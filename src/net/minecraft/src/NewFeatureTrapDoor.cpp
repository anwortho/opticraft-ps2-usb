#include "NewFeatureTrapDoor.h"

#include "Material.h"

NewFeatureTrapDoor::NewFeatureTrapDoor(int_t id, int_t textureIndex, Material *material, const char *name,
                                       float hardness, float resistance, const char *textureFile_)
    : BlockTrapDoor(id, material)
    , textureFile(textureFile_)
{
    blockIndexInTexture = textureIndex;
    setHardness(hardness);
    setResistance(resistance);
    setBlockName(name);
}
