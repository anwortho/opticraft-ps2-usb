#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace Ps2UsbAoaProto
{
constexpr std::uint16_t kMagic = 0x4F43u; // "OC" (OptiCraft)
constexpr std::size_t kHeaderSize = 8;
constexpr std::size_t kMaxPayloadSize = 1400;
constexpr std::size_t kMaxFrameSize = kHeaderSize + kMaxPayloadSize;
constexpr std::size_t kMaxSockets = 8;

// Commands sent over USB AOA Bulk IN/OUT (little-endian framing)
enum Cmd : std::uint8_t
{
    kCmdConnectTcp = 0x01,
    kCmdConnectUdp = 0x02,
    kCmdData       = 0x03,
    kCmdClose      = 0x04,
    kCmdPing       = 0x05,

    kCmdConnectOk  = 0x81,
    kCmdConnectErr = 0x82,
    kCmdPong       = 0x83,
};

struct FrameHeader
{
    std::uint16_t magic = 0;
    std::uint8_t cmd = 0;
    std::uint8_t socketId = 0;
    std::uint16_t length = 0;
    std::uint16_t flags = 0;
};

inline void writeU16Le(std::uint8_t *dst, std::uint16_t value)
{
    dst[0] = static_cast<std::uint8_t>(value & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
}

inline std::uint16_t readU16Le(const std::uint8_t *src)
{
    return static_cast<std::uint16_t>(src[0]) |
           (static_cast<std::uint16_t>(src[1]) << 8);
}

inline std::size_t encodeFrame(std::uint8_t *out, std::size_t outCapacity,
                               std::uint8_t cmd, std::uint8_t socketId,
                               const void *payload, std::size_t payloadLen,
                               std::uint16_t flags = 0)
{
    if (out == nullptr || payloadLen > kMaxPayloadSize || outCapacity < kHeaderSize + payloadLen)
        return 0;

    writeU16Le(out + 0, kMagic);
    out[2] = cmd;
    out[3] = socketId;
    writeU16Le(out + 4, static_cast<std::uint16_t>(payloadLen));
    writeU16Le(out + 6, flags);

    if (payloadLen > 0 && payload != nullptr)
        std::memcpy(out + kHeaderSize, payload, payloadLen);

    return kHeaderSize + payloadLen;
}

inline bool decodeHeader(const std::uint8_t *in, std::size_t inLen, FrameHeader &out)
{
    if (in == nullptr || inLen < kHeaderSize)
        return false;

    const std::uint16_t magic = readU16Le(in + 0);
    if (magic != kMagic)
        return false;

    const std::uint16_t length = readU16Le(in + 4);
    if (length > kMaxPayloadSize)
        return false;

    out.magic = magic;
    out.cmd = in[2];
    out.socketId = in[3];
    out.length = length;
    out.flags = readU16Le(in + 6);
    return true;
}

inline std::size_t encodeConnectPayload(std::uint8_t *out, std::size_t outCapacity,
                                        const std::string &host, std::uint16_t port)
{
    if (out == nullptr || host.empty() || host.size() > 255)
        return 0;
    const std::size_t needed = 3 + host.size();
    if (outCapacity < needed || needed > kMaxPayloadSize)
        return 0;

    writeU16Le(out + 0, port);
    out[2] = static_cast<std::uint8_t>(host.size());
    std::memcpy(out + 3, host.data(), host.size());
    return needed;
}

inline bool decodeConnectPayload(const std::uint8_t *in, std::size_t inLen,
                                 std::string &host, std::uint16_t &port)
{
    if (in == nullptr || inLen < 4)
        return false;
    port = readU16Le(in + 0);
    const std::size_t hostLen = in[2];
    if (hostLen == 0 || inLen != 3 + hostLen)
        return false;
    host.assign(reinterpret_cast<const char *>(in + 3), hostLen);
    return true;
}
} // namespace Ps2UsbAoaProto
