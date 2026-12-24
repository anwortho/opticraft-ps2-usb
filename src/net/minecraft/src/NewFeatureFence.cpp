#include "NewFeatureFence.h"

#include "Material.h"

NewFeatureFence::NewFeatureFence(int_t id, int_t textureIndex, Material *material, const char *name,
                                 float hardness, float resistance, const char *textureFile_)
    : BlockFence(id, textureIndex, material)
    , textureFile(textureFile_)
{
    setHardness(hardness);
    setResistance(resistance);
    setBlockName(name);
}
