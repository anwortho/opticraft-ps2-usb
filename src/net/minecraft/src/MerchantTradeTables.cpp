#include "MerchantTradeTables.h"

#include "Block.h"
#include "EnchantmentHelper.h"
#include "Item.h"
#include "ItemStack.h"
#include "MerchantOffer.h"
#include "java/Random.h"
#include "platform/Log.h"

#include <algorithm>
#include <cmath>

namespace
{
enum class TradeKind
{
	BuyItems,
	BuyItemsForCurrency,
	SellItem,
	TwoInput,
	EnchantService
};

struct TradeTemplate
{
	TradeKind kind;
	int_t itemId;
	int_t countMin;
	int_t countMax;
	int_t buy2Id;
	int_t buy2Count;
	int_t sellId;
	int_t sellMin;
	int_t sellMax;
	float chance;
};

TradeTemplate buy(int_t itemId, int_t countMin, int_t countMax, float chance)
{
	TradeTemplate t;
	t.kind = TradeKind::BuyItems;
	t.itemId = itemId;
	t.countMin = countMin;
	t.countMax = countMax;
	t.buy2Id = -1;
	t.buy2Count = 0;
	t.sellId = -1;
	t.sellMin = 0;
	t.sellMax = 0;
	t.chance = chance;
	return t;
}

// Villager buys an item and pays more than one currency unit. Used for the
// valuable raw materials (diamonds, gold) where one iron is not a fair price.
TradeTemplate buyFor(int_t itemId, int_t countMin, int_t countMax,
                     int_t currencyMin, int_t currencyMax, float chance)
{
	TradeTemplate t;
	t.kind = TradeKind::BuyItemsForCurrency;
	t.itemId = itemId;
	t.countMin = countMin;
	t.countMax = countMax;
	t.buy2Id = -1;
	t.buy2Count = 0;
	t.sellId = -1;
	t.sellMin = currencyMin;
	t.sellMax = currencyMax;
	t.chance = chance;
	return t;
}

TradeTemplate sell(int_t itemId, int_t priceMin, int_t priceMax, float chance)
{
	TradeTemplate t;
	t.kind = TradeKind::SellItem;
	t.itemId = itemId;
	t.countMin = priceMin;
	t.countMax = priceMax;
	t.buy2Id = -1;
	t.buy2Count = 0;
	t.sellId = -1;
	t.sellMin = 0;
	t.sellMax = 0;
	t.chance = chance;
	return t;
}

TradeTemplate two(int_t buy1Id, int_t buy1Min, int_t buy1Max,
                  int_t buy2Id, int_t buy2Count,
                  int_t sellId, int_t sellMin, int_t sellMax,
                  float chance)
{
	TradeTemplate t;
	t.kind = TradeKind::TwoInput;
	t.itemId = buy1Id;
	t.countMin = buy1Min;
	t.countMax = buy1Max;
	t.buy2Id = buy2Id;
	t.buy2Count = buy2Count;
	t.sellId = sellId;
	t.sellMin = sellMin;
	t.sellMax = sellMax;
	t.chance = chance;
	return t;
}

TradeTemplate enchantService(int_t itemId, float chance)
{
	TradeTemplate t;
	t.kind = TradeKind::EnchantService;
	t.itemId = itemId;
	t.countMin = 4;
	t.countMax = 9;
	t.buy2Id = -1;
	t.buy2Count = 0;
	t.sellId = itemId;
	t.sellMin = 1;
	t.sellMax = 1;
	t.chance = chance;
	return t;
}

bool validItem(int_t itemId)
{
	return ItemStack::isValidItemID(itemId);
}

bool validCountRange(int_t min, int_t max)
{
	return min >= 1 && max > min && max <= 64;
}

bool validTemplate(const TradeTemplate &t)
{
	if (!validItem(t.itemId))
		return false;

	switch (t.kind)
	{
	case TradeKind::BuyItems:
		return validCountRange(t.countMin, t.countMax);
	case TradeKind::BuyItemsForCurrency:
		return validCountRange(t.countMin, t.countMax) &&
			validCountRange(t.sellMin, t.sellMax);
	case TradeKind::SellItem:
		if (t.countMin == 0 || t.countMax == 0)
			return false;
		if ((t.countMin < 0) != (t.countMax < 0))
			return false;
		return t.countMin >= -64 && t.countMax >= -64 &&
			t.countMin <= 64 && t.countMax <= 64;
	case TradeKind::TwoInput:
		return validItem(t.buy2Id) && t.buy2Count >= 1 && t.buy2Count <= 64 &&
			validItem(t.sellId) && validCountRange(t.sellMin, t.sellMax);
	case TradeKind::EnchantService:
	{
		Item *item = Item::itemsList[t.itemId];
		return item != nullptr && item->getItemEnchantability() > 0;
	}
	}
	return false;
}

bool validOffer(const MerchantOffer &offer)
{
	if (offer.getBuy1() == nullptr || offer.getSell() == nullptr)
		return false;
	if (!validItem(offer.getBuy1()->itemID) || !validItem(offer.getSell()->itemID))
		return false;
	if (offer.getBuy1()->stackSize < 1 || offer.getBuy1()->stackSize > 64 ||
	    offer.getSell()->stackSize < 1 || offer.getSell()->stackSize > 64)
		return false;
	if (offer.getBuy2() != nullptr)
	{
		if (!validItem(offer.getBuy2()->itemID) ||
		    offer.getBuy2()->stackSize < 1 || offer.getBuy2()->stackSize > 64)
			return false;
	}
	return true;
}

int_t roll(int_t min, int_t max, Random &rand)
{
	if (max <= min)
		return min;
	return min + rand.nextInt(max - min);
}

int_t currencyId()
{
	// Iron is the trading currency in this port. Diamond stays a separate
	// material, so diamond tools and armor keep their vanilla recipes.
	return Item::ingotIron->shiftedIndex;
}

MerchantOffer makeOffer(const TradeTemplate &t, Random &rand)
{
	MerchantOffer offer;
	offer.maxUses = 7;

	if (t.kind == TradeKind::BuyItems)
	{
		offer.buy1.reset(new ItemStack(t.itemId, roll(t.countMin, t.countMax, rand), 0));
		offer.sell.reset(new ItemStack(currencyId(), 1, 0));
	}
	else if (t.kind == TradeKind::BuyItemsForCurrency)
	{
		offer.buy1.reset(new ItemStack(t.itemId, roll(t.countMin, t.countMax, rand), 0));
		offer.sell.reset(new ItemStack(currencyId(), roll(t.sellMin, t.sellMax, rand), 0));
	}
	else if (t.kind == TradeKind::SellItem)
	{
		const int_t price = roll(t.countMin, t.countMax, rand);
		if (price < 0)
		{
			offer.buy1.reset(new ItemStack(currencyId(), 1, 0));
			offer.sell.reset(new ItemStack(t.itemId, -price, 0));
		}
		else
		{
			offer.buy1.reset(new ItemStack(currencyId(), price, 0));
			offer.sell.reset(new ItemStack(t.itemId, 1, 0));
		}
	}
	else if (t.kind == TradeKind::EnchantService)
	{
		offer.buy1.reset(new ItemStack(t.itemId, 1, 0));
		offer.buy2.reset(new ItemStack(currencyId(), roll(t.countMin, t.countMax, rand), 0));
		ItemStack *enchanted = new ItemStack(t.itemId, 1, 0);
		EnchantmentHelper::addRandomEnchantment(rand, enchanted, 5 + rand.nextInt(15));
		offer.sell.reset(enchanted);
	}
	else
	{
		offer.buy1.reset(new ItemStack(t.itemId, roll(t.countMin, t.countMax, rand), 0));
		offer.buy2.reset(new ItemStack(t.buy2Id, t.buy2Count, 0));
		offer.sell.reset(new ItemStack(t.sellId, roll(t.sellMin, t.sellMax, rand), 0));
	}
	return offer;
}

MerchantOffer makeGoldOffer(Random &rand)
{
	MerchantOffer offer;
	offer.buy1.reset(new ItemStack(Item::ingotGold->shiftedIndex, roll(1, 3, rand), 0));
	offer.sell.reset(new ItemStack(currencyId(), 1, 0));
	return offer;
}

const std::vector<TradeTemplate> &templatesFor(int_t profession)
{
	// These function-local statics are built on the first trade, after
	// Item::initItems()/Block::initialize() have filled the static pointers.
	static const std::vector<TradeTemplate> farmer = {
		buy(Item::wheat->shiftedIndex, 18, 22, 0.9f),
		buy(Block::cloth->blockID, 14, 22, 0.5f),
		buy(Item::chickenRaw->shiftedIndex, 14, 18, 0.5f),
		buy(Item::fishCooked->shiftedIndex, 9, 13, 0.4f),
		sell(Item::bread->shiftedIndex, -4, -2, 0.9f),
		sell(Item::melon->shiftedIndex, -8, -4, 0.3f),
		sell(Item::appleRed->shiftedIndex, -8, -4, 0.3f),
		sell(Item::cookie->shiftedIndex, -10, -7, 0.3f),
		sell(Item::shears->shiftedIndex, 3, 4, 0.3f),
		sell(Item::flintAndSteel->shiftedIndex, 3, 4, 0.3f),
		sell(Item::chickenCooked->shiftedIndex, -8, -6, 0.3f),
		sell(Item::arrow->shiftedIndex, -12, -8, 0.5f),
		two(Block::gravel->blockID, 10, 10,
		    currencyId(), 1,
		    Item::flint->shiftedIndex, 4, 6, 0.5f)
	};

	static const std::vector<TradeTemplate> librarian = {
		buy(Item::paper->shiftedIndex, 24, 36, 0.8f),
		buy(Item::book->shiftedIndex, 11, 13, 0.8f),
		sell(Block::bookShelf->blockID, 3, 4, 0.8f),
		sell(Block::glass->blockID, -5, -3, 0.2f),
		sell(Item::compass->shiftedIndex, 10, 12, 0.2f),
		sell(Item::pocketSundial->shiftedIndex, 10, 12, 0.2f)
	};

	static const std::vector<TradeTemplate> priest = {
		sell(Item::eyeOfEnder->shiftedIndex, 7, 11, 0.3f),
		sell(Item::expBottle->shiftedIndex, -4, -1, 0.2f),
		sell(Item::redstone->shiftedIndex, -4, -1, 0.4f),
		sell(Block::glowStone->blockID, -3, -1, 0.3f),
		enchantService(Item::swordSteel->shiftedIndex, 0.05f),
		enchantService(Item::swordDiamond->shiftedIndex, 0.05f),
		enchantService(Item::plateSteel->shiftedIndex, 0.05f),
		enchantService(Item::plateDiamond->shiftedIndex, 0.05f),
		enchantService(Item::axeSteel->shiftedIndex, 0.05f),
		enchantService(Item::axeDiamond->shiftedIndex, 0.05f),
		enchantService(Item::pickaxeSteel->shiftedIndex, 0.05f),
		enchantService(Item::pickaxeDiamond->shiftedIndex, 0.05f)
	};

	static const std::vector<TradeTemplate> blacksmith = {
		buy(Item::coal->shiftedIndex, 16, 24, 0.7f),
		buyFor(Item::ingotGold->shiftedIndex, 1, 3, 1, 3, 0.5f),
		buyFor(Item::diamond->shiftedIndex, 1, 2, 3, 6, 0.5f),
		sell(Item::swordDiamond->shiftedIndex, 10, 15, 0.5f),
		sell(Item::axeDiamond->shiftedIndex, 14, 21, 0.3f),
		sell(Item::pickaxeDiamond->shiftedIndex, 14, 21, 0.5f),
		sell(Item::shovelDiamond->shiftedIndex, 6, 9, 0.2f),
		sell(Item::hoeDiamond->shiftedIndex, 10, 15, 0.2f),
		sell(Item::bootsDiamond->shiftedIndex, 18, 25, 0.2f),
		sell(Item::helmetDiamond->shiftedIndex, 22, 31, 0.2f),
		sell(Item::plateDiamond->shiftedIndex, 36, 49, 0.2f),
		sell(Item::legsDiamond->shiftedIndex, 32, 43, 0.2f),
		sell(Item::bootsChain->shiftedIndex, 5, 7, 0.1f),
		sell(Item::helmetChain->shiftedIndex, 5, 7, 0.1f),
		sell(Item::plateChain->shiftedIndex, 11, 15, 0.1f),
		sell(Item::legsChain->shiftedIndex, 9, 11, 0.1f)
	};

	static const std::vector<TradeTemplate> butcher = {
		buy(Item::coal->shiftedIndex, 16, 24, 0.7f),
		buy(Item::porkRaw->shiftedIndex, 14, 18, 0.5f),
		buy(Item::beefRaw->shiftedIndex, 14, 18, 0.5f),
		sell(Item::saddle->shiftedIndex, 6, 8, 0.1f),
		sell(Item::plateLeather->shiftedIndex, 4, 5, 0.3f),
		sell(Item::bootsLeather->shiftedIndex, 2, 4, 0.3f),
		sell(Item::helmetLeather->shiftedIndex, 2, 4, 0.3f),
		sell(Item::legsLeather->shiftedIndex, 2, 4, 0.3f),
		sell(Item::porkCooked->shiftedIndex, -7, -5, 0.3f),
		sell(Item::beefCooked->shiftedIndex, -7, -5, 0.3f)
	};

	static const std::vector<TradeTemplate> none;

	switch (profession)
	{
	case 0: return farmer;
	case 1: return librarian;
	case 2: return priest;
	case 3: return blacksmith;
	case 4: return butcher;
	default: return none;
	}
}
} // namespace

namespace MerchantTrades
{
bool addOfferForProfession(int_t profession, std::vector<MerchantOffer> &offers, Random &rand)
{
	const std::vector<TradeTemplate> &templates = templatesFor(profession);
	const float bonus = std::sqrt(static_cast<float>(offers.size())) * 0.2f;

	std::vector<MerchantOffer> candidates;
	for (std::size_t i = 0; i < templates.size(); ++i)
	{
		const TradeTemplate &t = templates[i];
		if (!validTemplate(t))
		{
			MC_LOG_ERROR("trades", "invalid template profession=%d index=%d\n",
				static_cast<int>(profession), static_cast<int>(i));
			continue;
		}
		float chance = t.chance + bonus;
		// 1.4.7 func_82188_j() reflects values above 0.9 around the ceiling
		// instead of clamping them. Clamping made high-probability recipes
		// almost guaranteed once the villager had a few offers.
		if (chance > 0.9f)
			chance = 0.9f - (chance - 0.9f);
		if (rand.nextFloat() < chance)
		{
			MerchantOffer offer = makeOffer(t, rand);
			if (!validOffer(offer))
			{
				MC_LOG_ERROR("trades", "invalid offer profession=%d index=%d\n",
					static_cast<int>(profession), static_cast<int>(i));
				continue;
			}
			candidates.push_back(std::move(offer));
		}
	}
	if (candidates.empty())
	{
		MerchantOffer fallback = makeGoldOffer(rand);
		if (validOffer(fallback))
			candidates.push_back(std::move(fallback));
	}
	if (candidates.empty())
		return false;

	// Collections.shuffle(candidates): Fisher-Yates with the world RNG.
	for (int_t i = static_cast<int_t>(candidates.size()) - 1; i > 0; --i)
	{
		const int_t j = rand.nextInt(i + 1);
		std::swap(candidates[i], candidates[j]);
	}

	// MerchantRecipeList.addToListWithCheck only looks at the first candidate.
	MerchantOffer &candidate = candidates.front();
	for (std::size_t i = 0; i < offers.size(); ++i)
	{
		MerchantOffer &existing = offers[i];
		if (candidate.hasSameIDsAs(existing))
		{
			if (candidate.hasSameItemsAs(existing))
			{
				existing = std::move(candidate);
				return true;
			}
			return false;
		}
	}

	offers.push_back(std::move(candidate));
	return true;
}
} // namespace MerchantTrades
