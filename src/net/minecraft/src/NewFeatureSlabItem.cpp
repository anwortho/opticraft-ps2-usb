#include "NewFeatureSlabItem.h"

#include "Block.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "StepSound.h"
#include "World.h"

NewFeatureSlabItem::NewFeatureSlabItem(int id, int singleId, int doubleId)
    : ItemBlock(id)
    , singleBlockId(singleId)
    , doubleBlockId(doubleId)
{
    setMaxDamage(0);
}

bool NewFeatureSlabItem::onItemUse(ItemStack *itemstack, EntityPlayer *player, World *world,
                                   int x, int y, int z, int side)
{
    if (itemstack == nullptr || itemstack->stackSize == 0 || world == nullptr)
        return false;
    if (player != nullptr && !player->canPlayerEdit(x, y, z))
        return false;

    const int existingId = world->getBlockId(x, y, z);
    const int existingMeta = world->getBlockMetadata(x, y, z);
    if (existingId == singleBlockId &&
        ((side == 1 && (existingMeta & 8) == 0) || (side == 0 && (existingMeta & 8) != 0)))
    {
        if (world->setBlockAndMetadataWithNotify(x, y, z, doubleBlockId, 0))
        {
            Block *placed = Block::blocksList[doubleBlockId];
            if (placed != nullptr)
                world->playSoundEffect((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f,
                                       placed->stepSound->getStepSound(),
                                       (placed->stepSound->getVolume() + 1.0f) / 2.0f,
                                       placed->stepSound->getPitch() * 0.8f);
            --itemstack->stackSize;
        }
        return true;
    }

    int placeX = x;
    int placeY = y;
    int placeZ = z;
    if (side == 0) --placeY;
    if (side == 1) ++placeY;
    if (side == 2) --placeZ;
    if (side == 3) ++placeZ;
    if (side == 4) --placeX;
    if (side == 5) ++placeX;

    Block *single = singleBlockId >= 0 && singleBlockId < Block::BLOCK_REGISTRY_SIZE
        ? Block::blocksList[singleBlockId] : nullptr;
    if (single == nullptr || !world->canBlockBePlacedAt(singleBlockId, placeX, placeY, placeZ, false, side))
        return false;

    const int metadata = side == 0 ? 8 : 0;
    if (!world->setBlockAndMetadataWithNotify(placeX, placeY, placeZ, singleBlockId, metadata))
        return false;

    single->onBlockPlaced(world, placeX, placeY, placeZ, side);
    single->onBlockPlacedBy(world, placeX, placeY, placeZ, player);
    world->playSoundEffect((float)placeX + 0.5f, (float)placeY + 0.5f, (float)placeZ + 0.5f,
                           single->stepSound->getStepSound(),
                           (single->stepSound->getVolume() + 1.0f) / 2.0f,
                           single->stepSound->getPitch() * 0.8f);
    --itemstack->stackSize;
    return true;
}
