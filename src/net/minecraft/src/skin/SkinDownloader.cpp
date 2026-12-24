#include "SkinDownloader.h"
#include "platform/Log.h"

#include <vector>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <algorithm>
#include <sstream>

#include "stb_image.h"

#ifdef PS2_PLATFORM
#include "ps2/network/Ps2Network.h"
#define LIBCGLUE_SYS_SOCKET_ALIASES 1
#include <sys/time.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <cerrno>
extern "C" {
#include <ps2ip.h>
}
#elif defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#endif

namespace
{

void closeSocketFd(int fd)
{
    if (fd < 0) return;
#if defined(_WIN32)
    ::closesocket(fd);
#else
    ::close(fd);
#endif
}

std::vector<unsigned char> decodeChunkedPayload(const unsigned char *data, size_t size)
{
    std::vector<unsigned char> result;
    size_t pos = 0;
    while (pos < size)
    {
        size_t lineEnd = pos;
        while (lineEnd < size && data[lineEnd] != '\n')
            lineEnd++;
        if (lineEnd >= size)
            break;

        std::string hexStr(reinterpret_cast<const char*>(data + pos), lineEnd - pos);
        size_t semi = hexStr.find(';');
        if (semi != std::string::npos)
            hexStr = hexStr.substr(0, semi);
        while (!hexStr.empty() && (hexStr.back() == '\r' || hexStr.back() == ' ' || hexStr.back() == '\t'))
            hexStr.pop_back();

        if (hexStr.empty())
        {
            pos = lineEnd + 1;
            continue;
        }

        char *endPtr = nullptr;
        unsigned long chunkSize = std::strtoul(hexStr.c_str(), &endPtr, 16);
        if (endPtr == hexStr.c_str())
            break;

        pos = lineEnd + 1;
        if (chunkSize == 0)
            break;

        if (pos + chunkSize > size)
        {
            result.insert(result.end(), data + pos, data + size);
            break;
        }

        result.insert(result.end(), data + pos, data + pos + chunkSize);
        pos += chunkSize;
        if (pos < size && data[pos] == '\r') pos++;
        if (pos < size && data[pos] == '\n') pos++;
    }
    return result;
}

bool extractPngBytes(const unsigned char *rawBody, size_t bodySize, bool isChunked, std::vector<unsigned char> &outPng)
{
    static const unsigned char pngMagic[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
    static const unsigned char pngIend[8]  = { 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82 };

    std::vector<unsigned char> decoded;
    const unsigned char *scanBuf = rawBody;
    size_t scanSize = bodySize;

    if (isChunked)
    {
        decoded = decodeChunkedPayload(rawBody, bodySize);
        scanBuf = decoded.data();
        scanSize = decoded.size();
        MC_LOG_INFO("skins", "[SkinDownloader] Decoded chunked payload: %zu bytes\n", scanSize);
    }

    if (scanSize < 8 || scanBuf == nullptr)
        return false;

    // 1. Direct magic check at offset 0
    if (scanSize >= 8 && std::memcmp(scanBuf, pngMagic, 8) == 0)
    {
        // Find IEND chunk if available
        size_t pngEnd = scanSize;
        for (size_t i = 8; i + 8 <= scanSize; ++i)
        {
            if (std::memcmp(scanBuf + i, pngIend, 8) == 0)
            {
                pngEnd = i + 8;
                break;
            }
        }
        outPng.assign(scanBuf, scanBuf + pngEnd);

        // Verify valid image decoding
        int w = 0, h = 0, comp = 0;
        unsigned char *test = stbi_load_from_memory(outPng.data(), static_cast<int>(outPng.size()), &w, &h, &comp, 4);
        if (test != nullptr)
        {
            stbi_image_free(test);
            MC_LOG_INFO("skins", "[SkinDownloader] PNG validated: %dx%d (%zu bytes)\n", w, h, outPng.size());
            return true;
        }
    }

    // 2. Scan for PNG magic anywhere in buffer
    size_t pngStart = std::string::npos;
    for (size_t i = 0; i + 8 <= scanSize; ++i)
    {
        if (std::memcmp(scanBuf + i, pngMagic, 8) == 0)
        {
            pngStart = i;
            break;
        }
    }

    if (pngStart == std::string::npos)
    {
        MC_LOG_WARN("skins", "[SkinDownloader] No PNG magic header found in %zu bytes\n", scanSize);
        return false;
    }

    size_t pngEnd = scanSize;
    for (size_t i = pngStart + 8; i + 8 <= scanSize; ++i)
    {
        if (std::memcmp(scanBuf + i, pngIend, 8) == 0)
        {
            pngEnd = i + 8;
            break;
        }
    }

    outPng.assign(scanBuf + pngStart, scanBuf + pngEnd);
    int w = 0, h = 0, comp = 0;
    unsigned char *test = stbi_load_from_memory(outPng.data(), static_cast<int>(outPng.size()), &w, &h, &comp, 4);
    if (test != nullptr)
    {
        stbi_image_free(test);
        MC_LOG_INFO("skins", "[SkinDownloader] Scanned PNG validated: %dx%d (%zu bytes)\n", w, h, outPng.size());
        return true;
    }

    MC_LOG_WARN("skins", "[SkinDownloader] PNG bytes failed stbi_load verification\n");
    return false;
}

bool fetchHttpRequest(const std::string &host, const std::vector<std::string> &fallbackIps, int port,
                      const std::string &path, std::vector<unsigned char> &outResponse,
                      std::string &outError, std::function<void(const std::string&)> onProgress,
                      int maxRedirects = 2)
{
    std::string currentHost = host;
    int currentPort = port;
    std::string currentPath = path;

    for (int redirectCount = 0; redirectCount <= maxRedirects; ++redirectCount)
    {
        MC_LOG_INFO("skins", "[SkinDownloader] HTTP Request: host='%s', port=%d, path='%s'\n",
                    currentHost.c_str(), currentPort, currentPath.c_str());

        if (onProgress)
            onProgress("Resolving " + currentHost + "...");

        std::vector<std::string> candidateIps;

        // Try DNS lookup first
        struct hostent *he = gethostbyname(currentHost.c_str());
        if (he != nullptr && he->h_addr_list != nullptr && he->h_addr_list[0] != nullptr)
        {
            struct in_addr *addr = reinterpret_cast<struct in_addr*>(he->h_addr_list[0]);
            const char *ipStr = inet_ntoa(*addr);
            if (ipStr != nullptr)
            {
                candidateIps.push_back(std::string(ipStr));
                MC_LOG_INFO("skins", "[SkinDownloader] DNS resolved %s -> %s\n", currentHost.c_str(), ipStr);
            }
        }
        else
        {
            MC_LOG_WARN("skins", "[SkinDownloader] DNS lookup failed for %s, using fallback IPs\n", currentHost.c_str());
        }

        // Append fallback IPs
        for (const auto &fbIp : fallbackIps)
        {
            if (std::find(candidateIps.begin(), candidateIps.end(), fbIp) == candidateIps.end())
                candidateIps.push_back(fbIp);
        }

        if (candidateIps.empty())
        {
            outError = "Could not resolve IP address for " + currentHost;
            MC_LOG_ERROR("skins", "[SkinDownloader] %s\n", outError.c_str());
            return false;
        }

        int sock = -1;
        std::string connectedIp;

        for (const auto &ip : candidateIps)
        {
            MC_LOG_INFO("skins", "[SkinDownloader] Connecting to %s:%d...\n", ip.c_str(), currentPort);
            if (onProgress)
                onProgress("Connecting to " + ip + "...");

            sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (sock < 0)
            {
                MC_LOG_WARN("skins", "[SkinDownloader] socket() failed (errno=%d)\n", errno);
                continue;
            }

            // Set socket timeouts (6 seconds)
            struct timeval tv{};
            tv.tv_sec = 6;
            tv.tv_usec = 0;
            ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&tv), sizeof(tv));
            ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char *>(&tv), sizeof(tv));

            int noDelay = 1;
            ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char *>(&noDelay), sizeof(noDelay));

            sockaddr_in target{};
            std::memset(&target, 0, sizeof(target));
            target.sin_family = AF_INET;
            target.sin_port = htons(static_cast<unsigned short>(currentPort));
            target.sin_addr.s_addr = inet_addr(ip.c_str());

            // BLOCKING connect -- required on PS2 lwIP to emit SYN packets!
            int conn = ::connect(sock, reinterpret_cast<sockaddr *>(&target), sizeof(target));
            if (conn == 0)
            {
                connectedIp = ip;
                MC_LOG_INFO("skins", "[SkinDownloader] Connected to %s:%d (fd=%d)\n", ip.c_str(), currentPort, sock);
                break;
            }

            MC_LOG_WARN("skins", "[SkinDownloader] Connect to %s:%d failed (errno=%d)\n", ip.c_str(), currentPort, errno);
            closeSocketFd(sock);
            sock = -1;
        }

        if (sock < 0)
        {
            outError = "Connection failed to " + currentHost;
            MC_LOG_ERROR("skins", "[SkinDownloader] %s\n", outError.c_str());
            return false;
        }

        if (onProgress)
            onProgress("Connected! Sending request...");

        std::string request = "GET " + currentPath + " HTTP/1.1\r\n"
                              "Host: " + currentHost + "\r\n"
                              "User-Agent: Mozilla/5.0 (Windows NT 10.0; Win64; x64) OptiCraft/1.2.5\r\n"
                              "Accept: image/png, image/*, */*\r\n"
                              "Connection: close\r\n\r\n";

        size_t totalSent = 0;
        while (totalSent < request.size())
        {
            int s = ::send(sock, request.c_str() + totalSent, static_cast<int>(request.size() - totalSent), 0);
            if (s <= 0)
            {
                closeSocketFd(sock);
                outError = "Failed to send HTTP request to " + currentHost;
                MC_LOG_ERROR("skins", "[SkinDownloader] %s\n", outError.c_str());
                return false;
            }
            totalSent += static_cast<size_t>(s);
        }

        MC_LOG_INFO("skins", "[SkinDownloader] HTTP request sent (%zu bytes)\n", totalSent);
        if (onProgress)
            onProgress("Downloading skin data...");

        outResponse.clear();
        char chunk[4096];
        size_t expectedContentLength = 0;
        bool foundContentLength = false;
        size_t headerEndPos = 0;
        bool headersComplete = false;

        while (true)
        {
            int r = ::recv(sock, chunk, sizeof(chunk), 0);
            if (r > 0)
            {
                outResponse.insert(outResponse.end(), chunk, chunk + r);

                if (!headersComplete && outResponse.size() >= 4)
                {
                    for (size_t i = 0; i + 3 < outResponse.size(); ++i)
                    {
                        if (outResponse[i] == '\r' && outResponse[i+1] == '\n' &&
                            outResponse[i+2] == '\r' && outResponse[i+3] == '\n')
                        {
                            headerEndPos = i + 4;
                            headersComplete = true;
                            std::string hdr(reinterpret_cast<char*>(outResponse.data()), i);
                            std::string lowerHdr = hdr;
                            std::transform(lowerHdr.begin(), lowerHdr.end(), lowerHdr.begin(), ::tolower);
                            size_t clPos = lowerHdr.find("content-length:");
                            if (clPos != std::string::npos)
                            {
                                size_t clValStart = clPos + 15;
                                while (clValStart < lowerHdr.size() && (lowerHdr[clValStart] == ' ' || lowerHdr[clValStart] == '\t'))
                                    clValStart++;
                                size_t clValEnd = lowerHdr.find("\r", clValStart);
                                if (clValEnd != std::string::npos)
                                {
                                    expectedContentLength = std::strtoul(lowerHdr.substr(clValStart, clValEnd - clValStart).c_str(), nullptr, 10);
                                    if (expectedContentLength > 0)
                                        foundContentLength = true;
                                }
                            }
                            MC_LOG_INFO("skins", "[SkinDownloader] Headers complete (%zu bytes), Content-Length: %zu\n",
                                        headerEndPos, expectedContentLength);
                            break;
                        }
                    }
                }

                if (headersComplete && foundContentLength)
                {
                    if (outResponse.size() >= headerEndPos + expectedContentLength)
                        break;
                }

                if (headersComplete && !foundContentLength && outResponse.size() >= 5)
                {
                    const size_t sz = outResponse.size();
                    if (outResponse[sz-5] == '0' && outResponse[sz-4] == '\r' && outResponse[sz-3] == '\n' &&
                        outResponse[sz-2] == '\r' && outResponse[sz-1] == '\n')
                    {
                        break;
                    }
                }
            }
            else
            {
                break;
            }
        }
        closeSocketFd(sock);

        MC_LOG_INFO("skins", "[SkinDownloader] Received total %zu bytes\n", outResponse.size());

        if (outResponse.empty())
        {
            outError = "No response from skin server " + currentHost;
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", outError.c_str());
            return false;
        }

        // Check for HTTP redirect
        if (headersComplete)
        {
            std::string headerStr(reinterpret_cast<char *>(outResponse.data()), headerEndPos);
            size_t spacePos = headerStr.find(' ');
            if (spacePos != std::string::npos)
            {
                int statusCode = std::atoi(headerStr.c_str() + spacePos + 1);
                MC_LOG_INFO("skins", "[SkinDownloader] HTTP status: %d\n", statusCode);

                if ((statusCode == 301 || statusCode == 302 || statusCode == 307 || statusCode == 308) && redirectCount < maxRedirects)
                {
                    std::string lowerHdr = headerStr;
                    std::transform(lowerHdr.begin(), lowerHdr.end(), lowerHdr.begin(), ::tolower);
                    size_t locPos = lowerHdr.find("location:");
                    if (locPos != std::string::npos)
                    {
                        size_t start = locPos + 9;
                        while (start < headerStr.size() && (headerStr[start] == ' ' || headerStr[start] == '\t'))
                            start++;
                        size_t end = headerStr.find("\r", start);
                        if (end != std::string::npos)
                        {
                            std::string newLoc = headerStr.substr(start, end - start);
                            MC_LOG_INFO("skins", "[SkinDownloader] Following redirect to: %s\n", newLoc.c_str());
                            if (newLoc.find("http://") == 0)
                            {
                                std::string noProto = newLoc.substr(7);
                                size_t slash = noProto.find('/');
                                if (slash != std::string::npos)
                                {
                                    currentHost = noProto.substr(0, slash);
                                    currentPath = noProto.substr(slash);
                                }
                                else
                                {
                                    currentHost = noProto;
                                    currentPath = "/";
                                }
                                size_t colon = currentHost.find(':');
                                if (colon != std::string::npos)
                                {
                                    currentPort = std::atoi(currentHost.substr(colon + 1).c_str());
                                    currentHost = currentHost.substr(0, colon);
                                }
                                else
                                {
                                    currentPort = 80;
                                }
                                outResponse.clear();
                                continue;
                            }
                            else if (newLoc.find('/') == 0)
                            {
                                currentPath = newLoc;
                                outResponse.clear();
                                continue;
                            }
                        }
                    }
                }
            }
        }

        return true;
    }

    return !outResponse.empty();
}

} // namespace

namespace SkinDownloader
{

SkinDownloadResult downloadSkin(const std::string &username,
                                std::function<void(const std::string&)> onProgress)
{
    SkinDownloadResult res;
    if (username.empty())
    {
        res.errorMessage = "Username cannot be empty.";
        return res;
    }

    MC_LOG_INFO("skins", "[SkinDownloader] Starting skin download for '%s'\n", username.c_str());

#if defined(_WIN32)
    static bool s_wsaInit = false;
    if (!s_wsaInit)
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0)
            s_wsaInit = true;
    }
#endif

#ifdef PS2_PLATFORM
    if (onProgress)
        onProgress("Checking PS2 network...");

    MC_LOG_INFO("network", "[SkinDownloader] Initializing PS2 network stack...\n");
    if (!Ps2Network::initialize())
    {
        res.errorMessage = "PS2 network initialization failed.";
        MC_LOG_ERROR("network", "[SkinDownloader] %s\n", res.errorMessage.c_str());
        return res;
    }
    MC_LOG_INFO("network", "[SkinDownloader] PS2 network stack ready.\n");
#endif

    struct Endpoint {
        std::string host;
        std::vector<std::string> fallbackIps;
        std::string path;
    };

    std::vector<Endpoint> endpoints;
    // Primary: crafthead.net (returns 64x32 direct PNG for classic skins, 64x64 for modern skins)
    endpoints.push_back({
        "crafthead.net",
        { "104.26.2.228", "104.26.3.228", "172.67.73.71", "104.21.72.207" },
        "/skin/" + username
    });
    // Secondary: minotar.net
    endpoints.push_back({
        "minotar.net",
        { "104.21.0.224", "172.67.128.88", "104.21.61.168" },
        "/skin/" + username
    });

    std::string lastError;
    for (const auto &ep : endpoints)
    {
        MC_LOG_INFO("skins", "[SkinDownloader] Trying endpoint: %s%s\n", ep.host.c_str(), ep.path.c_str());
        std::vector<unsigned char> responseBuf;
        std::string fetchError;
        if (!fetchHttpRequest(ep.host, ep.fallbackIps, 80, ep.path, responseBuf, fetchError, onProgress))
        {
            lastError = fetchError;
            continue;
        }

        // Split HTTP headers and body
        std::string headerStr;
        size_t bodyOffset = 0;
        for (size_t i = 0; i + 3 < responseBuf.size(); ++i)
        {
            if (responseBuf[i] == '\r' && responseBuf[i+1] == '\n' &&
                responseBuf[i+2] == '\r' && responseBuf[i+3] == '\n')
            {
                headerStr = std::string(reinterpret_cast<char *>(responseBuf.data()), i);
                bodyOffset = i + 4;
                break;
            }
        }

        if (bodyOffset == 0)
        {
            for (size_t i = 0; i + 1 < responseBuf.size(); ++i)
            {
                if (responseBuf[i] == '\n' && responseBuf[i+1] == '\n')
                {
                    headerStr = std::string(reinterpret_cast<char *>(responseBuf.data()), i);
                    bodyOffset = i + 2;
                    break;
                }
            }
        }

        if (bodyOffset == 0 || bodyOffset >= responseBuf.size())
        {
            lastError = "Malformed HTTP response from " + ep.host;
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
            continue;
        }

        // Check HTTP status
        size_t spacePos = headerStr.find(' ');
        if (spacePos == std::string::npos)
        {
            lastError = "Invalid HTTP status from " + ep.host;
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
            continue;
        }
        int statusCode = std::atoi(headerStr.c_str() + spacePos + 1);
        if (statusCode == 404)
        {
            lastError = "Skin not found for '" + username + "'.";
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
            continue;
        }
        if (statusCode != 200)
        {
            lastError = "HTTP Error " + std::to_string(statusCode) + " from " + ep.host;
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
            continue;
        }

        const unsigned char *bodyPtr = responseBuf.data() + bodyOffset;
        size_t bodySize = responseBuf.size() - bodyOffset;

        // Reject HTML error pages
        if (bodySize > 10)
        {
            std::string checkPrefix(reinterpret_cast<const char*>(bodyPtr), std::min<size_t>(bodySize, 32));
            std::transform(checkPrefix.begin(), checkPrefix.end(), checkPrefix.begin(), ::tolower);
            if (checkPrefix.find("<html") != std::string::npos || checkPrefix.find("<!doctype") != std::string::npos ||
                checkPrefix.find("error") != std::string::npos || checkPrefix.find("challenge") != std::string::npos)
            {
                lastError = "Server returned HTML error page instead of skin image.";
                MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
                continue;
            }
        }

        // Check if Transfer-Encoding is chunked
        std::string lowerHeader = headerStr;
        std::transform(lowerHeader.begin(), lowerHeader.end(), lowerHeader.begin(), ::tolower);
        bool isChunked = (lowerHeader.find("transfer-encoding: chunked") != std::string::npos ||
                          lowerHeader.find("transfer-encoding:chunked") != std::string::npos);

        if (onProgress)
            onProgress("Validating PNG image...");

        std::vector<unsigned char> pngData;
        if (!extractPngBytes(bodyPtr, bodySize, isChunked, pngData))
        {
            lastError = "Downloaded data is not a valid PNG image.";
            MC_LOG_WARN("skins", "[SkinDownloader] %s\n", lastError.c_str());
            continue;
        }

        MC_LOG_INFO("skins", "[SkinDownloader] Successfully downloaded valid PNG (%zu bytes) for '%s'\n",
                    pngData.size(), username.c_str());

        res.success = true;
        res.skinName = username;
        res.pngData = std::move(pngData);
        return res;
    }

    res.errorMessage = lastError.empty() ? "Failed to download skin." : lastError;
    MC_LOG_ERROR("skins", "[SkinDownloader] Download failed: %s\n", res.errorMessage.c_str());
    return res;
}

} // namespace SkinDownloader
