#pragma once

#include "platform/PlatformTuning.h"

// Terrain-noise acceleration is only meaningful for the desktop builds that
// keep the vanilla double-precision density field. The console profiles use
// float noise and PC Legacy uses its own float heightmap generator, so all of
// those keep the CPU path. The runtime still degrades gracefully when no
// OpenCL device (or no fp64 support) is present.
#ifndef PLATFORM_OPENCL_TERRAIN_NOISE
#  define PLATFORM_OPENCL_TERRAIN_NOISE \
    (PLATFORM_PC && !PLATFORM_USE_HEIGHTMAP_TERRAIN && !PLATFORM_FLOAT_TERRAIN_NOISE)
#endif

#if PLATFORM_PC

#include <cstdint>

// One octave of a Perlin octave stack, with every coordinate the CPU sampler
// would have computed already reduced to the values it feeds to the perlin
// table. Keeping the wrap/amplitude arithmetic on the CPU side guarantees the
// GPU sees exactly the same operands as NoiseGeneratorOctaves.
struct PcOpenClNoiseOctave
{
    // Octave-space base coordinate (after the 24-bit wrap).
    double baseX;
    double baseY;
    double baseZ;
    // NoiseGeneratorPerlin's random fractional offset.
    double offsetX;
    double offsetY;
    double offsetZ;
    // Per-octave sampling step (scale * amplitude).
    double stepX;
    double stepY;
    double stepZ;
    // 1 / amplitude, precomputed the same way the CPU does.
    double inverseAmplitude;
};

struct PcOpenClNoiseRequest
{
    // Output volume dimensions. Layout is the CPU one:
    //   index = (x * sizeZ + z) * sizeY + y
    int sizeX = 0;
    int sizeY = 0;
    int sizeZ = 0;
    int firstOctave = 0;
    int octaveCount = 0;
    // Contiguous permutation tables for every octave of the owning generator:
    // table[o * 512 + i]. The kernel indexes it with absolute octave numbers.
    // The hash lets the device-side cache notice a generator object that was
    // destroyed and recreated at the same address.
    const std::int32_t *permutations = nullptr;
    int permutationOctaves = 0;
    std::uint64_t permutationHash = 0;
    // Active octave descriptors only (octaveCount entries, firstOctave first).
    const PcOpenClNoiseOctave *octaves = nullptr;
    // CPU destination for the finished volume (terrain_noise_real_t == double).
    double *output = nullptr;
};

#endif // PLATFORM_PC
