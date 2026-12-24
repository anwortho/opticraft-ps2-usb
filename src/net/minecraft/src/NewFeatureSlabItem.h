#pragma once

#include "ItemBlock.h"

// Placement item for one New Feature slab pair. It merges two halves into the
// double block, just like the vanilla ItemSlab but without the hardcoded
// Block::stairSingle/Block::stairDouble globals.
class NewFeatureSlabItem : public ItemBlock
{
public:
    NewFeatureSlabItem(int id, int singleBlockId, int doubleBlockId);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *player, World *world,
                   int x, int y, int z, int side) override;

private:
    int singleBlockId;
    int doubleBlockId;
};
