#pragma once

#include "java/Type.h"

class Minecraft;

// Runtime view-distance policy.
//
// The console profiles fix the renderer grid at compile time, and until now the
// PS2 backend answered every View Distance read with the same constant
// (platformGameSettingsClampRenderDistance returned PLATFORM_DEFAULT_RENDER_DISTANCE),
// so a value written to options.txt was forced back to the profile default on
// load -- "you set 2 and it returns to 3" -- and the Video Settings slider had
// no travel at all.
//
// These accessors expose the selected distance as a runtime value instead. The
// non-PS2 implementations return the compile-time PLATFORM_* constants they
// replace, so every other backend keeps exactly the behaviour it had; the PS2
// walks the ladder declared in Ps2CoreTuning.h (16-block fine distance steps
// between PS2_VIEW_DISTANCE_MIN_RADIUS and PS2_VIEW_DISTANCE_MAX_RADIUS).
//
// Consumers: Config::getRenderDistanceFine() (far plane and slider range),
// ChunkMemoryPolicy (resident chunk window), RenderGlobal (renderer grid and
// the fog cull edge), EntityRenderer (fog edge, prefetch radius), WorldClient
// (multiplayer trim) and the GameSettings backend.

// Guaranteed visible chunk radius around the player, in chunks.
int_t platformViewDistanceVisibleRadius();
int_t platformViewDistanceVisibleDiameter();

// Resident chunk window that has to feed the render window: loadRadius around
// the player plus an unloadRadius hysteresis ring.
int_t platformViewDistanceChunkCacheRadius();
int_t platformViewDistanceChunkUnloadRadius();

// Fine-distance bounds in blocks (the OptiFine value the sliders move) and the
// granularity they snap to.
int_t platformViewDistanceMinFineBlocks();
int_t platformViewDistanceMaxFineBlocks();
int_t platformViewDistanceFineStepBlocks();

// Snaps a fine distance onto the platform ladder. Applied to values read back
// from options.txt, which another build may have written.
int_t platformViewDistanceClampFine(int_t fineBlocks);

// PS2 only: pushes the selected rung into the live world (resident chunk
// window). Safe without a world; a no-op on platforms that do not need it.
void platformViewDistanceApplyToWorld(Minecraft *minecraft);
