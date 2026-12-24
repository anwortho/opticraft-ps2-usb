#pragma once

#include "java/Type.h"

class World;
class Minecraft;

// Native port of AtomicStryker's Dynamic Lights. The light engine reads the
// current source list through activeFor()/getLightValue(); tick() keeps that
// list in sync with the entities around the local player.
namespace DynamicLights
{
// Accessed by the inline fast path in the light engine. g_world is only
// non-null while the list belongs to that world.
extern bool g_enabled;
extern World *g_world;
extern int_t g_sourceCount;

inline bool activeFor(const World *world)
{
    return g_enabled && world != nullptr && g_world == world && g_sourceCount > 0;
}

// Highest dynamic light level at the exact block, or 0 when none.
int_t getLightValue(const World *world, int_t x, int_t y, int_t z);

// Scans the loaded entities and applies source additions, moves and removals.
void tick(Minecraft *mc);

// Drops the source list without touching light values. Used when the world
// that owns those positions is being unloaded.
void reset();
}
