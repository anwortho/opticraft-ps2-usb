#pragma once

#include "Block.h"

// A full cube whose textures live in the external /newfeatures.png atlas
// instead of /terrain.png. topTexture/bottomTexture are -1 for a cube_all;
// logs and bottom/top blocks pass the end texture index.
class NewFeatureBlock : public Block
{
public:
    NewFeatureBlock(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                    Material *material, const char *name,
                    float hardness, float resistance, StepSound *stepSound, float light,
                    const char *textureFile);

    int_t getBlockTextureFromSide(int_t side) override;
    const char *getTextureFile() const override { return textureFile; }

private:
    int_t topTexture;
    int_t bottomTexture;
    const char *textureFile;
};

// A NewFeatureBlock that behaves like an ore: it drops its refined item
// instead of the block, in a 2-5 count like 26.3's copper ore loot table.
class NewFeatureCopperOre : public NewFeatureBlock
{
public:
    using NewFeatureBlock::NewFeatureBlock;

    int_t idDropped(int_t metadata, Random &random) override;
    int_t quantityDropped(Random &random) override;
};
