#include "StructureVillageStart.h"

#include "ComponentVillageChurch.h"
#include "ComponentVillageHall.h"
#include "ComponentVillageHouse1.h"
#include "ComponentVillageHouse2.h"
#include "ComponentVillageHouse3.h"
#include "ComponentVillageHouse4_Garden.h"
#include "ComponentVillageStartPiece.h"
#include "ComponentVillageWoodHut.h"
#include "StructureVillagePieces.h"
#include "World.h"
#include "java/Arithmetic.h"
#include "java/Random.h"

StructureVillageStart::StructureVillageStart(
	World *world, Random &random, int_t chunkX, int_t chunkZ, int_t terrainType)
	: hasVillagerBuilding(false)
{
	std::vector<StructureVillagePieceWeight *> weights =
		StructureVillagePieces::getStructureVillageWeightedPieceList(random, terrainType);
	const int_t x = JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkX, 16), 2);
	const int_t z = JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkZ, 16), 2);
	auto *start = new ComponentVillageStartPiece(
		world->getWorldChunkManager(), 0, random, x, z, weights, terrainType);
	addComponent(start);
	start->buildComponent(start, components, random);

	auto &pendingRoads = start->field_35106_f;
	auto &pendingBuildings = start->field_35108_e;
	while (!pendingRoads.empty() || !pendingBuildings.empty())
	{
		std::vector<StructureComponent *> &pending =
			!pendingRoads.empty() ? pendingRoads : pendingBuildings;
		const int_t index = random.nextInt(static_cast<int_t>(pending.size()));
		StructureComponent *component = pending[static_cast<std::size_t>(index)];
		pending.erase(pending.begin() + index);
		component->buildComponent(start, components, random);
	}

	updateBoundingBox();
	// Heritage PS2: the vanilla "more than two components" test counted every
	// non-road piece, including fields and torches. It discarded useful one-house
	// hamlets while accepting starts made only of fields. Count the components
	// that actually call spawnVillagers() instead: a village needs at least one
	// inhabited building, but not a minimum number of arbitrary pieces.
	for (StructureComponent *component : components)
	{
		if (dynamic_cast<ComponentVillageHouse1 *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageHouse2 *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageHouse3 *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageHouse4_Garden *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageWoodHut *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageHall *>(component) != nullptr ||
		    dynamic_cast<ComponentVillageChurch *>(component) != nullptr)
		{
			hasVillagerBuilding = true;
			break;
		}
	}
}

bool StructureVillageStart::isSizeableStructure() const
{
	return hasVillagerBuilding;
}
