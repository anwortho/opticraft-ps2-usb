#include "NewFeatureSlab.h"

#include "IBlockAccess.h"
#include "StepSound.h"
#include "World.h"
#include "java/Random.h"

NewFeatureSlab::NewFeatureSlab(int_t id, int_t textureIndex, int_t topTextureIndex, int_t bottomTextureIndex,
                               const char *name, float hardness, float resistance, StepSound *stepSound,
                               const char *textureFile_, bool doubleSlab_,
                               int_t singleBlockId_, int_t doubleBlockId_)
    : Block(id, textureIndex, Material::rock)
    , topTexture(topTextureIndex)
    , bottomTexture(bottomTextureIndex)
    , textureFile(textureFile_)
    , doubleSlab(doubleSlab_)
    , singleBlockId(singleBlockId_)
    , doubleBlockId(doubleBlockId_)
{
    setHardness(hardness);
    setResistance(resistance);
    setStepSound(stepSound);
    setBlockName(name);
    if (!doubleSlab)
        setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

void NewFeatureSlab::setBlockBoundsBasedOnState(IBlockAccess *blockAccess, int_t x, int_t y, int_t z)
{
    if (doubleSlab)
    {
        setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
        return;
    }
    if (blockAccess != nullptr && (blockAccess->getBlockMetadata(x, y, z) & 8) != 0)
        setBlockBounds(0.0f, 0.5f, 0.0f, 1.0f, 1.0f, 1.0f);
    else
        setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

int_t NewFeatureSlab::getBlockTextureFromSide(int_t side)
{
    if (side == 1 && topTexture >= 0)
        return topTexture;
    if (side == 0)
    {
        if (bottomTexture >= 0)
            return bottomTexture;
        if (topTexture >= 0)
            return topTexture;
    }
    return blockIndexInTexture;
}

int_t NewFeatureSlab::getBlockTextureFromSideAndMetadata(int_t side, int_t)
{
    return getBlockTextureFromSide(side);
}

void NewFeatureSlab::setBlockBoundsForItemRender()
{
    setBlockBounds(0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 1.0f);
}

void NewFeatureSlab::onBlockPlaced(World *world, int_t x, int_t y, int_t z, int_t side)
{
    if (doubleSlab || world == nullptr)
        return;
    if (side == 0)
        world->setBlockMetadataWithNotify(x, y, z, world->getBlockMetadata(x, y, z) | 8);
}

int_t NewFeatureSlab::idDropped(int_t, Random &)
{
    return singleBlockId;
}

int_t NewFeatureSlab::quantityDropped(Random &)
{
    return doubleSlab ? 2 : 1;
}

int_t NewFeatureSlab::damageDropped(int_t)
{
    return 0;
}

bool NewFeatureSlab::isOpaqueCube()
{
    return doubleSlab;
}

bool NewFeatureSlab::renderAsNormalBlock()
{
    return doubleSlab;
}
