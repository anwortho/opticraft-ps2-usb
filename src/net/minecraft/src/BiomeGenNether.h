#pragma once

#include "BiomeGenBase.h"

enum class NetherBiomeType
{
    Wastes,
    SoulSandValley,
    CrimsonForest,
    WarpedForest,
    BasaltDeltas
};

enum class NetherAmbientParticle
{
    None,
    Ash,
    WhiteAsh,
    CrimsonSpore,
    WarpedSpore
};

// One class with a type discriminator keeps the five biome registrations and
// their tuning in one place; the rest of the engine only sees BiomeGenBase.
class BiomeGenNether : public BiomeGenBase
{
public:
    BiomeGenNether(int_t id, NetherBiomeType type);

    NetherBiomeType getNetherType() const { return netherType; }

private:
    NetherBiomeType netherType;
};
