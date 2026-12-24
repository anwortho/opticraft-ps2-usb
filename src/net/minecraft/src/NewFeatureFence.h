#pragma once

#include "BlockFence.h"

// Fence with an external atlas texture (crimson/warped planks).
class NewFeatureFence : public BlockFence
{
public:
    NewFeatureFence(int_t id, int_t textureIndex, Material *material, const char *name,
                    float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
