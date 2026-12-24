#include "pc/DiscordRichPresence.h"

#if PLATFORM_PC

#include "platform/Log.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <cerrno>
#include <unistd.h>
#endif

// Discord application (client) id. Empty by default so the feature is a
// harmless no-op until the developer registers an application and passes
// -DOPTICRAFT_DISCORD_CLIENT_ID=<id>; the same value can be overridden at
// runtime through the OPTICRAFT_DISCORD_CLIENT_ID environment variable.
#ifndef OPTICRAFT_DISCORD_CLIENT_ID
#define OPTICRAFT_DISCORD_CLIENT_ID ""
#endif

namespace DiscordRichPresence
{
namespace
{
    // Discord IPC opcodes (see discord.com/developers/docs/topics/rpc).
    const uint32_t OP_HANDSHAKE = 0;
    const uint32_t OP_FRAME = 1;
    const uint32_t OP_CLOSE = 2;
    const uint32_t OP_PING = 3;
    const uint32_t OP_PONG = 4;

    // Registered Rich Presence asset key (upload the dirt tile from terrain.png
    // to the application's Rich Presence assets under this name).
    const char *PRESENCE_LARGE_IMAGE = "dirt";
    const char *PRESENCE_LARGE_TEXT = "OptiCraft: Heritage Edition";

    const long long CONNECT_RETRY_MS = 10000;
    const long long RECONNECT_DELAY_MS = 5000;
    const long long HANDSHAKE_TIMEOUT_MS = 10000;
    const long long PING_INTERVAL_MS = 30000;

    bool s_initialized = false;
    bool s_enabled = false;
    std::string s_clientId;

    bool s_connected = false;
    bool s_handshaking = false;

#if defined(_WIN32)
    HANDLE s_pipe = INVALID_HANDLE_VALUE;
#else
    int s_fd = -1;
#endif

    long long s_nextConnectAttemptMs = 0;
    long long s_handshakeDeadlineMs = 0;
    long long s_lastPingMs = 0;

    bool s_hasWorld = false;
    std::string s_worldName;
    int_t s_dimension = 0;
    bool s_presenceDirty = false;
    long long s_sessionStartMs = 0;

    std::vector<unsigned char> s_readBuffer;

    long long monotonicMs()
    {
        return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    long long epochMs()
    {
        return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }

    uint32_t readLE32(const unsigned char *p)
    {
        return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }

    void writeLE32(unsigned char *p, uint32_t v)
    {
        p[0] = (unsigned char)(v & 0xFF);
        p[1] = (unsigned char)((v >> 8) & 0xFF);
        p[2] = (unsigned char)((v >> 16) & 0xFF);
        p[3] = (unsigned char)((v >> 24) & 0xFF);
    }

    // ── Platform transport ──────────────────────────────────────────────────

#if defined(_WIN32)
    bool connectionOpen() { return s_pipe != INVALID_HANDLE_VALUE; }

    void closeConnection()
    {
        if (s_pipe != INVALID_HANDLE_VALUE)
        {
            CloseHandle(s_pipe);
            s_pipe = INVALID_HANDLE_VALUE;
        }
    }

    bool openConnection()
    {
        for (int i = 0; i < 10; ++i)
        {
            const std::string path = "\\\\.\\pipe\\discord-ipc-" + std::to_string(i);
            HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                   OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE)
            {
                s_pipe = h;
                return true;
            }
        }
        return false;
    }

    bool writeAll(const void *data, size_t size)
    {
        if (!connectionOpen())
            return false;
        const char *p = static_cast<const char *>(data);
        size_t remaining = size;
        while (remaining > 0)
        {
            DWORD written = 0;
            if (!WriteFile(s_pipe, p, (DWORD)remaining, &written, nullptr) || written == 0)
                return false;
            p += written;
            remaining -= written;
        }
        return true;
    }

    bool bytesAvailable()
    {
        if (!connectionOpen())
            return false;
        DWORD available = 0;
        if (!PeekNamedPipe(s_pipe, nullptr, 0, nullptr, &available, nullptr))
            return false;
        return available > 0;
    }

    int readSome(void *data, size_t size)
    {
        if (!connectionOpen())
            return -1;
        DWORD read = 0;
        if (!ReadFile(s_pipe, data, (DWORD)size, &read, nullptr))
            return -1;
        return (int)read;
    }
#else
    bool connectionOpen() { return s_fd >= 0; }

    void closeConnection()
    {
        if (s_fd >= 0)
        {
            ::close(s_fd);
            s_fd = -1;
        }
    }

    bool openConnection()
    {
        const char *base = std::getenv("XDG_RUNTIME_DIR");
        if (base == nullptr || *base == '\0') base = std::getenv("TMPDIR");
        if (base == nullptr || *base == '\0') base = std::getenv("TMP");
        if (base == nullptr || *base == '\0') base = std::getenv("TEMP");
        if (base == nullptr || *base == '\0') base = "/tmp";
        const std::string dir(base);

        for (int i = 0; i < 10; ++i)
        {
            const std::string path = dir + "/discord-ipc-" + std::to_string(i);
            const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0)
                return false;

            struct sockaddr_un addr;
            std::memset(&addr, 0, sizeof(addr));
            addr.sun_family = AF_UNIX;
            if (path.size() >= sizeof(addr.sun_path))
            {
                ::close(fd);
                continue;
            }
            std::memcpy(addr.sun_path, path.c_str(), path.size() + 1);

            if (::connect(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) == 0)
            {
                s_fd = fd;
#if defined(SO_NOSIGPIPE)
                int one = 1;
                ::setsockopt(s_fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
                return true;
            }
            ::close(fd);
        }
        return false;
    }

    bool writeAll(const void *data, size_t size)
    {
        if (!connectionOpen())
            return false;
        const char *p = static_cast<const char *>(data);
        size_t remaining = size;
        while (remaining > 0)
        {
#if defined(MSG_NOSIGNAL)
            const int flags = MSG_NOSIGNAL;
#else
            const int flags = 0;
#endif
            const ssize_t n = ::send(s_fd, p, remaining, flags);
            if (n < 0)
            {
                if (errno == EINTR)
                    continue;
                return false;
            }
            if (n == 0)
                return false;
            p += n;
            remaining -= (size_t)n;
        }
        return true;
    }

    bool bytesAvailable()
    {
        if (!connectionOpen())
            return false;
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(s_fd, &readSet);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 0;
        const int rc = ::select(s_fd + 1, &readSet, nullptr, nullptr, &tv);
        return rc > 0 && FD_ISSET(s_fd, &readSet) != 0;
    }

    int readSome(void *data, size_t size)
    {
        if (!connectionOpen())
            return -1;
        const ssize_t n = ::recv(s_fd, data, size, 0);
        if (n < 0)
            return errno == EINTR ? 0 : -1;
        return (int)n;
    }
#endif

    // ── JSON / payload helpers ──────────────────────────────────────────────

    std::string jsonEscape(const std::string &s)
    {
        std::string out;
        out.reserve(s.size() + 8);
        for (unsigned char c : s)
        {
            switch (c)
            {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                default:
                    if (c < 0x20)
                    {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    }
                    else
                    {
                        out += (char)c;
                    }
                    break;
            }
        }
        return out;
    }

    // Discord caps activity strings at 128 bytes. Truncate without splitting a
    // UTF-8 code point.
    std::string truncateUtf8(const std::string &s, size_t maxBytes)
    {
        if (s.size() <= maxBytes)
            return s;
        size_t end = maxBytes;
        while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80)
            --end;
        return s.substr(0, end);
    }

    std::string dimensionName(int_t dimension)
    {
        switch (dimension)
        {
            case 0: return "Overworld";
            case -1: return "Nether";
            case 1: return "The End";
            default: return "Dimension " + std::to_string(dimension);
        }
    }

    std::string pidString()
    {
#if defined(_WIN32)
        return std::to_string(static_cast<long long>(GetCurrentProcessId()));
#else
        return std::to_string(static_cast<long long>(::getpid()));
#endif
    }

    bool sendFrame(uint32_t opcode, const std::string &payload)
    {
        std::vector<unsigned char> packet(8 + payload.size());
        writeLE32(&packet[0], opcode);
        writeLE32(&packet[4], static_cast<uint32_t>(payload.size()));
        if (!payload.empty())
            std::memcpy(&packet[8], payload.data(), payload.size());
        return writeAll(packet.data(), packet.size());
    }

    std::string activityArgs(const std::string &activity)
    {
        return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + pidString() +
               ",\"activity\":" + activity + "},\"nonce\":\"" + std::to_string(epochMs()) + "\"}";
    }

    bool sendClearActivity()
    {
        return sendFrame(OP_FRAME, activityArgs("null"));
    }

    bool sendPresence()
    {
        std::string activity = "null";
        if (s_hasWorld)
        {
            std::string details = s_worldName.empty() ? std::string("Playing") : s_worldName;
            details += " - " + dimensionName(s_dimension);
            details = truncateUtf8(details, 128);

            activity = "{\"details\":\"" + jsonEscape(details) + "\"";
            activity += ",\"timestamps\":{\"start\":" + std::to_string(s_sessionStartMs) + "}";
            activity += ",\"assets\":{\"large_image\":\"" + jsonEscape(PRESENCE_LARGE_IMAGE) +
                        "\",\"large_text\":\"" + jsonEscape(PRESENCE_LARGE_TEXT) + "\"}}";
        }
        return sendFrame(OP_FRAME, activityArgs(activity));
    }

    // ── Connection state machine ────────────────────────────────────────────

    void disconnect(const char *reason)
    {
        closeConnection();
        s_connected = false;
        s_handshaking = false;
        s_readBuffer.clear();
        s_nextConnectAttemptMs = monotonicMs() + RECONNECT_DELAY_MS;
        if (reason != nullptr)
            MC_LOG_INFO("discord", "Disconnected from Discord IPC (%s)\n", reason);
    }

    void handleFrame(uint32_t opcode, const std::string &payload)
    {
        if (opcode == OP_PING)
        {
            sendFrame(OP_PONG, payload);
            return;
        }
        if (opcode == OP_CLOSE)
        {
            MC_LOG_WARN("discord", "Discord closed the IPC connection: %s\n", payload.c_str());
            disconnect(nullptr);
            return;
        }
        if (opcode != OP_FRAME)
            return;

        if (s_handshaking && !s_connected)
        {
            const bool ready = payload.find("\"evt\":\"READY\"") != std::string::npos ||
                               payload.find("\"evt\": \"READY\"") != std::string::npos;
            const bool error = payload.find("\"evt\":\"ERROR\"") != std::string::npos ||
                               payload.find("\"evt\": \"ERROR\"") != std::string::npos ||
                               payload.find("\"cmd\":\"ERROR\"") != std::string::npos ||
                               payload.find("\"cmd\": \"ERROR\"") != std::string::npos;
            if (ready)
            {
                s_connected = true;
                s_handshaking = false;
                s_lastPingMs = monotonicMs();
                s_presenceDirty = true;
                MC_LOG_INFO("discord", "Connected to Discord Rich Presence\n");
            }
            else if (error)
            {
                MC_LOG_WARN("discord", "Discord rejected the handshake: %s\n", payload.c_str());
                disconnect(nullptr);
            }
        }
    }

    void parseFrames()
    {
        while (s_readBuffer.size() >= 8)
        {
            const uint32_t opcode = readLE32(&s_readBuffer[0]);
            const uint32_t length = readLE32(&s_readBuffer[4]);
            if (s_readBuffer.size() < 8 + static_cast<size_t>(length))
                break;
            std::string payload;
            if (length > 0)
                payload.assign(reinterpret_cast<const char *>(&s_readBuffer[8]), length);
            s_readBuffer.erase(s_readBuffer.begin(), s_readBuffer.begin() + 8 + length);
            handleFrame(opcode, payload);
        }
    }

    void pumpReads()
    {
        int guard = 0;
        while (bytesAvailable() && guard++ < 64)
        {
            unsigned char temp[4096];
            const int n = readSome(temp, sizeof(temp));
            if (n < 0)
            {
                disconnect("read error");
                return;
            }
            if (n == 0)
                break;
            s_readBuffer.insert(s_readBuffer.end(), temp, temp + n);
        }
        parseFrames();
    }
}

bool isConfigured()
{
    initialize();
    return !s_clientId.empty();
}

void initialize()
{
    if (s_initialized)
        return;
    s_initialized = true;

    s_clientId = OPTICRAFT_DISCORD_CLIENT_ID;
    const char *env = std::getenv("OPTICRAFT_DISCORD_CLIENT_ID");
    if (env != nullptr && *env != '\0')
        s_clientId = env;

    while (!s_clientId.empty() && (s_clientId.front() == ' ' || s_clientId.front() == '\t'))
        s_clientId.erase(s_clientId.begin());
    while (!s_clientId.empty() && (s_clientId.back() == ' ' || s_clientId.back() == '\t'))
        s_clientId.pop_back();

    if (s_clientId.empty())
        MC_LOG_INFO("discord", "Discord Rich Presence: no application id configured "
                    "(build with -DOPTICRAFT_DISCORD_CLIENT_ID=<id> or set the "
                    "OPTICRAFT_DISCORD_CLIENT_ID environment variable)\n");
    else
        MC_LOG_INFO("discord", "Discord Rich Presence application id: %s\n", s_clientId.c_str());
}

bool isEnabled()
{
    return s_enabled;
}

void setEnabled(bool enabled)
{
    initialize();
    if (enabled == s_enabled)
        return;
    s_enabled = enabled;

    if (enabled)
    {
        s_nextConnectAttemptMs = 0; // connect on the next tick
        MC_LOG_INFO("discord", "Discord Rich Presence enabled\n");
    }
    else
    {
        if (s_connected)
            sendClearActivity();
        disconnect(nullptr);
        MC_LOG_INFO("discord", "Discord Rich Presence disabled\n");
    }
}

void setWorld(const std::string &worldName, int_t dimension)
{
    const bool newWorld = !s_hasWorld || s_worldName != worldName;
    s_hasWorld = true;
    s_worldName = worldName;
    s_dimension = dimension;
    if (newWorld)
        s_sessionStartMs = epochMs();
    s_presenceDirty = true;
}

void clearWorld()
{
    s_hasWorld = false;
    s_worldName.clear();
    s_presenceDirty = true;
}

void tick()
{
    if (!s_initialized)
        initialize();
    if (!s_enabled || s_clientId.empty())
        return;

    const long long now = monotonicMs();

    if (!s_connected && !s_handshaking)
    {
        if (now < s_nextConnectAttemptMs)
            return;
        if (!openConnection())
        {
            s_nextConnectAttemptMs = now + CONNECT_RETRY_MS;
            return;
        }
        if (!sendFrame(OP_HANDSHAKE, "{\"v\":1,\"client_id\":\"" + jsonEscape(s_clientId) + "\"}"))
        {
            disconnect("handshake write failed");
            return;
        }
        s_handshaking = true;
        s_handshakeDeadlineMs = now + HANDSHAKE_TIMEOUT_MS;
        return;
    }

    if (s_handshaking && !s_connected)
    {
        if (now > s_handshakeDeadlineMs)
        {
            disconnect("handshake timeout");
            return;
        }
        pumpReads();
        return;
    }

    if (s_connected)
    {
        pumpReads();
        if (!s_connected)
            return; // disconnected while pumping

        if (s_presenceDirty)
        {
            if (!sendPresence())
            {
                disconnect("presence write failed");
                return;
            }
            s_presenceDirty = false;
        }

        if (now - s_lastPingMs >= PING_INTERVAL_MS)
        {
            if (!sendFrame(OP_PING, "{}"))
            {
                disconnect("ping write failed");
                return;
            }
            s_lastPingMs = now;
        }
    }
}

void shutdown()
{
    if (s_connected)
        sendClearActivity();
    closeConnection();
    s_connected = false;
    s_handshaking = false;
    s_readBuffer.clear();
}

} // namespace DiscordRichPresence

#endif // PLATFORM_PC
