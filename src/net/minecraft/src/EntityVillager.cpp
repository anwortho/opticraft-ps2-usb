#include "EntityVillager.h"

#include "DataWatcher.h"
#include "EntityAIAvoidEntity.h"
#include "EntityAIFollowGolem.h"
#include "EntityAIMoveIndoors.h"
#include "EntityAIMoveTwardsRestriction.h"
#include "EntityAIOpenDoor.h"
#include "EntityAIPlay.h"
#include "EntityAIRestrictOpenDoor.h"
#include "EntityAISwimming.h"
#include "EntityAIVillagerMate.h"
#include "EntityAIWander.h"
#include "EntityAIWatchClosest.h"
#include "EntityAIWatchClosest2.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "EntityZombie.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "MerchantTradeTables.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "MathHelper.h"
#include "PathNavigate.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "Village.h"
#include "VillageCollection.h"
#include "World.h"
#include "WorldInfo.h"

#include <memory>
#include <utility>
#include <algorithm>

namespace
{
// Phase 2 removed the blacksmith's circular iron trades. Old saves can still
// contain them, so drop them when the villager is loaded.
bool isObsoleteBlacksmithOffer(const MerchantOffer &offer)
{
	if (offer.getBuy1() == nullptr || offer.getSell() == nullptr ||
	    Item::ingotIron == nullptr)
		return false;
	if (offer.getBuy1()->itemID != Item::ingotIron->shiftedIndex)
		return false;

	const int_t sellId = offer.getSell()->itemID;
	if (sellId == Item::ingotIron->shiftedIndex)
		return true;

	const Item *ironGear[] = {
		Item::swordSteel,
		Item::axeSteel,
		Item::pickaxeSteel,
		Item::shovelSteel,
		Item::hoeSteel,
		Item::bootsSteel,
		Item::helmetSteel,
		Item::plateSteel,
		Item::legsSteel
	};
	for (std::size_t i = 0; i < sizeof(ironGear) / sizeof(ironGear[0]); ++i)
		if (ironGear[i] != nullptr && sellId == ironGear[i]->shiftedIndex)
			return true;
	return false;
}
}

EntityVillager::EntityVillager(World *world)
	: EntityVillager(world, 0)
{
}

EntityVillager::EntityVillager(World *world, int_t profession)
	: EntityAgeable(world), randomTickDivider(0), isMatingFlag(false), isPlayingFlag(false),
	  buyingPlayer(nullptr), timeUntilReset(0), needsInitialization(false)
{
	ensureEntityInit();
	setProfession(profession);
	texture = "/mob/villager/villager.png";
	moveSpeed = 0.5f;
	health = 20;
	prevHealth = 20;
	if (getNavigator() != nullptr)
	{
		getNavigator()->setBreakDoors(true);
		getNavigator()->setAvoidsWater(true);
	}
	tasks.addTask(0, new EntityAISwimming(this));
	tasks.addTask(1, new EntityAIAvoidEntity(this, typeid(EntityZombie), 8.0f, 0.3f, 0.35f));
	tasks.addTask(2, new EntityAIMoveIndoors(this));
	tasks.addTask(3, new EntityAIRestrictOpenDoor(this));
	tasks.addTask(4, new EntityAIOpenDoor(this, true));
	tasks.addTask(5, new EntityAIMoveTwardsRestriction(this, 0.3f));
	tasks.addTask(6, new EntityAIVillagerMate(this));
	tasks.addTask(7, new EntityAIFollowGolem(this));
	tasks.addTask(8, new EntityAIPlay(this, 0.32f));
	tasks.addTask(9, new EntityAIWatchClosest2(this, typeid(EntityPlayer), 3.0f, 1.0f));
	tasks.addTask(9, new EntityAIWatchClosest2(this, typeid(EntityVillager), 5.0f, 0.02f));
	tasks.addTask(9, new EntityAIWander(this, 0.3f));
	tasks.addTask(10, new EntityAIWatchClosest(this, typeid(EntityLiving), 8.0f));
}

void EntityVillager::entityInit()
{
	EntityAgeable::entityInit();
	dataWatcher->addObject(16, int_t(0));
}

const char *EntityVillager::getEntityTexture()
{
	switch (getProfession())
	{
	case 0: return "/mob/villager/farmer.png";
	case 1: return "/mob/villager/librarian.png";
	case 2: return "/mob/villager/priest.png";
	case 3: return "/mob/villager/smith.png";
	case 4: return "/mob/villager/butcher.png";
	default: return EntityAgeable::getEntityTexture();
	}
}

void EntityVillager::writeEntityToNBT(NBTTagCompound *tag)
{
	EntityAgeable::writeEntityToNBT(tag);
	tag->setInteger("Profession", getProfession());
	if (!offers.empty())
	{
		NBTTagCompound *offersTag = new NBTTagCompound();
		NBTTagList *list = new NBTTagList();
		for (std::size_t i = 0; i < offers.size(); ++i)
		{
			NBTTagCompound *offerTag = new NBTTagCompound();
			offers[i].writeToNBT(offerTag);
			list->setTag(offerTag);
		}
		offersTag->setTag("Recipes", list);
		tag->setTag("Offers", offersTag);
	}
}

void EntityVillager::readEntityFromNBT(NBTTagCompound *tag)
{
	EntityAgeable::readEntityFromNBT(tag);
	setProfession(tag->getInteger("Profession"));
	offers.clear();
	if (tag->hasKey("Offers"))
	{
		NBTTagCompound *offersTag = tag->getCompoundTag("Offers");
		if (offersTag != nullptr && offersTag->hasKey("Recipes"))
		{
			NBTTagList *list = offersTag->getTagList("Recipes");
			for (int_t i = 0; i < list->tagCount(); ++i)
			{
				NBTTagCompound *offerTag = dynamic_cast<NBTTagCompound *>(list->tagAt(i));
				if (offerTag == nullptr)
					continue;
				std::unique_ptr<MerchantOffer> offer = MerchantOffer::readFromNBT(offerTag);
				if (offer != nullptr)
					offers.push_back(std::move(*offer));
			}
		}
	}

	if (getProfession() == 3 && !offers.empty())
	{
		const std::size_t before = offers.size();
		offers.erase(std::remove_if(offers.begin(), offers.end(), isObsoleteBlacksmithOffer), offers.end());
		if (offers.empty() && before > 0)
			ensureOffers();
	}
}

void EntityVillager::onLivingUpdate()
{
	EntityAgeable::onLivingUpdate();
	if (isRemoteEntity())
		return;
	// The merchant GUI stays open in this port. 1.4.7 paused this timer while
	// trading, which forced close/reopen to see the unlocked offer. Count down
	// live so the new trade appears in the still-open list.
	if (timeUntilReset > 0)
	{
		--timeUntilReset;
		if (timeUntilReset <= 0 && needsInitialization)
		{
			if (offers.size() > 1)
			{
				for (std::size_t i = 0; i < offers.size(); ++i)
					if (offers[i].isOutOfStock())
						offers[i].restock(rand.nextInt(6) + rand.nextInt(6) + 2);
			}
			MerchantTrades::addOfferForProfession(getProfession(), offers, rand);
			needsInitialization = false;

			// 1.4.7 grants regeneration and emits happy-villager particles
			// after a restock. 1.2.5 has no happyVillager particle, so the
			// existing heart particle carries the same feedback.
			if (Potion::regeneration != nullptr)
				addPotionEffect(new PotionEffect(Potion::regeneration->id, 200, 0));
			spawnRestockParticles();
		}
	}
}

void EntityVillager::spawnRestockParticles()
{
	if (worldObj == nullptr)
		return;
	for (int_t i = 0; i < 5; ++i)
	{
		const double vx = rand.nextGaussian() * 0.02;
		const double vy = rand.nextGaussian() * 0.02;
		const double vz = rand.nextGaussian() * 0.02;
		worldObj->spawnParticle("heart",
			posX + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			posY + 1.0 + static_cast<double>(rand.nextFloat() * height),
			posZ + static_cast<double>(rand.nextFloat() * width * 2.0f) - static_cast<double>(width),
			vx, vy, vz);
	}
}

bool EntityVillager::interact(EntityPlayer *entityplayer)
{
	if (entityplayer == nullptr)
		return false;

	ItemStack *held = entityplayer->inventory != nullptr ? entityplayer->inventory->getCurrentItem() : nullptr;
	const bool spawnEgg = held != nullptr && Item::monsterPlacer != nullptr &&
	                      held->itemID == Item::monsterPlacer->shiftedIndex;

	if (spawnEgg || !isEntityAlive() || isChild() || isTrading() || isRemoteEntity())
		return EntityAgeable::interact(entityplayer);

	if (worldObj == nullptr || worldObj->multiplayerWorld ||
	    worldObj->getWorldInfo() == nullptr ||
	    !worldObj->getWorldInfo()->isNewFeaturesEnabled())
		return EntityAgeable::interact(entityplayer);

	ensureOffers();
	setCustomer(entityplayer);
	entityplayer->displayGUIMerchant(this);
	return true;
}

void EntityVillager::onDeath(const DamageSource &source)
{
	closeCustomerScreen();
	EntityAgeable::onDeath(source);
}

void EntityVillager::setEntityDead()
{
	closeCustomerScreen();
	EntityAgeable::setEntityDead();
}

void EntityVillager::closeCustomerScreen()
{
	if (buyingPlayer == nullptr)
		return;
	EntityPlayer *player = buyingPlayer;
	buyingPlayer = nullptr;
	player->closeScreen();
}

void EntityVillager::ensureOffers()
{
	if (!offers.empty() || isRemoteEntity())
		return;
	if (worldObj == nullptr || worldObj->multiplayerWorld ||
	    worldObj->getWorldInfo() == nullptr ||
	    !worldObj->getWorldInfo()->isNewFeaturesEnabled())
		return;
	MerchantTrades::addOfferForProfession(getProfession(), offers, rand);
}

void EntityVillager::useRecipe(int_t index)
{
	if (index < 0 || index >= static_cast<int_t>(offers.size()))
		return;
	offers[index].incrementUses();
	if (worldObj != nullptr)
		worldObj->playSoundAtEntity(this, "mob.villager.default", 0.7f, 1.2f);
	if (offers[index].hasSameIDsAs(offers.back()))
	{
		timeUntilReset = 40;
		needsInitialization = true;
		lastBuyingPlayer = buyingPlayer != nullptr
			? static_cast<const std::string &>(buyingPlayer->username)
			: std::string();
	}
}

void EntityVillager::setCustomer(EntityPlayer *player)
{
	buyingPlayer = player;
}

EntityPlayer *EntityVillager::getCustomer() const
{
	return buyingPlayer;
}

bool EntityVillager::isTrading() const
{
	return buyingPlayer != nullptr;
}

bool EntityVillager::isRemoteEntity() const
{
	return worldObj != nullptr && worldObj->multiplayerWorld && isMultiplayerEntity;
}

bool EntityVillager::attackEntityFrom(Entity *entity, int_t damage)
{
	return EntityAgeable::attackEntityFrom(entity, damage);
}

void EntityVillager::setRevengeTarget(EntityLiving *target)
{
	EntityAgeable::setRevengeTarget(target);
	if (target == nullptr || worldObj == nullptr || worldObj->villageCollectionObj == nullptr)
		return;
	Village *village = worldObj->villageCollectionObj->findNearestVillage(
		MathHelper::floor_double(posX), MathHelper::floor_double(posY), MathHelper::floor_double(posZ), 32);
	if (village != nullptr)
		village->addOrRenewAgressor(target);
}

bool EntityVillager::isAIEnabled()
{
	return true;
}

int_t EntityVillager::getMaxHealth() const
{
	return 20;
}

void EntityVillager::updateAITick()
{
	if (--randomTickDivider <= 0)
	{
		randomTickDivider = 70 + rand.nextInt(50);
		if (worldObj != nullptr && worldObj->villageCollectionObj != nullptr)
		{
			int_t x = MathHelper::floor_double(posX);
			int_t y = MathHelper::floor_double(posY);
			int_t z = MathHelper::floor_double(posZ);
			worldObj->villageCollectionObj->addVillagerPosition(x, y, z);
			Village *village = worldObj->villageCollectionObj->findNearestVillage(x, y, z, 32);
			if (village == nullptr)
				detachHome();
			else
			{
				ChunkCoordinates center = village->getCenter();
				setHomeArea(center.x, center.y, center.z, village->getVillageRadius());
			}
		}
	}
	EntityAgeable::updateAITick();
}

bool EntityVillager::canDespawn()
{
	return false;
}

jstring EntityVillager::getLivingSound()
{
	return "mob.villager.default";
}

jstring EntityVillager::getHurtSound()
{
	return "mob.villager.defaulthurt";
}

jstring EntityVillager::getDeathSound()
{
	return "mob.villager.defaultdeath";
}

void EntityVillager::setProfession(int_t profession)
{
	if (getProfession() != profession)
	{
		offers.clear();
		timeUntilReset = 0;
		needsInitialization = false;
	}
	dataWatcher->updateObject(16, profession);
}

int_t EntityVillager::getProfession()
{
	return dataWatcher->getWatchableObjectInt(16);
}

bool EntityVillager::getIsMatingFlag() const
{
	return isMatingFlag;
}

void EntityVillager::setIsMatingFlag(bool value)
{
	isMatingFlag = value;
}

void EntityVillager::setIsPlayingFlag(bool value)
{
	isPlayingFlag = value;
}

bool EntityVillager::getIsPlayingFlag() const
{
	return isPlayingFlag;
}
