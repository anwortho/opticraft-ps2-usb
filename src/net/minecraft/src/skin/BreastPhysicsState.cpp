#include "BreastPhysicsState.h"

#include "EntityPlayer.h"
#include "InventoryPlayer.h"
#include "ItemArmor.h"
#include "ItemStack.h"

#include <algorithm>
#include <cmath>

namespace
{
inline float clampf(float v, float lo, float hi)
{
    return std::max(lo, std::min(hi, v));
}

inline float wrapAngleDeg(float deg)
{
    while (deg >= 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

inline float pseudoRandBetween(unsigned int seed, float lo, float hi)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    const float t = static_cast<float>(seed & 0xffffu) / 65535.0f;
    return lo + (hi - lo) * t;
}
} // namespace

void BreastPhysicsState::reset(float initialSize)
{
    prePositionX = positionX = velocityX = targetBounceX = bounceVelX = 0.0f;
    prePositionY = positionY = velocityY = targetBounceY = bounceVelY = 0.0f;
    preBounceRotation = bounceRotation = rotVelocity = targetRotVel = bounceRotVel = 0.0f;
    preBreastSize = breastSize = initialSize;
    hasPrevState = false;
}

void BreastPhysicsState::tickEntity(EntityPlayer *player, const PlayerGenderConfig &config,
                                    const BreastArmorProfile &armor, bool isRightSide)
{
    if (player == nullptr)
        return;

    if (!hasPrevState)
    {
        prevPosX = player->posX;
        prevPosY = player->posY;
        prevPosZ = player->posZ;
        prevBodyYaw = player->renderYawOffset;
        hasPrevState = true;
        float initSize = config.canHaveBreasts() ? config.breastSize : 0.0f;
        if (armor.coversBreasts && !config.overrideArmorPhysics)
            initSize *= (1.0f - 0.15f * clampf(armor.tightness, 0.0f, 1.0f));
        preBreastSize = breastSize = initSize;
    }

    const double dx = player->posX - prevPosX;
    const double dy = player->posY - prevPosY;
    const double dz = player->posZ - prevPosZ;
    const float yawDelta = wrapAngleDeg(player->renderYawOffset - prevBodyYaw);

    prevPosX = player->posX;
    prevPosY = player->posY;
    prevPosZ = player->posZ;
    prevBodyYaw = player->renderYawOffset;

    const unsigned int seed = static_cast<unsigned int>(player->ticksExisted) * 747796405u
                            + static_cast<unsigned int>(player->entityId) * 2891336453u
                            + (isRightSide ? 1u : 0u);

    stepSpring(config, armor, dx, dy, dz, yawDelta,
               player->onGround, player->isRiding(), player->isSneaking(),
               player->isSwinging, player->swingProgressInt,
               player->field_703_S, isRightSide, seed);
}

void BreastPhysicsState::tickPreview(const PlayerGenderConfig &config, float verticalImpulse,
                                     float walkPos, float walkSpeed, float swingProgress,
                                     bool isSneaking, bool isRightSide)
{
    static unsigned int s_previewTick = 0;
    ++s_previewTick;

    BreastArmorProfile noArmor{};
    const double dx = static_cast<double>(walkSpeed) * 0.4;
    const double dy = static_cast<double>(verticalImpulse);
    const bool swinging = swingProgress > 0.001f;
    const int swingInt = swinging ? static_cast<int>(swingProgress * 6.0f) : 0;

    stepSpring(config, noArmor, dx, dy, 0.0, 0.0f,
               true, false, isSneaking, swinging, swingInt,
               walkPos, isRightSide, s_previewTick + (isRightSide ? 97u : 13u));
}

void BreastPhysicsState::stepSpring(const PlayerGenderConfig &config, const BreastArmorProfile &armor,
                                    double dx, double dy, double dz, float yawDeltaDeg,
                                    bool onGround, bool isRiding, bool isSneaking,
                                    bool isSwinging, int swingProgressInt, float walkLimbSwing,
                                    bool isRightSide, unsigned int rngSeed)
{
    prePositionX = positionX;
    prePositionY = positionY;
    preBounceRotation = bounceRotation;
    preBreastSize = breastSize;

    // 1. Target breast size with armor tightness compression
    float targetSize = config.canHaveBreasts() ? config.breastSize : 0.0f;
    if (armor.coversBreasts && !config.overrideArmorPhysics)
    {
        const float tightness = clampf(armor.tightness, 0.0f, 1.0f);
        targetSize *= (1.0f - 0.15f * tightness);
    }
    breastSize += (targetSize - breastSize) * 0.5f;

    if (!config.physicsEnabled || targetSize <= 0.01f)
    {
        positionX *= 0.5f;
        positionY *= 0.5f;
        bounceRotation *= 0.5f;
        velocityX = velocityY = rotVelocity = 0.0f;
        bounceVelX = bounceVelY = bounceRotVel = 0.0f;
        targetBounceX = targetBounceY = targetRotVel = 0.0f;
        return;
    }

    // 2. Amplitude multiplier (size * bounce * armor resistance)
    const float bounceScale = clampf(config.bounceMultiplier, 0.0f, PlayerGenderConfig::kMaxBounce) * 3.0f;
    float bounciness = (targetSize * 3.0f) * bounceScale;
    bounciness = std::round(bounciness * 100.0f) / 100.0f;

    if (armor.coversBreasts && !config.overrideArmorPhysics)
    {
        const float resist = clampf(armor.physicsResistance, 0.0f, 1.0f);
        bounciness *= (1.0f - resist);
    }

    if (!config.uniboob)
    {
        bounciness *= pseudoRandBetween(rngSeed, 0.5f, 1.85f);
    }

    // 3. Linear & angular velocity impulses
    const float horizSpeed = std::sqrt(static_cast<float>(dx * dx + dz * dz));
    const float vertSpeed = static_cast<float>(dy);

    // Vertical impulse from falling/jumping + walk bob
    float verticalImpulse = -vertSpeed * 1.4f * bounciness;
    if (onGround && horizSpeed > 0.01f)
    {
        verticalImpulse += std::sin(walkLimbSwing * 0.6662f * 2.0f) * std::min(horizSpeed * 2.2f, 0.65f) * bounciness;
    }
    if (isSneaking)
    {
        verticalImpulse -= 0.12f * bounciness;
    }
    if (isRiding)
    {
        verticalImpulse += std::sin(walkLimbSwing * 0.4f) * 0.12f * bounciness;
    }

    // Lateral impulse from turning and arm swings
    float sideImpulse = -yawDeltaDeg * 0.018f * bounciness;
    if (onGround && horizSpeed > 0.01f)
    {
        const float phase = isRightSide && !config.uniboob ? 3.1415927f : 0.0f;
        sideImpulse += std::cos(walkLimbSwing * 0.6662f + phase) * std::min(horizSpeed * 1.1f, 0.3f) * bounciness;
    }

    float rotImpulse = yawDeltaDeg * 0.45f * bounciness;
    if (isSwinging && !config.uniboob)
    {
        const float swingWeight = (swingProgressInt <= 3 ? 0.35f : -0.15f);
        const float sideSign = isRightSide ? 1.0f : -0.55f;
        verticalImpulse += swingWeight * 0.30f * bounciness;
        rotImpulse += sideSign * swingWeight * 6.5f * bounciness;
    }

    // Integrate spring-damper targets
    const float h = 0.25f;
    const float floppiness = clampf(config.floppiness, PlayerGenderConfig::kMinFloppiness, PlayerGenderConfig::kMaxFloppiness);
    // Damping factor alpha scaled by floppiness (0.25 -> quick settle, 1.0 -> bouncy momentum)
    const float springAlpha = clampf(0.55f - floppiness * 0.32f, 0.18f, 0.65f);

    const float preVelY = targetBounceY - bounceVelY;
    targetBounceY = clampf(targetBounceY + verticalImpulse, -1.5f, 2.5f);
    velocityY = velocityY + (preVelY - velocityY) * springAlpha;
    // Pull velocity toward equilibrium
    velocityY += (-targetBounceY * 0.45f) * h;
    bounceVelY += velocityY * h * 1.1625f;
    targetBounceY *= 0.86f;

    targetBounceX = clampf(targetBounceX + sideImpulse, -0.60f, 0.60f);
    velocityX = velocityX + ((targetBounceX - bounceVelX) - velocityX) * springAlpha;
    velocityX += (-targetBounceX * 0.42f) * h;
    bounceVelX += velocityX * h;
    targetBounceX *= 0.85f;

    targetRotVel = clampf(targetRotVel + rotImpulse, -25.0f, 25.0f);
    rotVelocity = rotVelocity + ((targetRotVel - bounceRotVel) - rotVelocity) * springAlpha;
    rotVelocity += (-targetRotVel * 0.45f) * h;
    bounceRotVel += rotVelocity * h;
    targetRotVel *= 0.85f;

    // Position output with smooth spring restore toward 0
    positionY = clampf(bounceVelY - targetBounceY * 0.35f, -1.5f, 1.8f);
    positionX = clampf(bounceVelX - targetBounceX * 0.25f, -0.6f, 0.6f);
    bounceRotation = clampf(bounceRotVel - targetRotVel * 0.25f, -25.0f, 25.0f);

    // Light restoring damping so bounce settles cleanly to zero when standing still
    bounceVelY *= (0.72f + floppiness * 0.20f);
    bounceVelX *= (0.70f + floppiness * 0.20f);
    bounceRotVel *= (0.70f + floppiness * 0.20f);
}
