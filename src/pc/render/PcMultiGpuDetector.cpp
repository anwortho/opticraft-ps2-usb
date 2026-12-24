#include "pc/render/PcMultiGpuDetector.h"

#if PLATFORM_PC

#include <atomic>
#include <cstring>
#include <cstdlib>
#include "platform/Log.h"

// ---------------------------------------------------------------------------
// Platform-specific dynamic library loading (mirrors PcCudaAccelerator)
// ---------------------------------------------------------------------------
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <dlfcn.h>
#define MGPU_LIB_HANDLE void *
#define MGPU_LOAD_LIB(name) dlopen(name, RTLD_LAZY | RTLD_LOCAL)
#define MGPU_GET_PROC(handle, sym) dlsym(handle, sym)
#define MGPU_CLOSE_LIB(handle) dlclose(handle)
#elif defined(_WIN32)
#include <windows.h>
#define MGPU_LIB_HANDLE HMODULE
#define MGPU_LOAD_LIB(name) LoadLibraryA(name)
#define MGPU_GET_PROC(handle, sym) (void*)GetProcAddress(handle, sym)
#define MGPU_CLOSE_LIB(handle) FreeLibrary(handle)
#else
#define MGPU_LIB_HANDLE void *
#define MGPU_LOAD_LIB(name) nullptr
#define MGPU_GET_PROC(handle, sym) nullptr
#define MGPU_CLOSE_LIB(handle) do {} while (0)
#endif

// Windows driver APIs use a specific calling convention on 32-bit.
#if defined(_WIN32)
#  if defined(_M_IX86) || defined(__i386__)
#    define MGPU_CALL __stdcall
#  else
#    define MGPU_CALL
#  endif
#else
#  define MGPU_CALL
#endif

namespace
{
    // -------------------------------------------------------------------
    // CUDA Driver API types (subset needed for multi-GPU probing)
    // -------------------------------------------------------------------
    using CUresult  = int;
    using CUdevice  = int;
    using CUcontext = void *;

    constexpr CUresult CUDA_SUCCESS = 0;

    // P2P attribute keys used for NVLink detection
    constexpr int CU_DEVICE_P2P_ATTRIBUTE_PERFORMANCE_RANK          = 1;
    constexpr int CU_DEVICE_P2P_ATTRIBUTE_ACCESS_SUPPORTED          = 2;
    constexpr int CU_DEVICE_P2P_ATTRIBUTE_NATIVE_ATOMIC_SUPPORTED   = 3;
    constexpr int CU_DEVICE_P2P_ATTRIBUTE_CUDA_ARRAY_ACCESS_SUPPORTED = 7;
    constexpr int CU_DEVICE_P2P_ATTRIBUTE_LINK_TYPE                 = 10; // 0=PCIe, 1=NVSwitch/NVLink

    // Device attribute keys
    constexpr int CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR = 75;
    constexpr int CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MINOR = 76;

    // -------------------------------------------------------------------
    // CUDA Driver API function pointer types
    // -------------------------------------------------------------------
    using PFN_cuInit               = CUresult (MGPU_CALL *)(unsigned int);
    using PFN_cuDeviceGetCount     = CUresult (MGPU_CALL *)(int *);
    using PFN_cuDeviceGet          = CUresult (MGPU_CALL *)(CUdevice *, int);
    using PFN_cuDeviceGetName      = CUresult (MGPU_CALL *)(char *, int, CUdevice);
    using PFN_cuDeviceTotalMemV2   = CUresult (MGPU_CALL *)(std::size_t *, CUdevice);
    using PFN_cuDeviceTotalMemLegacy = CUresult (MGPU_CALL *)(unsigned int *, CUdevice);
    using PFN_cuDeviceGetAttribute = CUresult (MGPU_CALL *)(int *, int, CUdevice);
    using PFN_cuDeviceCanAccessPeer = CUresult (MGPU_CALL *)(int *, CUdevice, CUdevice);
    using PFN_cuDeviceGetP2PAttribute = CUresult (MGPU_CALL *)(int *, int, CUdevice, CUdevice);
    using PFN_cuCtxCreate          = CUresult (MGPU_CALL *)(CUcontext *, unsigned int, CUdevice);
    using PFN_cuCtxDestroy         = CUresult (MGPU_CALL *)(CUcontext);
    using PFN_cuCtxEnablePeerAccess = CUresult (MGPU_CALL *)(CUcontext, unsigned int);

    // -------------------------------------------------------------------
    // ADL function pointer types (Windows CrossFire detection)
    // -------------------------------------------------------------------
    using ADL_MAIN_MALLOC_CALLBACK = void *(*)(int);
    using PFN_ADL2_Main_Control_Create           = int (*)(ADL_MAIN_MALLOC_CALLBACK, int, void **);
    using PFN_ADL2_Main_Control_Destroy          = int (*)(void *);
    using PFN_ADL2_Adapter_NumberOfAdapters_Get  = int (*)(void *, int *);

    // -------------------------------------------------------------------
    // Loaded CUDA API
    // -------------------------------------------------------------------
    struct CudaP2PApi
    {
        PFN_cuInit                   cuInit = nullptr;
        PFN_cuDeviceGetCount         cuDeviceGetCount = nullptr;
        PFN_cuDeviceGet              cuDeviceGet = nullptr;
        PFN_cuDeviceGetName          cuDeviceGetName = nullptr;
        PFN_cuDeviceTotalMemV2       cuDeviceTotalMemV2 = nullptr;
        PFN_cuDeviceTotalMemLegacy   cuDeviceTotalMemLegacy = nullptr;
        PFN_cuDeviceGetAttribute     cuDeviceGetAttribute = nullptr;
        PFN_cuDeviceCanAccessPeer    cuDeviceCanAccessPeer = nullptr;
        PFN_cuDeviceGetP2PAttribute  cuDeviceGetP2PAttribute = nullptr;
        PFN_cuCtxCreate              cuCtxCreate = nullptr;
        PFN_cuCtxDestroy             cuCtxDestroy = nullptr;
        PFN_cuCtxEnablePeerAccess    cuCtxEnablePeerAccess = nullptr;
    };

    // -------------------------------------------------------------------
    // Static state
    // -------------------------------------------------------------------
    static MGPU_LIB_HANDLE s_cudaLib   = nullptr;
    static MGPU_LIB_HANDLE s_adlLib    = nullptr;
    static CudaP2PApi      s_api;

    static std::atomic<bool> s_checked{false};
    static std::atomic<bool> s_available{false};
    static std::atomic<bool> s_enabled{false};
    static std::atomic<bool> s_initialized{false};

    static PcMultiGpuMode    s_detectedMode = PcMultiGpuMode::None;
    static PcMultiGpuAfrMode s_afrMode      = PcMultiGpuAfrMode::Disabled;

    static std::atomic<int>  s_gpuCount{1};
    static char        s_primaryName[256]   = "Unknown GPU";
    static char        s_secondaryName[256] = "Unknown GPU";
    static std::atomic<std::size_t> s_primaryMem{0};
    static std::atomic<std::size_t> s_secondaryMem{0};

    // NVLink state
    static std::atomic<bool> s_hasNVLink{false};
    static std::atomic<bool> s_nvlinkPeerAccess{false};
    static std::atomic<int>  s_nvlinkBandwidthMBps{0};

    // Frame state
    static std::atomic<int> s_currentGpuIndex{0};
    static std::atomic<int> s_lastFrameNumber{-1};

    // ADL context (Windows CrossFire)
    static void *s_adlContext = nullptr;
    static PFN_ADL2_Main_Control_Destroy s_adlDestroy = nullptr;

    // -------------------------------------------------------------------
    // ADL malloc callback (required by ADL2_Main_Control_Create)
    // -------------------------------------------------------------------
    static void *adlMallocCallback(int size)
    {
        return std::malloc(static_cast<std::size_t>(size));
    }

    // -------------------------------------------------------------------
    // Approximate NVLink bandwidth by compute capability
    // -------------------------------------------------------------------
    static int estimateNVLinkBandwidthMBps(int computeMajor)
    {
        // NVLink versions by architecture (one-direction bandwidth per link):
        //   Volta   (7.x): NVLink 2.0 ~25 GB/s per link
        //   Ampere  (8.x): NVLink 3.0 ~25 GB/s per link (consumer typically 1 link)
        //   Hopper  (9.x): NVLink 4.0 ~25 GB/s per link (many links, but consumer rare)
        //   Ada     (8.9): typically PCIe, no NVLink on consumer cards
        // Return a conservative per-link estimate in MB/s
        switch (computeMajor)
        {
            case 7:  return 25000;   // NVLink 2.0
            case 8:  return 25000;   // NVLink 3.0
            case 9:  return 25000;   // NVLink 4.0
            default: return computeMajor >= 10 ? 25000 : 0;
        }
    }

    // -------------------------------------------------------------------
    // Query memory for a CUDA device
    // -------------------------------------------------------------------
    static std::size_t queryDeviceMemory(CUdevice device)
    {
        std::size_t mem = 0;
        if (s_api.cuDeviceTotalMemV2)
        {
            if (s_api.cuDeviceTotalMemV2(&mem, device) == CUDA_SUCCESS)
                return mem;
        }
        if (s_api.cuDeviceTotalMemLegacy)
        {
            unsigned int legacyMem = 0;
            if (s_api.cuDeviceTotalMemLegacy(&legacyMem, device) == CUDA_SUCCESS)
                return static_cast<std::size_t>(legacyMem);
        }
        return 0;
    }

    // -------------------------------------------------------------------
    // Load CUDA Driver API and enumerate GPUs / detect NVLink
    // -------------------------------------------------------------------
    static bool loadCudaAndProbe()
    {
        if (s_cudaLib != nullptr)
            return true;

#if defined(__linux__) || defined(__unix__)
        s_cudaLib = MGPU_LOAD_LIB("libcuda.so.1");
        if (!s_cudaLib)
            s_cudaLib = MGPU_LOAD_LIB("libcuda.so");
#elif defined(_WIN32)
        s_cudaLib = MGPU_LOAD_LIB("nvcuda.dll");
#endif

        if (!s_cudaLib)
            return false;

        // Core symbols
        s_api.cuInit             = reinterpret_cast<PFN_cuInit>(MGPU_GET_PROC(s_cudaLib, "cuInit"));
        s_api.cuDeviceGetCount   = reinterpret_cast<PFN_cuDeviceGetCount>(MGPU_GET_PROC(s_cudaLib, "cuDeviceGetCount"));
        s_api.cuDeviceGet        = reinterpret_cast<PFN_cuDeviceGet>(MGPU_GET_PROC(s_cudaLib, "cuDeviceGet"));
        s_api.cuDeviceGetName    = reinterpret_cast<PFN_cuDeviceGetName>(MGPU_GET_PROC(s_cudaLib, "cuDeviceGetName"));
        s_api.cuDeviceGetAttribute = reinterpret_cast<PFN_cuDeviceGetAttribute>(MGPU_GET_PROC(s_cudaLib, "cuDeviceGetAttribute"));

        // Memory query (v2 preferred, legacy fallback)
        s_api.cuDeviceTotalMemV2     = reinterpret_cast<PFN_cuDeviceTotalMemV2>(MGPU_GET_PROC(s_cudaLib, "cuDeviceTotalMem_v2"));
        s_api.cuDeviceTotalMemLegacy = reinterpret_cast<PFN_cuDeviceTotalMemLegacy>(MGPU_GET_PROC(s_cudaLib, "cuDeviceTotalMem"));

        // P2P / NVLink symbols
        s_api.cuDeviceCanAccessPeer   = reinterpret_cast<PFN_cuDeviceCanAccessPeer>(MGPU_GET_PROC(s_cudaLib, "cuDeviceCanAccessPeer"));
        s_api.cuDeviceGetP2PAttribute = reinterpret_cast<PFN_cuDeviceGetP2PAttribute>(MGPU_GET_PROC(s_cudaLib, "cuDeviceGetP2PAttribute"));

        // Context management
        s_api.cuCtxCreate = reinterpret_cast<PFN_cuCtxCreate>(MGPU_GET_PROC(s_cudaLib, "cuCtxCreate_v2"));
        if (!s_api.cuCtxCreate)
            s_api.cuCtxCreate = reinterpret_cast<PFN_cuCtxCreate>(MGPU_GET_PROC(s_cudaLib, "cuCtxCreate"));
        s_api.cuCtxDestroy = reinterpret_cast<PFN_cuCtxDestroy>(MGPU_GET_PROC(s_cudaLib, "cuCtxDestroy_v2"));
        if (!s_api.cuCtxDestroy)
            s_api.cuCtxDestroy = reinterpret_cast<PFN_cuCtxDestroy>(MGPU_GET_PROC(s_cudaLib, "cuCtxDestroy"));
        s_api.cuCtxEnablePeerAccess = reinterpret_cast<PFN_cuCtxEnablePeerAccess>(MGPU_GET_PROC(s_cudaLib, "cuCtxEnablePeerAccess"));

        // Validate minimum API
        if (!s_api.cuInit || !s_api.cuDeviceGetCount || !s_api.cuDeviceGet)
        {
            MGPU_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaP2PApi{};
            return false;
        }

        if (s_api.cuInit(0) != CUDA_SUCCESS)
        {
            MGPU_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaP2PApi{};
            return false;
        }

        int count = 0;
        if (s_api.cuDeviceGetCount(&count) != CUDA_SUCCESS || count <= 0)
        {
            MGPU_CLOSE_LIB(s_cudaLib);
            s_cudaLib = nullptr;
            s_api = CudaP2PApi{};
            return false;
        }

        s_gpuCount = count;

        // ---- Primary GPU info ----
        CUdevice dev0 = 0;
        if (s_api.cuDeviceGet(&dev0, 0) != CUDA_SUCCESS)
            dev0 = 0;
        s_primaryName[sizeof(s_primaryName) - 1] = '\0';
        if (s_api.cuDeviceGetName && s_api.cuDeviceGetName(s_primaryName, (int)sizeof(s_primaryName) - 1, dev0) == CUDA_SUCCESS)
            s_primaryName[sizeof(s_primaryName) - 1] = '\0'; // never rely on driver NUL padding
        s_primaryMem = queryDeviceMemory(dev0);

        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Primary GPU: %s (%zu MB VRAM)\n",
                    s_primaryName, s_primaryMem / (1024 * 1024));

        if (count < 2)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Single NVIDIA GPU detected, no multi-GPU\n");
            return true; // CUDA loaded, but only 1 GPU
        }

        // ---- Secondary GPU info ----
        CUdevice dev1 = 0;
        if (s_api.cuDeviceGet(&dev1, 1) != CUDA_SUCCESS)
            dev1 = 1;
        s_secondaryName[sizeof(s_secondaryName) - 1] = '\0';
        if (s_api.cuDeviceGetName && s_api.cuDeviceGetName(s_secondaryName, (int)sizeof(s_secondaryName) - 1, dev1) == CUDA_SUCCESS)
            s_secondaryName[sizeof(s_secondaryName) - 1] = '\0';
        s_secondaryMem = queryDeviceMemory(dev1);

        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Secondary GPU: %s (%zu MB VRAM)\n",
                    s_secondaryName, s_secondaryMem / (1024 * 1024));
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: %d NVIDIA GPUs detected\n", count);

        // ---- P2P / NVLink detection across every GPU pair (full mesh) ----
        // No rendering is split across GPUs by this class; this only reports
        // hardware peer access. Peer access is NOT enabled here (no per-GPU
        // contexts are created); see note in header.
        bool anyPeerAccess = false;
        bool anyNvLink = false;
        if (s_api.cuDeviceCanAccessPeer)
        {
            for (int i = 0; i < count; ++i)
            {
                CUdevice di = 0;
                if (s_api.cuDeviceGet(&di, i) != CUDA_SUCCESS)
                    continue;
                for (int j = i + 1; j < count; ++j)
                {
                    CUdevice dj = 0;
                    if (s_api.cuDeviceGet(&dj, j) != CUDA_SUCCESS)
                        continue;

                    int canAccessIJ = 0, canAccessJI = 0;
                    const bool ij = s_api.cuDeviceCanAccessPeer(&canAccessIJ, di, dj) == CUDA_SUCCESS && canAccessIJ;
                    const bool ji = s_api.cuDeviceCanAccessPeer(&canAccessJI, dj, di) == CUDA_SUCCESS && canAccessJI;
                    if (!(ij && ji))
                        continue; // bidirectional peer access only
                    anyPeerAccess = true;

                    // Check if the link is NVLink/NVSwitch (not just PCIe).
                    // CU_DEVICE_P2P_ATTRIBUTE_LINK_TYPE + link enum are
                    // CUDA-version dependent; only count it when the query
                    // succeeds AND reports a non-PCIe link. Fails closed.
                    if (s_api.cuDeviceGetP2PAttribute)
                    {
                        int linkType = 0;
                        if (s_api.cuDeviceGetP2PAttribute(&linkType, CU_DEVICE_P2P_ATTRIBUTE_LINK_TYPE, di, dj) == CUDA_SUCCESS)
                        {
                            // CUDA CU_DEVICE_P2P_LINK_TYPE: PCI=1, NVLINK=2, NVSWITCH=3
                            // (0=unknown, non-zero non-PCI = fabric); treat
                            // anything other than PCI as NVLink-class, verified.
                            if (linkType >= 2)
                                anyNvLink = true;
                        }
                    }
                }
            }
        }

        s_nvlinkPeerAccess.store(anyPeerAccess);
        if (anyNvLink)
        {
            s_hasNVLink.store(true);
            s_detectedMode = PcMultiGpuMode::NVLink;

            int computeMajor = 0;
            if (s_api.cuDeviceGetAttribute && s_api.cuDeviceGetAttribute(&computeMajor, CU_DEVICE_ATTRIBUTE_COMPUTE_CAPABILITY_MAJOR, dev0) != CUDA_SUCCESS)
                computeMajor = 0;
            s_nvlinkBandwidthMBps.store(estimateNVLinkBandwidthMBps(computeMajor));
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: NVLink/NVSwitch fabric detected (bidirectional peer access); bandwidth ~%d MB/s per-link estimate\n",
                        s_nvlinkBandwidthMBps.load());
        }
        else if (anyPeerAccess)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: bidirectional PCIe P2P peer access detected (not NVLink)\n");
        }

        // Multiple NVIDIA GPUs without a verified NVLink/NVSwitch fabric:
        // do NOT claim SLI. SLI bridge/driver mode cannot be confirmed
        // offline; NVAPI SLI query is not implemented. Keep mode None.
        if (s_detectedMode == PcMultiGpuMode::None && count >= 2)
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: %d NVIDIA GPUs; no verified NVLink/SLI multi-GPU\n", count);

        return true;
    }

    // -------------------------------------------------------------------
    // ADL CrossFire probe (Windows / Linux)
    // -------------------------------------------------------------------
    static bool probeAdlCrossFire()
    {
#if defined(_WIN32)
    #if defined(_M_X64) || defined(__x86_64__)
        s_adlLib = MGPU_LOAD_LIB("atiadlxx.dll");
    #else
        s_adlLib = MGPU_LOAD_LIB("atiadlxy.dll");
    #endif
#elif defined(__linux__)
        s_adlLib = MGPU_LOAD_LIB("libatiadlxx.so");
#endif

        if (!s_adlLib)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: AMD ADL library not found\n");
            return false;
        }

        auto adlCreate = reinterpret_cast<PFN_ADL2_Main_Control_Create>(
            MGPU_GET_PROC(s_adlLib, "ADL2_Main_Control_Create"));
        auto adlAdapterCount = reinterpret_cast<PFN_ADL2_Adapter_NumberOfAdapters_Get>(
            MGPU_GET_PROC(s_adlLib, "ADL2_Adapter_NumberOfAdapters_Get"));
        s_adlDestroy = reinterpret_cast<PFN_ADL2_Main_Control_Destroy>(
            MGPU_GET_PROC(s_adlLib, "ADL2_Main_Control_Destroy"));

        if (!adlCreate || !adlAdapterCount)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: ADL loaded but required symbols not found\n");
            MGPU_CLOSE_LIB(s_adlLib);
            s_adlLib = nullptr;
            return false;
        }

        // ADL2_Main_Control_Create returns ADL_OK (0) on success
        if (adlCreate(adlMallocCallback, 1, &s_adlContext) != 0)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: ADL2_Main_Control_Create failed\n");
            MGPU_CLOSE_LIB(s_adlLib);
            s_adlLib = nullptr;
            return false;
        }

        int adapterCount = 0;
        if (adlAdapterCount(s_adlContext, &adapterCount) != 0 || adapterCount < 2)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: ADL reports %d adapter(s), CrossFire not available\n", adapterCount);
            if (s_adlDestroy && s_adlContext)
                s_adlDestroy(s_adlContext);
            s_adlContext = nullptr;
            MGPU_CLOSE_LIB(s_adlLib);
            s_adlLib = nullptr;
            return false;
        }

        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: ADL reports %d adapters — CrossFire-capable\n", adapterCount);
        s_detectedMode = PcMultiGpuMode::CrossFire;
        { const int c = s_gpuCount.load(); s_gpuCount.store(adapterCount > c ? adapterCount : c); }

        // Populate GPU names from ADL if CUDA didn't already
        if (std::strcmp(s_primaryName, "Unknown GPU") == 0)
            std::strncpy(s_primaryName, "AMD GPU (Primary)", sizeof(s_primaryName) - 1);
        if (std::strcmp(s_secondaryName, "Unknown GPU") == 0)
            std::strncpy(s_secondaryName, "AMD GPU (Secondary)", sizeof(s_secondaryName) - 1);

        return true;
    }
} // anonymous namespace

// ===========================================================================
// PcMultiGpuDetector — public API
// ===========================================================================

bool PcMultiGpuDetector::isSupported()
{
#if defined(__linux__) || defined(_WIN32)
    return true;
#else
    return false;
#endif
}

bool PcMultiGpuDetector::isAvailable()
{
    if (!s_checked)
    {
        s_checked = true;

        // 1. CUDA / NVLink / SLI path (NVIDIA)
        bool cudaLoaded = loadCudaAndProbe();
        if (cudaLoaded)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: CUDA driver loaded, %d GPU(s)\n", s_gpuCount.load());
        }

        // 3. ADL CrossFire probe (if no NVIDIA multi-GPU found)
        if (s_detectedMode == PcMultiGpuMode::None || (!cudaLoaded))
        {
            probeAdlCrossFire();
        }

        s_available = (s_detectedMode != PcMultiGpuMode::None);

        if (s_available)
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Multi-GPU available — mode: %s, %d GPUs\n",
                        getModeName(s_detectedMode), s_gpuCount.load());
        }
        else
        {
            MC_LOG_INFO("multigpu", "PcMultiGpuDetector: No multi-GPU configuration detected\n");
        }
    }
    return s_available;
}

bool PcMultiGpuDetector::isEnabled()
{
    return s_enabled && s_available;
}

void PcMultiGpuDetector::setEnabled(bool enabled)
{
    s_enabled = enabled;
    if (enabled && s_available)
    {
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Multi-GPU enabled (%s)\n", getModeName(s_detectedMode));
    }
    else if (!enabled)
    {
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Multi-GPU disabled\n");
    }
}

PcMultiGpuMode PcMultiGpuDetector::getDetectedMode()
{
    return s_detectedMode;
}

const char* PcMultiGpuDetector::getModeName(PcMultiGpuMode mode)
{
    switch (mode)
    {
        case PcMultiGpuMode::None:      return "None";
        case PcMultiGpuMode::SLI:       return "NVIDIA SLI";
        case PcMultiGpuMode::CrossFire: return "AMD CrossFire";
        case PcMultiGpuMode::NVLink:    return "NVIDIA NVLink";
    }
    return "Unknown";
}

bool PcMultiGpuDetector::initialize()
{
    if (!isAvailable())
        return false;

    if (s_initialized)
        return true;

    s_initialized = true;

    // Default AFR mode based on detected technology
    if (s_detectedMode == PcMultiGpuMode::NVLink)
    {
        s_afrMode = PcMultiGpuAfrMode::Cooperative;
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Initialized with NVLink cooperative mode\n");
    }
    else
    {
        s_afrMode = PcMultiGpuAfrMode::AFR;
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Initialized with AFR mode (%s)\n",
                    getModeName(s_detectedMode));
    }

    MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Primary GPU: %s (%zu MB)\n",
                s_primaryName, s_primaryMem / (1024 * 1024));
    if (s_gpuCount >= 2)
    {
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Secondary GPU: %s (%zu MB)\n",
                    s_secondaryName, s_secondaryMem / (1024 * 1024));
        MC_LOG_INFO("multigpu", "PcMultiGpuDetector: Effective VRAM: %zu MB\n",
                    getEffectiveMemoryBytes() / (1024 * 1024));
    }

    return true;
}

void PcMultiGpuDetector::shutdown()
{
    // Destroy ADL context
    if (s_adlDestroy && s_adlContext)
    {
        s_adlDestroy(s_adlContext);
        s_adlContext = nullptr;
    }

    // Close loaded libraries
    if (s_adlLib)
    {
        MGPU_CLOSE_LIB(s_adlLib);
        s_adlLib = nullptr;
    }
    if (s_cudaLib)
    {
        MGPU_CLOSE_LIB(s_cudaLib);
        s_cudaLib = nullptr;
    }

    // Reset all state
    s_api = CudaP2PApi{};
    s_adlDestroy = nullptr;

    s_checked      = false;
    s_available    = false;
    s_enabled      = false;
    s_initialized  = false;
    s_detectedMode = PcMultiGpuMode::None;
    s_afrMode      = PcMultiGpuAfrMode::Disabled;
    s_gpuCount     = 1;
    s_primaryMem   = 0;
    s_secondaryMem = 0;
    s_hasNVLink          = false;
    s_nvlinkPeerAccess   = false;
    s_nvlinkBandwidthMBps = 0;
    s_currentGpuIndex.store(0);
    s_lastFrameNumber.store(-1);

    std::memset(s_primaryName, 0, sizeof(s_primaryName));
    std::strncpy(s_primaryName, "Unknown GPU", sizeof(s_primaryName) - 1);
    std::memset(s_secondaryName, 0, sizeof(s_secondaryName));
    std::strncpy(s_secondaryName, "Unknown GPU", sizeof(s_secondaryName) - 1);
}

// ---------------------------------------------------------------------------
// GPU Info
// ---------------------------------------------------------------------------

int PcMultiGpuDetector::getGpuCount()
{
    return s_gpuCount.load();
}

const char* PcMultiGpuDetector::getPrimaryGpuName()
{
    return s_primaryName;
}

const char* PcMultiGpuDetector::getSecondaryGpuName()
{
    return s_secondaryName;
}

std::size_t PcMultiGpuDetector::getPrimaryGpuMemoryBytes()
{
    return s_primaryMem;
}

std::size_t PcMultiGpuDetector::getSecondaryGpuMemoryBytes()
{
    return s_secondaryMem;
}

std::size_t PcMultiGpuDetector::getEffectiveMemoryBytes()
{
    if (s_gpuCount < 2)
        return s_primaryMem;

    if (s_afrMode == PcMultiGpuAfrMode::Cooperative && s_detectedMode == PcMultiGpuMode::NVLink)
    {
        // NVLink cooperative mode: combined memory pool
        return s_primaryMem + s_secondaryMem;
    }

    // SLI / CrossFire: effective memory is the minimum of the two
    return s_primaryMem < s_secondaryMem ? s_primaryMem : s_secondaryMem;
}

// ---------------------------------------------------------------------------
// NVLink-specific
// ---------------------------------------------------------------------------

bool PcMultiGpuDetector::hasNVLink()
{
    return s_hasNVLink;
}

bool PcMultiGpuDetector::nvlinkSupportsPeerAccess()
{
    return s_nvlinkPeerAccess;
}

int PcMultiGpuDetector::getNVLinkBandwidthMBps()
{
    return s_nvlinkBandwidthMBps.load();
}

// ---------------------------------------------------------------------------
// AFR management
// ---------------------------------------------------------------------------

void PcMultiGpuDetector::setAfrMode(PcMultiGpuAfrMode mode)
{
    s_afrMode = mode;
    MC_LOG_INFO("multigpu", "PcMultiGpuDetector: AFR mode set to %s\n", getAfrModeName(mode));
}

PcMultiGpuAfrMode PcMultiGpuDetector::getAfrMode()
{
    return s_afrMode;
}

const char* PcMultiGpuDetector::getAfrModeName(PcMultiGpuAfrMode mode)
{
    switch (mode)
    {
        case PcMultiGpuAfrMode::Disabled:    return "Disabled";
        case PcMultiGpuAfrMode::AFR:         return "Alternate Frame Rendering";
        case PcMultiGpuAfrMode::SplitFrame:  return "Split Frame Rendering";
        case PcMultiGpuAfrMode::Cooperative: return "Cooperative Rendering";
    }
    return "Unknown";
}

// ---------------------------------------------------------------------------
// Frame hooks
// ---------------------------------------------------------------------------

void PcMultiGpuDetector::beginFrame(int frameNumber)
{
    if (!s_available || !s_enabled || s_gpuCount < 2)
    {
        s_currentGpuIndex.store(0);
        return;
    }

    s_lastFrameNumber.store(frameNumber);

    switch (s_afrMode)
    {
        case PcMultiGpuAfrMode::AFR:
            // Alternate frames between GPU 0 and GPU 1
            s_currentGpuIndex.store(frameNumber % 2);
            break;

        case PcMultiGpuAfrMode::SplitFrame:
            // Both GPUs render halves; primary is the "current" for API purposes
            s_currentGpuIndex.store(0);
            break;

        case PcMultiGpuAfrMode::Cooperative:
            // NVLink cooperative: both GPUs share the workload
            s_currentGpuIndex.store(0);
            break;

        case PcMultiGpuAfrMode::Disabled:
        default:
            s_currentGpuIndex.store(0);
            break;
    }

    MC_LOG_DEBUG("multigpu", "PcMultiGpuDetector: beginFrame(%d) gpu=%d afrMode=%s\n",
                 frameNumber, s_currentGpuIndex.load(), getAfrModeName(s_afrMode));
}

void PcMultiGpuDetector::endFrame()
{
    if (!s_available || !s_enabled || s_gpuCount < 2)
        return;

    // Sync point for frame pacing across GPUs
    MC_LOG_DEBUG("multigpu", "PcMultiGpuDetector: endFrame() gpu=%d frame=%d\n",
                 s_currentGpuIndex.load(), s_lastFrameNumber.load());
}

int PcMultiGpuDetector::getCurrentGpuIndex()
{
    return s_currentGpuIndex.load();
}

#endif // PLATFORM_PC
