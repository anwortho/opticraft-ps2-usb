#pragma once

#include "Container.h"

#include "java/Type.h"

class EntityPlayer;
class EntityVillager;
class InventoryBasic;
class InventoryPlayer;
class ItemStack;
class MerchantOffer;
class Slot;

// net.minecraft.src.ContainerMerchant, using the 26.3 merchant layout and the
// pre-1.8 offer rules.
class ContainerMerchant : public Container
{
public:
	static constexpr int_t VIEW_ROWS = 7;

	ContainerMerchant(InventoryPlayer *inventoryplayer, EntityVillager *villager);
	~ContainerMerchant() override;

	bool isUsableByPlayer(EntityPlayer *entityplayer) override;
	void onCraftGuiClosed(EntityPlayer *entityplayer) override;
	ItemStack *slotClick(int_t slotIndex, int_t mouseButton, bool shiftClick, EntityPlayer *entityplayer) override;
	void updateCraftingResults() override;

	int_t getOfferCount() const;
	const MerchantOffer *getOffer(int_t index) const;
	int_t getSelectedOffer() const { return selectedOffer; }
	int_t getScrollOffset() const { return scrollOffset; }
	void setScrollOffset(int_t offset);
	Slot *getViewSlot(int_t row) const;
	int_t getViewSlotRow(const Slot *slot) const;
	void selectOffer(int_t index);
	void refreshResult();

	EntityVillager *getVillager() const { return villager; }

private:
	friend class SlotMerchantResult;

	void updateResult();
	void returnInputs();
	void returnInputSlot(int_t slot);
	void moveFromInventory(const ItemStack *required, int_t inputSlot);
	void giveToPlayer(ItemStack *stack);
	bool inputsMatch(const MerchantOffer &offer) const;
	void onResultTaken();

	InventoryBasic *merchantInventory;
	InventoryPlayer *playerInventory;
	EntityVillager *villager;
	int_t selectedOffer = -1;
	int_t scrollOffset = 0;
	bool closed = false;
};
