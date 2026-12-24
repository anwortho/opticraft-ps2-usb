#pragma once

#include "Block.h"

// Inventory-only block used by the four stair display items. Its metadata
// selects one of the stair textures; the real stair block is placed by
// NewFeatureStairDisplayItem. Render type 10 gives the inventory the usual
// three-dimensional stair silhouette.
class NewFeatureStairDisplay : public Block
{
public:
    NewFeatureStairDisplay(int_t id, const char *name);

    const char *getTextureFile() const override { return "/newfeatures.png"; }
    bool isOpaqueCube() override { return false; }
    bool renderAsNormalBlock() override { return false; }
    int_t getRenderType() override { return 10; }
    int_t getBlockTextureFromSideAndMetadata(int_t side, int_t metadata) override;
    int_t getBlockTextureFromSide(int_t side) override;
};
