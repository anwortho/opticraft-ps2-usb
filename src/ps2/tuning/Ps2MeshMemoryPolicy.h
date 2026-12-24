#pragma once

#include <cstddef>
#include <cstdint>

#include "ps2/tuning/Ps2MeshTuning.h"
#include "ps2/tuning/Ps2TuningProfile.h"

#ifdef PS2_PLATFORM
#include "ps2/tuning/Ps2TuningRuntime.h"
#endif

namespace Ps2MeshMemoryPolicy
{
enum class PressureLevel
{
    None,
    Soft,
    Hard
};

// Pure forms (host-testable with explicit budgets).
inline PressureLevel pressureLevel(std::size_t meshBytes, unsigned long freeKb,
                                   std::uint32_t targetBytes, std::uint32_t hardBytes,
                                   std::uint32_t emergencyFreeKb)
{
    if (meshBytes >= hardBytes || freeKb <= emergencyFreeKb)
        return PressureLevel::Hard;
    if (meshBytes >= targetBytes)
        return PressureLevel::Soft;
    return PressureLevel::None;
}

inline int maxEvictionsPerFrame(PressureLevel level, int softMax, int hardMax)
{
    if (level == PressureLevel::Hard)
        return hardMax;
    if (level == PressureLevel::Soft)
        return softMax;
    return 0;
}

inline bool shouldSkipOffscreenRebuilds(PressureLevel level)
{
    return level != PressureLevel::None;
}

inline bool canEvictRenderer(bool initialized, bool buildActive, bool inFrustum, float distanceSq,
                             float keepRadiusBlocks)
{
    const float keepSq = keepRadiusBlocks * keepRadiusBlocks;
    return initialized && !buildActive && !inFrustum && distanceSq > keepSq;
}

#ifdef PS2_PLATFORM
// Live forms: budgets come from the runtime tuning profile.
inline PressureLevel pressureLevel(std::size_t meshBytes, unsigned long freeKb)
{
    const Ps2TuningProfile &p = Ps2TuningRuntime::profile();
    return pressureLevel(meshBytes, freeKb, p.meshRamTargetBytes, p.meshRamHardBytes,
                         p.meshRamEmergencyFreeKb);
}

inline int maxEvictionsPerFrame(PressureLevel level)
{
    const Ps2TuningProfile &p = Ps2TuningRuntime::profile();
    return maxEvictionsPerFrame(level, p.meshTrimSoftPerFrame, p.meshTrimHardPerFrame);
}

inline bool canEvictRenderer(bool initialized, bool buildActive, bool inFrustum, float distanceSq)
{
    return canEvictRenderer(initialized, buildActive, inFrustum, distanceSq,
                            PS2_MESH_TRIM_KEEP_RADIUS_BLOCKS);
}
#endif // PS2_PLATFORM
}
