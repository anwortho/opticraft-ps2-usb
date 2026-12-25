#if defined(PS2_PLATFORM) && defined(PS2_USB_AOA_BRIDGE)

#include "ps2/network/Ps2UsbAoaBridge.h"
#include "ps2/network/Ps2UsbAoaProtocol.h"

#include "platform/Log.h"
#include "platform/Mutex.h"
#include "ps2/system/Ps2IrxLoader.h"

#include <delaythread.h>
#include <kernel.h>
#include <sifrpc.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <vector>

namespace
{
// Must match ps2_aoa_irx/usb_aoa.c
constexpr unsigned int kUsbAoaRpcId       = 0x004F4301u;
constexpr int kRpcGetStatus               = 0x01;
constexpr int kRpcSendBulk                = 0x02;
constexpr int kRpcRecvBulk                = 0x03;

constexpr std::uint32_t kAoaStatusConnected = (1u << 0);
constexpr std::size_t kAoaMaxXferSize     = 1536;

struct alignas(64) AoaXfer
{
    std::uint32_t flags = 0;
    std::uint32_t length = 0;
    std::uint8_t data[kAoaMaxXferSize]{};
};

struct VirtualSocket
{
    bool inUse = false;
    bool isUdp = false;
    bool connected = false;
    bool connectFailed = false;
    bool remoteClosed = false;
    std::atomic_bool closing{false};
    std::deque<std::uint8_t> rxQueue;
};

SifRpcClientData_t s_client __attribute__((aligned(64)));
AoaXfer s_txRpc;
AoaXfer s_rxRpc;

PlatformMutex s_rpcMutex;
PlatformMutex s_stateMutex;
std::atomic_bool s_initialized{false};
std::atomic_bool s_phoneConnected{false};
VirtualSocket s_sockets[Ps2UsbAoaProto::kMaxSockets];
std::vector<std::uint8_t> s_rxStream;
int s_nextSocketId = 0;

bool bindRpcClient(int retries)
{
    for (int i = 0; i < retries; ++i)
    {
        if (SifBindRpc(&s_client, kUsbAoaRpcId, 0) >= 0 && s_client.server != nullptr)
            return true;
        DelayThread(100000); // 100 ms
    }
    return false;
}

std::uint32_t queryStatusLocked()
{
    s_txRpc.flags = 0;
    s_txRpc.length = 0;
    if (SifCallRpc(&s_client, kRpcGetStatus, 0,
                   &s_txRpc, sizeof(s_txRpc),
                   &s_txRpc, sizeof(s_txRpc),
                   nullptr, nullptr) < 0)
    {
        return 0;
    }
    return s_txRpc.flags;
}

bool sendRawFrameLocked(const std::uint8_t *frame, std::size_t len)
{
    if (len == 0 || len > kAoaMaxXferSize)
        return false;

    s_txRpc.flags = 0;
    s_txRpc.length = static_cast<std::uint32_t>(len);
    std::memcpy(s_txRpc.data, frame, len);

    if (SifCallRpc(&s_client, kRpcSendBulk, 0,
                   &s_txRpc, sizeof(s_txRpc),
                   &s_txRpc, sizeof(s_txRpc),
                   nullptr, nullptr) < 0)
    {
        return false;
    }
    return s_txRpc.flags != 0 && s_txRpc.length == len;
}

bool sendCommandFrame(std::uint8_t cmd, std::uint8_t socketId,
                      const void *payload, std::size_t payloadLen)
{
    std::uint8_t frame[Ps2UsbAoaProto::kMaxFrameSize];
    const std::size_t frameLen = Ps2UsbAoaProto::encodeFrame(
        frame, sizeof(frame), cmd, socketId, payload, payloadLen);
    if (frameLen == 0)
        return false;

    std::lock_guard<PlatformMutex> guard(s_rpcMutex);
    return sendRawFrameLocked(frame, frameLen);
}

void processIncomingFrame(const Ps2UsbAoaProto::FrameHeader &hdr, const std::uint8_t *payload)
{
    std::lock_guard<PlatformMutex> guard(s_stateMutex);
    if (hdr.socketId >= Ps2UsbAoaProto::kMaxSockets)
        return;

    VirtualSocket &sock = s_sockets[hdr.socketId];
    if (!sock.inUse)
        return;
    switch (hdr.cmd)
    {
    case Ps2UsbAoaProto::kCmdConnectOk:
        sock.connected = true;
        sock.connectFailed = false;
        break;

    case Ps2UsbAoaProto::kCmdConnectErr:
        sock.connected = false;
        sock.connectFailed = true;
        sock.remoteClosed = true;
        break;

    case Ps2UsbAoaProto::kCmdClose:
        sock.remoteClosed = true;
        break;

    case Ps2UsbAoaProto::kCmdData:
        if (hdr.length > 0 && sock.inUse)
        {
            constexpr std::size_t kMaxRxQueueBytes = 64 * 1024;
            if (sock.rxQueue.size() + hdr.length <= kMaxRxQueueBytes)
            {
                sock.rxQueue.insert(sock.rxQueue.end(), payload, payload + hdr.length);
            }
        }
        break;

    case Ps2UsbAoaProto::kCmdPong:
    default:
        break;
    }
}

void pumpIncomingOnce()
{
    std::uint8_t tempBuf[kAoaMaxXferSize];
    std::uint32_t gotBytes = 0;

    {
        std::lock_guard<PlatformMutex> guard(s_rpcMutex);
        const std::uint32_t st = queryStatusLocked();
        const bool connected = (st & kAoaStatusConnected) != 0;
        s_phoneConnected.store(connected, std::memory_order_release);
        if (!connected)
            return;

        s_rxRpc.flags = 0;
        s_rxRpc.length = static_cast<std::uint32_t>(kAoaMaxXferSize);
        if (SifCallRpc(&s_client, kRpcRecvBulk, 0,
                       &s_rxRpc, sizeof(s_rxRpc),
                       &s_rxRpc, sizeof(s_rxRpc),
                       nullptr, nullptr) < 0)
        {
            return;
        }
        if (s_rxRpc.flags == 0 || s_rxRpc.length == 0 || s_rxRpc.length > kAoaMaxXferSize)
            return;

        gotBytes = s_rxRpc.length;
        std::memcpy(tempBuf, s_rxRpc.data, gotBytes);
    }

    if (s_rxStream.size() + gotBytes > 32768)
        s_rxStream.clear();
    s_rxStream.insert(s_rxStream.end(), tempBuf, tempBuf + gotBytes);

    std::size_t offset = 0;
    while (offset + Ps2UsbAoaProto::kHeaderSize <= s_rxStream.size())
    {
        // Resync to magic "OC" (0x4F, 0x43) if ever misaligned
        if (s_rxStream[offset] != 0x43 || s_rxStream[offset + 1] != 0x4F)
        {
            ++offset;
            continue;
        }
        Ps2UsbAoaProto::FrameHeader hdr{};
        if (!Ps2UsbAoaProto::decodeHeader(s_rxStream.data() + offset, s_rxStream.size() - offset, hdr))
        {
            ++offset;
            continue;
        }
        const std::size_t frameTotal = Ps2UsbAoaProto::kHeaderSize + hdr.length;
        if (offset + frameTotal > s_rxStream.size())
            break; // Wait for remaining bytes in next USB transfer
        processIncomingFrame(hdr, s_rxStream.data() + offset + Ps2UsbAoaProto::kHeaderSize);
        offset += frameTotal;
    }
    if (offset > 0)
        s_rxStream.erase(s_rxStream.begin(), s_rxStream.begin() + static_cast<std::ptrdiff_t>(offset));
}
} // namespace

namespace Ps2UsbAoaBridge
{
bool initialize()
{
    if (s_initialized.load(std::memory_order_acquire))
        return true;

    MC_LOG_INFO("network", "[PS2-USB-AOA] Loading usb_aoa.irx\n");
    McLog::flush();

    // Keep uLaunchELF's live usbd.irx untouched on USB boots; load usbd.irx only as fallback.
    int modId = Ps2IrxLoader::load("irx/usb_aoa.irx", "host:usb_aoa.irx");
    if (modId < 0) {
        (void)Ps2IrxLoader::load("irx/usbd.irx", "host:usbd.irx");
        modId = Ps2IrxLoader::load("irx/usb_aoa.irx", "host:usb_aoa.irx");
    }
    MC_LOG_INFO("network", "[PS2-USB-AOA] usb_aoa.irx load result=%d\n", modId);

    if (!bindRpcClient(8))
    {
        MC_LOG_ERROR("network", "[PS2-USB-AOA] Failed to bind SIF RPC 0x%08X\n", kUsbAoaRpcId);
        return false;
    }

    s_initialized.store(true, std::memory_order_release);

    // Wait briefly for the Redmi 13C / Android phone to re-enumerate in AOA mode.
    for (int i = 0; i < 4; ++i)
    {
        std::uint32_t st = 0;
        {
            std::lock_guard<PlatformMutex> guard(s_rpcMutex);
            st = queryStatusLocked();
        }
        if ((st & kAoaStatusConnected) != 0)
        {
            s_phoneConnected.store(true, std::memory_order_release);
            MC_LOG_INFO("network", "[PS2-USB-AOA] Android phone connected in AOA mode!\n");
            McLog::flush();
            return true;
        }
        DelayThread(250000); // 250 ms
    }

    MC_LOG_WARN("network", "[PS2-USB-AOA] Driver ready, waiting for phone USB connection\n");
    McLog::flush();
    return true;
}

bool isReady()
{
    return s_initialized.load(std::memory_order_acquire);
}

bool isPhoneConnected()
{
    return s_phoneConnected.load(std::memory_order_acquire);
}

int openSocket(bool isUdp, const std::string &host, std::uint16_t port, int timeoutMs)
{
    if (!initialize())
        return -1;

    int socketId = -1;
    {
        std::lock_guard<PlatformMutex> guard(s_stateMutex);
        constexpr int kMax = static_cast<int>(Ps2UsbAoaProto::kMaxSockets);
        for (int n = 0; n < kMax; ++n)
        {
            const int i = (s_nextSocketId + n) % kMax;
            if (!s_sockets[i].inUse)
            {
                s_sockets[i].inUse = true;
                s_sockets[i].isUdp = isUdp;
                s_sockets[i].connected = false;
                s_sockets[i].connectFailed = false;
                s_sockets[i].remoteClosed = false;
                s_sockets[i].closing.store(false, std::memory_order_release);
                s_sockets[i].rxQueue.clear();
                socketId = i;
                s_nextSocketId = (i + 1) % kMax;
                break;
            }
        }
    }

    if (socketId < 0)
        return -1;

    std::uint8_t payload[Ps2UsbAoaProto::kMaxPayloadSize];
    const std::size_t payloadLen =
        Ps2UsbAoaProto::encodeConnectPayload(payload, sizeof(payload), host, port);
    if (payloadLen == 0)
    {
        closeSocket(socketId);
        return -1;
    }

    const std::uint8_t cmd = isUdp ? Ps2UsbAoaProto::kCmdConnectUdp : Ps2UsbAoaProto::kCmdConnectTcp;
    if (!sendCommandFrame(cmd, static_cast<std::uint8_t>(socketId), payload, payloadLen))
    {
        closeSocket(socketId);
        return -1;
    }

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs > 0 ? timeoutMs : 5000);
    while (std::chrono::steady_clock::now() < deadline)
    {
        pumpIncomingOnce();
        {
            std::lock_guard<PlatformMutex> guard(s_stateMutex);
            VirtualSocket &sock = s_sockets[socketId];
            if (sock.connected)
                return socketId;
            if (sock.connectFailed || sock.closing.load(std::memory_order_acquire))
                break;
        }
        DelayThread(5000);
    }

    closeSocket(socketId);
    return -1;
}

int recvData(int socketId, char *buffer, int length, int timeoutMs)
{
    if (socketId < 0 || socketId >= static_cast<int>(Ps2UsbAoaProto::kMaxSockets) ||
        buffer == nullptr || length <= 0)
    {
        return -1;
    }

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs > 0 ? timeoutMs : 0);

    for (;;)
    {
        {
            std::lock_guard<PlatformMutex> guard(s_stateMutex);
            VirtualSocket &sock = s_sockets[socketId];
            if (!sock.inUse || sock.closing.load(std::memory_order_acquire))
                return -1;

            if (!sock.rxQueue.empty())
            {
                const std::size_t n = std::min(static_cast<std::size_t>(length), sock.rxQueue.size());
                for (std::size_t i = 0; i < n; ++i)
                {
                    buffer[i] = static_cast<char>(sock.rxQueue.front());
                    sock.rxQueue.pop_front();
                }
                return static_cast<int>(n);
            }

            if (sock.remoteClosed)
                return 0;
        }

        for (int burst = 0; burst < 4; ++burst)
            pumpIncomingOnce();

        if (timeoutMs > 0 && std::chrono::steady_clock::now() >= deadline)
            return -1;

        DelayThread(500);
    }
}

bool sendData(int socketId, const char *buffer, int length)
{
    if (socketId < 0 || socketId >= static_cast<int>(Ps2UsbAoaProto::kMaxSockets) || buffer == nullptr)
        return false;
    if (length <= 0)
        return true;

    int offset = 0;
    while (offset < length)
    {
        const int chunk = std::min(length - offset, static_cast<int>(Ps2UsbAoaProto::kMaxPayloadSize));
        if (!sendCommandFrame(Ps2UsbAoaProto::kCmdData, static_cast<std::uint8_t>(socketId),
                              buffer + offset, static_cast<std::size_t>(chunk)))
        {
            return false;
        }
        offset += chunk;
    }
    return true;
}

void interruptSocket(int socketId)
{
    if (socketId < 0 || socketId >= static_cast<int>(Ps2UsbAoaProto::kMaxSockets))
        return;
    s_sockets[socketId].closing.store(true, std::memory_order_release);
}

void closeSocket(int socketId)
{
    if (socketId < 0 || socketId >= static_cast<int>(Ps2UsbAoaProto::kMaxSockets))
        return;

    bool shouldSendClose = false;
    {
        std::lock_guard<PlatformMutex> guard(s_stateMutex);
        VirtualSocket &sock = s_sockets[socketId];
        if (sock.inUse)
        {
            shouldSendClose = true;
            sock.inUse = false;
            sock.connected = false;
            sock.connectFailed = false;
            sock.remoteClosed = true;
            sock.closing.store(true, std::memory_order_release);
            sock.rxQueue.clear();
        }
    }

    if (shouldSendClose)
        (void)sendCommandFrame(Ps2UsbAoaProto::kCmdClose, static_cast<std::uint8_t>(socketId), nullptr, 0);
}
} // namespace Ps2UsbAoaBridge

#endif // PS2_PLATFORM && PS2_USB_AOA_BRIDGE

#if defined(PS2_PLATFORM) && defined(PS2_USB_AOA_BRIDGE)
extern "C" int mbedtls_hardware_poll(void *data, unsigned char *output, size_t length,
                                     size_t *outputLength)
{
    (void)data;
    static std::uint64_t state = 0x9E3779B97F4A7C15ULL;
    state ^= static_cast<std::uint64_t>(GetThreadId()) * 0xBF58476D1CE4E5B9ULL;
    state ^= reinterpret_cast<std::uintptr_t>(&state);
    for (size_t i = 0; i < length; ++i)
    {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        output[i] = static_cast<unsigned char>((state >> 32) & 0xFFu);
    }
    if (outputLength != nullptr)
        *outputLength = length;
    return 0;
}
#endif
