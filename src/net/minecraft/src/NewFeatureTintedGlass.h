#pragma once

#include "NewFeatureGlass.h"

// Tinted glass: same full-cube glass rendering, but it blocks light.
class NewFeatureTintedGlass : public NewFeatureGlass
{
public:
    NewFeatureTintedGlass(int_t id, int_t textureIndex, const char *name,
                          float hardness, float resistance);
};
