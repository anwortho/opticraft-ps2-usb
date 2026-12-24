#include "NewFeaturePlant.h"

#include "AxisAlignedBB.h"
#include "Block.h"
#include "Material.h"
#include "World.h"
#include "java/Random.h"

NewFeaturePlant::NewFeaturePlant(int_t id, int_t textureIndex, Material *material, const char *name,
                                 float hardness, float resistance, float light,
                                 const char *textureFile_, int_t variant_)
    : Block(id, textureIndex, material)
    , textureFile(textureFile_)
    , variant(variant_)
{
    setHardness(hardness);
    setResistance(resistance);
    setBlockName(name);
    if (light > 0.0f)
        setLightValue(light);
    const float f = 0.2f;
    setBlockBounds(0.5f - f, 0.0f, 0.5f - f, 0.5f + f, f * 3.0f, 0.5f + f);
}

bool NewFeaturePlant::isNetherGround(int_t blockId) const
{
    return blockId == Block::netherrack->blockID ||
           blockId == Block::slowSand->blockID ||
           blockId == Block::netherBrick->blockID ||
           (Block::soulSoil != nullptr && blockId == Block::soulSoil->blockID) ||
           (Block::crimsonNylium != nullptr && blockId == Block::crimsonNylium->blockID) ||
           (Block::warpedNylium != nullptr && blockId == Block::warpedNylium->blockID) ||
           (Block::magmaBlock != nullptr && blockId == Block::magmaBlock->blockID) ||
           (Block::blackstone != nullptr && blockId == Block::blackstone->blockID) ||
           (Block::basalt != nullptr && blockId == Block::basalt->blockID);
}

bool NewFeaturePlant::canPlaceBlockAt(World *world, int_t x, int_t y, int_t z)
{
    if (!Block::canPlaceBlockAt(world, x, y, z))
        return false;

    if (variant == 1)
    {
        const int_t above = world->getBlockId(x, y + 1, z);
        return above == blockID || Block::isNormalCube(above) ||
               isNetherGround(world->getBlockId(x, y - 1, z));
    }
    return isNetherGround(world->getBlockId(x, y - 1, z));
}

bool NewFeaturePlant::canBlockStay(World *world, int_t x, int_t y, int_t z)
{
    if (variant == 1)
    {
        const int_t above = world->getBlockId(x, y + 1, z);
        return above == blockID || Block::isNormalCube(above) ||
               isNetherGround(world->getBlockId(x, y - 1, z));
    }
    return isNetherGround(world->getBlockId(x, y - 1, z));
}

void NewFeaturePlant::onNeighborBlockChange(World *world, int_t x, int_t y, int_t z, int_t)
{
    if (!canBlockStay(world, x, y, z))
        world->setBlockWithNotify(x, y, z, 0);
}

AxisAlignedBB *NewFeaturePlant::getCollisionBoundingBoxFromPool(World *, int_t, int_t, int_t)
{
    return nullptr;
}

bool NewFeaturePlant::isOpaqueCube()
{
    return false;
}

bool NewFeaturePlant::renderAsNormalBlock()
{
    return false;
}

int_t NewFeaturePlant::getRenderType()
{
    return 1;
}

int_t NewFeaturePlant::idDropped(int_t, Random &)
{
    return blockID;
}

int_t NewFeaturePlant::quantityDropped(Random &)
{
    return 1;
}
