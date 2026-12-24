#pragma once

#include "Block.h"

class World;

// Crossed-sprite Nether plant. kind 8 in NewFeaturesData.h.
// variant 0 = normal floor plant, 1 = hanging vine, 2 = soul fire/torch/lantern.
class NewFeaturePlant : public Block
{
public:
    NewFeaturePlant(int_t id, int_t textureIndex, Material *material, const char *name,
                    float hardness, float resistance, float light,
                    const char *textureFile, int_t variant);

    bool canPlaceBlockAt(World *world, int_t x, int_t y, int_t z) override;
    bool canBlockStay(World *world, int_t x, int_t y, int_t z) override;
    void onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t neighborId) override;
    AxisAlignedBB *getCollisionBoundingBoxFromPool(World *world, int_t x, int_t y, int_t z) override;
    bool isOpaqueCube() override;
    bool renderAsNormalBlock() override;
    int_t getRenderType() override;
    const char *getTextureFile() const override { return textureFile; }
    int_t idDropped(int_t metadata, Random &random) override;
    int_t quantityDropped(Random &random) override;

private:
    bool isNetherGround(int_t blockId) const;
    const char *textureFile;
    int_t variant;
};
