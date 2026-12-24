#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include "java/Type.h"

// PC-only "Focus On" performance mode.
//
// Mode 0 (Full CPU, default): CPU-prioritized baseline. Keeps chunk mesh work
//   tight so game logic gets headroom on weak processors.
// Mode 1 (GPU): GPU-biased workload -- increased chunk mesh throughput and
//   budget, prioritizing the GPU over the CPU. Best when your CPU is weaker
//   than your GPU.
// Mode 2 (Full GPU): Maximum GPU priority -- the most aggressive chunk mesh
//   throughput and budget, saturating the GPU pipeline.
//
// CUDA acceleration is now ALWAYS enabled when an NVIDIA GPU is present (via
// PcCudaAccelerator), independent of the Focus On mode. The mode only biases
// the CPU/GPU chunk scheduling balance.
//
// The settings this module exports are consumed by:
//   - PcLegacyMeshScheduler (chunk build counts/budget)
//   - GameSettings (UI cycling, persistence)
namespace PcFocusOn
{
    // Queries whether CUDA acceleration is available on this system via PcCudaAccelerator.
    bool isCudaAvailable();

    // Active focus mode accessor -- updated by setActiveFocusMode().
    void setActiveFocusMode(int_t mode);
    int_t getActiveFocusMode();

    // Chunk mesh scheduler overrides for the current focus mode.
    // These are queried each frame by pcLegacyRunMeshScheduler.
    int_t getMaxStepsPerFrame(int_t baseFocusOn);      // replaces PC_LEGACY_SCHEDULER_MAX_STEPS_PER_FRAME
    int_t getCandidatesPerFrame(int_t baseFocusOn);    // replaces PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME
    int_t getChunkBuildBudgetMs(int_t baseFocusOn);    // replaces PC_LEGACY_CHUNK_BUILD_BUDGET_MS
    int_t getChunkUpdates(int_t baseFocusOn, int_t ofChunkUpdates); // effective ofChunkUpdates

    // Multi-GPU awareness: when a dual-GPU setup is detected and enabled,
    // Full GPU mode (mode 2) further boosts scheduling to saturate both GPUs.
    bool isMultiGpuBoosted();
    int_t getMultiGpuStepMultiplier();

} // namespace PcFocusOn

#endif // PLATFORM_PC
