#pragma once

#include <vector>

#include "MapGenStructure.h"

class BiomeGenBase;
class ChunkPosition;

// net.minecraft.src.MapGenVillage
class MapGenVillage : public MapGenStructure
{
public:
	explicit MapGenVillage(int_t terrainType);

	// Finds the nearest already-plains candidate that would actually produce a
	// sizeable village, without generating chunk blocks. Used by the compiled
	// Village Locator mod through World::findClosestStructure("Village", ...).
	ChunkPosition *findNearestVillage(World *world, int_t x, int_t y, int_t z,
	                                  int_t maxRegionRadius);

	static std::vector<BiomeGenBase *> villageSpawnBiomes;

protected:
	bool projectDecorationReservationToAreaHeight() const override { return true; }
	bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
	StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
	static constexpr int_t SPACING = 20;
	static constexpr int_t SEPARATION = 8;
	const int_t terrainType;
};
