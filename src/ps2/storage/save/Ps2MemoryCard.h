#pragma once

#ifdef PS2_PLATFORM

#include <cstdint>

namespace Ps2MemoryCard
{
    bool initialize();
    bool probeWritable();
    bool isFormatted();
    std::int64_t getFreeBytes();
}

#endif // PS2_PLATFORM
