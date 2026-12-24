#pragma once

#include "EnumArmorMaterial.h"
#include "java/Type.h"

#include <algorithm>
#include <cmath>

enum class PlayerGender : int_t
{
    Male = 0,
    Female = 1,
    Other = 2
};

struct BreastArmorProfile
{
    float physicsResistance = 0.0f;
    float tightness = 0.0f;
    bool coversBreasts = false;
};

struct PlayerGenderConfig
{
    static constexpr float kMinBreastSize = 0.00f;
    static constexpr float kMaxBreastSize = 0.80f;
    static constexpr float kDefaultBreastSize = 0.60f;

    static constexpr float kMinOffsetXY = -1.00f;
    static constexpr float kMaxOffsetXY = 1.00f;
    static constexpr float kMinOffsetZ = -1.00f;
    static constexpr float kMaxOffsetZ = 0.00f;

    static constexpr float kMinCleavage = 0.00f;
    static constexpr float kMaxCleavage = 0.10f;

    static constexpr float kMinBounce = 0.00f;
    static constexpr float kMaxBounce = 0.50f;
    static constexpr float kDefaultBounce = 0.333f;

    static constexpr float kMinFloppiness = 0.25f;
    static constexpr float kMaxFloppiness = 1.00f;
    static constexpr float kDefaultFloppiness = 0.75f;

    static constexpr float kMinVoicePitch = 0.80f;
    static constexpr float kMaxVoicePitch = 1.20f;
    static constexpr float kDefaultVoicePitch = 1.00f;

    PlayerGender gender = PlayerGender::Male;
    float breastSize = kDefaultBreastSize;
    float xOffset = 0.00f;
    float yOffset = 0.00f;
    float zOffset = 0.00f;
    float cleavage = 0.00f;

    bool physicsEnabled = true;
    bool uniboob = true;
    float bounceMultiplier = kDefaultBounce;
    float floppiness = kDefaultFloppiness;
    bool breathingAnimation = true;

    bool showInArmor = true;
    bool overrideArmorPhysics = false;

    bool femaleHurtSounds = true;
    float voicePitch = kDefaultVoicePitch;

    bool applyToOtherPlayers = false;

    bool canHaveBreasts() const
    {
        return gender != PlayerGender::Male;
    }

    void resetToDefaults()
    {
        PlayerGender keepGender = gender;
        bool keepOthers = applyToOtherPlayers;
        *this = PlayerGenderConfig{};
        gender = keepGender;
        applyToOtherPlayers = keepOthers;
    }

    void clamp()
    {
        int_t g = static_cast<int_t>(gender);
        if (g < 0 || g > 2)
            gender = PlayerGender::Male;

        breastSize = std::max(kMinBreastSize, std::min(kMaxBreastSize, breastSize));
        xOffset = std::max(kMinOffsetXY, std::min(kMaxOffsetXY, xOffset));
        yOffset = std::max(kMinOffsetXY, std::min(kMaxOffsetXY, yOffset));
        zOffset = std::max(kMinOffsetZ, std::min(kMaxOffsetZ, zOffset));
        cleavage = std::max(kMinCleavage, std::min(kMaxCleavage, cleavage));
        bounceMultiplier = std::max(kMinBounce, std::min(kMaxBounce, bounceMultiplier));
        floppiness = std::max(kMinFloppiness, std::min(kMaxFloppiness, floppiness));
        voicePitch = std::max(kMinVoicePitch, std::min(kMaxVoicePitch, voicePitch));
    }

    static BreastArmorProfile armorProfileForMaterial(EnumArmorMaterial material)
    {
        switch (material)
        {
            case EnumArmorMaterial::CLOTH:
                return { 0.30f, 0.50f, true };
            case EnumArmorMaterial::CHAIN:
                return { 0.00f, 0.20f, true };
            case EnumArmorMaterial::GOLD:
                return { 0.85f, 0.00f, true };
            case EnumArmorMaterial::IRON:
            case EnumArmorMaterial::DIAMOND:
            case EnumArmorMaterial::COPPER:
            case EnumArmorMaterial::NETHERITE:
                return { 1.00f, 0.00f, true };
        }
        return { 0.00f, 0.00f, false };
    }
};
