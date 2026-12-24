#pragma once

#include "ModelBase.h"
#include "skin/PlayerGenderConfig.h"
#include "skin/BreastPhysicsState.h"

class ModelRenderer;

struct BipedGenderRenderParams
{
	bool active = false;
	bool isArmorLayer = false;
	bool breathing = true;
	bool uniboob = true;
	bool bounceEnabled = false;
	bool isChestplateOccupied = false;
	float breastSize = 0.6f;
	float xOffset = 0.0f;
	float yOffset = 0.0f;
	float zOffset = 0.0f;
	float cleavage = 0.0f;
	float leftSize = 0.6f;
	float leftPosX = 0.0f;
	float leftPosY = 0.0f;
	float leftRotY = 0.0f;
	float rightSize = 0.6f;
	float rightPosX = 0.0f;
	float rightPosY = 0.0f;
	float rightRotY = 0.0f;
};

// net.minecraft.src.ModelBiped
class ModelBiped : public ModelBase
{
public:
	ModelBiped();
	~ModelBiped() override;
	ModelBiped(float f);
	ModelBiped(float f, float f1);

	void render(float f, float f1, float f2, float f3, float f4, float f5) override;
	void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;
	void renderEars(float f);
	void renderCloak(float f);
	void configureBreastBoxes(bool armorUVs);
	void setGenderFromConfig(const PlayerGenderConfig *cfg,
	                         const BreastPhysicsState *leftPhys,
	                         const BreastPhysicsState *rightPhys,
	                         float partialTick, bool isArmor, bool chestplateOccupied);
	void clearGenderParams();

private:
	void renderBreasts(float ageInTicks, float scale);

public:
	ModelRenderer *bipedHead;
	ModelRenderer *bipedHeadwear;
	ModelRenderer *bipedBody;
	ModelRenderer *bipedRightArm;
	ModelRenderer *bipedLeftArm;
	ModelRenderer *bipedRightLeg;
	ModelRenderer *bipedLeftLeg;
	ModelRenderer *bipedEars;
	ModelRenderer *bipedCloak;
	ModelRenderer *bipedBreastLeft;
	ModelRenderer *bipedBreastRight;
	BipedGenderRenderParams genderParams;
	int heldItemLeft;
	int heldItemRight;
	bool isSneak;
	bool aimedBow;
};
