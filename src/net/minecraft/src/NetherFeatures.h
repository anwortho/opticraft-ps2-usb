#pragma once

#include "java/Type.h"

class World;
class Random;

// Compact PS2-friendly 26.3 Nether features. These are deliberately plain
// procedural generators rather than the modern NBT/jigsaw pipeline: the
// shapes are recognisable, the block count is bounded, and every generator
// fits in a single population step.
namespace NetherFeatures
{
void generateHugeFungus(World *world, Random &random, int_t x, int_t y, int_t z, bool warped);
void generatePlants(World *world, Random &random, int_t x, int_t y, int_t z, int_t type);
void generateVines(World *world, Random &random, int_t x, int_t y, int_t z, bool weeping);
void generateBasaltColumns(World *world, Random &random, int_t x, int_t y, int_t z);
void generateDelta(World *world, Random &random, int_t x, int_t y, int_t z);
void generateOre(World *world, Random &random, int_t x, int_t y, int_t z, int_t blockId, int_t size);
void generateFossil(World *world, Random &random, int_t x, int_t y, int_t z);
void generateRuinedPortal(World *world, Random &random, int_t x, int_t y, int_t z);
void generateBastion(World *world, Random &random, int_t x, int_t y, int_t z);
}
