#include "MerchantOffer.h"

#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"

namespace
{
// Offers saved before the iron-currency switch used diamond (item 8) as the
// coin. Those saves carry no "currency" tag, so every diamond stack in them is
// the old coin and can be migrated safely. New offers are tagged and keep
// legitimate diamond trades intact.
void migrateLegacyCurrency(ItemStack *stack)
{
	if (stack != nullptr && Item::diamond != nullptr && Item::ingotIron != nullptr &&
	    stack->itemID == Item::diamond->shiftedIndex)
	{
		stack->itemID = Item::ingotIron->shiftedIndex;
	}
}
}

MerchantOffer::MerchantOffer() = default;

MerchantOffer::~MerchantOffer() = default;

MerchantOffer::MerchantOffer(MerchantOffer &&other) noexcept = default;

MerchantOffer &MerchantOffer::operator=(MerchantOffer &&other) noexcept = default;

bool MerchantOffer::hasSameIDsAs(const MerchantOffer &other) const
{
	if (buy1 == nullptr || other.buy1 == nullptr || sell == nullptr || other.sell == nullptr)
		return false;
	if (buy1->itemID != other.buy1->itemID || sell->itemID != other.sell->itemID)
		return false;
	if ((buy2 == nullptr) != (other.buy2 == nullptr))
		return false;
	if (buy2 != nullptr && buy2->itemID != other.buy2->itemID)
		return false;
	return true;
}

bool MerchantOffer::hasSameItemsAs(const MerchantOffer &other) const
{
	if (!hasSameIDsAs(other))
		return false;
	// Pre-1.8 addToListWithCheck replaced an existing offer when the new one
	// asked for fewer items (a cheaper deal for the player).
	if (buy1->stackSize < other.buy1->stackSize)
		return true;
	if (buy2 != nullptr && other.buy2 != nullptr && buy2->stackSize < other.buy2->stackSize)
		return true;
	return false;
}

void MerchantOffer::writeToNBT(NBTTagCompound *tag) const
{
	if (tag == nullptr)
		return;
	if (buy1 != nullptr)
		tag->setTag("buy", buy1->writeToNBT(new NBTTagCompound()));
	if (sell != nullptr)
		tag->setTag("sell", sell->writeToNBT(new NBTTagCompound()));
	if (buy2 != nullptr)
		tag->setTag("buyB", buy2->writeToNBT(new NBTTagCompound()));
	tag->setInteger("uses", uses);
	tag->setInteger("maxUses", maxUses);
	tag->setString("currency", "iron");
}

std::unique_ptr<MerchantOffer> MerchantOffer::readFromNBT(NBTTagCompound *tag)
{
	if (tag == nullptr || !tag->hasKey("buy") || !tag->hasKey("sell"))
		return nullptr;

	const bool legacyCurrency = !tag->hasKey("currency");
	std::unique_ptr<MerchantOffer> offer(new MerchantOffer());
	offer->buy1.reset(ItemStack::loadItemStackFromNBT(tag->getCompoundTag("buy")));
	offer->sell.reset(ItemStack::loadItemStackFromNBT(tag->getCompoundTag("sell")));
	if (tag->hasKey("buyB"))
		offer->buy2.reset(ItemStack::loadItemStackFromNBT(tag->getCompoundTag("buyB")));
	offer->uses = tag->hasKey("uses") ? tag->getInteger("uses") : 0;
	offer->maxUses = tag->hasKey("maxUses") ? tag->getInteger("maxUses") : 7;
	if (offer->buy1 == nullptr || offer->sell == nullptr)
		return nullptr;

	if (legacyCurrency)
	{
		migrateLegacyCurrency(offer->buy1.get());
		migrateLegacyCurrency(offer->buy2.get());
		migrateLegacyCurrency(offer->sell.get());
	}

	if (!ItemStack::isValidItemID(offer->buy1->itemID) ||
	    !ItemStack::isValidItemID(offer->sell->itemID) ||
	    offer->buy1->stackSize < 1 || offer->buy1->stackSize > 64 ||
	    offer->sell->stackSize < 1 || offer->sell->stackSize > 64)
		return nullptr;
	if (offer->buy2 != nullptr &&
	    (!ItemStack::isValidItemID(offer->buy2->itemID) ||
	     offer->buy2->stackSize < 1 || offer->buy2->stackSize > 64))
		return nullptr;
	return offer;
}
