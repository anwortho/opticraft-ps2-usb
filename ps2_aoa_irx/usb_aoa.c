#include "irx_imports.h"

#define MODNAME "opticraft_usb_aoa"
IRX_ID(MODNAME, 1, 0);

#define USB_AOA_RPC_ID         0x004F4301
#define USB_AOA_RPC_GET_STATUS 0x01
#define USB_AOA_RPC_SEND_BULK  0x02
#define USB_AOA_RPC_RECV_BULK  0x03

#define AOA_STATUS_CONNECTED   (1 << 0)
#define AOA_STATUS_SWITCHING   (1 << 1)
#define AOA_STATUS_ERROR       (1 << 2)

#define AOA_VENDOR_ID          0x18D1
#define AOA_PRODUCT_ID         0x2D00
#define AOA_PRODUCT_ID_ADB     0x2D01

#define AOA_REQ_GET_PROTOCOL   51
#define AOA_REQ_SEND_STRING    52
#define AOA_REQ_START          53

#define AOA_MAX_XFER_SIZE      1536
#define AOA_RPC_BUF_SIZE       1600

typedef struct {
    u32 flags;
    u32 length;
    u8  data[AOA_MAX_XFER_SIZE];
} aoa_xfer_t;

static const char *g_aoaStrings[6] = {
    "OptiCraft",
    "PS2-USB-Bridge",
    "OptiCraft Heritage PS2 USB Internet Bridge",
    "1.0",
    "https://ocheritage.vercel.app",
    "PS2SLIM-001"
};

static int g_devId = -1;
static int g_epCtrl = -1;
static int g_epBulkIn = -1;
static int g_epBulkOut = -1;
static u16 g_bulkInMaxPkt = 64;
static u16 g_bulkOutMaxPkt = 64;
static volatile u32 g_status = 0;

static int g_ctrlSema = -1;
static volatile int g_ctrlResult = -1;

/* Non-blocking async Bulk IN / OUT state (never hangs the game!) */
static volatile int g_rxState = 0; /* 0=idle, 1=reading, 2=data ready */
static volatile int g_inBytes = 0;
static volatile int g_inResult = -1;

static volatile int g_txBusy = 0;
static volatile int g_outBytes = 0;
static volatile int g_outResult = -1;

static u16 g_aoaProtocol __attribute__((aligned(16)));
static u8  g_rpcBuf[AOA_RPC_BUF_SIZE] __attribute__((aligned(16)));
static u8  g_rxBuf[AOA_MAX_XFER_SIZE] __attribute__((aligned(16)));
static u8  g_txBuf[AOA_MAX_XFER_SIZE] __attribute__((aligned(16)));

static SifRpcDataQueue_t  g_rpcQueue __attribute__((aligned(16)));
static SifRpcServerData_t g_rpcServer __attribute__((aligned(16)));

static int is_aoa_device(u16 vid, u16 pid)
{
    return (vid == AOA_VENDOR_ID) &&
           (pid == AOA_PRODUCT_ID || pid == AOA_PRODUCT_ID_ADB);
}

static void ctrl_callback(int resultCode, int bytes, void *arg)
{
    (void)bytes;
    (void)arg;
    g_ctrlResult = resultCode;
    SignalSema(g_ctrlSema);
}

static void bulk_in_callback(int resultCode, int bytes, void *arg)
{
    (void)arg;
    g_inResult = resultCode;
    if (resultCode == USB_RC_OK && bytes > 0) {
        g_inBytes = bytes;
        g_rxState = 2;
    } else {
        g_inBytes = 0;
        g_rxState = 0;
    }
}

static void bulk_out_callback(int resultCode, int bytes, void *arg)
{
    (void)arg;
    g_outResult = resultCode;
    g_outBytes = bytes;
    g_txBusy = 0;
}

static void start_async_rx(void)
{
    int rc;
    if (!(g_status & AOA_STATUS_CONNECTED) || g_epBulkIn < 0 || g_rxState != 0)
        return;
    g_rxState = 1;
    rc = sceUsbdBulkTransfer(g_epBulkIn, g_rxBuf, AOA_MAX_XFER_SIZE, bulk_in_callback, NULL);
    if (rc != USB_RC_OK) {
        g_rxState = 0;
    }
}

static int aoa_control_transfer(u8 bmRequestType, u8 bRequest, u16 wValue,
                                u16 wIndex, void *data, u16 wLength)
{
    int rc;
    if (g_epCtrl < 0)
        return -1;
    rc = sceUsbdControlTransfer(g_epCtrl, bmRequestType, bRequest, wValue,
                                wIndex, wLength, data, ctrl_callback, NULL);
    if (rc != USB_RC_OK)
        return -rc;
    WaitSema(g_ctrlSema);
    return (g_ctrlResult == USB_RC_OK) ? 0 : -g_ctrlResult;
}

static int aoa_send_string(u16 index, const char *str)
{
    u16 len = (u16)(strlen(str) + 1);
    return aoa_control_transfer(
        USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        AOA_REQ_SEND_STRING, 0, index, (void *)str, len);
}

static int aoa_negotiate_accessory(int devId)
{
    int i, rc;
    g_epCtrl = sceUsbdOpenPipe(devId, NULL);
    if (g_epCtrl < 0)
        return -1;

    g_aoaProtocol = 0;
    rc = aoa_control_transfer(
        USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        AOA_REQ_GET_PROTOCOL, 0, 0, &g_aoaProtocol, sizeof(g_aoaProtocol));
    if (rc < 0 || g_aoaProtocol < 1) {
        sceUsbdClosePipe(g_epCtrl);
        g_epCtrl = -1;
        return -1;
    }

    for (i = 0; i < 6; ++i) {
        rc = aoa_send_string((u16)i, g_aoaStrings[i]);
        if (rc < 0) {
            sceUsbdClosePipe(g_epCtrl);
            g_epCtrl = -1;
            return -1;
        }
    }

    g_status = AOA_STATUS_SWITCHING;
    rc = aoa_control_transfer(
        USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        AOA_REQ_START, 0, 0, NULL, 0);
    sceUsbdClosePipe(g_epCtrl);
    g_epCtrl = -1;

    if (rc < 0) {
        g_status = AOA_STATUS_ERROR;
        return -1;
    }
    return 0;
}

static int usb_probe(int devId)
{
    UsbDeviceDescriptor *devDesc = (UsbDeviceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_DEVICE);
    UsbInterfaceDescriptor *ifDesc;
    if (!devDesc)
        return 0;
    if (devDesc->bDeviceClass == USB_CLASS_HUB)
        return 0;
    if (is_aoa_device(devDesc->idVendor, devDesc->idProduct))
        return 1;
    ifDesc = (UsbInterfaceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_INTERFACE);
    if (ifDesc && ifDesc->bInterfaceClass == USB_CLASS_MASS_STORAGE)
        return 0;
    if (devDesc->idVendor == 0x2717 || devDesc->idVendor == 0x18D1 ||
        devDesc->idVendor == 0x04E8 || devDesc->idVendor == 0x22D9 ||
        devDesc->idVendor == 0x2D95)
        return 1;
    return 0;
}

static int usb_connect(int devId)
{
    UsbDeviceDescriptor *devDesc = (UsbDeviceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_DEVICE);
    UsbConfigDescriptor *cfgDesc = (UsbConfigDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_CONFIG);
    UsbInterfaceDescriptor *ifDesc;
    UsbEndpointDescriptor *epDesc;
    void *ptr;
    int rc;

    if (!devDesc || !cfgDesc)
        return -1;
    if (!is_aoa_device(devDesc->idVendor, devDesc->idProduct)) {
        if (g_status & AOA_STATUS_CONNECTED)
            return -1;
        return aoa_negotiate_accessory(devId);
    }

    g_epCtrl = sceUsbdOpenPipe(devId, NULL);
    if (g_epCtrl < 0)
        return -1;

    rc = sceUsbdSetConfiguration(g_epCtrl, cfgDesc->bConfigurationValue, ctrl_callback, NULL);
    if (rc == USB_RC_OK)
        WaitSema(g_ctrlSema);

    g_epBulkIn = -1;
    g_epBulkOut = -1;
    ifDesc = (UsbInterfaceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, cfgDesc, USB_DT_INTERFACE);
    if (!ifDesc) {
        sceUsbdClosePipe(g_epCtrl);
        g_epCtrl = -1;
        return -1;
    }

    ptr = ifDesc;
    while ((epDesc = (UsbEndpointDescriptor *)sceUsbdScanStaticDescriptor(
                devId, ptr, USB_DT_ENDPOINT)) != NULL) {
        ptr = epDesc;
        if ((epDesc->bmAttributes & USB_ENDPOINT_XFERTYPE_MASK) != USB_ENDPOINT_XFER_BULK)
            continue;
        if ((epDesc->bEndpointAddress & USB_ENDPOINT_DIR_MASK) == USB_DIR_IN && g_epBulkIn < 0) {
            g_epBulkIn = sceUsbdOpenPipe(devId, epDesc);
            g_bulkInMaxPkt = (u16)(epDesc->wMaxPacketSizeLB | (epDesc->wMaxPacketSizeHB << 8));
        } else if ((epDesc->bEndpointAddress & USB_ENDPOINT_DIR_MASK) == USB_DIR_OUT && g_epBulkOut < 0) {
            g_epBulkOut = sceUsbdOpenPipe(devId, epDesc);
            g_bulkOutMaxPkt = (u16)(epDesc->wMaxPacketSizeLB | (epDesc->wMaxPacketSizeHB << 8));
        }
        if (g_epBulkIn >= 0 && g_epBulkOut >= 0)
            break;
    }

    if (g_epBulkIn < 0 || g_epBulkOut < 0) {
        if (g_epBulkIn >= 0) sceUsbdClosePipe(g_epBulkIn);
        if (g_epBulkOut >= 0) sceUsbdClosePipe(g_epBulkOut);
        sceUsbdClosePipe(g_epCtrl);
        g_epBulkIn = g_epBulkOut = g_epCtrl = -1;
        g_status = AOA_STATUS_ERROR;
        return -1;
    }

    g_devId = devId;
    g_rxState = 0;
    g_txBusy = 0;
    g_status = AOA_STATUS_CONNECTED;
    start_async_rx();
    printf("[%s] AOA connected (async)! inMax=%u outMax=%u\n", MODNAME, g_bulkInMaxPkt, g_bulkOutMaxPkt);
    return 0;
}

static int usb_disconnect(int devId)
{
    if (devId == g_devId) {
        g_status = 0;
        g_rxState = 0;
        g_txBusy = 0;
        if (g_epBulkIn >= 0) { sceUsbdClosePipe(g_epBulkIn); g_epBulkIn = -1; }
        if (g_epBulkOut >= 0) { sceUsbdClosePipe(g_epBulkOut); g_epBulkOut = -1; }
        if (g_epCtrl >= 0) { sceUsbdClosePipe(g_epCtrl); g_epCtrl = -1; }
        g_devId = -1;
    }
    return 0;
}

static sceUsbdLddOps g_aoaDriver = {
    NULL, NULL,
    "opticraft_aoa",
    usb_probe,
    usb_connect,
    usb_disconnect,
    0, 0, 0
};

static void *rpc_handler(int cmd, void *buf, int size)
{
    aoa_xfer_t *xfer = (aoa_xfer_t *)buf;
    (void)size;

    switch (cmd) {
    case USB_AOA_RPC_GET_STATUS:
        xfer->flags = g_status;
        xfer->length = 0;
        return xfer;

    case USB_AOA_RPC_SEND_BULK: {
        int rc, wait;
        u32 len = xfer->length;
        if (!(g_status & AOA_STATUS_CONNECTED) || g_epBulkOut < 0 ||
            len == 0 || len > AOA_MAX_XFER_SIZE || g_txBusy) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        g_txBusy = 1;
        g_outResult = -1;
        g_outBytes = 0;
        memcpy(g_txBuf, xfer->data, len);
        rc = sceUsbdBulkTransfer(g_epBulkOut, g_txBuf, (int)len, bulk_out_callback, NULL);
        if (rc != USB_RC_OK) {
            g_txBusy = 0;
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        /* Bounded 200 ms wait so the game can NEVER freeze */
        for (wait = 0; wait < 100 && g_txBusy; ++wait) {
            DelayThread(2000);
        }
        if (!g_txBusy && g_outResult == USB_RC_OK) {
            xfer->flags = 1;
            xfer->length = (u32)g_outBytes;
        } else {
            xfer->flags = 0;
            xfer->length = 0;
        }
        return xfer;
    }

    case USB_AOA_RPC_RECV_BULK: {
        if (!(g_status & AOA_STATUS_CONNECTED) || g_epBulkIn < 0) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        if (g_rxState == 2 && g_inBytes > 0) {
            u32 n = (u32)g_inBytes;
            if (n > AOA_MAX_XFER_SIZE) n = AOA_MAX_XFER_SIZE;
            memcpy(xfer->data, g_rxBuf, n);
            xfer->flags = 1;
            xfer->length = n;
            g_rxState = 0;
            start_async_rx();
            return xfer;
        }
        if (g_rxState == 0) {
            start_async_rx();
        }
        /* Never block waiting for incoming USB packet */
        xfer->flags = 0;
        xfer->length = 0;
        return xfer;
    }

    default:
        xfer->flags = 0;
        xfer->length = 0;
        return xfer;
    }
}

static void rpc_thread(void *arg)
{
    (void)arg;
    sceSifSetRpcQueue(&g_rpcQueue, GetThreadId());
    sceSifRegisterRpc(&g_rpcServer, USB_AOA_RPC_ID, rpc_handler, g_rpcBuf, NULL, NULL, &g_rpcQueue);
    sceSifRpcLoop(&g_rpcQueue);
}

int _start(int argc, char *argv[])
{
    iop_sema_t sema;
    iop_thread_t th;
    int thid, rc;
    (void)argc;
    (void)argv;

    sema.attr = 0;
    sema.option = 0;
    sema.initial = 0;
    sema.max = 1;

    g_ctrlSema = CreateSema(&sema);
    if (g_ctrlSema < 0)
        return MODULE_NO_RESIDENT_END;

    rc = sceUsbdRegisterLdd(&g_aoaDriver);
    if (rc != USB_RC_OK)
        return MODULE_NO_RESIDENT_END;

    th.attr = TH_C;
    th.option = 0;
    th.thread = rpc_thread;
    th.stacksize = 0x1000;
    th.priority = 0x24;
    thid = CreateThread(&th);
    if (thid < 0)
        return MODULE_NO_RESIDENT_END;
    StartThread(thid, NULL);

    printf("[%s] Ready on RPC 0x%08X (async)\n", MODNAME, USB_AOA_RPC_ID);
    return MODULE_RESIDENT_END;
}
