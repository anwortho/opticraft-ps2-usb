#pragma once

#include "ItemBlock.h"

// Item for the four stair display blocks. Its damage chooses the stair
// variant; placing it creates the real high-id stair block.
class NewFeatureStairDisplayItem : public ItemBlock
{
public:
    NewFeatureStairDisplayItem(int_t id, int_t displayBlockId);

    bool onItemUse(ItemStack *itemstack, EntityPlayer *entityplayer, World *world,
                   int_t i, int_t j, int_t k, int_t l) override;
    std::string getItemNameIS(ItemStack *itemstack) override;
    std::string getItemName() override;
    int getMetadata(int damage) override;
};
