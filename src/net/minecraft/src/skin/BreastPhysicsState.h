#pragma once

#include "PlayerGenderConfig.h"

class EntityPlayer;

class BreastPhysicsState
{
public:
    void reset(float initialSize = 0.0f);

    void tickEntity(EntityPlayer *player, const PlayerGenderConfig &config,
                    const BreastArmorProfile &armor, bool isRightSide);

    void tickPreview(const PlayerGenderConfig &config, float verticalImpulse,
                     float walkPos, float walkSpeed, float swingProgress,
                     bool isSneaking, bool isRightSide);

    float getPositionX(float partialTick = 1.0f) const
    {
        return prePositionX + (positionX - prePositionX) * partialTick;
    }

    float getPositionY(float partialTick = 1.0f) const
    {
        return prePositionY + (positionY - prePositionY) * partialTick;
    }

    float getBounceRotation(float partialTick = 1.0f) const
    {
        return preBounceRotation + (bounceRotation - preBounceRotation) * partialTick;
    }

    float getBreastSize(float partialTick = 1.0f) const
    {
        return preBreastSize + (breastSize - preBreastSize) * partialTick;
    }

private:
    void stepSpring(const PlayerGenderConfig &config, const BreastArmorProfile &armor,
                    double dx, double dy, double dz, float yawDeltaDeg,
                    bool onGround, bool isRiding, bool isSneaking,
                    bool isSwinging, int swingProgressInt, float walkLimbSwing,
                    bool isRightSide, unsigned int rngSeed);

    float prePositionX = 0.0f;
    float positionX = 0.0f;
    float velocityX = 0.0f;
    float targetBounceX = 0.0f;
    float bounceVelX = 0.0f;

    float prePositionY = 0.0f;
    float positionY = 0.0f;
    float velocityY = 0.0f;
    float targetBounceY = 0.0f;
    float bounceVelY = 0.0f;

    float preBounceRotation = 0.0f;
    float bounceRotation = 0.0f;
    float rotVelocity = 0.0f;
    float targetRotVel = 0.0f;
    float bounceRotVel = 0.0f;

    float preBreastSize = 0.0f;
    float breastSize = 0.0f;

    bool hasPrevState = false;
    double prevPosX = 0.0;
    double prevPosY = 0.0;
    double prevPosZ = 0.0;
    float prevBodyYaw = 0.0f;
};
