#ifdef PS2_PERF_HARNESS

#include "ps2/perf/Ps2PerfHarness.h"

#include "client/Minecraft.h"
#include "java/System.h"
#include "net/minecraft/src/EnumOptions.h"
#include "net/minecraft/src/GameSettings.h"
#include "platform/Log.h"
#include "platform/Profiler.h"
#include "ps2/render/Ps2RenderStats.h"
#include "ps2/tuning/Ps2CoreTuning.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

extern "C" long ps2_dbg_malloc_used_kb();
extern "C" long ps2_dbg_malloc_free_kb();

namespace
{
enum class Phase
{
    WaitWorld,
    Warmup,
    LoadMeasure,
    Settle,
    SteadyMeasure,
    Done
};

constexpr long long kWarmupMs = 6000;
constexpr long long kLoadMeasureMs = 4000;
constexpr long long kSettleMs = 5000;
constexpr long long kSteadyMeasureMs = 8000;

// Enough for the steady window at 60 FPS plus headroom; the vector is reused
// between phases and only cleared, never reallocated per frame.
constexpr std::size_t kMaxSamples = 8192;

Minecraft* s_mc = nullptr;
Phase s_phase = Phase::WaitWorld;
int s_rung = PS2_VIEW_DISTANCE_MIN_RADIUS;
long long s_phaseStartMs = 0;
std::vector<long long> s_samples;
Ps2RenderStats s_phaseStartStats;
std::uint64_t s_tickNsSum = 0;
std::uint64_t s_renderNsSum = 0;
unsigned long s_lastBuildTotal = 0;
long long s_lastBuildChangeMs = 0;

constexpr long long kSettleQuietMs = 2500;
constexpr long long kSettleMaxMs = 20000;

long long nowMs()
{
    return static_cast<long long>(System::currentTimeMillis());
}

void resetSamples()
{
    s_samples.clear();
    if (s_samples.capacity() < kMaxSamples)
        s_samples.reserve(kMaxSamples);
    s_tickNsSum = 0;
    s_renderNsSum = 0;
}

float percentileMs(const std::vector<long long>& sorted, float fraction)
{
    if (sorted.empty())
        return 0.0f;

    std::size_t index = static_cast<std::size_t>(fraction * static_cast<float>(sorted.size() - 1) + 0.5f);
    if (index >= sorted.size())
        index = sorted.size() - 1;
    return static_cast<float>(sorted[index]) / 1000000.0f;
}

void logPhase(const char* phase, int rung, long long elapsedMs)
{
    if (s_samples.empty())
    {
        MC_LOG_INFO("perf", "[PERF] phase=%s rung=%d fine=%d frames=0 elapsed=%lldms\n",
                    phase, rung, rung * 16, elapsedMs);
        return;
    }

    std::uint64_t totalNs = 0;
    long long minNs = s_samples[0];
    long long maxNs = s_samples[0];
    for (long long sample : s_samples)
    {
        totalNs += static_cast<std::uint64_t>(sample);
        if (sample < minNs) minNs = sample;
        if (sample > maxNs) maxNs = sample;
    }

    std::vector<long long> sorted = s_samples;
    std::sort(sorted.begin(), sorted.end());

    const double framesCount = static_cast<double>(s_samples.size());
    const double meanNs = static_cast<double>(totalNs) / framesCount;
    const double fps = meanNs > 0.0 ? 1000000000.0 / meanNs : 0.0;
    const double tickMs = static_cast<double>(s_tickNsSum) / framesCount / 1000000.0;
    const double renderMs = static_cast<double>(s_renderNsSum) / framesCount / 1000000.0;
    const double otherMs = meanNs / 1000000.0 - tickMs - renderMs;

    const Ps2RenderStats &endStats = ps2_render_stats();
    const long drawCalls = endStats.draw3dCalls - s_phaseStartStats.draw3dCalls;
    const long drawPrims = endStats.draw3dPrims - s_phaseStartStats.draw3dPrims;
    const long nativeHits = endStats.nativeHits - s_phaseStartStats.nativeHits;
    const long orthoSprites = endStats.orthoSprites - s_phaseStartStats.orthoSprites;

    MC_LOG_INFO("perf",
                "[PERF] phase=%s rung=%d fine=%d frames=%u elapsed=%lldms fps=%.2f "
                "mean=%.2fms p50=%.2fms p95=%.2fms p99=%.2fms min=%.2fms max=%.2fms "
                "tick=%.2fms render=%.2fms other=%.2fms "
                "draws=%ld prims=%ld native=%ld sprites=%ld "
                "heapUsed=%ldKB heapFree=%ldKB\n",
                phase, rung, rung * 16,
                static_cast<unsigned>(s_samples.size()), elapsedMs, fps,
                meanNs / 1000000.0,
                percentileMs(sorted, 0.50f),
                percentileMs(sorted, 0.95f),
                percentileMs(sorted, 0.99f),
                static_cast<double>(minNs) / 1000000.0,
                static_cast<double>(maxNs) / 1000000.0,
                tickMs, renderMs, otherMs,
                drawCalls, drawPrims, nativeHits, orthoSprites,
                ps2_dbg_malloc_used_kb(), ps2_dbg_malloc_free_kb());
}

void applyRung(int rung)
{
    if (s_mc == nullptr || s_mc->gameSettings == nullptr)
        return;

    constexpr int minRung = PS2_VIEW_DISTANCE_MIN_RADIUS;
    constexpr int maxRung = PS2_VIEW_DISTANCE_MAX_RADIUS;
    const float fraction = maxRung > minRung
        ? static_cast<float>(rung - minRung) / static_cast<float>(maxRung - minRung)
        : 1.0f;

    MC_LOG_INFO("perf", "[PERF] applying rung=%d fine=%d fraction=%.3f\n",
                rung, rung * 16, fraction);
    s_mc->gameSettings->setOptionFloatValue(EnumOptions::RENDER_DISTANCE_FINE, fraction);
}

void beginLoadPhase(int rung)
{
    applyRung(rung);
    s_phase = Phase::LoadMeasure;
    s_phaseStartMs = nowMs();
    s_phaseStartStats = ps2_render_stats();
    s_lastBuildTotal = ps2_perf_total_chunk_builds();
    s_lastBuildChangeMs = s_phaseStartMs;
    resetSamples();
}

void advance(Phase next)
{
    s_phase = next;
    s_phaseStartMs = nowMs();
    s_phaseStartStats = ps2_render_stats();
    resetSamples();
}
}

namespace Ps2PerfHarness
{
void frame(Minecraft* mc, long long frameNs)
{
    if (s_mc != mc)
    {
        s_mc = mc;
        s_phase = Phase::WaitWorld;
        s_rung = PS2_VIEW_DISTANCE_MIN_RADIUS;
        s_phaseStartMs = 0;
        resetSamples();
    }

    if (mc == nullptr || mc->theWorld == nullptr || mc->thePlayer == nullptr)
    {
        if (s_phase != Phase::WaitWorld)
        {
            MC_LOG_INFO("perf", "[PERF] world not ready; waiting\n");
            s_phase = Phase::WaitWorld;
            s_phaseStartMs = 0;
            resetSamples();
        }
        return;
    }

    const long long now = nowMs();
    const long long elapsed = s_phaseStartMs > 0 ? now - s_phaseStartMs : 0;

    switch (s_phase)
    {
    case Phase::WaitWorld:
        s_phase = Phase::Warmup;
        s_phaseStartMs = now;
        resetSamples();
        MC_LOG_INFO("perf", "[PERF] tutorial world ready; warmup %lldms\n", kWarmupMs);
        break;

    case Phase::Warmup:
        if (elapsed >= kWarmupMs)
        {
            s_rung = PS2_VIEW_DISTANCE_MIN_RADIUS;
            MC_LOG_INFO("perf", "[PERF] warmup done; starting sweep\n");
            beginLoadPhase(s_rung);
        }
        break;

    case Phase::LoadMeasure:
        s_samples.push_back(frameNs);
        if (elapsed >= kLoadMeasureMs)
        {
            logPhase("load", s_rung, elapsed);
            advance(Phase::Settle);
            s_lastBuildTotal = ps2_perf_total_chunk_builds();
            s_lastBuildChangeMs = s_phaseStartMs;
        }
        break;

    case Phase::Settle:
    {
        const unsigned long builds = ps2_perf_total_chunk_builds();
        if (builds != s_lastBuildTotal)
        {
            s_lastBuildTotal = builds;
            s_lastBuildChangeMs = now;
        }
        if (now - s_lastBuildChangeMs >= kSettleQuietMs || elapsed >= kSettleMaxMs)
        {
            MC_LOG_INFO("perf",
                        "[PERF] settle done at rung=%d builds=%lu quiet=%lldms elapsed=%lldms\n",
                        s_rung, builds, now - s_lastBuildChangeMs, elapsed);
            advance(Phase::SteadyMeasure);
        }
    }
    break;

    case Phase::SteadyMeasure:
        s_samples.push_back(frameNs);
        if (elapsed >= kSteadyMeasureMs)
        {
            logPhase("steady", s_rung, elapsed);
            if (s_rung < PS2_VIEW_DISTANCE_MAX_RADIUS)
            {
                ++s_rung;
                beginLoadPhase(s_rung);
            }
            else
            {
                s_phase = Phase::Done;
                s_phaseStartMs = now;
                resetSamples();
                MC_LOG_INFO("perf", "[PERF] sweep done (max rung=%d)\n", s_rung);
            }
        }
        break;

    case Phase::Done:
        break;
    }
}

void tick(Minecraft* mc, long long ns)
{
    if (mc == nullptr || s_mc != mc)
        return;
    s_tickNsSum += static_cast<std::uint64_t>(ns > 0 ? ns : 0);
}

void render(Minecraft* mc, long long ns)
{
    if (mc == nullptr || s_mc != mc)
        return;
    s_renderNsSum += static_cast<std::uint64_t>(ns > 0 ? ns : 0);
}
}

#endif // PS2_PERF_HARNESS
