#include "SlotMerchantResult.h"

#include "ContainerMerchant.h"

SlotMerchantResult::SlotMerchantResult(ContainerMerchant *container, IInventory *inventory, int_t slotIndex, int_t x, int_t y)
	: Slot(inventory, slotIndex, x, y)
	, container(container)
{
}

bool SlotMerchantResult::isItemValid(ItemStack *itemstack)
{
	(void)itemstack;
	return false;
}

void SlotMerchantResult::onPickupFromSlot(ItemStack *itemstack)
{
	if (container != nullptr)
		container->onResultTaken();
	Slot::onPickupFromSlot(itemstack);
}
