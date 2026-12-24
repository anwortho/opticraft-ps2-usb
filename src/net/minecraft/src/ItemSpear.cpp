#include "ItemSpear.h"

ItemSpear::ItemSpear(int id, EnumToolMaterial material)
    : ItemSword(id, material)
{
}

EnumAction ItemSpear::getItemUseAction(ItemStack *)
{
    return EnumAction::none;
}

int ItemSpear::getMaxItemUseDuration(ItemStack *)
{
    return 0;
}

ItemStack *ItemSpear::onItemRightClick(ItemStack *itemstack, World *, EntityPlayer *)
{
    return itemstack;
}
