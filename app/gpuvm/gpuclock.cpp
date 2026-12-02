#include "gpuclock.h"

#include <SDL.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

using Microsoft::WRL::ComPtr;
#endif

namespace GpuVM {

#ifdef _WIN32
namespace {

// nvapi_interface.h ids and NV_SET_SLEEP_MODE_PARAMS_V1 (nvapi.h, R610).
constexpr unsigned int kNvInitialize = 0x0150E828;
constexpr unsigned int kNvSetSleepMode = 0xAC1CA9E0;

struct SleepModeParams {
    unsigned int version;
    unsigned char lowLatencyMode;
    unsigned char lowLatencyBoost;
    unsigned int minimumIntervalUs;
    unsigned char useMarkersToOptimize;
    unsigned char useMinQueueTime;
    unsigned char reserved[30];
};
static_assert(sizeof(SleepModeParams) == 44, "NV_SET_SLEEP_MODE_PARAMS_V1");

using QueryInterfaceFn = void* (__cdecl*)(unsigned int);
using InitializeFn = int (__cdecl*)();
using SetSleepModeFn = int (__cdecl*)(IUnknown*, SleepModeParams*);

ComPtr<ID3D11Device> s_Device;
SetSleepModeFn s_SetSleepMode = nullptr;

bool request(bool boost)
{
    SleepModeParams p = {};
    p.version = sizeof(SleepModeParams) | (1u << 16);
    p.lowLatencyBoost = boost ? 1 : 0;
    return s_SetSleepMode(s_Device.Get(), &p) == 0;
}

ComPtr<IDXGIAdapter1> nvidiaAdapter()
{
    ComPtr<IDXGIFactory1> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        return nullptr;
    }
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; i++) {
        DXGI_ADAPTER_DESC1 desc;
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && desc.VendorId == 0x10DE && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            return adapter;
        }
        adapter.Reset();
    }
    return nullptr;
}

}
#endif

void keepGpuClocksUp(bool on)
{
#ifdef _WIN32
    if (!on) {
        if (s_Device && s_SetSleepMode) {
            request(false);
        }
        s_Device.Reset();
        return;
    }
    if (s_Device) {
        return;
    }
    ComPtr<IDXGIAdapter1> adapter = nvidiaAdapter();
    if (!adapter) {
        return;
    }
    // From System32 only: never a copy next to the viewer.
    HMODULE nvapi = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto query = nvapi ? reinterpret_cast<QueryInterfaceFn>(GetProcAddress(nvapi, "nvapi_QueryInterface")) : nullptr;
    auto initialize = query ? reinterpret_cast<InitializeFn>(query(kNvInitialize)) : nullptr;
    s_SetSleepMode = query ? reinterpret_cast<SetSleepModeFn>(query(kNvSetSleepMode)) : nullptr;
    if (!initialize || !s_SetSleepMode || initialize() != 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "GpuVM: NVIDIA's API is unavailable; the GPU may lower its clocks");
        s_SetSleepMode = nullptr;
        return;
    }
    if (FAILED(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                 &s_Device, nullptr, nullptr))) {
        return;
    }
    const bool ok = request(true);
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "GpuVM: GPU clocks kept up while streaming: %s", ok ? "yes" : "refused");
    if (!ok) {
        s_Device.Reset();
    }
#else
    (void)on;
#endif
}

}
