#include "NewFeatureTintedGlass.h"

NewFeatureTintedGlass::NewFeatureTintedGlass(int_t id, int_t textureIndex, const char *name,
                                             float hardness, float resistance)
    : NewFeatureGlass(id, textureIndex, name, hardness, resistance, 0.0f, "/newfeatures.png")
{
    setLightOpacity(15);
}
