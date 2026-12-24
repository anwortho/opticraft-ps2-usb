#pragma once

#include <memory>

#include "java/Type.h"

class ItemStack;
class NBTTagCompound;

// net.minecraft.src.MerchantRecipe (pre-1.8 trading offer).
//
// The three ItemStacks are owned by the offer. The class is move-only so it
// can live in a std::vector without duplicating stacks.
class MerchantOffer
{
public:
	MerchantOffer();
	~MerchantOffer();

	MerchantOffer(MerchantOffer &&other) noexcept;
	MerchantOffer &operator=(MerchantOffer &&other) noexcept;

	MerchantOffer(const MerchantOffer &) = delete;
	MerchantOffer &operator=(const MerchantOffer &) = delete;

	bool hasSameIDsAs(const MerchantOffer &other) const;
	bool hasSameItemsAs(const MerchantOffer &other) const;
	bool isOutOfStock() const { return uses >= maxUses; }
	void incrementUses() { ++uses; }
	void restock(int_t extraUses) { maxUses += extraUses; }

	ItemStack *getBuy1() const { return buy1.get(); }
	ItemStack *getBuy2() const { return buy2.get(); }
	ItemStack *getSell() const { return sell.get(); }

	void writeToNBT(NBTTagCompound *tag) const;
	static std::unique_ptr<MerchantOffer> readFromNBT(NBTTagCompound *tag);

	std::unique_ptr<ItemStack> buy1;
	std::unique_ptr<ItemStack> buy2;
	std::unique_ptr<ItemStack> sell;
	int_t uses = 0;
	int_t maxUses = 7;
};
