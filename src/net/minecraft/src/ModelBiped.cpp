#include "ModelBiped.h"

#include "MathHelper.h"
#include "ModelBox.h"
#include "ModelRenderer.h"
#include "platform/RenderAPI.h"

#include <algorithm>
#include <cmath>

ModelBiped::~ModelBiped()
{
	delete bipedHead;
	delete bipedHeadwear;
	delete bipedBody;
	delete bipedRightArm;
	delete bipedLeftArm;
	delete bipedRightLeg;
	delete bipedLeftLeg;
	delete bipedEars;
	delete bipedCloak;
	delete bipedBreastLeft;
	delete bipedBreastRight;
}

ModelBiped::ModelBiped() : ModelBiped(0.0f)
{
}

ModelBiped::ModelBiped(float f) : ModelBiped(f, 0.0f)
{
}

ModelBiped::ModelBiped(float f, float f1)
{
	heldItemLeft = 0;
	heldItemRight = 0;
	isSneak = false;
	aimedBow = false;
	bipedCloak = new ModelRenderer(0, 0);
	bipedCloak->addBox(-5.0f, 0.0f, -1.0f, 10, 16, 1, f);
	bipedEars = new ModelRenderer(24, 0);
	bipedEars->addBox(-3.0f, -6.0f, -1.0f, 6, 6, 1, f);
	bipedHead = new ModelRenderer(0, 0);
	bipedHead->addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, f);
	bipedHead->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedHeadwear = new ModelRenderer(32, 0);
	bipedHeadwear->addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, f + 0.5f);
	bipedHeadwear->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedBody = new ModelRenderer(16, 16);
	bipedBody->addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, f);
	bipedBody->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedRightArm = new ModelRenderer(40, 16);
	bipedRightArm->addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4, f);
	bipedRightArm->setRotationPoint(-5.0f, 2.0f + f1, 0.0f);
	bipedLeftArm = new ModelRenderer(40, 16);
	bipedLeftArm->mirror = true;
	bipedLeftArm->addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4, f);
	bipedLeftArm->setRotationPoint(5.0f, 2.0f + f1, 0.0f);
	bipedRightLeg = new ModelRenderer(0, 16);
	bipedRightLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, f);
	bipedRightLeg->setRotationPoint(-2.0f, 12.0f + f1, 0.0f);
	bipedLeftLeg = new ModelRenderer(0, 16);
	bipedLeftLeg->mirror = true;
	bipedLeftLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, f);
	bipedLeftLeg->setRotationPoint(2.0f, 12.0f + f1, 0.0f);

	bipedBreastLeft = nullptr;
	bipedBreastRight = nullptr;
	configureBreastBoxes(false);
}

void ModelBiped::configureBreastBoxes(bool armorUVs)
{
	delete bipedBreastLeft;
	delete bipedBreastRight;

	static const CustomBoxFaceUV kSkinLeftUVs[5] = {
		{ 24, 21, 27, 26 }, // +X inner
		{ 16, 21, 20, 26 }, // -X outer
		{ 20, 17, 24, 21 }, // -Y top
		{ 20, 25, 24, 27 }, // +Y bottom
		{ 20, 21, 24, 26 }  // -Z front
	};
	static const CustomBoxFaceUV kSkinRightUVs[5] = {
		{ 28, 21, 32, 26 }, // +X outer
		{ 21, 21, 24, 26 }, // -X inner
		{ 24, 17, 28, 21 }, // -Y top
		{ 24, 25, 28, 27 }, // +Y bottom
		{ 24, 21, 28, 26 }  // -Z front
	};
	static const CustomBoxFaceUV kArmorLeftUVs[5] = {
		{ 24, 21, 28, 26 },
		{ 16, 21, 20, 26 },
		{ 20, 17, 24, 21 },
		{ 20, 25, 24, 27 },
		{ 20, 21, 24, 26 }
	};
	static const CustomBoxFaceUV kArmorRightUVs[5] = {
		{ 28, 21, 32, 26 },
		{ 20, 21, 24, 26 },
		{ 24, 17, 28, 21 },
		{ 24, 25, 28, 27 },
		{ 24, 21, 28, 26 }
	};

	bipedBreastLeft = new ModelRenderer(0, 0);
	bipedBreastLeft->setTextureSize(64, 32);
	bipedBreastLeft->addCustomUVBox(-4.0f, 0.0f, 0.0f, 4, 5, 3, 0.0f,
	                                armorUVs ? kArmorLeftUVs : kSkinLeftUVs, true);

	bipedBreastRight = new ModelRenderer(0, 0);
	bipedBreastRight->setTextureSize(64, 32);
	bipedBreastRight->addCustomUVBox(0.0f, 0.0f, 0.0f, 4, 5, 3, 0.0f,
	                                 armorUVs ? kArmorRightUVs : kSkinRightUVs, true);
}

void ModelBiped::setGenderFromConfig(const PlayerGenderConfig *cfg,
                                     const BreastPhysicsState *leftPhys,
                                     const BreastPhysicsState *rightPhys,
                                     float partialTick, bool isArmor, bool chestplateOccupied)
{
	if (cfg == nullptr || !cfg->canHaveBreasts() || (isArmor && !cfg->showInArmor))
	{
		genderParams.active = false;
		return;
	}

	genderParams.active = true;
	genderParams.isArmorLayer = isArmor;
	genderParams.breathing = cfg->breathingAnimation;
	genderParams.uniboob = cfg->uniboob;
	genderParams.breastSize = cfg->breastSize;
	genderParams.xOffset = std::round(cfg->xOffset * 10.0f) / 10.0f;
	genderParams.yOffset = -std::round(cfg->yOffset * 10.0f) / 10.0f;
	genderParams.zOffset = -std::round(cfg->zOffset * 10.0f) / 10.0f;
	genderParams.cleavage = cfg->cleavage;
	genderParams.isChestplateOccupied = chestplateOccupied;

	if (leftPhys != nullptr && rightPhys != nullptr)
	{
		genderParams.bounceEnabled = cfg->physicsEnabled;
		genderParams.leftSize = leftPhys->getBreastSize(partialTick);
		genderParams.leftPosX = leftPhys->getPositionX(partialTick);
		genderParams.leftPosY = leftPhys->getPositionY(partialTick);
		genderParams.leftRotY = leftPhys->getBounceRotation(partialTick);
		if (cfg->uniboob)
		{
			genderParams.rightSize = genderParams.leftSize;
			genderParams.rightPosX = genderParams.leftPosX;
			genderParams.rightPosY = genderParams.leftPosY;
			genderParams.rightRotY = genderParams.leftRotY;
		}
		else
		{
			genderParams.rightSize = rightPhys->getBreastSize(partialTick);
			genderParams.rightPosX = rightPhys->getPositionX(partialTick);
			genderParams.rightPosY = rightPhys->getPositionY(partialTick);
			genderParams.rightRotY = rightPhys->getBounceRotation(partialTick);
		}
	}
	else
	{
		genderParams.bounceEnabled = false;
		genderParams.leftSize = genderParams.rightSize = cfg->breastSize;
		genderParams.leftPosX = genderParams.rightPosX = 0.0f;
		genderParams.leftPosY = genderParams.rightPosY = 0.0f;
		genderParams.leftRotY = genderParams.rightRotY = 0.0f;
	}
}

void ModelBiped::clearGenderParams()
{
	genderParams.active = false;
}

void ModelBiped::renderBreasts(float ageInTicks, float scale)
{
	if (!genderParams.active || bipedBody == nullptr || !bipedBody->showModel)
		return;

	const float outwardDeg = std::min(static_cast<float>(std::round(genderParams.cleavage * 100.0f)), 10.0f);

	renderPushMatrix();
	bipedBody->postRender(scale);

	for (int side = 0; side < 2; ++side)
	{
		const bool isLeft = (side == 0);
		ModelRenderer *boxPart = isLeft ? bipedBreastLeft : bipedBreastRight;
		if (boxPart == nullptr || !boxPart->showModel)
			continue;

		const float rawSize = isLeft ? genderParams.leftSize : genderParams.rightSize;
		float bSize = std::min(rawSize * 1.5f, 0.70f);
		if (rawSize > 0.70f)
			bSize = rawSize;
		if (bSize < 0.02f)
			continue;

		const float zDepthOffset = 0.0625f - (rawSize * 0.0625f);
		bSize += std::fabs(rawSize - 0.70f);

		const float physX = isLeft ? genderParams.leftPosX : genderParams.rightPosX;
		const float physY = isLeft ? genderParams.leftPosY : genderParams.rightPosY;
		const float physRotY = isLeft ? genderParams.leftRotY : genderParams.rightRotY;
		const float sideSign = isLeft ? -1.0f : 1.0f;

		renderPushMatrix();
		if (genderParams.bounceEnabled)
			renderTranslate(physX / 32.0f, physY / 32.0f, 0.0f);

		renderTranslate(sideSign * genderParams.xOffset * 0.0625f,
		                0.05625f + genderParams.yOffset * 0.0625f,
		                zDepthOffset - 0.125f + genderParams.zOffset * 0.0425f);

		if (!genderParams.uniboob && genderParams.bounceEnabled)
		{
			renderTranslate(sideSign * -0.125f, 0.0f, 0.0f);
			renderRotate(physRotY, 0.0f, 1.0f, 0.0f);
			renderTranslate(sideSign * 0.125f, 0.0f, 0.0f);
		}

		float pitchScale = bSize;
		if (genderParams.bounceEnabled)
		{
			renderTranslate(0.0f, -0.035f * bSize, 0.0f);
			pitchScale -= physY / 12.0f;
		}
		pitchScale = std::min(pitchScale, bSize + 0.20f);
		pitchScale = std::min(pitchScale, 1.00f);

		if (genderParams.isArmorLayer)
		{
			renderTranslate(0.0f, 0.0f, -0.015f);
			renderScale(1.05f, 1.05f, 1.05f);
		}
		else if (genderParams.isChestplateOccupied)
		{
			renderTranslate(0.0f, 0.0f, 0.010f);
		}

		renderRotate((isLeft ? 1.0f : -1.0f) * outwardDeg, 0.0f, 1.0f, 0.0f);

		float tiltDeg = -35.0f * pitchScale;
		if (genderParams.breathing)
		{
			tiltDeg += (-std::cos(ageInTicks * 0.09f) * 0.45f + 0.45f);
		}
		renderRotate(tiltDeg, 1.0f, 0.0f, 0.0f);
		renderScale(0.9995f, 1.0f, 1.0f);

		boxPart->render(scale);
		renderPopMatrix();
	}

	renderPopMatrix();
}

void ModelBiped::render(float f, float f1, float f2, float f3, float f4, float f5)
{
	setRotationAngles(f, f1, f2, f3, f4, f5);
	bipedHead->render(f5);
	bipedBody->render(f5);
	renderBreasts(f2, f5);
	bipedRightArm->render(f5);
	bipedLeftArm->render(f5);
	bipedRightLeg->render(f5);
	bipedLeftLeg->render(f5);
	bipedHeadwear->render(f5);
}

void ModelBiped::setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5)
{
	bipedHead->rotateAngleY = f3 / 57.295776f;
	bipedHead->rotateAngleX = f4 / 57.295776f;
	bipedHeadwear->rotateAngleY = bipedHead->rotateAngleY;
	bipedHeadwear->rotateAngleX = bipedHead->rotateAngleX;
	bipedRightArm->rotateAngleX = MathHelper::cos(f * 0.6662f + 3.1415927f) * 2.0f * f1 * 0.5f;
	bipedLeftArm->rotateAngleX = MathHelper::cos(f * 0.6662f) * 2.0f * f1 * 0.5f;
	bipedRightArm->rotateAngleZ = 0.0f;
	bipedLeftArm->rotateAngleZ = 0.0f;
	bipedRightLeg->rotateAngleX = MathHelper::cos(f * 0.6662f) * 1.4f * f1;
	bipedLeftLeg->rotateAngleX = MathHelper::cos(f * 0.6662f + 3.1415927f) * 1.4f * f1;
	bipedRightLeg->rotateAngleY = 0.0f;
	bipedLeftLeg->rotateAngleY = 0.0f;
	if (isRiding)
	{
		bipedRightArm->rotateAngleX += -0.6283185f;
		bipedLeftArm->rotateAngleX += -0.6283185f;
		bipedRightLeg->rotateAngleX = -1.2566371f;
		bipedLeftLeg->rotateAngleX = -1.2566371f;
		bipedRightLeg->rotateAngleY = 0.3141593f;
		bipedLeftLeg->rotateAngleY = -0.3141593f;
	}
	if (heldItemLeft != 0)
	{
		bipedLeftArm->rotateAngleX = bipedLeftArm->rotateAngleX * 0.5f - 0.3141593f * static_cast<float>(heldItemLeft);
	}
	if (heldItemRight != 0)
	{
		bipedRightArm->rotateAngleX = bipedRightArm->rotateAngleX * 0.5f - 0.3141593f * static_cast<float>(heldItemRight);
	}
	bipedRightArm->rotateAngleY = 0.0f;
	bipedLeftArm->rotateAngleY = 0.0f;
	if (onGround > -9990.0f)
	{
		float f6 = onGround;
		bipedBody->rotateAngleY = MathHelper::sin(MathHelper::sqrt_float(f6) * 3.1415927f * 2.0f) * 0.2f;
		bipedRightArm->rotationPointZ = MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
		bipedRightArm->rotationPointX = -MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
		bipedLeftArm->rotationPointZ = -MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
		bipedLeftArm->rotationPointX = MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
		bipedRightArm->rotateAngleY += bipedBody->rotateAngleY;
		bipedLeftArm->rotateAngleY += bipedBody->rotateAngleY;
		bipedLeftArm->rotateAngleX += bipedBody->rotateAngleY;
		f6 = 1.0f - onGround;
		f6 *= f6;
		f6 *= f6;
		f6 = 1.0f - f6;
		float f7 = MathHelper::sin(f6 * 3.1415927f);
		float f8 = MathHelper::sin(onGround * 3.1415927f) * -(bipedHead->rotateAngleX - 0.7f) * 0.75f;
		bipedRightArm->rotateAngleX -= f7 * 1.2f + f8;
		bipedRightArm->rotateAngleY += bipedBody->rotateAngleY * 2.0f;
		bipedRightArm->rotateAngleZ = MathHelper::sin(onGround * 3.1415927f) * -0.4f;
	}
	if (isSneak)
	{
		bipedBody->rotateAngleX = 0.5f;
		bipedRightLeg->rotateAngleX -= 0.0f;
		bipedLeftLeg->rotateAngleX -= 0.0f;
		bipedRightArm->rotateAngleX += 0.4f;
		bipedLeftArm->rotateAngleX += 0.4f;
		bipedRightLeg->rotationPointZ = 4.0f;
		bipedLeftLeg->rotationPointZ = 4.0f;
		bipedRightLeg->rotationPointY = 9.0f;
		bipedLeftLeg->rotationPointY = 9.0f;
		bipedHead->rotationPointY = 1.0f;
	}
	else
	{
		bipedBody->rotateAngleX = 0.0f;
		bipedRightLeg->rotationPointZ = 0.0f;
		bipedLeftLeg->rotationPointZ = 0.0f;
		bipedRightLeg->rotationPointY = 12.0f;
		bipedLeftLeg->rotationPointY = 12.0f;
		bipedHead->rotationPointY = 0.0f;
	}
	bipedRightArm->rotateAngleZ += MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
	bipedLeftArm->rotateAngleZ -= MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
	bipedRightArm->rotateAngleX += MathHelper::sin(f2 * 0.067f) * 0.05f;
	bipedLeftArm->rotateAngleX -= MathHelper::sin(f2 * 0.067f) * 0.05f;
	if (aimedBow)
	{
		const float bowYawOffset = 0.0f;
		const float bowPitchOffset = 0.0f;
		bipedRightArm->rotateAngleZ = 0.0f;
		bipedLeftArm->rotateAngleZ = 0.0f;
		bipedRightArm->rotateAngleY = -(0.1f - bowYawOffset * 0.6f) + bipedHead->rotateAngleY;
		bipedLeftArm->rotateAngleY = 0.1f - bowYawOffset * 0.6f + bipedHead->rotateAngleY + 0.4f;
		bipedRightArm->rotateAngleX = -1.5707964f + bipedHead->rotateAngleX;
		bipedLeftArm->rotateAngleX = -1.5707964f + bipedHead->rotateAngleX;
		bipedRightArm->rotateAngleX -= bowYawOffset * 1.2f - bowPitchOffset * 0.4f;
		bipedLeftArm->rotateAngleX -= bowYawOffset * 1.2f - bowPitchOffset * 0.4f;
		bipedRightArm->rotateAngleZ += MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
		bipedLeftArm->rotateAngleZ -= MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
		bipedRightArm->rotateAngleX += MathHelper::sin(f2 * 0.067f) * 0.05f;
		bipedLeftArm->rotateAngleX -= MathHelper::sin(f2 * 0.067f) * 0.05f;
	}
}

void ModelBiped::renderEars(float f)
{
	bipedEars->rotateAngleY = bipedHead->rotateAngleY;
	bipedEars->rotateAngleX = bipedHead->rotateAngleX;
	bipedEars->rotationPointX = 0.0f;
	bipedEars->rotationPointY = 0.0f;
	bipedEars->render(f);
}

void ModelBiped::renderCloak(float f)
{
	bipedCloak->render(f);
}
