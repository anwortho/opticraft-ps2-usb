#include "ContainerMerchant.h"

#include "EntityPlayer.h"
#include "EntityVillager.h"
#include "InventoryBasic.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "MerchantOffer.h"
#include "Slot.h"
#include "SlotMerchantResult.h"
#include "platform/Log.h"

#include <algorithm>

namespace
{
// Container slot indices. The first seven are the invisible controller rows;
// 7 and 8 are the two trade inputs; 9 is the result; 10..45 are the player.
constexpr int_t kInputSlotA = 7;
constexpr int_t kInputSlotB = 8;
constexpr int_t kResultSlot = 9;
constexpr int_t kFirstPlayerSlot = 10;
constexpr int_t kMainInventoryEnd = 37;
constexpr int_t kPlayerSlotEnd = 46;

static_assert(ContainerMerchant::VIEW_ROWS == 7, "merchant view row count drifted");
static_assert(kInputSlotA == ContainerMerchant::VIEW_ROWS, "merchant input slot A drifted");
static_assert(kInputSlotB == kInputSlotA + 1, "merchant input slot B drifted");
static_assert(kResultSlot == kInputSlotB + 1, "merchant result slot drifted");
static_assert(kFirstPlayerSlot == kResultSlot + 1, "merchant player slots drifted");
static_assert(kPlayerSlotEnd == kFirstPlayerSlot + 27 + 9, "merchant slot count drifted");

// Console QoL: selecting a row pre-fills the inputs from the inventory. Set
// this to false for the exact 1.4.7 Java flow, where the player placed the
// items by hand.
constexpr bool kAutoFillTradeInputs = true;

bool matchesRequired(const ItemStack *provided, const ItemStack *required)
{
	if (required == nullptr)
		return provided == nullptr;
	return provided != nullptr && provided->itemID == required->itemID &&
		provided->stackSize >= required->stackSize;
}

bool matchesOrder(const MerchantOffer &offer, const ItemStack *first, const ItemStack *second)
{
	return matchesRequired(first, offer.getBuy1()) &&
		matchesRequired(second, offer.getBuy2());
}
}

ContainerMerchant::ContainerMerchant(InventoryPlayer *inventoryplayer, EntityVillager *villager)
	: merchantInventory(nullptr)
	, playerInventory(inventoryplayer)
	, villager(villager)
{
	merchantInventory = new InventoryBasic("Merchant", 10, true);
	if (villager != nullptr)
		villager->ensureOffers();

	// Invisible offer rows for controller navigation. The GUI draws the
	// actual icons; these slots only give the D-pad seven fixed targets.
	for (int_t row = 0; row < VIEW_ROWS; ++row)
		addSlot(new Slot(merchantInventory, 3 + row, 5, 18 + row * 20));

	// 26.3 main trade slots.
	addSlot(new Slot(merchantInventory, 0, 136, 37));
	addSlot(new Slot(merchantInventory, 1, 162, 37));
	addSlot(new SlotMerchantResult(this, merchantInventory, 2, 220, 37));

	// 26.3 player inventory: three rows at y=84/102/120, hotbar at y=142.
	for (int_t i = 0; i < 3; ++i)
		for (int_t k = 0; k < 9; ++k)
			addSlot(new Slot(inventoryplayer, k + i * 9 + 9, 108 + k * 18, 84 + i * 18));
	for (int_t j = 0; j < 9; ++j)
		addSlot(new Slot(inventoryplayer, j, 108 + j * 18, 142));

	if (static_cast<int_t>(slots.size()) != kPlayerSlotEnd)
		MC_LOG_ERROR("trades", "merchant container has %d slots, expected %d\n",
			static_cast<int>(slots.size()), static_cast<int>(kPlayerSlotEnd));
}

ContainerMerchant::~ContainerMerchant()
{
	if (!closed)
	{
		returnInputs();
		if (villager != nullptr)
			villager->setCustomer(nullptr);
	}
	delete merchantInventory;
	merchantInventory = nullptr;
}

bool ContainerMerchant::isUsableByPlayer(EntityPlayer *entityplayer)
{
	if (entityplayer == nullptr || villager == nullptr || !villager->isEntityAlive())
		return false;
	return entityplayer->getDistanceSqToEntity(villager) <= 64.0;
}

void ContainerMerchant::onCraftGuiClosed(EntityPlayer *entityplayer)
{
	if (closed)
		return;
	closed = true;
	returnInputs();
	updateResult();
	if (villager != nullptr)
		villager->setCustomer(nullptr);
	Container::onCraftGuiClosed(entityplayer);
}

void ContainerMerchant::updateCraftingResults()
{
	updateResult();
	Container::updateCraftingResults();
}

int_t ContainerMerchant::getOfferCount() const
{
	return villager != nullptr ? static_cast<int_t>(villager->getOffers().size()) : 0;
}

const MerchantOffer *ContainerMerchant::getOffer(int_t index) const
{
	if (villager == nullptr || index < 0 || index >= static_cast<int_t>(villager->getOffers().size()))
		return nullptr;
	return &villager->getOffers()[index];
}

Slot *ContainerMerchant::getViewSlot(int_t row) const
{
	if (row < 0 || row >= VIEW_ROWS || row >= static_cast<int_t>(slots.size()))
		return nullptr;
	return slots[row];
}

int_t ContainerMerchant::getViewSlotRow(const Slot *slot) const
{
	if (slot == nullptr)
		return -1;
	for (int_t row = 0; row < VIEW_ROWS && row < static_cast<int_t>(slots.size()); ++row)
		if (slots[row] == slot)
			return row;
	return -1;
}

void ContainerMerchant::setScrollOffset(int_t offset)
{
	const int_t maxOffset = std::max(0, getOfferCount() - VIEW_ROWS);
	const int_t newOffset = std::max(0, std::min(offset, maxOffset));
	if (newOffset == scrollOffset)
		return;
	scrollOffset = newOffset;
	selectedOffer = -1;
	if (kAutoFillTradeInputs)
		returnInputs();
	updateResult();
}

void ContainerMerchant::selectOffer(int_t index)
{
	if (index < 0 || index >= getOfferCount())
	{
		selectedOffer = -1;
		if (kAutoFillTradeInputs)
			returnInputs();
		updateResult();
		return;
	}

	// Always re-fill, even when the same row is clicked again: after a trade
	// the inputs have been consumed and the 26.3 GUI expects the row click to
	// prepare the next trade.
	if (kAutoFillTradeInputs)
		returnInputs();
	selectedOffer = index;

	const MerchantOffer *offer = getOffer(index);
	if (kAutoFillTradeInputs && offer != nullptr && !offer->isOutOfStock())
	{
		if (offer->getBuy1() != nullptr)
			moveFromInventory(offer->getBuy1(), 0);
		if (offer->getBuy2() != nullptr)
			moveFromInventory(offer->getBuy2(), 1);
	}
	updateResult();
}

void ContainerMerchant::refreshResult()
{
	updateResult();
}

bool ContainerMerchant::inputsMatch(const MerchantOffer &offer) const
{
	if (offer.getBuy1() == nullptr || offer.getSell() == nullptr)
		return false;

	ItemStack *slot0 = merchantInventory->getStackInSlot(0);
	ItemStack *slot1 = merchantInventory->getStackInSlot(1);
	return matchesOrder(offer, slot0, slot1) || matchesOrder(offer, slot1, slot0);
}

void ContainerMerchant::updateResult()
{
	ItemStack *old = merchantInventory->getStackInSlot(2);
	const MerchantOffer *offer = getOffer(selectedOffer);
	if (offer == nullptr || offer->isOutOfStock() || !inputsMatch(*offer))
	{
		if (old != nullptr)
			merchantInventory->setInventorySlotContents(2, nullptr);
		return;
	}

	ItemStack *desired = offer->getSell();
	if (old != nullptr && old->isItemStackEqual(desired))
		return;

	merchantInventory->setInventorySlotContents(2, desired->copy());
}

void ContainerMerchant::onResultTaken()
{
	const MerchantOffer *offer = getOffer(selectedOffer);
	if (offer == nullptr)
		return;

	ItemStack *slot0 = merchantInventory->getStackInSlot(0);
	ItemStack *slot1 = merchantInventory->getStackInSlot(1);
	int_t firstSlot = -1;
	int_t secondSlot = -1;
	if (matchesOrder(*offer, slot0, slot1))
	{
		firstSlot = 0;
		secondSlot = 1;
	}
	else if (matchesOrder(*offer, slot1, slot0))
	{
		firstSlot = 1;
		secondSlot = 0;
	}
	if (firstSlot < 0)
		return;

	if (offer->getBuy1() != nullptr)
	{
		ItemStack *removed = merchantInventory->decrStackSize(firstSlot, offer->getBuy1()->stackSize);
		delete removed;
	}
	if (offer->getBuy2() != nullptr)
	{
		ItemStack *removed = merchantInventory->decrStackSize(secondSlot, offer->getBuy2()->stackSize);
		delete removed;
	}

	if (villager != nullptr)
		villager->useRecipe(selectedOffer);
	updateResult();
}

void ContainerMerchant::returnInputs()
{
	returnInputSlot(0);
	returnInputSlot(1);
}

void ContainerMerchant::returnInputSlot(int_t slot)
{
	ItemStack *stack = merchantInventory->getStackInSlot(slot);
	if (stack == nullptr)
		return;
	ItemStack *taken = merchantInventory->decrStackSize(slot, stack->stackSize);
	if (taken != nullptr)
		giveToPlayer(taken);
}

void ContainerMerchant::giveToPlayer(ItemStack *stack)
{
	if (stack == nullptr)
		return;
	if (playerInventory == nullptr || playerInventory->player == nullptr)
	{
		delete stack;
		return;
	}
	if (!playerInventory->addItemStackToInventory(stack))
	{
		playerInventory->player->dropPlayerItem(stack);
		return;
	}
	if (stack->stackSize > 0)
		playerInventory->player->dropPlayerItem(stack);
	else
		delete stack;
}

void ContainerMerchant::moveFromInventory(const ItemStack *required, int_t inputSlot)
{
	if (required == nullptr || playerInventory == nullptr || required->stackSize <= 0)
		return;

	int_t remaining = required->stackSize;
	while (remaining > 0)
	{
		const int_t sourceSlot = playerInventory->getInventorySlotContainItem(required->itemID);
		if (sourceSlot < 0)
			break;
		ItemStack *source = playerInventory->getStackInSlot(sourceSlot);
		if (source == nullptr)
			break;

		const int_t amount = std::min(remaining, source->stackSize);
		if (amount <= 0)
			break;

		ItemStack *moved = playerInventory->decrStackSize(sourceSlot, amount);
		if (moved == nullptr)
			break;

		ItemStack *dest = merchantInventory->getStackInSlot(inputSlot);
		if (dest == nullptr)
			merchantInventory->setInventorySlotContents(inputSlot, moved);
		else
		{
			dest->stackSize += moved->stackSize;
			delete moved;
		}
		remaining -= amount;
	}
}

ItemStack *ContainerMerchant::slotClick(int_t slotIndex, int_t mouseButton, bool shiftClick, EntityPlayer *entityplayer)
{
	if (entityplayer == nullptr)
		return nullptr;

	if (shiftClick)
	{
		if (slotIndex < kInputSlotA || slotIndex >= kPlayerSlotEnd)
			return nullptr;
		Slot *slot = getSlot(slotIndex);
		if (slot == nullptr || !slot->getHasStack())
			return nullptr;

		ItemStack *source = slot->getStack();
		ItemStack *original = source->copy();
		bool moved = false;

		if (slotIndex == kResultSlot)
		{
			moved = mergeItemStack(source, kFirstPlayerSlot, kPlayerSlotEnd, true);
			if (moved)
				slot->onSlotChange(source, original);
		}
		else if (slotIndex == kInputSlotA || slotIndex == kInputSlotB)
		{
			moved = mergeItemStack(source, kFirstPlayerSlot, kPlayerSlotEnd, false);
		}
		else
		{
			moved = mergeItemStack(source, kInputSlotA, kResultSlot, false);
			if (!moved)
			{
				if (slotIndex < kMainInventoryEnd)
					moved = mergeItemStack(source, kMainInventoryEnd, kPlayerSlotEnd, false);
				else
					moved = mergeItemStack(source, kFirstPlayerSlot, kMainInventoryEnd, false);
			}
		}

		if (!moved)
		{
			delete original;
			return nullptr;
		}

		ItemStack *orphaned = nullptr;
		if (source->stackSize == 0)
			orphaned = slot->takeStack();
		else
			slot->onSlotChanged();

		if (source->stackSize == original->stackSize)
		{
			delete orphaned;
			delete original;
			return nullptr;
		}

		slot->onPickupFromSlot(source);
		updateResult();
		delete orphaned;
		return original;
	}

	if (slotIndex >= 0 && slotIndex < VIEW_ROWS)
	{
		selectOffer(scrollOffset + slotIndex);
		return nullptr;
	}

	if (slotIndex == 7 || slotIndex == 8)
	{
		ItemStack *result = Container::slotClick(slotIndex, mouseButton, false, entityplayer);
		updateResult();
		return result;
	}

	if (slotIndex == 9)
	{
		if (mouseButton != 0 && mouseButton != 1)
			return nullptr;
		if (entityplayer->inventory->getItemStack() != nullptr)
			return nullptr;

		Slot *slot = getSlot(slotIndex);
		if (slot == nullptr)
			return nullptr;
		ItemStack *result = slot->getStack();
		if (result == nullptr)
			return nullptr;

		ItemStack *taken = slot->decrStackSize(result->stackSize);
		if (taken == nullptr)
			return nullptr;
		entityplayer->inventory->setItemStack(taken);
		slot->onPickupFromSlot(taken);
		updateResult();
		return nullptr;
	}

	// The base shift-click path is recursive for containers without a custom
	// retrySlotClick; the merchant menu uses normal clicks and auto-fill.
	if (shiftClick)
		return nullptr;

	ItemStack *result = Container::slotClick(slotIndex, mouseButton, false, entityplayer);
	updateResult();
	return result;
}
