#include "ItemArmor.h"
#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "World.h"

const int ItemArmor::maxDamageArray[4] = { 11, 16, 15, 13 };

ItemArmor::ItemArmor(int id, EnumArmorMaterial armorMaterial, int render, int type)
    : Item(id), material(armorMaterial), armorType(type),
      damageReduceAmount(EnumArmorMaterialHelper::getDamageReductionAmount(armorMaterial, type)),
      renderIndex(render)
{
    setMaxDamage(EnumArmorMaterialHelper::getDurability(armorMaterial, type));
    maxStackSize = 1;
}

int ItemArmor::getItemEnchantability()
{
    return EnumArmorMaterialHelper::getEnchantability(material);
}

ItemStack *ItemArmor::onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer)
{
    if (itemstack == nullptr || entityplayer == nullptr || entityplayer->inventory == nullptr ||
        world == nullptr || world->multiplayerWorld)
    {
        return itemstack;
    }
    if (armorType < 0 || armorType >= 4)
        return itemstack;

    const int_t slotIdx = 3 - armorType;
    ItemStack *equipped = entityplayer->inventory->armorInventory[slotIdx];
    if (itemstack->stackSize <= 1)
    {
        entityplayer->inventory->armorInventory[slotIdx] = itemstack->copy();
        entityplayer->inventory->inventoryChanged = true;
        world->playSoundAtEntity(entityplayer, "random.pop", 0.35f, 1.15f);
        if (equipped != nullptr)
            return equipped;
        return entityplayer->capabilities.isCreativeMode ? itemstack : nullptr;
    }

    ItemStack *single = itemstack->splitStack(1);
    entityplayer->inventory->armorInventory[slotIdx] = single;
    entityplayer->inventory->inventoryChanged = true;
    world->playSoundAtEntity(entityplayer, "random.pop", 0.35f, 1.15f);
    if (equipped != nullptr && !entityplayer->inventory->addItemStackToInventory(equipped))
        entityplayer->dropPlayerItem(equipped);
    return itemstack;
}
