#pragma once

#include "BlockGlass.h"

// Stained glass: full cube, transparent atlas texels, drops itself instead of
// vanishing like the 1.2.5 clear glass.
class NewFeatureGlass : public BlockGlass
{
public:
    NewFeatureGlass(int_t id, int_t textureIndex, const char *name,
                    float hardness, float resistance, float light,
                    const char *textureFile);

    int_t quantityDropped(Random &random) override;
    const char *getTextureFile() const override { return textureFile; }

private:
    const char *textureFile;
};
