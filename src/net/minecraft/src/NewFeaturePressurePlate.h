#pragma once

#include "BlockPressurePlate.h"

class NewFeaturePressurePlate : public BlockPressurePlate
{
public:
    NewFeaturePressurePlate(int_t id, int_t textureIndex, const char *name,
                            float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
