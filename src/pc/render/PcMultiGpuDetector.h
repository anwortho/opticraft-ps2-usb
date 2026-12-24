#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <cstddef>
#include <cstdint>

// PcMultiGpuDetector: Multi-GPU *detection* for PC.
//
// HONEST SCOPE: this class only probes hardware and exposes it. It does NOT
// render, split frames, enable peer access, or route work across GPUs. The
// AFR frame hooks and PcMultiGpuAfrMode are state hooks; nothing in this
// build renders to GPU N. Effective-memory and "cooperative" numbers are
// hardware facts, not a pooled/enabled resource. "multi-GPU available" means
// a multi-GPU *mode was detected*, not that multi-GPU rendering happens.
//
// Detection:
//   - NVIDIA NVLink/NVSwitch fabric + bidirectional CUDA P2P peer access
//     (CUDA Driver API `cuDeviceCanAccessPeer` + `cuDeviceGetP2PAttribute`,
//     full-mesh scan of every GPU pair). Peer access is NOT enabled here.
//   - Multiple NVIDIA GPUs: reported, but SLI is NOT claimed (a bridge/driver
//     SLI mode cannot be verified offline; NVAPI SLI query not implemented).
//   - AMD CrossFire/CrossFireX (legacy; ADL adapter count on Windows /
//     libatiadlxx on Linux; bridge/driver mode not verified).
//   - NVIDIA SLI mode enum retained for API stability; not currently set.
//
// NOTE: `CU_DEVICE_P2P_ATTRIBUTE_LINK_TYPE` + `CU_DEVICE_P2P_LINK_TYPE_*`
// values are CUDA-version dependent and can't be verified against an
// installed `cuda.h` on all targets; detection FAILS CLOSED. NVLink
// bandwidth is a conservative per-link ESTIMATE by compute capability, not
// measured. CrossFire/SLI strings are capability hints. Peer access + real
// multi-GPU rendering are the next real step. Unverifiable detail should be
// confirmed against target `cuda.h` / `nvapi.h` / `adl_defines.h` + hardware.
//
// Dynamic driver loading follows PcCudaAccelerator's pattern: dlopen on
// Linux, LoadLibrary on Windows, no link-time dependencies. Thread-safe
// atomics. `shutdown()` closes contexts/libs + clears state.

enum class PcMultiGpuMode
{
    None = 0,        // Single GPU or multi-GPU not detected/enabled
    SLI = 1,         // NVIDIA SLI (legacy)
    CrossFire = 2,   // AMD CrossFire/CrossFireX (legacy)
    NVLink = 3       // NVIDIA NVLink (modern peer-to-peer)
};

enum class PcMultiGpuAfrMode
{
    Disabled = 0,     // No AFR, single-GPU rendering
    AFR = 1,          // Alternate Frame Rendering (classic SLI/CrossFire mode)
    SplitFrame = 2,   // Split Frame Rendering (top/bottom halves)
    Cooperative = 3   // Cooperative rendering (NVLink shared memory pool)
};

class PcMultiGpuDetector
{
public:
    // Detection & State
    static bool isSupported();
    static bool isAvailable();
    static bool isEnabled();
    static void setEnabled(bool enabled);
    static PcMultiGpuMode getDetectedMode();
    static const char* getModeName(PcMultiGpuMode mode);

    // Lifecycle
    static bool initialize();
    static void shutdown();

    // GPU Info
    static int getGpuCount();
    static const char* getPrimaryGpuName();
    static const char* getSecondaryGpuName();
    static std::size_t getPrimaryGpuMemoryBytes();
    static std::size_t getSecondaryGpuMemoryBytes();
    static std::size_t getEffectiveMemoryBytes();

    // NVLink-specific
    static bool hasNVLink();
    static bool nvlinkSupportsPeerAccess();
    static int getNVLinkBandwidthMBps();

    // AFR (Alternate Frame Rendering) management
    static void setAfrMode(PcMultiGpuAfrMode mode);
    static PcMultiGpuAfrMode getAfrMode();
    static const char* getAfrModeName(PcMultiGpuAfrMode mode);

    // Frame hooks (called by the render loop). AFR state hook only; no
    // rendering is routed across GPUs in this build. currentGpuIndex is 0
    // unless AFR toggles it; nothing consumes it to target a device.
    static void beginFrame(int frameNumber);
    static void endFrame();
    static int getCurrentGpuIndex();
};

#endif // PLATFORM_PC
