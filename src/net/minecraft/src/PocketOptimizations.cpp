#include "PocketOptimizations.h"

#include "Config.h"
#include "platform/PlatformTuning.h"

namespace PocketOptimizations
{
bool enabled()
{
	return Config::isPocketOptimizations();
}

int_t maxRenderDistanceFine()
{
#if PLATFORM_PS2 || PLATFORM_WII
	// PS2 defaults to 32 blocks and can reach 96; Wii's fixed profile sits at
	// 64. Cap high selections at one rung above the PS2 default while leaving
	// both defaults untouched.
	return 64;
#elif PLATFORM_3DS || PLATFORM_PSP
	// These profiles are already at or below 32 blocks.
	return 32;
#else
	// Desktop's default fine distance is 128 blocks. Users who raised it keep
	// the full value as soon as the toggle is turned off.
	return 128;
#endif
}

float entityRenderRadius(bool player)
{
	// Remote players get the larger ring so multiplayer still shows nearby
	// arrivals; ordinary mobs use the cheaper Pocket-style radius.
	return player ? 96.0f : 64.0f;
}

float tileEntityRenderRadius()
{
	return 64.0f;
}

float particleRenderDistance()
{
	return 48.0f;
}

int_t maxParticlesPerLayer(int_t platformLimit)
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_3DS || PLATFORM_PSP
	const int_t cap = 128;
#else
	const int_t cap = 512;
#endif
	return platformLimit < cap ? platformLimit : cap;
}

int_t blockDestroyParticleGrid(int_t platformLimit)
{
	return platformLimit < 2 ? platformLimit : 2;
}

int_t randomDisplayProbeCount(int_t platformProbes)
{
	if (platformProbes <= 0)
		return 0;
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_3DS || PLATFORM_PSP
	const int_t divisor = 2;
#else
	const int_t divisor = 4;
#endif
	int_t count = platformProbes / divisor;
	if (count < 16 && platformProbes >= 16)
		count = 16;
	return count;
}

int_t dynamicTextureIntervalTicks(int_t platformInterval)
{
	return platformInterval > 2 ? platformInterval : 2;
}

int_t lightmapUpdateIntervalFrames()
{
	return 2;
}

int_t weatherRenderRange(int_t platformRange)
{
	const int_t range = platformRange >= 0 ? platformRange : 5;
	return range < 5 ? range : 5;
}

int_t rainSplashParticleCount(int_t count)
{
	return count > 0 ? count / 2 : count;
}

int_t rainSplashRange(int_t range)
{
	return range < 5 ? range : 5;
}

int_t chunkCacheRenderDistance(int_t userTier)
{
	if (!enabled())
		return userTier;

	const int_t fine = Config::getRenderDistanceFine();
	int_t fineTier = 3;
	if (fine >= 256)
		fineTier = 0;
	else if (fine >= 128)
		fineTier = 1;
	else if (fine >= 64)
		fineTier = 2;

	// Tiers count down as distance grows (0 = Far .. 3 = Tiny), so the larger
	// number is the smaller cache. Keep the user's choice when it is already
	// tighter than the effective render distance.
	return fineTier > userTier ? fineTier : userTier;
}
}
