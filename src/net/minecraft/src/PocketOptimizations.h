#pragma once

#include "java/Type.h"

// Runtime performance profile inspired by the Pocket Edition / DS ports.
//
// This is intentionally a runtime layer instead of another platform tuning
// table: the toggle lives in Video Settings, defaults to on, and every helper
// here returns the original platform value when it is off. That keeps the
// existing PS2/Wii/3DS/PSP compile-time profiles authoritative while still
// giving desktop and high-distance console settings a cheap, reversible way to
// shed entity, particle, lightmap and chunk-cache work.
namespace PocketOptimizations
{
	bool enabled();

	// Ceiling used while the toggle is on. The per-platform value is only a
	// cap: Config::getRenderDistanceFine() still takes the smaller of this and
	// the user's selection, so the default distance is not raised.
	int_t maxRenderDistanceFine();

	// Entity/tile-entity render radii in blocks. RenderGlobal keeps the smaller
	// of these and the platform's own limit, so console profiles never become
	// more expensive.
	float entityRenderRadius(bool player);
	float tileEntityRenderRadius();
	float particleRenderDistance();

	// Particle and block-break budgets. The platform limit is the starting
	// point; these only ever lower it.
	int_t maxParticlesPerLayer(int_t platformLimit);
	int_t blockDestroyParticleGrid(int_t platformLimit);

	// World ambient-display probing. Vanilla runs 1000 probes per tick; the
	// reference DS/PSP profiles run far fewer because most probes only spawn
	// decorative particles.
	int_t randomDisplayProbeCount(int_t platformProbes);

	// Texture/lightmap update cadence. Returning at least the platform value
	// keeps PS2's already-slow animation cadence untouched.
	int_t dynamicTextureIntervalTicks(int_t platformInterval);
	int_t lightmapUpdateIntervalFrames();

	// Weather sweep radius and splash budget.
	int_t weatherRenderRange(int_t platformRange);
	int_t rainSplashParticleCount(int_t count);
	int_t rainSplashRange(int_t range);

	// Chunk cache tier derived from the effective fine distance. Lower numbers
	// mean a wider cache (0 = Far .. 3 = Tiny). Returns userTier unchanged when
	// the toggle is off or when the user already selected a smaller cache.
	int_t chunkCacheRenderDistance(int_t userTier);
}
