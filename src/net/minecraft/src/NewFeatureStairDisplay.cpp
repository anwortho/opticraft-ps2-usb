#include "NewFeatureStairDisplay.h"

#include "Material.h"
#include "NewFeatures.h"

NewFeatureStairDisplay::NewFeatureStairDisplay(int_t id, const char *name)
    : Block(id, 0, Material::rock)
{
    setHardness(1.0f);
    setResistance(1.0f);
    setBlockName(name);
    disableStats();
}

int_t NewFeatureStairDisplay::getBlockTextureFromSideAndMetadata(int_t side, int_t metadata)
{
    const int_t tile = NewFeatures::stairTextureForDisplay(blockID, metadata, side);
    return tile >= 0 ? tile : 0;
}

int_t NewFeatureStairDisplay::getBlockTextureFromSide(int_t side)
{
    return getBlockTextureFromSideAndMetadata(side, 0);
}
