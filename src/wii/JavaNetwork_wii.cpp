#include "java/JavaNetwork.h"

#ifdef WII_PLATFORM

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <istream>
#include <mutex>
#include <ostream>
#include <streambuf>
#include <unordered_map>

#include <network.h>
#include <poll.h>
#include <unistd.h>

#include "platform/Log.h"
#include "wii/WiiNetwork.h"

namespace JavaNetwork
{
namespace
{

constexpr int kConnectTimeoutMs = 8000;
constexpr int kPollSliceMs = 100;
constexpr int kWriteStallTimeoutMs = 12000;
constexpr int kWriteChunkBytes = 2048;
constexpr int kSocketTimeoutSeconds = 5;
constexpr int kDnsCacheTtlSeconds = 300;

bool transientSocketError(s32 code)
{
	return code == -EINTR || code == -EAGAIN || code == -EWOULDBLOCK;
}

bool connectInProgress(s32 code)
{
	return code == -EINPROGRESS || code == -EALREADY || code == -EWOULDBLOCK ||
	       code == -EAGAIN;
}

struct DnsCacheEntry
{
	in_addr address{};
	std::chrono::steady_clock::time_point expires{};
};

std::mutex dnsCacheMutex;
std::unordered_map<std::string, DnsCacheEntry> dnsCache;

bool resolveHost(const std::string &host, in_addr &address)
{
	if (host.empty())
		return false;

	if (inet_aton(host.c_str(), &address))
		return true;

	const auto now = std::chrono::steady_clock::now();
	{
		std::lock_guard<std::mutex> lock(dnsCacheMutex);
		auto cached = dnsCache.find(host);
		if (cached != dnsCache.end())
		{
			if (now < cached->second.expires)
			{
				address = cached->second.address;
				return true;
			}
			dnsCache.erase(cached);
		}
	}

	// libogc's resolver uses one process-wide static reply buffer and has no
	// cancellation. Serialize it so the server-list worker and a join worker
	// cannot overwrite each other's answer.
	for (int attempt = 0; attempt < 2; ++attempt)
	{
		{
			std::lock_guard<std::mutex> lock(dnsCacheMutex);
			hostent *resolved = net_gethostbyname(host.c_str());
			if (resolved != nullptr && resolved->h_addr_list != nullptr &&
			    resolved->h_addr_list[0] != nullptr)
			{
				std::memcpy(&address, resolved->h_addr_list[0], sizeof(address));
				DnsCacheEntry entry;
				entry.address = address;
				entry.expires = now + std::chrono::seconds(kDnsCacheTtlSeconds);
				dnsCache[host] = entry;
				return true;
			}
		}
		usleep(150000);
	}
	return false;
}

void setIntOption(s32 socketFd, u32 level, u32 option, int value)
{
	(void)net_setsockopt(socketFd, level, option, &value, sizeof(value));
}

void applySocketOptions(s32 socketFd)
{
	setIntOption(socketFd, IPPROTO_TCP, TCP_NODELAY, 1);
	setIntOption(socketFd, SOL_SOCKET, SO_KEEPALIVE, 1);
	setIntOption(socketFd, SOL_SOCKET, SO_SNDBUF, 64 * 1024);
	setIntOption(socketFd, SOL_SOCKET, SO_RCVBUF, 64 * 1024);

	u32 keepAliveMs = 10000;
	(void)net_setsockopt(socketFd, IPPROTO_TCP, TCP_KEEPALIVE, &keepAliveMs,
	                     sizeof(keepAliveMs));

	struct timeval timeout;
	timeout.tv_sec = kSocketTimeoutSeconds;
	timeout.tv_usec = 0;
	(void)net_setsockopt(socketFd, SOL_SOCKET, SO_SNDTIMEO, &timeout,
	                     sizeof(timeout));
	(void)net_setsockopt(socketFd, SOL_SOCKET, SO_RCVTIMEO, &timeout,
	                     sizeof(timeout));
}

// 1 = ready, 0 = deadline, -1 = socket error.
int waitSocket(s32 socketFd, int timeoutMs, u32 events, bool checkConnectError)
{
	const auto deadline = std::chrono::steady_clock::now() +
	                      std::chrono::milliseconds(std::max(0, timeoutMs));

	for (;;)
	{
		int slice = kPollSliceMs;
		if (timeoutMs > 0)
		{
			const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
			    deadline - std::chrono::steady_clock::now()).count();
			if (remaining <= 0)
				return 0;
			slice = std::min<int>(kPollSliceMs, static_cast<int>(remaining));
		}

		pollsd descriptor{};
		descriptor.socket = socketFd;
		descriptor.events = events;
		const s32 ready = net_poll(&descriptor, 1, slice);
		if (ready < 0)
		{
			if (transientSocketError(ready))
				continue;
			return -1;
		}
		if (ready == 0)
		{
			if (timeoutMs > 0 && std::chrono::steady_clock::now() >= deadline)
				return 0;
			continue;
		}

		if ((descriptor.revents & events) != 0)
		{
			if (!checkConnectError)
				return 1;

			int socketError = 0;
			u32 errorLength = sizeof(socketError);
			if (net_getsockopt(socketFd, SOL_SOCKET, SO_ERROR, &socketError,
			                   &errorLength) < 0)
				return -1;
			if (socketError == 0)
				return 1;
			if (connectInProgress(socketError))
				continue;
			return -1;
		}

		if ((descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0)
			return -1;
	}
}

class WiiSocket final : public Socket
{
public:
	~WiiSocket() override { releaseSocket(); }

	bool connect(const std::string &host, int port) override
	{
		releaseSocket();
		closing.store(false, std::memory_order_release);
		readInterrupted.store(false, std::memory_order_release);
		readTimeoutMs.store(0, std::memory_order_release);
		receivedBytes.store(0, std::memory_order_release);
		sentBytes.store(0, std::memory_order_release);
		remoteAddress = host + ":" + std::to_string(port);

		if (host.empty() || port < 1 || port > 65535)
			return false;
		if (!WiiNetwork::initialize())
		{
			MC_LOG_ERROR("network", "Wii network unavailable: %s\n",
			             WiiNetwork::lastError().c_str());
			return false;
		}

		in_addr resolvedAddress{};
		if (!resolveHost(host, resolvedAddress))
		{
			MC_LOG_ERROR("network", "Wii DNS failed for %s\n", host.c_str());
			return false;
		}

		sockaddr_in target{};
		target.sin_len = sizeof(target);
		target.sin_family = AF_INET;
		target.sin_port = htons(static_cast<u16>(port));
		target.sin_addr = resolvedAddress;

		const s32 socketFd = net_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (socketFd < 0)
		{
			MC_LOG_ERROR("network", "Wii socket() failed: %d\n", static_cast<int>(socketFd));
			return false;
		}
		fd.store(socketFd, std::memory_order_release);
		WiiNetwork::acquireSocket();

		applySocketOptions(socketFd);

		u32 nonBlocking = 1;
		if (net_ioctl(socketFd, FIONBIO, &nonBlocking) < 0)
		{
			MC_LOG_ERROR("network", "Wii FIONBIO failed for %s:%d\n",
			             host.c_str(), port);
			close();
			return false;
		}

		s32 result = net_connect(socketFd, reinterpret_cast<sockaddr *>(&target),
		                         sizeof(target));
		bool connected = result == 0 || result == -EISCONN;
		if (!connected && connectInProgress(result))
			connected = waitSocket(socketFd, kConnectTimeoutMs, POLLOUT, true) == 1;

		if (!connected)
		{
			MC_LOG_ERROR("network", "Wii connect %s:%d failed (%d)\n",
			             host.c_str(), port, static_cast<int>(result));
			close();
			return false;
		}

		nonBlocking = 0;
		if (net_ioctl(socketFd, FIONBIO, &nonBlocking) < 0)
		{
			MC_LOG_ERROR("network", "Wii could not restore blocking mode for %s:%d\n",
			             host.c_str(), port);
			close();
			return false;
		}
		return true;
	}

	int read(char *buffer, int length) override
	{
		const s32 socketFd = fd.load(std::memory_order_acquire);
		if (socketFd < 0 || buffer == nullptr || length <= 0 ||
		    closing.load(std::memory_order_acquire))
			return -1;

		const int timeout = readTimeoutMs.load(std::memory_order_acquire);
		const auto deadline = std::chrono::steady_clock::now() +
		                      std::chrono::milliseconds(std::max(0, timeout));

		while (!closing.load(std::memory_order_acquire) &&
		       !readInterrupted.load(std::memory_order_acquire))
		{
			int slice = kPollSliceMs;
			if (timeout > 0)
			{
				const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
				    deadline - std::chrono::steady_clock::now()).count();
				if (remaining <= 0)
					return -1;
				slice = std::min<int>(kPollSliceMs, static_cast<int>(remaining));
			}

			pollsd descriptor{};
			descriptor.socket = socketFd;
			descriptor.events = POLLIN;
			const s32 ready = net_poll(&descriptor, 1, slice);
			if (ready < 0)
			{
				if (transientSocketError(ready))
					continue;
				return -1;
			}
			if (ready == 0)
			{
				if (timeout > 0 && std::chrono::steady_clock::now() >= deadline)
					return -1;
				continue;
			}

			if ((descriptor.revents & POLLIN) != 0)
			{
				const s32 count = net_recv(socketFd, buffer, length, 0);
				if (count > 0)
				{
					receivedBytes.fetch_add(static_cast<std::size_t>(count),
					                        std::memory_order_relaxed);
					return static_cast<int>(count);
				}
				if (count == 0)
					return -1;
				if (transientSocketError(count))
					continue;
				return -1;
			}

			if ((descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0)
				return -1;
		}
		return -1;
	}

	bool write(const char *buffer, int length) override
	{
		const s32 socketFd = fd.load(std::memory_order_acquire);
		if (socketFd < 0 || buffer == nullptr || length <= 0 ||
		    closing.load(std::memory_order_acquire))
			return false;

		const auto deadline = std::chrono::steady_clock::now() +
		                      std::chrono::milliseconds(kWriteStallTimeoutMs);

		int offset = 0;
		while (offset < length)
		{
			if (closing.load(std::memory_order_acquire))
				return false;
			if (std::chrono::steady_clock::now() >= deadline)
			{
				MC_LOG_ERROR("network", "Wii write stalled for %d bytes\n",
				             length - offset);
				return false;
			}
			const int writable = waitSocket(socketFd, kPollSliceMs, POLLOUT, false);
			if (writable < 0)
				return false;
			if (writable == 0)
				continue;

			const int chunk = std::min(kWriteChunkBytes, length - offset);
			const s32 count = net_send(socketFd, buffer + offset, chunk, 0);
			if (count > 0)
			{
				sentBytes.fetch_add(static_cast<std::size_t>(count),
				                    std::memory_order_relaxed);
				offset += static_cast<int>(count);
				continue;
			}
			if (count == 0)
				return false;
			if (transientSocketError(count))
				continue;
			return false;
		}
		return true;
	}

	bool flush() override
	{
		return fd.load(std::memory_order_acquire) >= 0 &&
		       !closing.load(std::memory_order_acquire);
	}

	void setReadTimeout(int timeoutMs) override
	{
		readTimeoutMs.store(std::max(0, timeoutMs), std::memory_order_release);
	}

	void interruptRead() override
	{
		readInterrupted.store(true, std::memory_order_release);
	}

	void close() override
	{
		closing.store(true, std::memory_order_release);
		readInterrupted.store(true, std::memory_order_release);
		const s32 socketFd = fd.exchange(-1, std::memory_order_acq_rel);
		if (socketFd >= 0)
		{
			net_shutdown(socketFd, 2);
			net_close(socketFd);
			WiiNetwork::releaseSocket();
		}
	}

	std::string getRemoteSocketAddress() const override { return remoteAddress; }
	std::size_t getReceivedByteCount() const override { return receivedBytes.load(std::memory_order_relaxed); }
	std::size_t getSentByteCount() const override { return sentBytes.load(std::memory_order_relaxed); }

private:
	void releaseSocket()
	{
		closing.store(true, std::memory_order_release);
		readInterrupted.store(true, std::memory_order_release);
		const s32 socketFd = fd.exchange(-1, std::memory_order_acq_rel);
		if (socketFd >= 0)
		{
			net_shutdown(socketFd, 2);
			net_close(socketFd);
			WiiNetwork::releaseSocket();
		}
	}

	std::atomic<s32> fd{-1};
	std::atomic_bool closing{true};
	std::atomic_bool readInterrupted{false};
	std::atomic<int> readTimeoutMs{0};
	std::atomic<std::size_t> receivedBytes{0};
	std::atomic<std::size_t> sentBytes{0};
	std::string remoteAddress;
};

class SocketInputBuffer final : public std::streambuf
{
public:
	explicit SocketInputBuffer(Socket &value) : socket(value) { setg(buffer, buffer, buffer); }

protected:
	int_type underflow() override
	{
		if (gptr() < egptr())
			return traits_type::to_int_type(*gptr());
		int count = socket.read(buffer, sizeof(buffer));
		if (count <= 0)
			return traits_type::eof();
		setg(buffer, buffer, buffer + count);
		return traits_type::to_int_type(*gptr());
	}

private:
	Socket &socket;
	char buffer[512];
};

class SocketOutputBuffer final : public std::streambuf
{
public:
	explicit SocketOutputBuffer(Socket &value) : socket(value)
	{
		setp(buffer, buffer + sizeof(buffer));
	}
	~SocketOutputBuffer() override { sync(); }

protected:
	std::streamsize xsputn(const char *data, std::streamsize length) override
	{
		std::streamsize written = 0;
		while (written < length)
		{
			std::streamsize space = epptr() - pptr();
			if (space == 0)
			{
				if (!flushBuffer())
					return written;
				space = epptr() - pptr();
			}

			const std::streamsize remaining = length - written;
			const std::streamsize count = remaining < space ? remaining : space;
			std::memcpy(pptr(), data + written, static_cast<std::size_t>(count));
			pbump(static_cast<int>(count));
			written += count;
		}
		return written;
	}

	int_type overflow(int_type value) override
	{
		if (traits_type::eq_int_type(value, traits_type::eof()))
			return traits_type::not_eof(value);
		if (!flushBuffer())
			return traits_type::eof();
		*pptr() = traits_type::to_char_type(value);
		pbump(1);
		return value;
	}

	int sync() override
	{
		return flushBuffer() && socket.flush() ? 0 : -1;
	}

private:
	bool flushBuffer()
	{
		const std::streamsize count = pptr() - pbase();
		if (count > 0 && !socket.write(pbase(), static_cast<int>(count)))
			return false;
		pbump(-static_cast<int>(count));
		return true;
	}

	Socket &socket;
	char buffer[5120];
};

class SocketInputStream final : public std::istream
{
public:
	explicit SocketInputStream(Socket &socket) : std::istream(nullptr), buffer(socket)
	{
		rdbuf(&buffer);
	}
private:
	SocketInputBuffer buffer;
};

class SocketOutputStream final : public std::ostream
{
public:
	explicit SocketOutputStream(Socket &socket) : std::ostream(nullptr), buffer(socket)
	{
		rdbuf(&buffer);
	}
private:
	SocketOutputBuffer buffer;
};

class WiiUdpSocket final : public UdpSocket
{
public:
	~WiiUdpSocket() override { close(); }

	bool connect(const std::string &host, int port) override
	{
		close();
		if (host.empty() || port < 1 || port > 65535 || !WiiNetwork::isReady())
			return false;
		in_addr resolvedAddress{};
		if (!resolveHost(host, resolvedAddress))
			return false;
		sockaddr_in target{};
		target.sin_len = sizeof(target);
		target.sin_family = AF_INET;
		target.sin_port = htons(static_cast<u16>(port));
		target.sin_addr = resolvedAddress;

		const s32 s = net_socket(AF_INET, SOCK_DGRAM, 0);
		if (s < 0)
			return false;
		WiiNetwork::acquireSocket();
		if (net_connect(s, reinterpret_cast<sockaddr *>(&target), sizeof(target)) < 0)
		{
			net_close(s);
			WiiNetwork::releaseSocket();
			return false;
		}
		fd_.store(s, std::memory_order_release);
		closing_.store(false, std::memory_order_release);
		return true;
	}

	int recvPacket(void *buffer, int maxLength) override
	{
		if (buffer == nullptr || maxLength <= 0)
			return -1;
		const s32 s = fd_.load(std::memory_order_acquire);
		if (s < 0 || closing_.load(std::memory_order_acquire))
			return -1;
		const int timeoutMs = readTimeoutMs_.load(std::memory_order_acquire);
		struct pollsd pfd{};
		pfd.socket = s;
		pfd.events = POLLIN;
		const s32 ready = net_poll(&pfd, 1, timeoutMs > 0 ? timeoutMs : 50);
		if (ready == 0)
			return 0;
		if (ready < 0)
			return -1;
		const s32 r = net_recv(s, buffer, maxLength, 0);
		return r > 0 ? static_cast<int>(r) : (r == 0 ? 0 : -1);
	}

	bool sendPacket(const void *data, int length) override
	{
		if (data == nullptr || length <= 0)
			return false;
		const s32 s = fd_.load(std::memory_order_acquire);
		if (s < 0 || closing_.load(std::memory_order_acquire))
			return false;
		return net_send(s, data, length, 0) == length;
	}

	void setReadTimeout(int timeoutMs) override
	{
		readTimeoutMs_.store(timeoutMs > 0 ? timeoutMs : 0, std::memory_order_release);
	}

	void close() override
	{
		closing_.store(true, std::memory_order_release);
		const s32 s = fd_.load(std::memory_order_acquire);
		if (s >= 0)
		{
			fd_.store(-1, std::memory_order_release);
			net_close(s);
			WiiNetwork::releaseSocket();
		}
	}

private:
	std::atomic<s32> fd_{-1};
	std::atomic<bool> closing_{false};
	std::atomic<int> readTimeoutMs_{50};
};

}

std::unique_ptr<Socket> createSocket() { return std::make_unique<WiiSocket>(); }
std::unique_ptr<UdpSocket> createUdpSocket() { return std::make_unique<WiiUdpSocket>(); }
std::unique_ptr<std::istream> createInputStream(Socket &socket) { return std::make_unique<SocketInputStream>(socket); }
std::unique_ptr<std::ostream> createOutputStream(Socket &socket) { return std::make_unique<SocketOutputStream>(socket); }



bool readUrl(const std::string &, std::vector<unsigned char> &) { return false; }
int getResponseCode(const std::string &) { return -1; }
bool postUrl(const std::string &, const std::string &, const std::string &,
             std::vector<unsigned char> &) { return false; }

}

#endif
