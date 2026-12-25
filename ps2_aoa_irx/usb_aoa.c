/*
 * OptiCraft Heritage PS2 — Android Open Accessory (AOA v1) USB Bridge IOP Driver
 *
 * Registers with PS2SDK usbd.irx as a USB Host driver, negotiates AOA v1 mode
 * with an attached Android phone (tested design for Redmi 13C / Android 13-14+),
 * claims Bulk IN/OUT endpoints, and exposes a lightweight SIF RPC server for
 * the Emotion Engine (EE) side of OptiCraft Heritage.
 *
 * Build with PS2SDK IOP toolchain (Makefile included).
 */

#include "irx_imports.h"

#define MODNAME "opticraft_usb_aoa"
IRX_ID(MODNAME, 1, 0);

/* Shared SIF RPC identifier (must match Ps2UsbAoaBridge.cpp) */
#define USB_AOA_RPC_ID         0x004F4301

/* RPC function codes */
#define USB_AOA_RPC_GET_STATUS 0x01
#define USB_AOA_RPC_SEND_BULK  0x02
#define USB_AOA_RPC_RECV_BULK  0x03

/* Status bitmask returned by USB_AOA_RPC_GET_STATUS */
#define AOA_STATUS_CONNECTED   (1 << 0)
#define AOA_STATUS_SWITCHING   (1 << 1)
#define AOA_STATUS_ERROR       (1 << 2)

/* Google AOA v1 Vendor / Product IDs */
#define AOA_VENDOR_ID          0x18D1
#define AOA_PRODUCT_ID         0x2D00
#define AOA_PRODUCT_ID_ADB     0x2D01

/* AOA v1 USB Control Requests */
#define AOA_REQ_GET_PROTOCOL   51
#define AOA_REQ_SEND_STRING    52
#define AOA_REQ_START          53

/* AOA string indices */
#define AOA_STR_MANUFACTURER   0
#define AOA_STR_MODEL          1
#define AOA_STR_DESCRIPTION    2
#define AOA_STR_VERSION        3
#define AOA_STR_URI            4
#define AOA_STR_SERIAL         5

/* Bulk packet sizing (bounded for IOP RAM budget) */
#define AOA_MAX_XFER_SIZE      1536
#define AOA_RPC_BUF_SIZE       1600

/* Must match EE-side RPC transfer structs (16-byte aligned) */
typedef struct {
    u32 flags;
    u32 length;
    u8  data[AOA_MAX_XFER_SIZE];
} aoa_xfer_t;

/* Accessory identity strings (must match android_usb_bridge/res/xml/accessory_filter.xml) */
static const char *g_aoaStrings[6] = {
    "OptiCraft",                                  /* Manufacturer */
    "PS2-USB-Bridge",                             /* Model */
    "OptiCraft Heritage PS2 USB Internet Bridge", /* Description */
    "1.0",                                        /* Version */
    "https://ocheritage.vercel.app",              /* URI */
    "PS2SLIM-001"                                 /* Serial */
};

/* Global driver state */
static int g_devId = -1;
static int g_epCtrl = -1;
static int g_epBulkIn = -1;
static int g_epBulkOut = -1;
static u16 g_bulkInMaxPkt = 64;
static u16 g_bulkOutMaxPkt = 64;
static volatile u32 g_status = 0;

static int g_ctrlSema = -1;
static int g_inSema = -1;
static int g_outSema = -1;
static int g_ctrlResult = -1;
static int g_inResult = -1;
static int g_outResult = -1;
static int g_inBytes = 0;
static int g_outBytes = 0;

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
    g_inBytes = bytes;
    SignalSema(g_inSema);
}

static void bulk_out_callback(int resultCode, int bytes, void *arg)
{
    (void)arg;
    g_outResult = resultCode;
    g_outBytes = bytes;
    SignalSema(g_outSema);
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
        AOA_REQ_SEND_STRING,
        0,
        index,
        (void *)str,
        len
    );
}

static int aoa_negotiate_accessory(int devId)
{
    int i;
    int rc;

    g_epCtrl = sceUsbdOpenPipe(devId, NULL);
    if (g_epCtrl < 0) {
        printf("[%s] Failed to open control pipe\n", MODNAME);
        return -1;
    }

    /* Step 1: Query AOA protocol version */
    g_aoaProtocol = 0;
    rc = aoa_control_transfer(
        USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        AOA_REQ_GET_PROTOCOL,
        0, 0,
        &g_aoaProtocol, sizeof(g_aoaProtocol)
    );
    if (rc < 0 || g_aoaProtocol < 1) {
        printf("[%s] Device does not report AOA support (rc=%d proto=%u)\n",
               MODNAME, rc, g_aoaProtocol);
        sceUsbdClosePipe(g_epCtrl);
        g_epCtrl = -1;
        return -1;
    }

    printf("[%s] Android AOA protocol v%u detected, sending identity strings\n",
           MODNAME, g_aoaProtocol);

    /* Step 2: Send accessory strings */
    for (i = 0; i < 6; ++i) {
        rc = aoa_send_string((u16)i, g_aoaStrings[i]);
        if (rc < 0) {
            printf("[%s] AOA SEND_STRING[%d] failed rc=%d\n", MODNAME, i, rc);
            sceUsbdClosePipe(g_epCtrl);
            g_epCtrl = -1;
            return -1;
        }
    }

    /* Step 3: Request switch into AOA mode (device will disconnect & re-enumerate) */
    g_status = AOA_STATUS_SWITCHING;
    rc = aoa_control_transfer(
        USB_DIR_OUT | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
        AOA_REQ_START,
        0, 0,
        NULL, 0
    );

    sceUsbdClosePipe(g_epCtrl);
    g_epCtrl = -1;

    if (rc < 0) {
        printf("[%s] AOA START failed rc=%d\n", MODNAME, rc);
        g_status = AOA_STATUS_ERROR;
        return -1;
    }

    printf("[%s] Switched phone into AOA accessory mode\n", MODNAME);
    return 0;
}

static int usb_probe(int devId)
{
    UsbDeviceDescriptor *devDesc = (UsbDeviceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_DEVICE);
    if (!devDesc)
        return 0;

    /* Ignore USB hubs and mass storage devices (keep user's flash drive untouched!) */
    if (devDesc->bDeviceClass == USB_CLASS_HUB)
        return 0;

    if (is_aoa_device(devDesc->idVendor, devDesc->idProduct)) {
        printf("[%s] Found device already in AOA mode (%04x:%04x)\n",
               MODNAME, devDesc->idVendor, devDesc->idProduct);
        return 1;
    }

    /* Probe composite/MTP/vendor Android phones when not already claimed */
    UsbInterfaceDescriptor *ifDesc = (UsbInterfaceDescriptor *)sceUsbdScanStaticDescriptor(
        devId, NULL, USB_DT_INTERFACE);
    if (ifDesc && ifDesc->bInterfaceClass == USB_CLASS_MASS_STORAGE) {
        /* NEVER touch the USB flash drive used for uLaunchELF/OptiCraft.elf */
        return 0;
    }

    /* Xiaomi/Redmi VID 0x2717, Google 0x18D1, or generic MTP/vendor Android phone */
    if (devDesc->idVendor == 0x2717 ||
        devDesc->idVendor == 0x18D1 ||
        devDesc->idVendor == 0x04E8 || /* Samsung */
        devDesc->idVendor == 0x22D9 || /* OPPO/Realme */
        devDesc->idVendor == 0x2D95) { /* Vivo */
        printf("[%s] Candidate Android device %04x:%04x\n",
               MODNAME, devDesc->idVendor, devDesc->idProduct);
        return 1;
    }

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

    /* If not yet in AOA accessory mode, negotiate switch and let it re-enumerate */
    if (!is_aoa_device(devDesc->idVendor, devDesc->idProduct)) {
        if (g_status & AOA_STATUS_CONNECTED)
            return -1;
        return aoa_negotiate_accessory(devId);
    }

    /* Select configuration 1 */
    g_epCtrl = sceUsbdOpenPipe(devId, NULL);
    if (g_epCtrl < 0)
        return -1;

    rc = sceUsbdSetConfiguration(g_epCtrl, cfgDesc->bConfigurationValue, ctrl_callback, NULL);
    if (rc == USB_RC_OK)
        WaitSema(g_ctrlSema);

    /* Find first interface's Bulk IN & Bulk OUT endpoints */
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

        if ((epDesc->bEndpointAddress & USB_ENDPOINT_DIR_MASK) == USB_DIR_IN &&
            g_epBulkIn < 0) {
            g_epBulkIn = sceUsbdOpenPipe(devId, epDesc);
            g_bulkInMaxPkt = (u16)(epDesc->wMaxPacketSizeLB | (epDesc->wMaxPacketSizeHB << 8));
        } else if ((epDesc->bEndpointAddress & USB_ENDPOINT_DIR_MASK) == USB_DIR_OUT &&
                   g_epBulkOut < 0) {
            g_epBulkOut = sceUsbdOpenPipe(devId, epDesc);
            g_bulkOutMaxPkt = (u16)(epDesc->wMaxPacketSizeLB | (epDesc->wMaxPacketSizeHB << 8));
        }
        if (g_epBulkIn >= 0 && g_epBulkOut >= 0)
            break;
    }

    if (g_epBulkIn < 0 || g_epBulkOut < 0) {
        printf("[%s] Failed to open AOA bulk pipes (in=%d out=%d)\n",
               MODNAME, g_epBulkIn, g_epBulkOut);
        if (g_epBulkIn >= 0) sceUsbdClosePipe(g_epBulkIn);
        if (g_epBulkOut >= 0) sceUsbdClosePipe(g_epBulkOut);
        sceUsbdClosePipe(g_epCtrl);
        g_epBulkIn = g_epBulkOut = g_epCtrl = -1;
        g_status = AOA_STATUS_ERROR;
        return -1;
    }

    g_devId = devId;
    g_status = AOA_STATUS_CONNECTED;
    printf("[%s] AOA bridge connected! inMax=%u outMax=%u\n",
           MODNAME, g_bulkInMaxPkt, g_bulkOutMaxPkt);
    return 0;
}

static int usb_disconnect,
    0(int devId)
{
    if (devId == g_devId) {
        printf("[%s] AOA device disconnected\n", MODNAME);
        g_status = 0;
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
    0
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
        int rc;
        u32 len = xfer->length;
        if (!(g_status & AOA_STATUS_CONNECTED) || g_epBulkOut < 0 || len == 0 || len > AOA_MAX_XFER_SIZE) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        memcpy(g_txBuf, xfer->data, len);
        rc = sceUsbdBulkTransfer(g_epBulkOut, g_txBuf, (int)len, NULL, bulk_out_callback, NULL);
        if (rc != USB_RC_OK) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        WaitSema(g_outSema);
        if (g_outResult == USB_RC_OK) {
            xfer->flags = 1;
            xfer->length = (u32)g_outBytes;
        } else {
            xfer->flags = 0;
            xfer->length = 0;
        }
        return xfer;
    }

    case USB_AOA_RPC_RECV_BULK: {
        int rc;
        u32 reqLen = xfer->length;
        if (!(g_status & AOA_STATUS_CONNECTED) || g_epBulkIn < 0) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        if (reqLen == 0 || reqLen > AOA_MAX_XFER_SIZE)
            reqLen = AOA_MAX_XFER_SIZE;

        rc = sceUsbdBulkTransfer(g_epBulkIn, g_rxBuf, (int)reqLen, NULL, bulk_in_callback, NULL);
        if (rc != USB_RC_OK) {
            xfer->flags = 0;
            xfer->length = 0;
            return xfer;
        }
        WaitSema(g_inSema);
        if (g_inResult == USB_RC_OK && g_inBytes > 0) {
            memcpy(xfer->data, g_rxBuf, (u32)g_inBytes);
            xfer->flags = 1;
            xfer->length = (u32)g_inBytes;
        } else {
            xfer->flags = 0;
            xfer->length = 0;
        }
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
    int thid;
    int rc;

    (void)argc;
    (void)argv;

    sema.attr = 0;
    sema.option = 0;
    sema.initial = 0;
    sema.max = 1;

    g_ctrlSema = CreateSema(&sema);
    g_inSema   = CreateSema(&sema);
    g_outSema  = CreateSema(&sema);
    if (g_ctrlSema < 0 || g_inSema < 0 || g_outSema < 0) {
        printf("[%s] Failed to create semaphores\n", MODNAME);
        return MODULE_NO_RESIDENT_END;
    }

    rc = sceUsbdRegisterLdd(&g_aoaDriver);
    if (rc != USB_RC_OK) {
        printf("[%s] sceUsbdRegisterLdd failed rc=%d\n", MODNAME, rc);
        return MODULE_NO_RESIDENT_END;
    }

    th.attr = TH_C;
    th.option = 0;
    th.thread = rpc_thread;
    th.stacksize = 0x1000;
    th.priority = 0x24;
    thid = CreateThread(&th);
    if (thid < 0) {
        printf("[%s] Failed to create RPC thread\n", MODNAME);
        return MODULE_NO_RESIDENT_END;
    }
    StartThread(thid, NULL);

    printf("[%s] Loaded and listening on SIF RPC 0x%08X\n", MODNAME, USB_AOA_RPC_ID);
    return MODULE_RESIDENT_END;
}
