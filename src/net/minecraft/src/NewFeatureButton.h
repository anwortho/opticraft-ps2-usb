#pragma once

#include "BlockButton.h"

class NewFeatureButton : public BlockButton
{
public:
    NewFeatureButton(int_t id, int_t textureIndex, const char *name,
                     float hardness, float resistance, const char *textureFile);

    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
