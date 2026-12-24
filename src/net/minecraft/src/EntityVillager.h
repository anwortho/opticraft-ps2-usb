#pragma once

#include <string>
#include <vector>

#include "EntityAgeable.h"
#include "MerchantOffer.h"

// net.minecraft.src.EntityVillager
class DamageSource;
class Village;

class EntityVillager : public EntityAgeable
{
public:
	explicit EntityVillager(World *world);
	EntityVillager(World *world, int_t profession);

	static constexpr int_t CLASS_ID = 28;
	int_t getEntityClassID() const override { return CLASS_ID; }

	const char *getEntityTexture() override;
	void writeEntityToNBT(NBTTagCompound *tag) override;
	void readEntityFromNBT(NBTTagCompound *tag) override;
	void onLivingUpdate() override;
	bool interact(EntityPlayer *entityplayer) override;
	void onDeath(const DamageSource &source) override;
	void setEntityDead() override;
	bool attackEntityFrom(Entity *entity, int_t damage) override;
	void setRevengeTarget(EntityLiving *target) override;
	bool isAIEnabled() override;
	int_t getMaxHealth() const;

	void setProfession(int_t profession);
	int_t getProfession();

	// Pre-1.8 trading (only active in New Features worlds).
	void ensureOffers();
	void useRecipe(int_t index);
	const std::vector<MerchantOffer> &getOffers() const { return offers; }
	void setCustomer(EntityPlayer *player);
	EntityPlayer *getCustomer() const;
	bool isTrading() const;
	bool getIsMatingFlag() const;
	void setIsMatingFlag(bool value);
	void setIsPlayingFlag(bool value);
	bool getIsPlayingFlag() const;

protected:
	void entityInit() override;
	void updateAITick() override;
	bool canDespawn() override;
	jstring getLivingSound() override;
	jstring getHurtSound() override;
	jstring getDeathSound() override;

private:
	void closeCustomerScreen();
	void spawnRestockParticles();
	bool isRemoteEntity() const;

	int_t randomTickDivider;
	bool isMatingFlag;
	bool isPlayingFlag;
	std::vector<MerchantOffer> offers;
	EntityPlayer *buyingPlayer;
	int_t timeUntilReset;
	bool needsInitialization;
	// Pre-1.8 compatibility field: 1.4.7 remembers the last customer when the
	// final offer is used. 1.2.5 has no village-reputation table, so it is
	// currently informational only.
	std::string lastBuyingPlayer;
};
