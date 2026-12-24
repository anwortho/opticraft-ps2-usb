#pragma once

// Compatibility umbrella for existing PS2 code. Keep the domain tuning
// files ordered because later policies intentionally reference earlier constants.
#include "ps2/tuning/Ps2CoreTuning.h"
#include "ps2/tuning/Ps2MeshTuning.h"
#include "ps2/tuning/Ps2WorldTuning.h"
#include "ps2/tuning/Ps2PresentationTuning.h"
#include "ps2/tuning/Ps2InputTuning.h"
// Runtime profile (defaults initialized from the macros above). Included last
// so PlatformGameTuning.h can redefine the exposed PLATFORM_* aliases onto it.
#include "ps2/tuning/Ps2TuningRuntime.h"
