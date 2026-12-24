#pragma once

#include "BlockBreakable.h"

// Full cube with alpha-cutout texels (leaves, grate). Same cube geometry as a
// normal block, but neighbours are not culled through it and the atlas texels
// may be transparent.
class NewFeatureCutout : public BlockBreakable
{
public:
    NewFeatureCutout(int_t id, int_t textureIndex, Material *material, const char *name,
                     float hardness, float resistance, StepSound *stepSound, float light,
                     const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
    bool renderAsNormalBlock() override { return false; }
};
