#include "pc/render/PcOpenClAccelerator.h"

#if PLATFORM_PC

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "platform/Log.h"

#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <dlfcn.h>
#define PC_OPENCL_LIB_HANDLE void *
#define PC_OPENCL_LOAD_LIB(name) dlopen(name, RTLD_LAZY | RTLD_LOCAL)
#define PC_OPENCL_GET_PROC(handle, sym) dlsym(handle, sym)
#define PC_OPENCL_CLOSE_LIB(handle) dlclose(handle)
#elif defined(_WIN32)
#include <windows.h>
#define PC_OPENCL_LIB_HANDLE HMODULE
#define PC_OPENCL_LOAD_LIB(name) LoadLibraryA(name)
#define PC_OPENCL_GET_PROC(handle, sym) (void *)GetProcAddress(handle, sym)
#define PC_OPENCL_CLOSE_LIB(handle) FreeLibrary(handle)
#else
#define PC_OPENCL_LIB_HANDLE void *
#define PC_OPENCL_LOAD_LIB(name) nullptr
#define PC_OPENCL_GET_PROC(handle, sym) nullptr
#define PC_OPENCL_CLOSE_LIB(handle) do {} while (0)
#endif

#if defined(_WIN32)
#  if defined(_M_IX86) || defined(__i386__)
#    define PC_CL_API_CALL __stdcall
#  else
#    define PC_CL_API_CALL
#  endif
#else
#  define PC_CL_API_CALL
#endif

namespace
{
    // ------------------------------------------------------------------
    // Minimal OpenCL ABI. Keeping these in the .cpp means the build never
    // needs CL/cl.h and never links against the ICD loader.
    // ------------------------------------------------------------------
    using cl_int = std::int32_t;
    using cl_uint = std::uint32_t;
    using cl_ulong = std::uint64_t;
    using cl_bitfield = cl_ulong;
    using cl_device_type = cl_bitfield;
    using cl_mem_flags = cl_bitfield;
    using cl_command_queue_properties = cl_bitfield;
    using cl_context_properties = std::intptr_t;
    using cl_queue_properties = cl_bitfield;

    struct _cl_platform_id;
    struct _cl_device_id;
    struct _cl_context;
    struct _cl_command_queue;
    struct _cl_program;
    struct _cl_kernel;
    struct _cl_mem;
    using cl_platform_id = _cl_platform_id *;
    using cl_device_id = _cl_device_id *;
    using cl_context = _cl_context *;
    using cl_command_queue = _cl_command_queue *;
    using cl_program = _cl_program *;
    using cl_kernel = _cl_kernel *;
    using cl_mem = _cl_mem *;
    using cl_platform_info = cl_uint;
    using cl_device_info = cl_uint;
    using cl_program_build_info = cl_uint;

    constexpr cl_int CL_SUCCESS = 0;
    constexpr cl_int CL_DEVICE_NOT_FOUND = -1;

    constexpr cl_device_type CL_DEVICE_TYPE_CPU = 1ULL << 1;
    constexpr cl_device_type CL_DEVICE_TYPE_GPU = 1ULL << 2;

    constexpr cl_platform_info CL_PLATFORM_NAME = 0x0902;
    constexpr cl_platform_info CL_PLATFORM_VENDOR = 0x0903;

    constexpr cl_device_info CL_DEVICE_NAME = 0x102B;
    constexpr cl_device_info CL_DEVICE_VENDOR = 0x102C;
    constexpr cl_device_info CL_DEVICE_TYPE_INFO = 0x1000;
    constexpr cl_device_info CL_DEVICE_VERSION = 0x102F;
    constexpr cl_device_info CL_DRIVER_VERSION = 0x102D;
    constexpr cl_device_info CL_DEVICE_MAX_COMPUTE_UNITS = 0x1002;
    constexpr cl_device_info CL_DEVICE_GLOBAL_MEM_SIZE = 0x101F;
    constexpr cl_device_info CL_DEVICE_DOUBLE_FP_CONFIG = 0x1033;
    constexpr cl_device_info CL_DEVICE_EXTENSIONS = 0x1030;
    constexpr cl_device_info CL_DEVICE_HOST_UNIFIED_MEMORY = 0x1035;

    constexpr cl_context_properties CL_CONTEXT_PLATFORM = 0x1084;
    constexpr cl_mem_flags CL_MEM_READ_ONLY = 1ULL << 2;
    constexpr cl_mem_flags CL_MEM_WRITE_ONLY = 1ULL << 1;
    constexpr cl_mem_flags CL_MEM_COPY_HOST_PTR = 1ULL << 5;
    constexpr cl_uint CL_TRUE = 1;
    constexpr cl_uint CL_FALSE = 0;
    constexpr cl_program_build_info CL_PROGRAM_BUILD_LOG = 0x1183;

    using cl_context_callback = void (PC_CL_API_CALL *)(const char *, const void *, size_t, void *);
    using cl_program_callback = void (PC_CL_API_CALL *)(cl_program, void *);

    using PFN_clGetPlatformIDs = cl_int (PC_CL_API_CALL *)(cl_uint, cl_platform_id *, cl_uint *);
    using PFN_clGetPlatformInfo = cl_int (PC_CL_API_CALL *)(cl_platform_id, cl_platform_info, size_t, void *, size_t *);
    using PFN_clGetDeviceIDs = cl_int (PC_CL_API_CALL *)(cl_platform_id, cl_device_type, cl_uint, cl_device_id *, cl_uint *);
    using PFN_clGetDeviceInfo = cl_int (PC_CL_API_CALL *)(cl_device_id, cl_device_info, size_t, void *, size_t *);
    using PFN_clCreateContext = cl_context (PC_CL_API_CALL *)(const cl_context_properties *, cl_uint,
                                                              const cl_device_id *, cl_context_callback, void *, cl_int *);
    using PFN_clReleaseContext = cl_int (PC_CL_API_CALL *)(cl_context);
    using PFN_clCreateCommandQueue = cl_command_queue (PC_CL_API_CALL *)(cl_context, cl_device_id,
                                                                        cl_command_queue_properties, cl_int *);
    using PFN_clCreateCommandQueueWithProperties = cl_command_queue (PC_CL_API_CALL *)(
        cl_context, cl_device_id, const cl_queue_properties *, cl_int *);
    using PFN_clReleaseCommandQueue = cl_int (PC_CL_API_CALL *)(cl_command_queue);
    using PFN_clCreateProgramWithSource = cl_program (PC_CL_API_CALL *)(cl_context, cl_uint, const char **,
                                                                       const size_t *, cl_int *);
    using PFN_clBuildProgram = cl_int (PC_CL_API_CALL *)(cl_program, cl_uint, const cl_device_id *, const char *,
                                                        cl_program_callback, void *);
    using PFN_clGetProgramBuildInfo = cl_int (PC_CL_API_CALL *)(cl_program, cl_device_id, cl_program_build_info,
                                                                size_t, void *, size_t *);
    using PFN_clReleaseProgram = cl_int (PC_CL_API_CALL *)(cl_program);
    using PFN_clCreateKernel = cl_kernel (PC_CL_API_CALL *)(cl_program, const char *, cl_int *);
    using PFN_clReleaseKernel = cl_int (PC_CL_API_CALL *)(cl_kernel);
    using PFN_clSetKernelArg = cl_int (PC_CL_API_CALL *)(cl_kernel, cl_uint, size_t, const void *);
    using PFN_clCreateBuffer = cl_mem (PC_CL_API_CALL *)(cl_context, cl_mem_flags, size_t, void *, cl_int *);
    using PFN_clReleaseMemObject = cl_int (PC_CL_API_CALL *)(cl_mem);
    using PFN_clEnqueueWriteBuffer = cl_int (PC_CL_API_CALL *)(cl_command_queue, cl_mem, cl_uint, size_t, size_t,
                                                              const void *, cl_uint, const void *, void *);
    using PFN_clEnqueueReadBuffer = cl_int (PC_CL_API_CALL *)(cl_command_queue, cl_mem, cl_uint, size_t, size_t,
                                                             void *, cl_uint, const void *, void *);
    using PFN_clEnqueueNDRangeKernel = cl_int (PC_CL_API_CALL *)(cl_command_queue, cl_kernel, cl_uint,
                                                                const size_t *, const size_t *, const size_t *,
                                                                cl_uint, const void *, void *);
    using PFN_clFinish = cl_int (PC_CL_API_CALL *)(cl_command_queue);
    using PFN_clFlush = cl_int (PC_CL_API_CALL *)(cl_command_queue);

    struct OpenClApi
    {
        PFN_clGetPlatformIDs clGetPlatformIDs = nullptr;
        PFN_clGetPlatformInfo clGetPlatformInfo = nullptr;
        PFN_clGetDeviceIDs clGetDeviceIDs = nullptr;
        PFN_clGetDeviceInfo clGetDeviceInfo = nullptr;
        PFN_clCreateContext clCreateContext = nullptr;
        PFN_clReleaseContext clReleaseContext = nullptr;
        PFN_clCreateCommandQueue clCreateCommandQueue = nullptr;
        PFN_clCreateCommandQueueWithProperties clCreateCommandQueueWithProperties = nullptr;
        PFN_clReleaseCommandQueue clReleaseCommandQueue = nullptr;
        PFN_clCreateProgramWithSource clCreateProgramWithSource = nullptr;
        PFN_clBuildProgram clBuildProgram = nullptr;
        PFN_clGetProgramBuildInfo clGetProgramBuildInfo = nullptr;
        PFN_clReleaseProgram clReleaseProgram = nullptr;
        PFN_clCreateKernel clCreateKernel = nullptr;
        PFN_clReleaseKernel clReleaseKernel = nullptr;
        PFN_clSetKernelArg clSetKernelArg = nullptr;
        PFN_clCreateBuffer clCreateBuffer = nullptr;
        PFN_clReleaseMemObject clReleaseMemObject = nullptr;
        PFN_clEnqueueWriteBuffer clEnqueueWriteBuffer = nullptr;
        PFN_clEnqueueReadBuffer clEnqueueReadBuffer = nullptr;
        PFN_clEnqueueNDRangeKernel clEnqueueNDRangeKernel = nullptr;
        PFN_clFinish clFinish = nullptr;
        PFN_clFlush clFlush = nullptr;
    };

    constexpr std::size_t kPermutationTableSize = 512;
    constexpr std::size_t kOctaveParamCount = 10;
    constexpr int kMaxBatchJobs = 8;
    constexpr int kMaxOctaves = 16;
    constexpr std::size_t kOutputCapacityElements = 1u << 17; // 1 MB of doubles
    constexpr std::size_t kParamCapacityDoubles = kMaxBatchJobs * kMaxOctaves * kOctaveParamCount;
    constexpr std::size_t kMaxPermutationEntries = 16;

    const char *kKernelSource = R"CLC(
#pragma OPENCL FP_CONTRACT OFF

inline double pc_fade(double t)
{
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

inline double pc_lerp(double t, double a, double b)
{
    return a + t * (b - a);
}

inline int pc_floor_int(double value)
{
    return (int)floor(value);
}

// NoiseGeneratorPerlin::getBlockMetadata in the double build. The conditional
// multiplications preserve the same signed-zero behaviour as the CPU form.
inline double pc_grad2(int hash, double x, double z)
{
    const int j = hash & 0xf;
    const double d2 = (j >= 8 ? 0.0 : 1.0) * x;
    const double d3 = j >= 4 ? (((j != 12) && (j != 14)) ? z : x) : 0.0;
    return ((j & 1) != 0 ? -d2 : d2) + ((j & 2) != 0 ? -d3 : d3);
}

inline double pc_grad3(int hash, double x, double y, double z)
{
    const int j = hash & 0xf;
    const double d3 = j >= 8 ? y : x;
    const double d4 = j >= 4 ? (((j != 12) && (j != 14)) ? z : x) : y;
    return ((j & 1) != 0 ? -d3 : d3) + ((j & 2) != 0 ? -d4 : d4);
}

__kernel void pc_perlin_octaves(
    __global const int *permutations,
    __global const double *params,
    const int paramBase,
    const int sizeX,
    const int sizeY,
    const int sizeZ,
    const int firstOctave,
    const int octaveCount,
    __global double *output,
    const int outputBase)
{
    // One work-item per output sample. The CPU sampler loops X, Z, then Y and
    // keeps a small Y-cell cache, but every sample only depends on its own
    // coordinate; spreading the Y loop across work-items keeps the same
    // per-sample operand order while giving the device useful parallelism.
    const int element = (int)get_global_id(0);
    if (element >= sizeX * sizeY * sizeZ)
        return;

    const int y = element % sizeY;
    const int column = element / sizeY;
    const int z = column % sizeZ;
    const int x = column / sizeZ;
    double result = 0.0;

    if (sizeY == 1)
    {
        // NoiseGeneratorPerlin::getCanSpawnHere's j == 1 branch.
        for (int o = 0; o < octaveCount; ++o)
        {
            __global const int *p = permutations + (firstOctave + o) * 512;
            const int pb = paramBase + o * 10;
            const double baseX = params[pb + 0];
            const double baseZ = params[pb + 2];
            const double offsetX = params[pb + 3];
            const double offsetZ = params[pb + 5];
            const double stepX = params[pb + 6];
            const double stepZ = params[pb + 8];
            const double inverseAmplitude = params[pb + 9];

            const double d14 = baseX + (double)x * stepX + offsetX;
            const int j4 = pc_floor_int(d14);
            const int k4 = j4 & 0xff;
            const double fx = d14 - (double)j4;
            const double d17 = pc_fade(fx);

            const double d19 = baseZ + (double)z * stepZ + offsetZ;
            const int j5 = pc_floor_int(d19);
            const int l5 = j5 & 0xff;
            const double fz = d19 - (double)j5;
            const double d21 = pc_fade(fz);

            const int l = p[k4] + 0;
            const int j1 = p[l] + l5;
            const int k1 = p[k4 + 1] + 0;
            const int l1 = p[k1] + l5;
            const double d9 = pc_lerp(d17, pc_grad2(p[j1], fx, fz),
                                      pc_grad3(p[l1], fx - 1.0, 0.0, fz));
            const double d11 = pc_lerp(d17, pc_grad3(p[j1 + 1], fx, 0.0, fz - 1.0),
                                       pc_grad3(p[l1 + 1], fx - 1.0, 0.0, fz - 1.0));
            result += pc_lerp(d21, d9, d11) * inverseAmplitude;
        }
    }
    else
    {
        // NoiseGeneratorPerlin::getCanSpawnHere's general 3D branch. The CPU
        // caches the four Y-cell corners between samples of the same cell;
        // recomputing them here yields bit-identical values and avoids a
        // serial Y loop.
        for (int o = 0; o < octaveCount; ++o)
        {
            __global const int *p = permutations + (firstOctave + o) * 512;
            const int pb = paramBase + o * 10;
            const double baseX = params[pb + 0];
            const double baseY = params[pb + 1];
            const double baseZ = params[pb + 2];
            const double offsetX = params[pb + 3];
            const double offsetY = params[pb + 4];
            const double offsetZ = params[pb + 5];
            const double stepX = params[pb + 6];
            const double stepY = params[pb + 7];
            const double stepZ = params[pb + 8];
            const double inverseAmplitude = params[pb + 9];

            const double d20 = baseX + (double)x * stepX + offsetX;
            const int k5 = pc_floor_int(d20);
            const int i6 = k5 & 0xff;
            const double fx = d20 - (double)k5;
            const double d22 = pc_fade(fx);

            const double d24 = baseZ + (double)z * stepZ + offsetZ;
            const int k6 = pc_floor_int(d24);
            const int l6 = k6 & 0xff;
            const double fz = d24 - (double)k6;
            const double d25 = pc_fade(fz);

            const double d26 = baseY + (double)y * stepY + offsetY;
            const int j7 = pc_floor_int(d26);
            const int k7 = j7 & 0xff;
            const double fy = d26 - (double)j7;
            const double d27 = pc_fade(fy);

            const int j2 = p[i6] + k7;
            const int k2 = p[j2] + l6;
            const int l2 = p[j2 + 1] + l6;
            const int i3 = p[i6 + 1] + k7;
            const int k3 = p[i3] + l6;
            const int l3 = p[i3 + 1] + l6;
            const double d13 = pc_lerp(d22, pc_grad3(p[k2], fx, fy, fz),
                                       pc_grad3(p[k3], fx - 1.0, fy, fz));
            const double d15 = pc_lerp(d22, pc_grad3(p[l2], fx, fy - 1.0, fz),
                                       pc_grad3(p[l3], fx - 1.0, fy - 1.0, fz));
            const double d16 = pc_lerp(d22, pc_grad3(p[k2 + 1], fx, fy, fz - 1.0),
                                       pc_grad3(p[k3 + 1], fx - 1.0, fy, fz - 1.0));
            const double d18 = pc_lerp(d22, pc_grad3(p[l2 + 1], fx, fy - 1.0, fz - 1.0),
                                       pc_grad3(p[l3 + 1], fx - 1.0, fy - 1.0, fz - 1.0));

            const double value = pc_lerp(d25, pc_lerp(d27, d13, d15),
                                          pc_lerp(d27, d16, d18));
            result += value * inverseAmplitude;
        }
    }

    output[outputBase + element] = result;
}
)CLC";

    // ------------------------------------------------------------------
    // Runtime state
    // ------------------------------------------------------------------
    static PC_OPENCL_LIB_HANDLE s_library = nullptr;
    static OpenClApi s_api;
    static bool s_checked = false;
    static bool s_available = false;
    static bool s_initialized = false;
    static bool s_fp64 = false;
    static bool s_integrated = false;
    static std::atomic<bool> s_noiseEnabled{true};
    static bool s_noiseSelfTestPassed = false;
    static std::atomic<bool> s_noiseVerified{false};
    static bool s_verifyEveryBatch = false;

    static cl_platform_id s_platform = nullptr;
    static cl_device_id s_device = nullptr;
    static cl_context s_context = nullptr;
    static cl_command_queue s_queue = nullptr;
    static cl_program s_program = nullptr;
    static cl_kernel s_kernel = nullptr;

    static char s_platformName[256] = "Unknown OpenCL platform";
    static char s_deviceName[256] = "Unknown OpenCL device";
    static char s_driverVersion[256] = "Unknown OpenCL driver";
    static int s_computeUnits = 0;

    static cl_mem s_paramsBuffer = nullptr;
    static cl_mem s_outputBuffer = nullptr;

    struct PermutationCacheEntry
    {
        const void *key = nullptr;
        std::uint64_t hash = 0;
        int octaves = 0;
        cl_mem buffer = nullptr;
    };

    static std::vector<PermutationCacheEntry> s_permutationCache;

    struct BatchJob
    {
        double *output = nullptr;
        int outputOffset = 0;
        int elements = 0;
    };

    struct BatchState
    {
        bool active = false;
        bool failed = false;
        int jobCount = 0;
        int totalElements = 0;
        BatchJob jobs[kMaxBatchJobs];
    };

    static BatchState s_batch;
    static std::mutex s_batchMutex;
    static std::atomic<bool> s_batchLocked{false};
    static std::thread::id s_batchOwner;
    static std::vector<double> s_readback;
    static std::vector<double> s_paramScratch;

    // ------------------------------------------------------------------
    // Small helpers
    // ------------------------------------------------------------------
    static bool envFlag(const char *name, bool defaultValue)
    {
        const char *value = std::getenv(name);
        if (value == nullptr || *value == '\0')
            return defaultValue;
        return !(value[0] == '0' || value[0] == 'n' || value[0] == 'N' ||
                 value[0] == 'f' || value[0] == 'F');
    }

    enum class NoiseMode
    {
        Auto,
        On,
        Off
    };

    static NoiseMode noiseModeFromEnv()
    {
        const char *value = std::getenv("OPTICRAFT_OPENCL_NOISE");
        if (value == nullptr || *value == '\0')
            return NoiseMode::Auto;
        if (value[0] == '0' || value[0] == 'n' || value[0] == 'N' ||
            value[0] == 'f' || value[0] == 'F')
            return NoiseMode::Off;
        if (value[0] == 'a' || value[0] == 'A')
            return NoiseMode::Auto;
        return NoiseMode::On;
    }

    static bool queryString(cl_device_id device, cl_device_info info, char *out, std::size_t capacity)
    {
        if (out == nullptr || capacity == 0 || s_api.clGetDeviceInfo == nullptr)
            return false;
        out[0] = '\0';
        std::size_t size = 0;
        if (s_api.clGetDeviceInfo(device, info, 0, nullptr, &size) != CL_SUCCESS || size == 0)
            return false;
        std::vector<char> buffer(size + 1, '\0');
        if (s_api.clGetDeviceInfo(device, info, size, buffer.data(), &size) != CL_SUCCESS)
            return false;
        const std::size_t copy = std::min(capacity - 1, size);
        std::memcpy(out, buffer.data(), copy);
        out[copy] = '\0';
        return true;
    }

    static bool queryPlatformString(cl_platform_id platform, cl_platform_info info, char *out, std::size_t capacity)
    {
        if (out == nullptr || capacity == 0 || s_api.clGetPlatformInfo == nullptr)
            return false;
        out[0] = '\0';
        std::size_t size = 0;
        if (s_api.clGetPlatformInfo(platform, info, 0, nullptr, &size) != CL_SUCCESS || size == 0)
            return false;
        std::vector<char> buffer(size + 1, '\0');
        if (s_api.clGetPlatformInfo(platform, info, size, buffer.data(), &size) != CL_SUCCESS)
            return false;
        const std::size_t copy = std::min(capacity - 1, size);
        std::memcpy(out, buffer.data(), copy);
        out[copy] = '\0';
        return true;
    }

    static std::string deviceExtensionString(cl_device_id device)
    {
        std::size_t size = 0;
        if (s_api.clGetDeviceInfo == nullptr ||
            s_api.clGetDeviceInfo(device, CL_DEVICE_EXTENSIONS, 0, nullptr, &size) != CL_SUCCESS ||
            size == 0)
            return std::string();
        std::vector<char> buffer(size + 1, '\0');
        if (s_api.clGetDeviceInfo(device, CL_DEVICE_EXTENSIONS, size, buffer.data(), &size) != CL_SUCCESS)
            return std::string();
        return std::string(buffer.data());
    }

    static bool deviceSupportsFp64(cl_device_id device)
    {
        cl_ulong config = 0;
        if (s_api.clGetDeviceInfo != nullptr &&
            s_api.clGetDeviceInfo(device, CL_DEVICE_DOUBLE_FP_CONFIG, sizeof(config), &config, nullptr) == CL_SUCCESS &&
            config != 0)
            return true;
        const std::string extensions = deviceExtensionString(device);
        return extensions.find("cl_khr_fp64") != std::string::npos;
    }

    static bool loadRuntime()
    {
        if (s_library != nullptr)
            return true;

#if defined(__APPLE__)
        s_library = PC_OPENCL_LOAD_LIB("/System/Library/Frameworks/OpenCL.framework/OpenCL");
#elif defined(_WIN32)
        s_library = PC_OPENCL_LOAD_LIB("OpenCL.dll");
#else
        s_library = PC_OPENCL_LOAD_LIB("libOpenCL.so.1");
        if (s_library == nullptr)
            s_library = PC_OPENCL_LOAD_LIB("libOpenCL.so");
#endif

        if (s_library == nullptr)
            return false;

        s_api.clGetPlatformIDs = reinterpret_cast<PFN_clGetPlatformIDs>(
            PC_OPENCL_GET_PROC(s_library, "clGetPlatformIDs"));
        s_api.clGetPlatformInfo = reinterpret_cast<PFN_clGetPlatformInfo>(
            PC_OPENCL_GET_PROC(s_library, "clGetPlatformInfo"));
        s_api.clGetDeviceIDs = reinterpret_cast<PFN_clGetDeviceIDs>(
            PC_OPENCL_GET_PROC(s_library, "clGetDeviceIDs"));
        s_api.clGetDeviceInfo = reinterpret_cast<PFN_clGetDeviceInfo>(
            PC_OPENCL_GET_PROC(s_library, "clGetDeviceInfo"));
        s_api.clCreateContext = reinterpret_cast<PFN_clCreateContext>(
            PC_OPENCL_GET_PROC(s_library, "clCreateContext"));
        s_api.clReleaseContext = reinterpret_cast<PFN_clReleaseContext>(
            PC_OPENCL_GET_PROC(s_library, "clReleaseContext"));
        s_api.clCreateCommandQueue = reinterpret_cast<PFN_clCreateCommandQueue>(
            PC_OPENCL_GET_PROC(s_library, "clCreateCommandQueue"));
        s_api.clCreateCommandQueueWithProperties = reinterpret_cast<PFN_clCreateCommandQueueWithProperties>(
            PC_OPENCL_GET_PROC(s_library, "clCreateCommandQueueWithProperties"));
        s_api.clReleaseCommandQueue = reinterpret_cast<PFN_clReleaseCommandQueue>(
            PC_OPENCL_GET_PROC(s_library, "clReleaseCommandQueue"));
        s_api.clCreateProgramWithSource = reinterpret_cast<PFN_clCreateProgramWithSource>(
            PC_OPENCL_GET_PROC(s_library, "clCreateProgramWithSource"));
        s_api.clBuildProgram = reinterpret_cast<PFN_clBuildProgram>(
            PC_OPENCL_GET_PROC(s_library, "clBuildProgram"));
        s_api.clGetProgramBuildInfo = reinterpret_cast<PFN_clGetProgramBuildInfo>(
            PC_OPENCL_GET_PROC(s_library, "clGetProgramBuildInfo"));
        s_api.clReleaseProgram = reinterpret_cast<PFN_clReleaseProgram>(
            PC_OPENCL_GET_PROC(s_library, "clReleaseProgram"));
        s_api.clCreateKernel = reinterpret_cast<PFN_clCreateKernel>(
            PC_OPENCL_GET_PROC(s_library, "clCreateKernel"));
        s_api.clReleaseKernel = reinterpret_cast<PFN_clReleaseKernel>(
            PC_OPENCL_GET_PROC(s_library, "clReleaseKernel"));
        s_api.clSetKernelArg = reinterpret_cast<PFN_clSetKernelArg>(
            PC_OPENCL_GET_PROC(s_library, "clSetKernelArg"));
        s_api.clCreateBuffer = reinterpret_cast<PFN_clCreateBuffer>(
            PC_OPENCL_GET_PROC(s_library, "clCreateBuffer"));
        s_api.clReleaseMemObject = reinterpret_cast<PFN_clReleaseMemObject>(
            PC_OPENCL_GET_PROC(s_library, "clReleaseMemObject"));
        s_api.clEnqueueWriteBuffer = reinterpret_cast<PFN_clEnqueueWriteBuffer>(
            PC_OPENCL_GET_PROC(s_library, "clEnqueueWriteBuffer"));
        s_api.clEnqueueReadBuffer = reinterpret_cast<PFN_clEnqueueReadBuffer>(
            PC_OPENCL_GET_PROC(s_library, "clEnqueueReadBuffer"));
        s_api.clEnqueueNDRangeKernel = reinterpret_cast<PFN_clEnqueueNDRangeKernel>(
            PC_OPENCL_GET_PROC(s_library, "clEnqueueNDRangeKernel"));
        s_api.clFinish = reinterpret_cast<PFN_clFinish>(
            PC_OPENCL_GET_PROC(s_library, "clFinish"));
        s_api.clFlush = reinterpret_cast<PFN_clFlush>(
            PC_OPENCL_GET_PROC(s_library, "clFlush"));

        const bool required =
            s_api.clGetPlatformIDs && s_api.clGetDeviceIDs && s_api.clGetDeviceInfo &&
            s_api.clCreateContext && s_api.clCreateCommandQueue && s_api.clCreateProgramWithSource &&
            s_api.clBuildProgram && s_api.clCreateKernel && s_api.clSetKernelArg &&
            s_api.clCreateBuffer && s_api.clEnqueueWriteBuffer && s_api.clEnqueueReadBuffer &&
            s_api.clEnqueueNDRangeKernel && s_api.clFinish;

        if (!required)
        {
            PC_OPENCL_CLOSE_LIB(s_library);
            s_library = nullptr;
            s_api = OpenClApi{};
            return false;
        }
        return true;
    }

    static int scoreDevice(cl_device_id device, bool fp64, cl_uint computeUnits, cl_ulong globalMemory)
    {
        (void)device;
        int score = fp64 ? 1000000 : 0;
        score += static_cast<int>(std::min<cl_uint>(computeUnits, 4096)) * 100;
        score += static_cast<int>(std::min<cl_ulong>(globalMemory / (256ULL * 1024ULL * 1024ULL), 2000));
        return score;
    }

    struct DeviceCandidate
    {
        cl_platform_id platform = nullptr;
        cl_device_id device = nullptr;
        bool fp64 = false;
        bool integrated = false;
        cl_uint computeUnits = 0;
        cl_ulong globalMemory = 0;
        int score = 0;
        char name[256] = {};
        char driver[256] = {};
        char platformName[256] = {};
    };

    static bool selectDevice(DeviceCandidate &best)
    {
        cl_uint platformCount = 0;
        if (s_api.clGetPlatformIDs(0, nullptr, &platformCount) != CL_SUCCESS || platformCount == 0)
            return false;

        std::vector<cl_platform_id> platforms(platformCount, nullptr);
        if (s_api.clGetPlatformIDs(platformCount, platforms.data(), &platformCount) != CL_SUCCESS)
            return false;

        bool found = false;
        for (cl_uint p = 0; p < platformCount; ++p)
        {
            cl_uint deviceCount = 0;
            const cl_int countResult = s_api.clGetDeviceIDs(platforms[p], CL_DEVICE_TYPE_GPU, 0, nullptr, &deviceCount);
            if (countResult != CL_SUCCESS || deviceCount == 0)
                continue;

            std::vector<cl_device_id> devices(deviceCount, nullptr);
            if (s_api.clGetDeviceIDs(platforms[p], CL_DEVICE_TYPE_GPU, deviceCount, devices.data(), &deviceCount) != CL_SUCCESS)
                continue;

            char platformName[256] = {};
            queryPlatformString(platforms[p], CL_PLATFORM_NAME, platformName, sizeof(platformName));

            for (cl_uint d = 0; d < deviceCount; ++d)
            {
                const cl_device_id device = devices[d];
                DeviceCandidate candidate;
                candidate.platform = platforms[p];
                candidate.device = device;
                candidate.fp64 = deviceSupportsFp64(device);
                queryString(device, CL_DEVICE_NAME, candidate.name, sizeof(candidate.name));
                queryString(device, CL_DRIVER_VERSION, candidate.driver, sizeof(candidate.driver));
                std::memcpy(candidate.platformName, platformName, sizeof(candidate.platformName));

                cl_device_type type = 0;
                s_api.clGetDeviceInfo(device, CL_DEVICE_TYPE_INFO, sizeof(type), &type, nullptr);
                if ((type & CL_DEVICE_TYPE_GPU) == 0)
                    continue;

                s_api.clGetDeviceInfo(device, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(candidate.computeUnits),
                                      &candidate.computeUnits, nullptr);
                s_api.clGetDeviceInfo(device, CL_DEVICE_GLOBAL_MEM_SIZE, sizeof(candidate.globalMemory),
                                      &candidate.globalMemory, nullptr);

                cl_uint unified = 0;
                if (s_api.clGetDeviceInfo(device, CL_DEVICE_HOST_UNIFIED_MEMORY, sizeof(unified), &unified,
                                          nullptr) == CL_SUCCESS && unified != 0)
                    candidate.integrated = true;

                candidate.score = scoreDevice(device, candidate.fp64, candidate.computeUnits,
                                              candidate.globalMemory);
                if (!candidate.integrated)
                    candidate.score += 5000;

                if (!found || candidate.score > best.score)
                {
                    best = candidate;
                    found = true;
                }
            }
        }
        return found;
    }

    static bool buildKernel(const char *options)
    {
        if (s_api.clReleaseKernel && s_kernel != nullptr)
        {
            s_api.clReleaseKernel(s_kernel);
            s_kernel = nullptr;
        }
        if (s_api.clReleaseProgram && s_program != nullptr)
        {
            s_api.clReleaseProgram(s_program);
            s_program = nullptr;
        }

        const char *source = kKernelSource;
        cl_int error = CL_SUCCESS;
        s_program = s_api.clCreateProgramWithSource(s_context, 1, &source, nullptr, &error);
        if (s_program == nullptr || error != CL_SUCCESS)
        {
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: clCreateProgramWithSource failed (%d)\n", (int)error);
            return false;
        }

        error = s_api.clBuildProgram(s_program, 1, &s_device, options, nullptr, nullptr);
        if (error != CL_SUCCESS)
        {
            if (s_api.clGetProgramBuildInfo != nullptr)
            {
                std::size_t logSize = 0;
                if (s_api.clGetProgramBuildInfo(s_program, s_device, CL_PROGRAM_BUILD_LOG, 0, nullptr,
                                                &logSize) == CL_SUCCESS && logSize > 1)
                {
                    std::string log(logSize, '\0');
                    if (s_api.clGetProgramBuildInfo(s_program, s_device, CL_PROGRAM_BUILD_LOG, log.size(),
                                                    &log[0], &logSize) == CL_SUCCESS)
                    {
                        MC_LOG_WARN("opencl", "PcOpenClAccelerator: kernel build failed (%d):\n%s\n",
                                    (int)error, log.c_str());
                    }
                }
            }
            if (s_api.clReleaseProgram)
                s_api.clReleaseProgram(s_program);
            s_program = nullptr;
            return false;
        }

        s_kernel = s_api.clCreateKernel(s_program, "pc_perlin_octaves", &error);
        if (s_kernel == nullptr || error != CL_SUCCESS)
        {
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: clCreateKernel failed (%d)\n", (int)error);
            if (s_api.clReleaseProgram)
                s_api.clReleaseProgram(s_program);
            s_program = nullptr;
            return false;
        }
        return true;
    }

    // ------------------------------------------------------------------
    // CPU reference, used by the startup self-test and by the benchmark.
    // It intentionally mirrors NoiseGeneratorPerlin's double sampler.
    // ------------------------------------------------------------------
    static double referenceFade(double t)
    {
        return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    }

    static double referenceLerp(double t, double a, double b)
    {
        return a + t * (b - a);
    }

    static int referenceFloorInt(double value)
    {
        const int truncated = static_cast<int>(value);
        return value < static_cast<double>(truncated) ? truncated - 1 : truncated;
    }

    static double referenceGrad2(int hash, double x, double z)
    {
        const int j = hash & 0xf;
        const double d2 = (j >= 8 ? 0.0 : 1.0) * x;
        const double d3 = j >= 4 ? (((j != 12) && (j != 14)) ? z : x) : 0.0;
        return ((j & 1) != 0 ? -d2 : d2) + ((j & 2) != 0 ? -d3 : d3);
    }

    static double referenceGrad3(int hash, double x, double y, double z)
    {
        const int j = hash & 0xf;
        const double d3 = j >= 8 ? y : x;
        const double d4 = j >= 4 ? (((j != 12) && (j != 14)) ? z : x) : y;
        return ((j & 1) != 0 ? -d3 : d3) + ((j & 2) != 0 ? -d4 : d4);
    }

    static void referenceNoise(const PcOpenClNoiseRequest &request, std::vector<double> &output)
    {
        const std::size_t elements = static_cast<std::size_t>(request.sizeX) *
                                     static_cast<std::size_t>(request.sizeY) *
                                     static_cast<std::size_t>(request.sizeZ);
        output.assign(elements, 0.0);

        for (int x = 0; x < request.sizeX; ++x)
        {
            for (int z = 0; z < request.sizeZ; ++z)
            {
                const std::size_t columnBase = (static_cast<std::size_t>(x) * request.sizeZ + z) *
                                               static_cast<std::size_t>(request.sizeY);
                for (int o = 0; o < request.octaveCount; ++o)
                {
                    const PcOpenClNoiseOctave &octave = request.octaves[o];
                    const std::int32_t *p = request.permutations +
                        static_cast<std::size_t>(request.firstOctave + o) * kPermutationTableSize;

                    const double baseX = octave.baseX;
                    const double baseY = octave.baseY;
                    const double baseZ = octave.baseZ;
                    const double offsetX = octave.offsetX;
                    const double offsetY = octave.offsetY;
                    const double offsetZ = octave.offsetZ;
                    const double stepX = octave.stepX;
                    const double stepY = octave.stepY;
                    const double stepZ = octave.stepZ;
                    const double inverseAmplitude = octave.inverseAmplitude;

                    if (request.sizeY == 1)
                    {
                        const double d14 = baseX + static_cast<double>(x) * stepX + offsetX;
                        const int j4 = referenceFloorInt(d14);
                        const int k4 = j4 & 0xff;
                        const double fx = d14 - static_cast<double>(j4);
                        const double d17 = referenceFade(fx);

                        const double d19 = baseZ + static_cast<double>(z) * stepZ + offsetZ;
                        const int j5 = referenceFloorInt(d19);
                        const int l5 = j5 & 0xff;
                        const double fz = d19 - static_cast<double>(j5);
                        const double d21 = referenceFade(fz);

                        const int l = p[k4] + 0;
                        const int j1 = p[l] + l5;
                        const int k1 = p[k4 + 1] + 0;
                        const int l1 = p[k1] + l5;
                        const double d9 = referenceLerp(d17, referenceGrad2(p[j1], fx, fz),
                                                        referenceGrad3(p[l1], fx - 1.0, 0.0, fz));
                        const double d11 = referenceLerp(d17, referenceGrad3(p[j1 + 1], fx, 0.0, fz - 1.0),
                                                         referenceGrad3(p[l1 + 1], fx - 1.0, 0.0, fz - 1.0));
                        output[columnBase] += referenceLerp(d21, d9, d11) * inverseAmplitude;
                        continue;
                    }

                    const double d20 = baseX + static_cast<double>(x) * stepX + offsetX;
                    const int k5 = referenceFloorInt(d20);
                    const int i6 = k5 & 0xff;
                    const double fx = d20 - static_cast<double>(k5);
                    const double d22 = referenceFade(fx);

                    const double d24 = baseZ + static_cast<double>(z) * stepZ + offsetZ;
                    const int k6 = referenceFloorInt(d24);
                    const int l6 = k6 & 0xff;
                    const double fz = d24 - static_cast<double>(k6);
                    const double d25 = referenceFade(fz);

                    int i2 = -1;
                    double d13 = 0.0;
                    double d15 = 0.0;
                    double d16 = 0.0;
                    double d18 = 0.0;

                    for (int i7 = 0; i7 < request.sizeY; ++i7)
                    {
                        const double d26 = baseY + static_cast<double>(i7) * stepY + offsetY;
                        const int j7 = referenceFloorInt(d26);
                        const int k7 = j7 & 0xff;
                        const double fy = d26 - static_cast<double>(j7);
                        const double d27 = referenceFade(fy);

                        if (i7 == 0 || k7 != i2)
                        {
                            i2 = k7;
                            const int j2 = p[i6] + k7;
                            const int k2 = p[j2] + l6;
                            const int l2 = p[j2 + 1] + l6;
                            const int i3 = p[i6 + 1] + k7;
                            const int k3 = p[i3] + l6;
                            const int l3 = p[i3 + 1] + l6;
                            d13 = referenceLerp(d22, referenceGrad3(p[k2], fx, fy, fz),
                                                referenceGrad3(p[k3], fx - 1.0, fy, fz));
                            d15 = referenceLerp(d22, referenceGrad3(p[l2], fx, fy - 1.0, fz),
                                                referenceGrad3(p[l3], fx - 1.0, fy - 1.0, fz));
                            d16 = referenceLerp(d22, referenceGrad3(p[k2 + 1], fx, fy, fz - 1.0),
                                                referenceGrad3(p[k3 + 1], fx - 1.0, fy, fz - 1.0));
                            d18 = referenceLerp(d22, referenceGrad3(p[l2 + 1], fx, fy - 1.0, fz - 1.0),
                                                referenceGrad3(p[l3 + 1], fx - 1.0, fy - 1.0, fz - 1.0));
                        }

                        const double value = referenceLerp(d25, referenceLerp(d27, d13, d15),
                                                           referenceLerp(d27, d16, d18));
                        output[columnBase + static_cast<std::size_t>(i7)] += value * inverseAmplitude;
                    }
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // Device buffers and batch execution
    // ------------------------------------------------------------------
    static bool ensureBuffers()
    {
        if (s_api.clCreateBuffer == nullptr)
            return false;

        if (s_paramsBuffer == nullptr)
        {
            cl_int error = CL_SUCCESS;
            s_paramsBuffer = s_api.clCreateBuffer(s_context, CL_MEM_READ_ONLY,
                                                  kParamCapacityDoubles * sizeof(double), nullptr, &error);
            if (s_paramsBuffer == nullptr || error != CL_SUCCESS)
            {
                MC_LOG_WARN("opencl", "PcOpenClAccelerator: parameter buffer allocation failed (%d)\n", (int)error);
                return false;
            }
        }

        if (s_outputBuffer == nullptr)
        {
            cl_int error = CL_SUCCESS;
            s_outputBuffer = s_api.clCreateBuffer(s_context, CL_MEM_WRITE_ONLY,
                                                  kOutputCapacityElements * sizeof(double), nullptr, &error);
            if (s_outputBuffer == nullptr || error != CL_SUCCESS)
            {
                MC_LOG_WARN("opencl", "PcOpenClAccelerator: output buffer allocation failed (%d)\n", (int)error);
                return false;
            }
        }

        return true;
    }

    static cl_mem permutationBufferFor(const PcOpenClNoiseRequest &request)
    {
        if (request.permutations == nullptr || request.permutationOctaves <= 0)
            return nullptr;

        PermutationCacheEntry *entry = nullptr;
        for (PermutationCacheEntry &candidate : s_permutationCache)
        {
            if (candidate.key == request.permutations)
            {
                entry = &candidate;
                break;
            }
        }

        if (entry == nullptr)
        {
            if (s_permutationCache.size() >= kMaxPermutationEntries)
            {
                PermutationCacheEntry &victim = s_permutationCache.front();
                if (victim.buffer != nullptr && s_api.clReleaseMemObject != nullptr)
                    s_api.clReleaseMemObject(victim.buffer);
                s_permutationCache.erase(s_permutationCache.begin());
            }
            s_permutationCache.push_back(PermutationCacheEntry{});
            entry = &s_permutationCache.back();
            entry->key = request.permutations;
        }

        if (entry->buffer != nullptr && entry->hash == request.permutationHash &&
            entry->octaves >= request.permutationOctaves)
            return entry->buffer;

        if (entry->buffer != nullptr && s_api.clReleaseMemObject != nullptr)
        {
            s_api.clReleaseMemObject(entry->buffer);
            entry->buffer = nullptr;
        }

        const std::size_t bytes = static_cast<std::size_t>(request.permutationOctaves) *
                                  kPermutationTableSize * sizeof(std::int32_t);
        cl_int error = CL_SUCCESS;
        entry->buffer = s_api.clCreateBuffer(s_context, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                                             bytes, const_cast<std::int32_t *>(request.permutations), &error);
        if (entry->buffer == nullptr || error != CL_SUCCESS)
        {
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: permutation upload failed (%d)\n", (int)error);
            entry->buffer = nullptr;
            return nullptr;
        }
        entry->hash = request.permutationHash;
        entry->octaves = request.permutationOctaves;
        return entry->buffer;
    }

    static bool enqueueNoise(const PcOpenClNoiseRequest &request)
    {
        if (!s_batch.active || s_batch.failed)
            return false;
        if (request.sizeX <= 0 || request.sizeY <= 0 || request.sizeZ <= 0 ||
            request.octaveCount <= 0 || request.octaveCount > kMaxOctaves ||
            request.firstOctave < 0 || request.octaves == nullptr || request.output == nullptr)
            return false;

        const std::size_t elements = static_cast<std::size_t>(request.sizeX) *
                                     static_cast<std::size_t>(request.sizeY) *
                                     static_cast<std::size_t>(request.sizeZ);
        if (elements == 0 || elements > kOutputCapacityElements ||
            s_batch.totalElements + elements > kOutputCapacityElements ||
            s_batch.jobCount >= kMaxBatchJobs)
            return false;

        cl_mem permutations = permutationBufferFor(request);
        if (permutations == nullptr)
            return false;

        if (!ensureBuffers())
            return false;

        const int jobIndex = s_batch.jobCount;
        const int paramBase = jobIndex * kMaxOctaves * static_cast<int>(kOctaveParamCount);
        const std::size_t paramDoubles = static_cast<std::size_t>(request.octaveCount) * kOctaveParamCount;
        std::vector<double> &params = s_paramScratch;
        double *paramRows = params.data() + static_cast<std::size_t>(paramBase);
        for (int o = 0; o < request.octaveCount; ++o)
        {
            const PcOpenClNoiseOctave &octave = request.octaves[o];
            double *row = paramRows + static_cast<std::size_t>(o) * kOctaveParamCount;
            row[0] = octave.baseX;
            row[1] = octave.baseY;
            row[2] = octave.baseZ;
            row[3] = octave.offsetX;
            row[4] = octave.offsetY;
            row[5] = octave.offsetZ;
            row[6] = octave.stepX;
            row[7] = octave.stepY;
            row[8] = octave.stepZ;
            row[9] = octave.inverseAmplitude;
        }

        // Non-blocking: a blocking write would wait for the earlier kernels in
        // the in-order queue and serialize the whole batch. The staging vector
        // stays alive (and untouched) until finishBatchInternal().
        cl_int error = s_api.clEnqueueWriteBuffer(
            s_queue, s_paramsBuffer, CL_FALSE,
            static_cast<std::size_t>(paramBase) * sizeof(double),
            paramDoubles * sizeof(double), paramRows, 0, nullptr, nullptr);
        if (error != CL_SUCCESS)
        {
            s_batch.failed = true;
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: parameter upload failed (%d)\n", (int)error);
            return false;
        }

        const int outputOffset = s_batch.totalElements;
        const int intElements = static_cast<int>(elements);
        const int firstOctave = request.firstOctave;
        const int octaveCount = request.octaveCount;

        error = s_api.clSetKernelArg(s_kernel, 0, sizeof(cl_mem), &permutations);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 1, sizeof(cl_mem), &s_paramsBuffer);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 2, sizeof(cl_int), &paramBase);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 3, sizeof(cl_int), &request.sizeX);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 4, sizeof(cl_int), &request.sizeY);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 5, sizeof(cl_int), &request.sizeZ);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 6, sizeof(cl_int), &firstOctave);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 7, sizeof(cl_int), &octaveCount);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 8, sizeof(cl_mem), &s_outputBuffer);
        if (error == CL_SUCCESS)
            error = s_api.clSetKernelArg(s_kernel, 9, sizeof(cl_int), &outputOffset);
        if (error != CL_SUCCESS)
        {
            s_batch.failed = true;
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: kernel argument setup failed (%d)\n", (int)error);
            return false;
        }

        const std::size_t globalSize = static_cast<std::size_t>(elements);
        error = s_api.clEnqueueNDRangeKernel(s_queue, s_kernel, 1, nullptr, &globalSize, nullptr, 0, nullptr, nullptr);
        if (error != CL_SUCCESS)
        {
            s_batch.failed = true;
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: kernel enqueue failed (%d)\n", (int)error);
            return false;
        }

        if (s_api.clFlush != nullptr)
            s_api.clFlush(s_queue);

        BatchJob &job = s_batch.jobs[jobIndex];
        job.output = request.output;
        job.outputOffset = outputOffset;
        job.elements = intElements;
        s_batch.totalElements += intElements;
        ++s_batch.jobCount;
        return true;
    }

    static bool beginBatchInternal()
    {
        if (!s_initialized || s_kernel == nullptr || s_queue == nullptr)
            return false;
        if (s_batch.active)
            return false;
        s_batch = BatchState{};
        s_batch.active = true;
        // Stable host staging for non-blocking parameter uploads. Resize only
        // while no upload can be in flight.
        s_paramScratch.assign(kParamCapacityDoubles, 0.0);
        return true;
    }

    static bool finishBatchInternal()
    {
        if (!s_batch.active)
            return false;

        bool ok = !s_batch.failed && s_batch.jobCount > 0;
        if (ok)
        {
            const std::size_t total = static_cast<std::size_t>(s_batch.totalElements);
            if (total == 0 || total > kOutputCapacityElements)
                ok = false;
            else
            {
                s_readback.resize(total);
                const cl_int error = s_api.clEnqueueReadBuffer(
                    s_queue, s_outputBuffer, CL_TRUE, 0, total * sizeof(double),
                    s_readback.data(), 0, nullptr, nullptr);
                if (error != CL_SUCCESS)
                {
                    MC_LOG_WARN("opencl", "PcOpenClAccelerator: result readback failed (%d)\n", (int)error);
                    ok = false;
                }
            }

            if (ok)
            {
                for (int i = 0; i < s_batch.jobCount; ++i)
                {
                    const BatchJob &job = s_batch.jobs[i];
                    if (job.output == nullptr || job.elements <= 0)
                        continue;
                    std::memcpy(job.output, s_readback.data() + job.outputOffset,
                                static_cast<std::size_t>(job.elements) * sizeof(double));
                }
            }
        }

        if (s_api.clFinish != nullptr)
            s_api.clFinish(s_queue);

        s_batch = BatchState{};
        return ok;
    }

    static void cancelBatchInternal()
    {
        if (s_batch.active && s_api.clFinish != nullptr && s_queue != nullptr)
            s_api.clFinish(s_queue);
        s_batch = BatchState{};
    }

    // ------------------------------------------------------------------
    // Startup self-test and optional benchmark
    // ------------------------------------------------------------------
    static void fillTestPermutations(std::vector<std::int32_t> &table, int octaves,
                                     std::uint32_t seed = 0x9e3779b9u)
    {
        table.assign(static_cast<std::size_t>(octaves) * kPermutationTableSize, 0);
        std::int32_t base[256];
        for (int i = 0; i < 256; ++i)
            base[i] = i;

        std::uint32_t state = seed;
        for (int i = 255; i > 0; --i)
        {
            state = state * 1664525u + 1013904223u;
            const int j = static_cast<int>(state % static_cast<std::uint32_t>(i + 1));
            std::swap(base[i], base[j]);
        }

        for (int o = 0; o < octaves; ++o)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int rotated = (i + o * 29) & 0xff;
                table[static_cast<std::size_t>(o) * kPermutationTableSize + i] = base[rotated];
            }
        }
    }

    static void fillTestOctaves(std::vector<PcOpenClNoiseOctave> &octaves, int count)
    {
        octaves.assign(static_cast<std::size_t>(count), PcOpenClNoiseOctave{});
        double amplitude = 1.0;
        for (int o = 0; o < count; ++o)
        {
            PcOpenClNoiseOctave &octave = octaves[static_cast<std::size_t>(o)];
            octave.baseX = 1234.567 + static_cast<double>(o) * 0.137;
            octave.baseY = -987.654 + static_cast<double>(o) * 0.211;
            octave.baseZ = 44.25 - static_cast<double>(o) * 0.173;
            octave.offsetX = 51.25;
            octave.offsetY = -77.5;
            octave.offsetZ = 3.75;
            octave.stepX = 0.3125 * amplitude;
            octave.stepY = 4.25 * amplitude;
            octave.stepZ = 0.1875 * amplitude;
            octave.inverseAmplitude = 1.0 / amplitude;
            amplitude *= 0.5;
        }
    }

    static bool runSelfTest()
    {
        std::vector<std::int32_t> permutations;
        std::vector<PcOpenClNoiseOctave> octaves;
        fillTestPermutations(permutations, kMaxOctaves);
        fillTestOctaves(octaves, kMaxOctaves);

        struct Shape { int x, y, z; };
        const Shape shapes[2] = { {5, 17, 5}, {5, 1, 5} };
        std::uint64_t permutationHash = 0xcbf29ce484222325ULL;
        for (std::int32_t value : permutations)
        {
            permutationHash ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(value));
            permutationHash *= 0x100000001b3ULL;
        }

        for (const Shape &shape : shapes)
        {
            PcOpenClNoiseRequest request;
            request.sizeX = shape.x;
            request.sizeY = shape.y;
            request.sizeZ = shape.z;
            request.firstOctave = 0;
            request.octaveCount = kMaxOctaves;
            request.permutations = permutations.data();
            request.permutationOctaves = kMaxOctaves;
            request.permutationHash = permutationHash;
            request.octaves = octaves.data();

            std::vector<double> reference;
            referenceNoise(request, reference);

            std::vector<double> accelerated(reference.size(), 0.0);
            request.output = accelerated.data();

            if (!beginBatchInternal() || !enqueueNoise(request) || !finishBatchInternal())
            {
                cancelBatchInternal();
                return false;
            }

            if (std::memcmp(reference.data(), accelerated.data(),
                            reference.size() * sizeof(double)) != 0)
            {
                return false;
            }
        }
        return true;
    }

    struct NoiseBenchmark
    {
        double cpuUs = 0.0;
        double gpuUs = 0.0;
        bool identical = false;
        bool ran = false;
    };

    // Times the same three-field batch the chunk generator submits (8, 16 and
    // 16 octaves over a 5x17x5 volume), including the readback. The result is
    // used to keep the CPU path on machines where the device round-trip costs
    // more than the noise it replaces.
    static NoiseBenchmark measureNoiseBatch()
    {
        NoiseBenchmark result;

        std::vector<std::int32_t> permutations[3];
        std::vector<PcOpenClNoiseOctave> octaves[3];
        const int octaveCounts[3] = { 8, kMaxOctaves, kMaxOctaves };
        for (int field = 0; field < 3; ++field)
        {
            const std::uint32_t seed = 0x9e3779b9u + static_cast<std::uint32_t>(field) * 0x85ebca6bu;
            fillTestPermutations(permutations[field], octaveCounts[field], seed);
            fillTestOctaves(octaves[field], octaveCounts[field]);
        }

        PcOpenClNoiseRequest requests[3];
        std::vector<double> cpu[3];
        std::vector<double> gpu[3];
        const std::size_t elements = 5u * 17u * 5u;
        for (int field = 0; field < 3; ++field)
        {
            std::uint64_t hash = 0xcbf29ce484222325ULL;
            for (std::int32_t value : permutations[field])
            {
                hash ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(value));
                hash *= 0x100000001b3ULL;
            }

            PcOpenClNoiseRequest &request = requests[field];
            request.sizeX = 5;
            request.sizeY = 17;
            request.sizeZ = 5;
            request.firstOctave = 0;
            request.octaveCount = octaveCounts[field];
            request.permutations = permutations[field].data();
            request.permutationOctaves = octaveCounts[field];
            request.permutationHash = hash;
            request.octaves = octaves[field].data();

            cpu[field].assign(elements, 0.0);
            gpu[field].assign(elements, 0.0);
        }

        // Warm the permutation buffers and the queue before timing.
        for (int field = 0; field < 3; ++field)
        {
            requests[field].output = gpu[field].data();
            referenceNoise(requests[field], cpu[field]);
        }
        if (!beginBatchInternal())
            return result;
        for (int field = 0; field < 3; ++field)
        {
            if (!enqueueNoise(requests[field]))
            {
                cancelBatchInternal();
                return result;
            }
        }
        if (!finishBatchInternal())
        {
            cancelBatchInternal();
            return result;
        }

        constexpr int iterations = 10;
        for (int field = 0; field < 3; ++field)
            requests[field].output = cpu[field].data();
        const auto cpuStart = std::chrono::steady_clock::now();
        for (int iteration = 0; iteration < iterations; ++iteration)
        {
            for (int field = 0; field < 3; ++field)
                referenceNoise(requests[field], cpu[field]);
        }
        const auto cpuEnd = std::chrono::steady_clock::now();

        for (int field = 0; field < 3; ++field)
            requests[field].output = gpu[field].data();
        const auto gpuStart = std::chrono::steady_clock::now();
        bool ok = true;
        for (int iteration = 0; iteration < iterations && ok; ++iteration)
        {
            if (!beginBatchInternal())
            {
                ok = false;
                break;
            }
            for (int field = 0; field < 3; ++field)
            {
                if (!enqueueNoise(requests[field]))
                {
                    ok = false;
                    break;
                }
            }
            if (!ok || !finishBatchInternal())
            {
                cancelBatchInternal();
                ok = false;
            }
        }
        const auto gpuEnd = std::chrono::steady_clock::now();

        result.cpuUs = std::chrono::duration<double, std::micro>(cpuEnd - cpuStart).count() / iterations;
        result.gpuUs = std::chrono::duration<double, std::micro>(gpuEnd - gpuStart).count() / iterations;
        result.identical = ok &&
            std::memcmp(cpu[0].data(), gpu[0].data(), elements * sizeof(double)) == 0 &&
            std::memcmp(cpu[1].data(), gpu[1].data(), elements * sizeof(double)) == 0 &&
            std::memcmp(cpu[2].data(), gpu[2].data(), elements * sizeof(double)) == 0;
        result.ran = true;
        return result;
    }
}

bool PcOpenClAccelerator::initialize()
{
    if (s_initialized)
        return s_available;
    if (s_checked)
        return s_available;
    s_checked = true;

    if (!envFlag("OPTICRAFT_OPENCL", true))
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: disabled by OPTICRAFT_OPENCL\n");
        return false;
    }
    if (!loadRuntime())
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: OpenCL runtime not detected; CPU terrain noise stays active\n");
        return false;
    }

    DeviceCandidate chosen;
    if (!selectDevice(chosen))
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: no OpenCL GPU detected; CPU terrain noise stays active\n");
        PC_OPENCL_CLOSE_LIB(s_library);
        s_library = nullptr;
        s_api = OpenClApi{};
        return false;
    }

    s_platform = chosen.platform;
    s_device = chosen.device;
    s_fp64 = chosen.fp64;
    s_integrated = chosen.integrated;
    s_computeUnits = static_cast<int>(chosen.computeUnits);
    std::snprintf(s_platformName, sizeof(s_platformName), "%s", chosen.platformName);
    std::snprintf(s_deviceName, sizeof(s_deviceName), "%s", chosen.name);
    std::snprintf(s_driverVersion, sizeof(s_driverVersion), "%s", chosen.driver);

    const cl_context_properties properties[] = {
        CL_CONTEXT_PLATFORM, reinterpret_cast<cl_context_properties>(s_platform), 0
    };
    cl_int error = CL_SUCCESS;
    s_context = s_api.clCreateContext(properties, 1, &s_device, nullptr, nullptr, &error);
    if (s_context == nullptr || error != CL_SUCCESS)
    {
        MC_LOG_WARN("opencl", "PcOpenClAccelerator: context creation failed (%d)\n", (int)error);
        PC_OPENCL_CLOSE_LIB(s_library);
        s_library = nullptr;
        s_api = OpenClApi{};
        return false;
    }

    if (s_api.clCreateCommandQueue != nullptr)
        s_queue = s_api.clCreateCommandQueue(s_context, s_device, 0, &error);
    else if (s_api.clCreateCommandQueueWithProperties != nullptr)
        s_queue = s_api.clCreateCommandQueueWithProperties(s_context, s_device, nullptr, &error);
    else
        error = -30;

    if (s_queue == nullptr || error != CL_SUCCESS)
    {
        MC_LOG_WARN("opencl", "PcOpenClAccelerator: command queue creation failed (%d)\n", (int)error);
        if (s_api.clReleaseContext)
            s_api.clReleaseContext(s_context);
        s_context = nullptr;
        PC_OPENCL_CLOSE_LIB(s_library);
        s_library = nullptr;
        s_api = OpenClApi{};
        return false;
    }

    if (!buildKernel(nullptr))
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: retrying kernel build with optimisations disabled\n");
        if (!buildKernel("-cl-opt-disable"))
        {
            MC_LOG_WARN("opencl", "PcOpenClAccelerator: kernel compilation failed; GPU terrain noise unavailable\n");
            if (s_api.clReleaseCommandQueue && s_queue != nullptr)
                s_api.clReleaseCommandQueue(s_queue);
            s_queue = nullptr;
            if (s_api.clReleaseContext && s_context != nullptr)
                s_api.clReleaseContext(s_context);
            s_context = nullptr;
            PC_OPENCL_CLOSE_LIB(s_library);
            s_library = nullptr;
            s_api = OpenClApi{};
            return false;
        }
    }

    s_initialized = true;
    s_available = true;
    s_verifyEveryBatch = envFlag("OPTICRAFT_OPENCL_NOISE_VERIFY", false);

    if (!s_fp64)
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: %s (%s, %d CUs) has no fp64 support; double-precision terrain noise stays on the CPU\n",
                    s_deviceName, s_platformName, s_computeUnits);
        s_noiseEnabled = false;
        return true;
    }

    if (!runSelfTest())
    {
        MC_LOG_WARN("opencl", "PcOpenClAccelerator: fp64 self-test mismatch on %s; GPU terrain noise disabled\n",
                    s_deviceName);
        s_noiseEnabled = false;
        return true;
    }

    s_noiseSelfTestPassed = true;
    const NoiseMode noiseMode = noiseModeFromEnv();
    s_noiseEnabled = noiseMode != NoiseMode::Off;

    if (noiseMode == NoiseMode::Auto || envFlag("OPTICRAFT_OPENCL_BENCH", false))
    {
        const NoiseBenchmark benchmark = measureNoiseBatch();
        if (envFlag("OPTICRAFT_OPENCL_BENCH", false))
        {
            if (benchmark.ran)
            {
                MC_LOG_INFO("opencl", "PcOpenClAccelerator: benchmark 3 fields 5x17x5 (8/16/16 octaves): CPU %.1f us, GPU %.1f us, identical=%d\n",
                            benchmark.cpuUs, benchmark.gpuUs, benchmark.identical ? 1 : 0);
            }
            else
            {
                MC_LOG_WARN("opencl", "PcOpenClAccelerator: benchmark could not run\n");
            }
        }

        if (noiseMode == NoiseMode::Auto)
        {
            if (!benchmark.ran)
            {
                s_noiseEnabled = false;
            }
            else if (!benchmark.identical)
            {
                MC_LOG_WARN("opencl", "PcOpenClAccelerator: benchmark output differs from the CPU; GPU terrain noise disabled\n");
                s_noiseEnabled = false;
            }
            else
            {
                // The device has to beat the CPU on the same batch, readback
                // included, or the CPU path is simply cheaper.
                s_noiseEnabled = benchmark.gpuUs < benchmark.cpuUs;
                MC_LOG_INFO("opencl", "PcOpenClAccelerator: auto-tune: CPU %.1f us vs GPU %.1f us; terrain-noise acceleration %s\n",
                            benchmark.cpuUs, benchmark.gpuUs, s_noiseEnabled ? "enabled" : "disabled");
            }
        }
    }

    if (s_noiseEnabled)
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: %s (%s, %d CUs, fp64) initialised; terrain-noise acceleration enabled\n",
                    s_deviceName, s_platformName, s_computeUnits);
    }
    else
    {
        MC_LOG_INFO("opencl", "PcOpenClAccelerator: %s (%s, %d CUs, fp64) initialised; terrain-noise acceleration disabled\n",
                    s_deviceName, s_platformName, s_computeUnits);
    }
    return true;
}

void PcOpenClAccelerator::shutdown()
{
    cancelBatchInternal();
    if (s_batchLocked.exchange(false) && s_batchOwner == std::this_thread::get_id())
        s_batchMutex.unlock();

    for (PermutationCacheEntry &entry : s_permutationCache)
    {
        if (entry.buffer != nullptr && s_api.clReleaseMemObject != nullptr)
            s_api.clReleaseMemObject(entry.buffer);
    }
    s_permutationCache.clear();

    if (s_outputBuffer != nullptr && s_api.clReleaseMemObject != nullptr)
        s_api.clReleaseMemObject(s_outputBuffer);
    s_outputBuffer = nullptr;
    if (s_paramsBuffer != nullptr && s_api.clReleaseMemObject != nullptr)
        s_api.clReleaseMemObject(s_paramsBuffer);
    s_paramsBuffer = nullptr;

    if (s_kernel != nullptr && s_api.clReleaseKernel != nullptr)
        s_api.clReleaseKernel(s_kernel);
    s_kernel = nullptr;
    if (s_program != nullptr && s_api.clReleaseProgram != nullptr)
        s_api.clReleaseProgram(s_program);
    s_program = nullptr;
    if (s_queue != nullptr && s_api.clReleaseCommandQueue != nullptr)
        s_api.clReleaseCommandQueue(s_queue);
    s_queue = nullptr;
    if (s_context != nullptr && s_api.clReleaseContext != nullptr)
        s_api.clReleaseContext(s_context);
    s_context = nullptr;

    if (s_library != nullptr)
        PC_OPENCL_CLOSE_LIB(s_library);
    s_library = nullptr;

    s_api = OpenClApi{};
    s_checked = false;
    s_available = false;
    s_initialized = false;
    s_fp64 = false;
    s_integrated = false;
    s_noiseEnabled = true;
    s_noiseSelfTestPassed = false;
    s_noiseVerified = false;
    s_verifyEveryBatch = false;
    s_computeUnits = 0;
    std::memset(s_platformName, 0, sizeof(s_platformName));
    std::memset(s_deviceName, 0, sizeof(s_deviceName));
    std::memset(s_driverVersion, 0, sizeof(s_driverVersion));
    std::snprintf(s_platformName, sizeof(s_platformName), "Unknown OpenCL platform");
    std::snprintf(s_deviceName, sizeof(s_deviceName), "Unknown OpenCL device");
    std::snprintf(s_driverVersion, sizeof(s_driverVersion), "Unknown OpenCL driver");
}

bool PcOpenClAccelerator::isAvailable()
{
    return initialize();
}

bool PcOpenClAccelerator::isInitialized()
{
    return s_initialized;
}

const char *PcOpenClAccelerator::getPlatformName()
{
    return s_platformName;
}

const char *PcOpenClAccelerator::getDeviceName()
{
    return s_deviceName;
}

const char *PcOpenClAccelerator::getDriverVersion()
{
    return s_driverVersion;
}

int PcOpenClAccelerator::getComputeUnits()
{
    return s_computeUnits;
}

bool PcOpenClAccelerator::supportsDoublePrecision()
{
    return s_fp64;
}

bool PcOpenClAccelerator::isIntegratedDevice()
{
    return s_integrated;
}

bool PcOpenClAccelerator::isNoiseAccelerationEnabled()
{
    return s_initialized && s_fp64 && s_noiseSelfTestPassed && s_noiseEnabled.load();
}

void PcOpenClAccelerator::setNoiseAccelerationEnabled(bool enabled)
{
    s_noiseEnabled.store(enabled);
}

bool PcOpenClAccelerator::isNoiseVerified()
{
    return s_noiseVerified.load();
}

void PcOpenClAccelerator::setNoiseVerified(bool verified)
{
    s_noiseVerified.store(verified);
}

bool PcOpenClAccelerator::isVerificationEnabled()
{
    return s_verifyEveryBatch;
}

bool PcOpenClAccelerator::beginNoiseBatch()
{
    if (!isNoiseAccelerationEnabled())
        return false;

    // Non-blocking: a caller that cannot reserve the accelerator runs the CPU
    // path instead of stalling behind another chunk's batch. The outputs are
    // bit-identical either way, so this only changes who does the work.
    if (!s_batchMutex.try_lock())
        return false;
    if (!beginBatchInternal())
    {
        s_batchMutex.unlock();
        return false;
    }
    s_batchOwner = std::this_thread::get_id();
    s_batchLocked.store(true);
    return true;
}

bool PcOpenClAccelerator::submitNoise(const PcOpenClNoiseRequest &request)
{
    return enqueueNoise(request);
}

bool PcOpenClAccelerator::finishNoiseBatch()
{
    if (!s_batchLocked.load() || s_batchOwner != std::this_thread::get_id())
        return false;
    const bool ok = finishBatchInternal();
    s_batchLocked.store(false);
    s_batchMutex.unlock();
    return ok;
}

void PcOpenClAccelerator::cancelNoiseBatch()
{
    if (!s_batchLocked.load() || s_batchOwner != std::this_thread::get_id())
        return;
    cancelBatchInternal();
    s_batchLocked.store(false);
    s_batchMutex.unlock();
}

bool PcOpenClAccelerator::computeNoise(const PcOpenClNoiseRequest &request)
{
    if (!beginNoiseBatch())
        return false;
    if (!enqueueNoise(request))
    {
        cancelNoiseBatch();
        return false;
    }
    return finishNoiseBatch();
}

#endif // PLATFORM_PC
