#pragma once

#include "Block.h"

// 26.3 Nether slab. kind 9 is the single block, kind 10 the double block.
// Both use the external atlas and the standard half-cube bounds; no custom
// renderer is needed.
class NewFeatureSlab : public Block
{
public:
    NewFeatureSlab(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                   const char *name, float hardness, float resistance, StepSound *stepSound,
                   const char *textureFile, bool doubleSlab,
                   int_t singleBlockId, int_t doubleBlockId);

    void setBlockBoundsBasedOnState(IBlockAccess *blockAccess, int_t x, int_t y, int_t z) override;
    void setBlockBoundsForItemRender() override;
    void onBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t side) override;
    int_t idDropped(int_t metadata, Random &random) override;
    int_t quantityDropped(Random &random) override;
    int_t damageDropped(int_t metadata) override;
    bool isOpaqueCube() override;
    bool renderAsNormalBlock() override;
    const char *getTextureFile() const override { return textureFile; }
    int_t getBlockTextureFromSide(int_t side) override;
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;

private:
    int_t topTexture;
    int_t bottomTexture;
    const char *textureFile;
    bool doubleSlab;
    int_t singleBlockId;
    int_t doubleBlockId;
};
