#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PC

#include <cstddef>
#include <cstdint>

#include "pc/render/PcOpenClNoise.h"

// PcOpenClAccelerator: optional OpenCL acceleration for desktop builds.
//
// The ICD is loaded at runtime (libOpenCL.so.1 / OpenCL.dll / the macOS
// framework), so OptiCraft has no link-time dependency on an OpenCL SDK and
// still starts when no driver is installed. Initialization enumerates GPU
// devices, prefers one with fp64 support, and builds the embedded kernels.
// Every entry point degrades to a plain "false" so the CPU path can continue.
//
// The first accelerated workload is the vanilla 3D density noise. A batch is
// submitted before the CPU computes the small biome-noise fields, which lets
// the GPU and CPU work at the same time for the same chunk instead of merely
// moving all of the work onto one processor.
class PcOpenClAccelerator
{
public:
    // Lifecycle. initialize() is idempotent and safe to call even when no
    // OpenCL runtime or GPU is present.
    static bool initialize();
    static void shutdown();
    static bool isAvailable();
    static bool isInitialized();

    // Hardware information (valid after initialize()).
    static const char *getPlatformName();
    static const char *getDeviceName();
    static const char *getDriverVersion();
    static int getComputeUnits();
    static bool supportsDoublePrecision();
    static bool isIntegratedDevice();

    // Terrain-noise toggle. Defaults to enabled; a device without fp64, a
    // failed self-test, or OPTICRAFT_OPENCL_NOISE=0 turns it off.
    static bool isNoiseAccelerationEnabled();
    static void setNoiseAccelerationEnabled(bool enabled);

    // One verification pass over a freshly generated chunk. The caller asks
    // isNoiseVerified() once, marks it after a bit-exact match, and turns the
    // accelerator off on a mismatch. OPTICRAFT_OPENCL_NOISE_VERIFY=1 keeps
    // verifying every batch (slow; for development only).
    static bool isNoiseVerified();
    static void setNoiseVerified(bool verified);
    static bool isVerificationEnabled();

    // Batched octave-noise dispatch. begin() reserves the accelerator, each
    // submit() enqueues one kernel without waiting, and finish() waits once
    // and copies every result back into the request's output pointer. Any
    // failure leaves the caller free to run the CPU fallback.
    static bool beginNoiseBatch();
    static bool submitNoise(const PcOpenClNoiseRequest &request);
    static bool finishNoiseBatch();
    static void cancelNoiseBatch();
    static bool computeNoise(const PcOpenClNoiseRequest &request);
};

#endif // PLATFORM_PC
