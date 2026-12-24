#include "pc/PcFocusOn.h"

#if PLATFORM_PC

#include "pc/render/PcCudaAccelerator.h"
#include "pc/render/PcMultiGpuDetector.h"
#include "pc/tuning/PcLegacyTuning.h"
#include "platform/Log.h"

namespace PcFocusOn
{

static int_t s_activeFocusMode = 0;

void setActiveFocusMode(int_t mode)
{
    s_activeFocusMode = mode;
    // CUDA acceleration is independent of Focus On (no CUDA compute is
    // dispatched; see PcCudaAccelerator). This mode only biases CPU-side
    // chunk-scheduling budgets; it does not route rendering across GPUs.
    switch (mode)
    {
        case 0: MC_LOG_INFO("focuson", "Focus On: Full CPU (CPU-prioritized)\n"); break;
        case 1: MC_LOG_INFO("focuson", "Focus On: GPU (higher CPU-side scheduling budget; no CUDA compute dispatched)\n"); break;
        case 2: MC_LOG_INFO("focuson", "Focus On: Full GPU (highest CPU-side scheduling budget; no CUDA compute dispatched)\n"); break;
        default: MC_LOG_INFO("focuson", "Focus On: Full CPU (CPU-prioritized)\n"); break;
    }

    if (mode == 2 && PcMultiGpuDetector::isAvailable() && PcMultiGpuDetector::isEnabled())
    {
        // multi-GPU boost = scale CPU scheduling budgets; no rendering split.
        MC_LOG_INFO("focuson", "Focus On: multi-GPU boost active (%s, %d GPUs; scheduling only)\n",
                    PcMultiGpuDetector::getModeName(PcMultiGpuDetector::getDetectedMode()),
                    PcMultiGpuDetector::getGpuCount());
    }
}

int_t getActiveFocusMode()
{
    return s_activeFocusMode;
}

bool isCudaAvailable()
{
    return PcCudaAccelerator::isAvailable();
}

bool isMultiGpuBoosted()
{
    return s_activeFocusMode == 2 &&
           PcMultiGpuDetector::isAvailable() &&
           PcMultiGpuDetector::isEnabled();
}

int_t getMultiGpuStepMultiplier()
{
    return isMultiGpuBoosted() ? 2 : 1;
}

// ---------------------------------------------------------------------------
// Scheduler tuning by mode
// ---------------------------------------------------------------------------

int_t getMaxStepsPerFrame(int_t focusOn)
{
    switch (focusOn)
    {
        case 2: // Full GPU: saturate the GPU pipeline with the most chunk builds per frame
            return PC_LEGACY_SCHEDULER_MAX_STEPS_PER_FRAME * 3 * getMultiGpuStepMultiplier();
        case 1: // GPU: allow more chunk builds per frame so the GPU pipeline stays fed (prioritizes GPU over CPU)
            return PC_LEGACY_SCHEDULER_MAX_STEPS_PER_FRAME * 2;
        case 0: // Full CPU: slight uplift for low-end CPUs to amortize scheduler overhead
        default:
            return PC_LEGACY_SCHEDULER_MAX_STEPS_PER_FRAME + 2;
    }
}

int_t getCandidatesPerFrame(int_t focusOn)
{
    switch (focusOn)
    {
        case 2: // Full GPU: consider the most dirty sections each frame
            return PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME * 3 * getMultiGpuStepMultiplier();
        case 1: // GPU: consider more dirty sections each frame
            return PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME * 2;
        case 0:
        default: // Full CPU: keep default candidate window
            return PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME;
    }
}

int_t getChunkBuildBudgetMs(int_t focusOn)
{
    switch (focusOn)
    {
        case 2: // Full GPU: give the most wall-clock time to chunk building
            return PC_LEGACY_CHUNK_BUILD_BUDGET_MS * 3 * getMultiGpuStepMultiplier();
        case 1: // GPU: give more wall-clock time to chunk building
            return PC_LEGACY_CHUNK_BUILD_BUDGET_MS * 2;
        case 0:
        default: // Full CPU: tighter budget to leave headroom for game logic
            return PC_LEGACY_CHUNK_BUILD_BUDGET_MS;
    }
}

int_t getChunkUpdates(int_t focusOn, int_t ofChunkUpdates)
{
    switch (focusOn)
    {
        case 2: // Full GPU: honour at least 3 chunk updates per tick, or 5 with multi-GPU boost
        {
            const int_t minimum = isMultiGpuBoosted() ? 5 : 3;
            return (ofChunkUpdates < minimum) ? minimum : ofChunkUpdates;
        }
        case 1: // GPU: honour at least 2 chunk updates per tick
            return (ofChunkUpdates < 2) ? 2 : ofChunkUpdates;
        case 0:
        default:
            return ofChunkUpdates;
    }
}

} // namespace PcFocusOn

#endif // PLATFORM_PC
