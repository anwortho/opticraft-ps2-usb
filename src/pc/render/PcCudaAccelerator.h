#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <cstddef>
#include <cstdint>
#include <string>

#include "java/Type.h"

// PcCudaAccelerator: NVIDIA CUDA detection, context and managed-memory
// scaffolding for PC.
//
// When an NVIDIA GPU + CUDA driver are present this dynamically loads the CUDA
// Driver API, creates one shared context, and exposes hardware info, CUDA 6+
// managed-memory allocation, per-thread `cuCtxSetCurrent`, and a full-context
// `sync()`.
//
// IMPORTANT / HONEST SCOPE: this build does NOT submit any CUDA kernels.
// There is no module load, no NVRTC, no `cuLaunchKernel`, no stream/event
// pipeline, and no async copy. `beginFrame`/`endFrame` are hooks; `sync` only
// synchronizes an (otherwise empty) context. "Tensor core capable" reports
// hardware capability only; no tensor-core work is dispatched. CUDA
// `utilization` is advisory and has no effect on output. Deterministic CPU
// work is unaffected; actual GPU compute in this build is provided separately
// by `PcOpenClAccelerator`. Every path degrades to a plain "unavailable/false"
// so the CPU path always remains.
//
// Dynamic driver loading:
// Uses dlopen on Linux (libcuda.so.1 / libcuda.so) and LoadLibrary on Windows (nvcuda.dll)
// so OptiCraft runs without any link-time dependency on the CUDA Toolkit.

class PcCudaAccelerator
{
public:
    // Detection & State
    static bool isSupported();
    static bool isAvailable();
    static bool isEnabled();
    static void setEnabled(bool enabled);
    // Requests CUDA-always-on when an NVIDIA GPU is present (independent of
    // the Focus On mode); setEnabled(false) can still turn it off. Call at
    // startup. isEnabled() requires available + always + enabled.
    static bool isCudaAlwaysEnabled();
    static void ensureCudaEnabled();

    // Lifecycle
    static bool initialize();
    static void shutdown();

    // Tensor-core capable hardware (RTX / Turing compute 7.5 and newer).
    // Hardware capability only; no tensor-core CUDA work is dispatched.
    static bool supportsTensorCores();
    static void setUtilizeTensorCores(bool utilize);
    static bool isUtilizingTensorCores();


    // Hardware Info. Core count is an estimate (SM count * arch table),
    // not driver-queried truth. Total VRAM uses cuDeviceTotalMem_v2.
    static const char *getDeviceName();
    static int getComputeCapabilityMajor();
    static int getComputeCapabilityMinor();
    static int getMultiprocessorCount();
    static int getEstimatedCudaCores();
    // Driver version uses CUDA's integer encoding (major * 1000 + minor * 10).
    static int getDriverVersion();
    static bool supportsUnifiedMemory();
    static std::size_t getTotalMemoryBytes();
    static std::size_t getFreeMemoryBytes();
    // CUDA 6+ managed allocations are CPU-accessible and GPU-accessible. The
    // returned pointer must be released with freeUnifiedMemory().
    static void *allocateUnifiedMemory(std::size_t bytes);
    static bool freeUnifiedMemory(void *memory);

    // Frame hooks. No async CUDA work exists to synchronize in this build;
    // sync() performs a full-context cuCtxSynchronize on the calling thread
    // (context made current first). endFrame() is a no-op.
    static void beginFrame();
    static void endFrame();
    static void sync();
};

#endif // PLATFORM_PC
