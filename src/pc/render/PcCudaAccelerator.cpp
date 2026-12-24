#include "pc/render/PcCudaAccelerator.h"

#if PLATFORM_PC

#include <atomic>
#include <cstdio>
#include <cstring>
#include "platform/Log.h"

#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <dlfcn.h>
#define CUDA_LIB_HANDLE void *
#define CUDA_LOAD_LIB(name) dlopen(name, RTLD_LAZY | RTLD_LOCAL)
#define CUDA_GET_PROC(handle, sym) dlsym(handle, sym)
#define CUDA_CLOSE_LIB(handle) dlclose(handle)
#elif defined(_WIN32)
#include <windows.h>
#define CUDA_LIB_HANDLE HMODULE
#define CUDA_LOAD_LIB(name) LoadLibraryA(name)
#define CUDA_GET_PROC(handle, sym) (void*)GetProcAddress(handle, sym)
#define CUDA_CLOSE_LIB(handle) FreeLibrary(handle)
#else
#define CUDA_LIB_HANDLE void *
#define CUDA_LOAD_LIB(name) nullptr
#define CUDA_GET_PROC(handle, sym) nullptr
#define CUDA_CLOSE_LIB(handle) do {} while (0)
#endif

// CUDA driver API on 32-bit Windows is __stdcall (this mirrors
// PcOpenClAccelerator's calling-convention handling for OpenCL).
#if defined(_WIN32)
#  if defined(_M_IX86) || defined(__i386__)
#    define CUDA_API_CALL __stdcall
#  else
#    define CUDA_API_CALL
#  endif
#else
#  define CUDA_API_CALL
#endif

namespace
{
    using CUresult = int;
    using CUdevice = int;
    using CUcontext = void *;
    using CUdeviceptr = std::uint64_t;

    constexpr CUresult CUDA_SUCCESS = 0;
    constexpr int CUDA_VERSION_6_0 = 6000;
    constexpr unsigned int CU_MEM_ATTACH_GLOBAL = 1;

    constexpr int CU_DEVICE_ATTRIBUTE_MAX_THREADS_PER_BLOCK = 1;
    constexpr int CU_DEVICE_ATTRIBUTE_MULTIPROCESSOR_COUNT = 16;
    constexpr int CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR = 75;
    constexpr int CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR = 76;

    using PFN_cuInit = CUresult (CUDA_API_CALL *)(unsigned int);
    using PFN_cuDriverGetVersion = CUresult (CUDA_API_CALL *)(int *);
    using PFN_cuDeviceGetCount = CUresult (CUDA_API_CALL *)(int *);
    using PFN_cuDeviceGet = CUresult (CUDA_API_CALL *)(CUdevice *, int);
    using PFN_cuDeviceGetName = CUresult (CUDA_API_CALL *)(char *, int, CUdevice);
    using PFN_cuDeviceTotalMemV2 = CUresult (CUDA_API_CALL *)(std::size_t *, CUdevice);
    using PFN_cuDeviceTotalMemLegacy = CUresult (CUDA_API_CALL *)(unsigned int *, CUdevice);
    using PFN_cuDeviceGetAttribute = CUresult (CUDA_API_CALL *)(int *, int, CUdevice);
    using PFN_cuCtxCreate = CUresult (CUDA_API_CALL *)(CUcontext *, unsigned int, CUdevice);
    using PFN_cuCtxDestroy = CUresult (CUDA_API_CALL *)(CUcontext);
    using PFN_cuCtxSetCurrent = CUresult (CUDA_API_CALL *)(CUcontext);
    using PFN_cuCtxGetCurrent = CUresult (CUDA_API_CALL *)(CUcontext *);
    using PFN_cuMemGetInfoV2 = CUresult (CUDA_API_CALL *)(std::size_t *, std::size_t *);
    using PFN_cuMemGetInfoLegacy = CUresult (CUDA_API_CALL *)(unsigned int *, unsigned int *);
    using PFN_cuCtxSynchronize = CUresult (CUDA_API_CALL *)();
    using PFN_cuMemAllocManaged = CUresult (CUDA_API_CALL *)(CUdeviceptr *, std::size_t, unsigned int);
    using PFN_cuMemFree = CUresult (CUDA_API_CALL *)(CUdeviceptr);

    struct CudaDriverApi
    {
        PFN_cuInit cuInit = nullptr;
        PFN_cuDriverGetVersion cuDriverGetVersion = nullptr;
        PFN_cuDeviceGetCount cuDeviceGetCount = nullptr;
        PFN_cuDeviceGet cuDeviceGet = nullptr;
        PFN_cuDeviceGetName cuDeviceGetName = nullptr;
        PFN_cuDeviceTotalMemV2 cuDeviceTotalMemV2 = nullptr;
        PFN_cuDeviceTotalMemLegacy cuDeviceTotalMemLegacy = nullptr;
        PFN_cuDeviceGetAttribute cuDeviceGetAttribute = nullptr;
        PFN_cuCtxCreate cuCtxCreate = nullptr;
        PFN_cuCtxDestroy cuCtxDestroy = nullptr;
        PFN_cuCtxSetCurrent cuCtxSetCurrent = nullptr;
        PFN_cuCtxGetCurrent cuCtxGetCurrent = nullptr;
        PFN_cuMemGetInfoV2 cuMemGetInfoV2 = nullptr;
        PFN_cuMemGetInfoLegacy cuMemGetInfoLegacy = nullptr;
        PFN_cuCtxSynchronize cuCtxSynchronize = nullptr;
        PFN_cuMemAllocManaged cuMemAllocManaged = nullptr;
        PFN_cuMemFree cuMemFree = nullptr;
    };

    CUDA_LIB_HANDLE s_cudaLib = nullptr;
    CudaDriverApi s_api;
    std::atomic<bool> s_checked{false};
    std::atomic<bool> s_available{false};
    std::atomic<bool> s_enabled{false};
    std::atomic<bool> s_initialized{false};
    // Holds the thread affinity note for callers; context is shared.
    CUcontext s_context = nullptr;
    std::atomic<CUdevice> s_device{0};

    char s_deviceName[256] = "Unknown NVIDIA GPU";
    std::atomic<int> s_computeMajor{0};
    std::atomic<int> s_computeMinor{0};
    std::atomic<int> s_multiProcessorCount{0};
    std::atomic<std::size_t> s_totalMem{0};
    std::atomic<int> s_driverVersion{0};
    // CUDA is always enabled when an NVIDIA GPU is present.
    std::atomic<bool> s_cudaAlwaysEnabled{true};
    // Tensor cores (RTX / Turing compute 7.5 and newer). NOTE: no
    // tensor-core CUDA kernel exists in this build; the flag only reports
    // hardware capability, it does not route any work.
    std::atomic<bool> s_utilizeTensorCores{false};

    int calculateCudaCoresPerSM(int major, int minor)
    {
        // CUDA Cores per Streaming Multiprocessor by GPU architecture.
        // ESTIMATE ONLY: not queried from the driver.
        switch (major)
        {
            case 2: // Fermi
                return (minor == 1) ? 48 : 32;
            case 3: // Kepler
                return 192;
            case 5: // Maxwell
                return 128;
            case 6: // Pascal
                return (minor == 1 || minor == 2) ? 128 : 64;
            case 7: // Volta (7.0/7.2) and Turing (7.5)
                return 64;
            case 8: // Ampere (8.0, 8.6, 8.7) and Ada Lovelace (8.9)
                return (minor == 0) ? 64 : 128;
            case 9: // Hopper (9.0)
                return 128;
            default: // Blackwell (10.x/12.x) and newer
                return (major >= 10) ? 128 : 64;
        }
    }

    template <typename T>
    T loadProc(CUDA_LIB_HANDLE lib, const char *name)
    {
        return reinterpret_cast<T>(CUDA_GET_PROC(lib, name));
    }

    // Bind the shared context to the calling thread. CUDA requires a current
    // context per thread; every context-needing entry point calls this first.
    bool makeCurrent()
    {
        if (s_context == nullptr || !s_api.cuCtxSetCurrent)
            return false;
        return s_api.cuCtxSetCurrent(s_context) == CUDA_SUCCESS;
    }

    bool loadDriverApi()
    {
        if (s_cudaLib != nullptr)
            return true;

#if defined(__linux__) || defined(__unix__)
        s_cudaLib = CUDA_LOAD_LIB("libcuda.so.1");
        if (!s_cudaLib)
            s_cudaLib = CUDA_LOAD_LIB("libcuda.so");
#elif defined(_WIN32)
        s_cudaLib = CUDA_LOAD_LIB("nvcuda.dll");
#endif

        if (!s_cudaLib)
            return false;

        // Reset so a partial populate can never leave dangling pointers.
        s_api = CudaDriverApi{};

        s_api.cuInit = loadProc<PFN_cuInit>(s_cudaLib, "cuInit");
        s_api.cuDriverGetVersion = loadProc<PFN_cuDriverGetVersion>(s_cudaLib, "cuDriverGetVersion");
        s_api.cuDeviceGetCount = loadProc<PFN_cuDeviceGetCount>(s_cudaLib, "cuDeviceGetCount");
        s_api.cuDeviceGet = loadProc<PFN_cuDeviceGet>(s_cudaLib, "cuDeviceGet");
        s_api.cuDeviceGetName = loadProc<PFN_cuDeviceGetName>(s_cudaLib, "cuDeviceGetName");
        s_api.cuDeviceTotalMemV2 = loadProc<PFN_cuDeviceTotalMemV2>(s_cudaLib, "cuDeviceTotalMem_v2");
        s_api.cuDeviceTotalMemLegacy = loadProc<PFN_cuDeviceTotalMemLegacy>(s_cudaLib, "cuDeviceTotalMem");
        s_api.cuDeviceGetAttribute = loadProc<PFN_cuDeviceGetAttribute>(s_cudaLib, "cuDeviceGetAttribute");
        s_api.cuCtxCreate = loadProc<PFN_cuCtxCreate>(s_cudaLib, "cuCtxCreate_v2");
        if (!s_api.cuCtxCreate)
            s_api.cuCtxCreate = loadProc<PFN_cuCtxCreate>(s_cudaLib, "cuCtxCreate");
        s_api.cuCtxDestroy = loadProc<PFN_cuCtxDestroy>(s_cudaLib, "cuCtxDestroy_v2");
        if (!s_api.cuCtxDestroy)
            s_api.cuCtxDestroy = loadProc<PFN_cuCtxDestroy>(s_cudaLib, "cuCtxDestroy");
        s_api.cuCtxSetCurrent = loadProc<PFN_cuCtxSetCurrent>(s_cudaLib, "cuCtxSetCurrent");
        s_api.cuCtxGetCurrent = loadProc<PFN_cuCtxGetCurrent>(s_cudaLib, "cuCtxGetCurrent");
        s_api.cuMemGetInfoV2 = loadProc<PFN_cuMemGetInfoV2>(s_cudaLib, "cuMemGetInfo_v2");
        s_api.cuMemGetInfoLegacy = loadProc<PFN_cuMemGetInfoLegacy>(s_cudaLib, "cuMemGetInfo");
        s_api.cuCtxSynchronize = loadProc<PFN_cuCtxSynchronize>(s_cudaLib, "cuCtxSynchronize");

        // Required for anything beyond plain detection.
        if (!s_api.cuInit || !s_api.cuDeviceGetCount || !s_api.cuDeviceGet || !s_api.cuCtxSetCurrent)
        {
            CUDA_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaDriverApi{};
            return false;
        }

        if (s_api.cuInit(0) != CUDA_SUCCESS)
        {
            CUDA_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaDriverApi{};
            return false;
        }

        int count = 0;
        if (s_api.cuDeviceGetCount(&count) != CUDA_SUCCESS || count <= 0)
        {
            CUDA_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaDriverApi{};
            return false;
        }

        CUdevice device = 0;
        if (s_api.cuDeviceGet(&device, 0) != CUDA_SUCCESS)
        {
            CUDA_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaDriverApi{};
            return false;
        }
        s_device.store(device);

        // Hardware info. Best-effort; missing attributes simply stay zero.
        if (s_api.cuDeviceGetName)
        {
            s_deviceName[0] = '\0';
            s_deviceName[sizeof(s_deviceName) - 1] = '\0';
            if (s_api.cuDeviceGetName(s_deviceName, (int)sizeof(s_deviceName) - 1, device) != CUDA_SUCCESS)
                s_deviceName[0] = '\0';
            s_deviceName[sizeof(s_deviceName) - 1] = '\0'; // never rely on driver NUL padding
            if (s_deviceName[0] == '\0')
                std::snprintf(s_deviceName, sizeof(s_deviceName), "Unknown NVIDIA GPU");
        }

        int major = 0, minor = 0, smCount = 0;
        if (s_api.cuDeviceGetAttribute)
        {
            int value = 0;
            if (s_api.cuDeviceGetAttribute(&value, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR, device) == CUDA_SUCCESS)
                major = value;
            if (s_api.cuDeviceGetAttribute(&value, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR, device) == CUDA_SUCCESS)
                minor = value;
            if (s_api.cuDeviceGetAttribute(&value, CU_DEVICE_ATTRIBUTE_MULTIPROCESSOR_COUNT, device) == CUDA_SUCCESS)
                smCount = value;
            // CU_DEVICE_ATTRIBUTE_MAX_THREADS_PER_BLOCK intentionally not read.
        }
        s_computeMajor.store(major);
        s_computeMinor.store(minor);
        s_multiProcessorCount.store(smCount);

        // Tensor-core capable hardware (Turing 7.5+); no tensor kernel is dispatched.
        s_utilizeTensorCores.store(major > 7 || (major == 7 && minor >= 5));

        int driverVersion = 0;
        if (s_api.cuDriverGetVersion && s_api.cuDriverGetVersion(&driverVersion) == CUDA_SUCCESS)
            s_driverVersion.store(driverVersion);

        std::size_t totalMem = 0;
        if (s_api.cuDeviceTotalMemV2)
        {
            std::size_t total = 0;
            if (s_api.cuDeviceTotalMemV2(&total, device) == CUDA_SUCCESS)
                totalMem = total;
        }
        else if (s_api.cuDeviceTotalMemLegacy)
        {
            unsigned int legacyTotal = 0;
            if (s_api.cuDeviceTotalMemLegacy(&legacyTotal, device) == CUDA_SUCCESS)
                totalMem = legacyTotal; // legacy 32-bit query; VRAM truncated at 4 GB on old drivers
        }
        s_totalMem.store(totalMem);

        // CUDA 6+ managed allocations.
        if (s_driverVersion.load() >= CUDA_VERSION_6_0)
        {
            s_api.cuMemAllocManaged = loadProc<PFN_cuMemAllocManaged>(s_cudaLib, "cuMemAllocManaged");
            s_api.cuMemFree = loadProc<PFN_cuMemFree>(s_cudaLib, "cuMemFree_v2");
            if (!s_api.cuMemFree)
                s_api.cuMemFree = loadProc<PFN_cuMemFree>(s_cudaLib, "cuMemFree");
        }

        return true;
    }
}

bool PcCudaAccelerator::isSupported()
{
#if defined(__linux__) || defined(_WIN32)
    return true; // a supported build platform; says nothing about hardware
#else
    return false;
#endif
}

bool PcCudaAccelerator::isAvailable()
{
    bool expected = false;
    if (s_checked.compare_exchange_strong(expected, true))
    {
        s_available.store(loadDriverApi());
        if (s_available.load())
        {
            const int cores = getEstimatedCudaCores();
            MC_LOG_INFO("cuda", "PcCudaAccelerator: NVIDIA GPU detected: %s (Compute %d.%d, %d SMs, ~%d CUDA cores, %zu MB VRAM)\n",
                        s_deviceName, s_computeMajor.load(), s_computeMinor.load(), s_multiProcessorCount.load(),
                        cores, s_totalMem.load() / (1024 * 1024));
        }
        else
        {
            MC_LOG_INFO("cuda", "PcCudaAccelerator: CUDA driver not detected; GPU+CUDA acceleration disabled\n");
        }
    }
    return s_available.load();
}

bool PcCudaAccelerator::isEnabled()
{
    // Honor setEnabled(); always-enabled applies while available AND a real
    // CUDA context was successfully created (not just a detected driver).
    return s_enabled.load() && s_cudaAlwaysEnabled.load() && s_available.load() && s_initialized.load();
}

bool PcCudaAccelerator::isCudaAlwaysEnabled()
{
    return s_cudaAlwaysEnabled.load();
}

void PcCudaAccelerator::ensureCudaEnabled()
{
    s_cudaAlwaysEnabled.store(true);
    setEnabled(true);
    initialize();
}

void PcCudaAccelerator::setEnabled(bool enabled)
{
    s_enabled.store(enabled);
}

bool PcCudaAccelerator::initialize()
{
    if (!isAvailable())
        return false;

    if (s_initialized.load())
        return true;

    // Honest success: only claim initialized if a real context exists and is
    // current on this thread.
    if (!s_api.cuCtxCreate)
        return false;

    CUcontext context = nullptr;
    const CUresult res = s_api.cuCtxCreate(&context, 0, s_device.load());
    if (res != CUDA_SUCCESS || context == nullptr)
    {
        MC_LOG_WARN("cuda", "PcCudaAccelerator: cuCtxCreate failed (%d); CUDA stays unavailable\n", (int)res);
        return false;
    }
    s_context = context;

    if (!makeCurrent())
    {
        MC_LOG_WARN("cuda", "PcCudaAccelerator: cuCtxSetCurrent failed; CUDA stays unavailable\n");
        s_api.cuCtxDestroy(s_context);
        s_context = nullptr;
        return false;
    }

    // Belt-and-braces: confirm a context is actually current where supported.
    if (s_api.cuCtxGetCurrent)
    {
        CUcontext current = nullptr;
        if (s_api.cuCtxGetCurrent(&current) != CUDA_SUCCESS || current == nullptr)
        {
            MC_LOG_WARN("cuda", "PcCudaAccelerator: no current CUDA context; CUDA stays unavailable\n");
            s_api.cuCtxDestroy(s_context);
            s_context = nullptr;
            return false;
        }
    }

    s_initialized.store(true);
    MC_LOG_INFO("cuda", "PcCudaAccelerator: CUDA context successfully initialized for %s\n", s_deviceName);
    // Tensor-core capable hardware only; no tensor-core kernel is dispatched.
    if (s_utilizeTensorCores.load())
        MC_LOG_INFO("cuda", "PcCudaAccelerator: tensor-core capable GPU %s (Compute %d.%d)\n",
                    s_deviceName, s_computeMajor.load(), s_computeMinor.load());
    return true;
}

void PcCudaAccelerator::shutdown()
{
    if (s_context && s_api.cuCtxSetCurrent)
        s_api.cuCtxSetCurrent(s_context);
    if (s_context && s_api.cuCtxSynchronize)
        s_api.cuCtxSynchronize();
    if (s_context && s_api.cuCtxDestroy)
    {
        s_api.cuCtxDestroy(s_context);
        s_context = nullptr;
    }

    if (s_cudaLib)
    {
        CUDA_CLOSE_LIB(s_cudaLib);
        s_cudaLib = nullptr;
    }

    s_api = CudaDriverApi{}; // clear dangling function pointers after dlclose

    s_initialized.store(false);
    s_available.store(false);
    s_checked.store(false);
    s_enabled.store(false);
    s_cudaAlwaysEnabled.store(true);
    s_device.store(0);
    s_driverVersion.store(0);
    s_totalMem.store(0);
    s_computeMajor.store(0);
    s_computeMinor.store(0);
    s_multiProcessorCount.store(0);
    s_utilizeTensorCores.store(false);
    std::memset(s_deviceName, 0, sizeof(s_deviceName));
    std::snprintf(s_deviceName, sizeof(s_deviceName), "Unknown NVIDIA GPU");
}

const char *PcCudaAccelerator::getDeviceName()
{
    return s_deviceName;
}

int PcCudaAccelerator::getComputeCapabilityMajor()
{
    return s_computeMajor.load();
}

int PcCudaAccelerator::getComputeCapabilityMinor()
{
    return s_computeMinor.load();
}

int PcCudaAccelerator::getMultiprocessorCount()
{
    return s_multiProcessorCount.load();
}

int PcCudaAccelerator::getEstimatedCudaCores()
{
    // Estimate from SM count * architecture table; not driver-queried truth.
    const int perSM = calculateCudaCoresPerSM(s_computeMajor.load(), s_computeMinor.load());
    return s_multiProcessorCount.load() * perSM;
}

bool PcCudaAccelerator::supportsTensorCores()
{
    // Hardware capability only; no tensor-core CUDA work is dispatched.
    return s_available.load() && s_utilizeTensorCores.load();
}

void PcCudaAccelerator::setUtilizeTensorCores(bool utilize)
{
    s_utilizeTensorCores.store(utilize && supportsTensorCores());
}

bool PcCudaAccelerator::isUtilizingTensorCores()
{
    return s_utilizeTensorCores.load();
}

int PcCudaAccelerator::getDriverVersion()
{
    return s_driverVersion.load();
}

bool PcCudaAccelerator::supportsUnifiedMemory()
{
    return s_available.load() && s_driverVersion.load() >= CUDA_VERSION_6_0 &&
        s_api.cuMemAllocManaged != nullptr && s_api.cuMemFree != nullptr;
}

std::size_t PcCudaAccelerator::getTotalMemoryBytes()
{
    return s_totalMem.load();
}

std::size_t PcCudaAccelerator::getFreeMemoryBytes()
{
    if (!s_initialized.load())
        return 0;
    if (!makeCurrent())
        return 0;
    if (s_api.cuMemGetInfoV2)
    {
        std::size_t freeMem = 0, totalMem = 0;
        if (s_api.cuMemGetInfoV2(&freeMem, &totalMem) == CUDA_SUCCESS)
            return freeMem;
    }
    else if (s_api.cuMemGetInfoLegacy)
    {
        unsigned int freeMem = 0, totalMem = 0;
        if (s_api.cuMemGetInfoLegacy(&freeMem, &totalMem) == CUDA_SUCCESS)
            return freeMem;
    }
    return 0;
}

void *PcCudaAccelerator::allocateUnifiedMemory(std::size_t bytes)
{
    if (!s_initialized.load() || !supportsUnifiedMemory() || bytes == 0)
        return nullptr;
    if (!makeCurrent())
        return nullptr;

    CUdeviceptr allocation = 0;
    if (s_api.cuMemAllocManaged(&allocation, bytes, CU_MEM_ATTACH_GLOBAL) != CUDA_SUCCESS || allocation == 0)
        return nullptr;
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(allocation));
}

bool PcCudaAccelerator::freeUnifiedMemory(void *memory)
{
    if (memory == nullptr || !supportsUnifiedMemory())
        return false;
    if (!makeCurrent())
        return false;
    const CUdeviceptr allocation = static_cast<CUdeviceptr>(reinterpret_cast<std::uintptr_t>(memory));
    return s_api.cuMemFree(allocation) == CUDA_SUCCESS;
}

void PcCudaAccelerator::beginFrame()
{
    // Hook called at beginning of PC frame for CUDA dispatch.
    // No CUDA work is submitted in this build; the utilization knob is
    // advisory. Full context sync is NOT done per frame.
    if (!s_available.load() || !s_cudaAlwaysEnabled.load() || !s_enabled.load() || !s_initialized.load())
        return;

    const int smCount = s_multiProcessorCount.load() > 0 ? s_multiProcessorCount.load() : 1;

    MC_LOG_DEBUG("cuda", "PcCudaAccelerator: beginFrame smCount=%d tensorCapable=%d\n",
                 smCount, s_utilizeTensorCores.load() ? 1 : 0);
}

void PcCudaAccelerator::endFrame()
{
    // Hook called at end of PC frame. No async CUDA work to synchronize.
}

void PcCudaAccelerator::sync()
{
    if (s_initialized.load() && s_api.cuCtxSynchronize && s_context != nullptr)
    {
        if (makeCurrent())
            s_api.cuCtxSynchronize(); // full-context synchronization
    }
}

#endif // PLATFORM_PC
