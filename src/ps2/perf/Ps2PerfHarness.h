#pragma once

#ifdef PS2_PERF_HARNESS

class Minecraft;

namespace Ps2PerfHarness
{
// Called once per completed frame from Minecraft::run(). frameNs is the whole
// loop iteration (tick + render + present) in nanoseconds.
void frame(Minecraft* mc, long long frameNs);
void tick(Minecraft* mc, long long ns);
void render(Minecraft* mc, long long ns);
}

#endif // PS2_PERF_HARNESS
