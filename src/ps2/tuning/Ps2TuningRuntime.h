#pragma once

// Live PS2 tuning profile instance. Common code reaches it only through the
// PLATFORM_* macro redefines in PlatformGameTuning.h (PLATFORM_PS2 block) and
// direct PS2 sites; PC/Wii/3DS/PSP never include this header's state.

#ifdef PS2_PLATFORM

#include "ps2/tuning/Ps2TuningProfile.h"

namespace Ps2TuningRuntime
{
const Ps2TuningProfile &profile();
void setProfile(const Ps2TuningProfile &value);
void resetToDefaults();
} // namespace Ps2TuningRuntime

#endif // PS2_PLATFORM
