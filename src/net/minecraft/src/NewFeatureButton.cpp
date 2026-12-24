#include "NewFeatureButton.h"

NewFeatureButton::NewFeatureButton(int_t id, int_t textureIndex, const char *name,
                                   float hardness, float resistance, const char *textureFile_)
    : BlockButton(id, textureIndex)
    , textureFile(textureFile_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setBlockName(name);
}
