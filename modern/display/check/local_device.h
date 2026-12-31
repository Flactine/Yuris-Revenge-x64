// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <d3d11on12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

namespace YR::Check {
using Microsoft::WRL::ComPtr;

// Each removal runs in a fresh fixture process. Only its first device is
// 11-on-12. Keep both identities alive through recovery to rule out reuse.
struct LocalDevice {
    HMODULE runtime = nullptr;
    ComPtr<ID3D12Device5> owner;
    ComPtr<ID3D11Device> wrapped;
    ComPtr<ID3D11On12Device1> bridge;
    DWORD pid = 0;
    HRESULT setup = E_PENDING;

    ~LocalDevice()
    {
        bridge.Reset();
        wrapped.Reset();
        owner.Reset();
        if (runtime) FreeLibrary(runtime);
    }

    HRESULT Create(IDXGIAdapter* adapter, UINT flags, const D3D_FEATURE_LEVEL* levels, UINT count,
        ID3D11Device** device, D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
    {
        if (!adapter) return E_INVALIDARG;
        // Keep the original DX11-only regression runnable without D3D12.
        runtime = LoadLibraryExW(L"d3d12.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto create = runtime ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(
            GetProcAddress(runtime, "D3D12CreateDevice")) : nullptr;
        const auto wrap = reinterpret_cast<PFN_D3D11ON12_CREATE_DEVICE>(
            GetProcAddress(GetModuleHandleW(L"d3d11.dll"), "D3D11On12CreateDevice"));
        if (!create || !wrap) return DXGI_ERROR_UNSUPPORTED;
        pid = GetCurrentProcessId();
        HRESULT hr = create(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&owner));
        if (FAILED(hr)) return hr;
        D3D12_COMMAND_QUEUE_DESC desc{};
        desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        ComPtr<ID3D12CommandQueue> queue;
        hr = owner->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue));
        if (FAILED(hr)) return hr;
        IUnknown* direct = queue.Get();
        hr = wrap(owner.Get(), flags, levels, count, &direct, 1, 0, device, context, level);
        if (FAILED(hr)) return hr;
        wrapped = *device;
        return wrapped.As(&bridge);
    }
};
} // namespace YR::Check
