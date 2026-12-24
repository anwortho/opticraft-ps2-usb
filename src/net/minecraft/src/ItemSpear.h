#pragma once

#include "ItemSword.h"

// 26.3's spear is a melee weapon without the sword's right-click block.
// 1.2.5 has no attack cooldown/reach, so it keeps sword damage and durability.
class ItemSpear : public ItemSword
{
public:
    ItemSpear(int id, EnumToolMaterial material);

    EnumAction getItemUseAction(ItemStack *itemstack) override;
    int getMaxItemUseDuration(ItemStack *itemstack) override;
    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
};
