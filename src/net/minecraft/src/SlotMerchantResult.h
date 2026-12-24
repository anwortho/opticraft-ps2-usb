#pragma once

#include "Slot.h"

class ContainerMerchant;
class IInventory;
class ItemStack;

// net.minecraft.src.SlotMerchantResult
class SlotMerchantResult : public Slot
{
public:
	SlotMerchantResult(ContainerMerchant *container, IInventory *inventory, int_t slotIndex, int_t x, int_t y);

	bool isItemValid(ItemStack *itemstack) override;
	void onPickupFromSlot(ItemStack *itemstack) override;

private:
	ContainerMerchant *container;
};
