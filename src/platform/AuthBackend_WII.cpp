// AuthBackend_WII.cpp -- login transport stub plus the bare-metal entropy
// hooks used by the protocol-encryption adapter. libogc ships no TLS stack and
// every endpoint of the Microsoft login flow is HTTPS-only, so Wii builds stay
// offline for account login; the common flow code keeps the classic offline
// identity (GameSettings::playerName).
//
// The AES/RSA half of the 1.8.9 protocol still works. Mbed TLS is built from
// external/mbedtls for the Wii (see cmake/wii.cmake) and its console config
// selects MBEDTLS_ENTROPY_HARDWARE_ALT / MBEDTLS_PLATFORM_MS_TIME_ALT, so the
// two functions below must exist whenever networking is enabled.
#include "platform/PlatformAuth.h"

#if defined(WII_ENABLE_NETWORK) && WII_ENABLE_NETWORK

#include "java/System.h"

#include <mbedtls/platform_time.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace
{
void mixEntropy(std::uint64_t value, std::uint64_t &state)
{
	state ^= value;
	state ^= state << 13;
	state ^= state >> 7;
	state ^= state << 17;
}
} // namespace

extern "C" mbedtls_ms_time_t mbedtls_ms_time(void)
{
	return static_cast<mbedtls_ms_time_t>(System::currentTimeMillis());
}

extern "C" int mbedtls_hardware_poll(void *data, unsigned char *output,
                                     size_t length, size_t *outputLength)
{
	(void)data;
	std::uint64_t state = static_cast<std::uint64_t>(System::nanoTime());

	// Timing jitter: measure steady-clock deltas across variable idle work.
	for (int round = 0; round < 16; ++round)
	{
		const std::uint64_t before =
			static_cast<std::uint64_t>(System::nanoTime());
		for (volatile unsigned spin =
		         (static_cast<unsigned>(before) & 63u) + 1u; spin > 0u; --spin)
		{
		}
		mixEntropy(before ^
		           (static_cast<std::uint64_t>(System::nanoTime()) << 3),
		           state);
	}

	mixEntropy(static_cast<std::uint64_t>(::time(nullptr)), state);
	mixEntropy(static_cast<std::uint64_t>(std::clock()), state);
	mixEntropy(reinterpret_cast<std::uintptr_t>(&state), state);
	void *heapSlot = std::malloc(16);
	if (heapSlot != nullptr)
	{
		mixEntropy(reinterpret_cast<std::uintptr_t>(heapSlot), state);
		std::free(heapSlot);
	}

	for (std::size_t offset = 0; offset < length; offset += 8)
	{
		mixEntropy(static_cast<std::uint64_t>(System::nanoTime()), state);
		state *= 0x9E3779B97F4A7C15ULL;
		unsigned char block[8];
		std::memcpy(block, &state, sizeof block);
		const std::size_t take =
			(length - offset < sizeof block) ? length - offset : sizeof block;
		std::memcpy(output + offset, block, take);
	}
	*outputLength = length;
	return 0;
}

#endif // WII_ENABLE_NETWORK

bool PlatformAuth::microsoftLoginSupported()
{
	return false;
}

bool PlatformAuth::httpsRequest(const HttpRequest &request, HttpResponse &response)
{
	(void)request;
	(void)response;
	return false;
}
