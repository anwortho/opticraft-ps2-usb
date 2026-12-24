#include "platform/Log.h"
#include "wii/WiiNetwork.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <mutex>

#include <network.h>
#include <unistd.h>

#include "wii/WiiEarlyInit.h"

namespace WiiNetwork
{
namespace
{
std::mutex stateMutex;
bool ready = false;
std::string address;
std::string lastErrorText;
std::atomic<int> activeSockets{0};

bool retryableInitError(s32 code)
{
	return code == -EAGAIN || code == -ETIMEDOUT || code == -EBUSY ||
	       code == -ENETDOWN || code == -ENETUNREACH || code == -ENETRESET ||
	       code == -EHOSTUNREACH || code == -ENODEV;
}

void formatIp(u32 host, char *text, std::size_t size)
{
	std::snprintf(text, size, "%u.%u.%u.%u",
	              static_cast<unsigned>((host >> 24) & 0xff),
	              static_cast<unsigned>((host >> 16) & 0xff),
	              static_cast<unsigned>((host >> 8) & 0xff),
	              static_cast<unsigned>(host & 0xff));
}
}

bool initialize()
{
	std::lock_guard<std::mutex> guard(stateMutex);

	if (ready)
	{
		// Wi-Fi can drop and come back while the title screen is open. The
		// socket layer asks again before every new connection, so distinguish
		// a live stack from a cached "ready" flag with a real address probe.
		const u32 current = net_gethostip();
		if (current != 0)
			return true;

		if (activeSockets.load(std::memory_order_acquire) > 0)
		{
			lastErrorText = "Wii network link lost while a connection is still open";
			MC_LOG_ERROR("wii", "network: link lost with %d socket(s) still active\n",
			             activeSockets.load(std::memory_order_relaxed));
			return false;
		}

		MC_LOG_INFO("wii", "network: link lost, reinitializing\n");
		net_deinit();
		ready = false;
		address.clear();
	}

	lastErrorText.clear();
	s32 result = -EAGAIN;

	// libogc's net_init already waits for DHCP internally. Retry the whole
	// sequence once for the common "access point not associated yet" case,
	// but do not leave a failed connection screen spinning forever.
	for (int attempt = 0; attempt < 2; ++attempt)
	{
		result = net_init();
		if (result == 0)
		{
			const u32 host = net_gethostip();
			if (host != 0)
			{
				char text[16];
				formatIp(host, text, sizeof(text));
				address = text;
				ready = true;
				MC_LOG_INFO("wii", "network: ready, ip=%s\n", address.c_str());
				return true;
			}
			result = -ETIMEDOUT;
		}

		if (!retryableInitError(result))
			break;

		MC_LOG_INFO("wii", "network: init attempt %d failed (%d), retrying\n",
		            attempt + 1, static_cast<int>(result));
		net_deinit();
		usleep(300000);
	}

	lastErrorText = "Wii network unavailable (check the console's Wi-Fi/Ethernet connection)";
	MC_LOG_INFO("wii", "network: net_init failed (%d)\n", static_cast<int>(result));
	return false;
}

bool isReady()
{
	std::lock_guard<std::mutex> guard(stateMutex);
	return ready;
}

const std::string &localAddress()
{
	return address;
}

const std::string &lastError()
{
	return lastErrorText;
}

void acquireSocket()
{
	activeSockets.fetch_add(1, std::memory_order_acq_rel);
}

void releaseSocket()
{
	int current = activeSockets.load(std::memory_order_acquire);
	while (current > 0 && !activeSockets.compare_exchange_weak(
	           current, current - 1, std::memory_order_acq_rel))
	{
	}
}

void shutdown()
{
	std::lock_guard<std::mutex> guard(stateMutex);
	if (ready && activeSockets.load(std::memory_order_acquire) == 0)
		net_deinit();
	ready = false;
	address.clear();
	lastErrorText.clear();
}

}
