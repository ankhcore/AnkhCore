// AnkhCore — DirectX / DirectComposition Hardware Animation Helper
// Standalone module (zero conflict with core UI/app files).
// Dynamically probes D3D11 / DXGI / DirectComposition availability and provides
// a frame-rate-independent Spring & Cubic-Bezier animation solver for 60-240Hz GPU animations.
#pragma once
#include "base.h"
#include <dxgi.h>
#include <d3d11.h>

namespace ak {

struct DxCapabilityInfo {
    bool dxgiAvailable = false;
    bool d3d11Available = false;
    bool dcompAvailable = false;
    bool hardwareAccelerated = false;
    std::wstring adapterName;
    uint64_t dedicatedVramMB = 0;
    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_9_1;
};

struct SpringState {
    float value = 0.0f;
    float velocity = 0.0f;
    float target = 0.0f;
};

class DxAnimationEngine {
public:
    // Probes GPU + D3D11 + DirectComposition support without requiring static link to dcomp.lib/dxgi.lib.
    static DxCapabilityInfo ProbeCapabilities() {
        DxCapabilityInfo info{};

        HMODULE hDxgi = LoadLibraryW(L"dxgi.dll");
        HMODULE hD3d11 = LoadLibraryW(L"d3d11.dll");
        HMODULE hDcomp = LoadLibraryW(L"dcomp.dll");

        info.dcompAvailable = (hDcomp != nullptr && GetProcAddress(hDcomp, "DCompositionCreateDevice") != nullptr);

        if (hDxgi) {
            using FnCreateFactory = HRESULT(WINAPI*)(REFIID, void**);
            auto fnFactory = reinterpret_cast<FnCreateFactory>(GetProcAddress(hDxgi, "CreateDXGIFactory1"));
            if (fnFactory) {
                IDXGIFactory1* factory = nullptr;
                if (SUCCEEDED(fnFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory) {
                    info.dxgiAvailable = true;
                    IDXGIAdapter1* adapter = nullptr;
                    if (SUCCEEDED(factory->EnumAdapters1(0, &adapter)) && adapter) {
                        DXGI_ADAPTER_DESC1 desc{};
                        if (SUCCEEDED(adapter->GetDesc1(&desc))) {
                            info.adapterName = desc.Description;
                            info.dedicatedVramMB = static_cast<uint64_t>(desc.DedicatedVideoMemory / (1024ULL * 1024ULL));
                            info.hardwareAccelerated = ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0);
                        }
                        adapter->Release();
                    }
                    factory->Release();
                }
            }
        }

        if (hD3d11) {
            using FnCreateDev = HRESULT(WINAPI*)(
                IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
                const D3D_FEATURE_LEVEL*, UINT, UINT,
                ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
            auto fnDev = reinterpret_cast<FnCreateDev>(GetProcAddress(hD3d11, "D3D11CreateDevice"));
            if (fnDev) {
                const D3D_FEATURE_LEVEL levels[] = {
                    D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1
                };
                ID3D11Device* dev = nullptr;
                D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_9_1;
                if (SUCCEEDED(fnDev(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                    levels, 3, D3D11_SDK_VERSION, &dev, &fl, nullptr)) && dev) {
                    info.d3d11Available = true;
                    info.featureLevel = fl;
                    dev->Release();
                }
            }
        }

        if (hDcomp) FreeLibrary(hDcomp);
        if (hD3d11) FreeLibrary(hD3d11);
        if (hDxgi) FreeLibrary(hDxgi);
        return info;
    }

    // Frame-rate-independent critically-damped / under-damped spring step.
    // Returns true while still animating; false once settled within epsilon.
    static bool StepSpring(SpringState& s, float dtSec, float stiffness = 240.0f, float damping = 22.0f, float eps = 0.001f) {
        if (dtSec <= 0.0f) return true;
        // Clamp dt to avoid explosion after a pause/minimize
        if (dtSec > 0.05f) dtSec = 0.05f;

        const float force = (s.target - s.value) * stiffness;
        const float accel = force - (s.velocity * damping);
        s.velocity += accel * dtSec;
        s.value += s.velocity * dtSec;

        if (std::fabs(s.target - s.value) < eps && std::fabs(s.velocity) < eps) {
            s.value = s.target;
            s.velocity = 0.0f;
            return false;
        }
        return true;
    }

    // Smooth ease-out cubic curve (t in [0, 1]) for DirectComposition keyframes.
    static float EaseOutCubic(float t) {
        if (t <= 0.0f) return 0.0f;
        if (t >= 1.0f) return 1.0f;
        const float inv = 1.0f - t;
        return 1.0f - (inv * inv * inv);
    }
};

} // namespace ak
