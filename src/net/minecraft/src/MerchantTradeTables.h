#pragma once

#include <vector>

#include "java/Type.h"

class MerchantOffer;
class Random;

// Pre-1.8 villager trade generation (MerchantRecipeList.addDefaultEquipmentAndRecipies).
namespace MerchantTrades
{
// Adds at most one new offer to `offers` for the given villager profession,
// using the candidate-list/shuffle/add-with-check rules from 1.4.7. Returns
// true when the list changed (an offer was appended or a cheaper duplicate
// replaced an existing one).
bool addOfferForProfession(int_t profession, std::vector<MerchantOffer> &offers, Random &rand);
}
