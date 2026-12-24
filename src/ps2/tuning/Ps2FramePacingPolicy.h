#pragma once

#include <cstdint>

namespace Ps2FramePacingPolicy
{
inline int fieldsPerFrame(int fieldHz, int targetFps)
{
    // 0 means uncapped: present on every field, no extra pacing waits.
    if (targetFps <= 0)
        return 1;
    int fields = (fieldHz + targetFps / 2) / targetFps;
    if (fields < 1)
        fields = 1;
    if (fields > 4)
        fields = 4;
    return fields;
}

inline std::uint64_t targetPeriodUs(int targetFps)
{
    if (targetFps <= 0)
        return 0;
    return 1000000ULL / static_cast<std::uint64_t>(targetFps);
}

inline bool shouldWaitForTarget(std::uint64_t lastPresentUs,
                                std::uint64_t nowUs,
                                std::uint64_t periodUs)
{
    if (lastPresentUs == 0)
        return true;
    return nowUs - lastPresentUs < periodUs;
}

// Scheduled pacing (accumulator). fieldsPerFrame() above quantizes the
// target to a whole number of fields per frame, which on PAL turns a 30 FPS
// request into a steady 25 (2 fields x 20 ms). The schedule instead keeps an
// ideal next-present time and waits whole fields until the hardware clock
// reaches it: presents land on field boundaries at-or-after each ideal time,
// so intervals alternate (e.g. PAL 35: 40/20 ms) and the *average* rate
// is the requested one, at the cost of mild cadence judder. That is the
// trade the Tuning menu's Target FPS stops now make deliberately.
inline bool shouldWaitForSchedule(std::uint64_t nowUs, std::uint64_t nextPresentUs)
{
    return nowUs < nextPresentUs;
}

inline std::uint64_t initialSchedule(std::uint64_t lastPresentUs, std::uint64_t periodUs)
{
    return lastPresentUs + periodUs;
}

// After a present at `nowUs`, advance the ideal time by one period. If a
// hitch (loading, world entry) put the schedule more than one period in the
// past, drop the missed slots instead of bursting presents to catch up.
inline std::uint64_t advanceSchedule(std::uint64_t nextPresentUs,
                                     std::uint64_t periodUs,
                                     std::uint64_t nowUs)
{
    if (periodUs == 0)
        return nowUs;
    std::uint64_t next = nextPresentUs + periodUs;
    if (next < nowUs && nowUs - next > periodUs)
        next = nowUs + periodUs;
    return next;
}
}
