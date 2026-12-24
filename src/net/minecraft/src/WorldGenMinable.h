#pragma once

#include "WorldGenerator.h"

class Chunk;

// net.minecraft.src.WorldGenMinable
class WorldGenMinable : public WorldGenerator
{
public:
	WorldGenMinable(int_t i, int_t j);

	bool generate(World *world, Random &random, int_t i, int_t j, int_t k) override;

	// Same vein shape, written directly into a freshly built chunk. Needed for
	// block ids above 255, which cannot go through the 8-bit chunk-local
	// decoration buffer. Positions outside the chunk are clipped.
	bool generateInChunk(Chunk *chunk, Random &random, int_t chunkX, int_t chunkZ,
	                     int_t i, int_t j, int_t k);

private:
	int_t minableBlockId;
	int_t numberOfBlocks;
};
