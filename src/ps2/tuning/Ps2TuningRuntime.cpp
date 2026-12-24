#ifdef PS2_PLATFORM

#include "ps2/tuning/Ps2TuningRuntime.h"

namespace
{
Ps2TuningProfile g_profile = ps2TuningCompiledDefaults();
}

namespace Ps2TuningRuntime
{
const Ps2TuningProfile &profile()
{
    return g_profile;
}

void setProfile(const Ps2TuningProfile &value)
{
    g_profile = value;
    Ps2TuningProfilePolicy::sanitize(g_profile);
}

void resetToDefaults()
{
    g_profile = ps2TuningCompiledDefaults();
}

} // namespace Ps2TuningRuntime

#endif // PS2_PLATFORM
