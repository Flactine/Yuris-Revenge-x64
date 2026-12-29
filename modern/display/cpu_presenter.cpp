// SPDX-License-Identifier: GPL-3.0-or-later
#include "cpu_presenter.h"
#include "system_graphics.h"
#include <cstring>
#include <d3d9.h>
#include <wrl/client.h>

namespace YR::Display {

struct CpuPresenter::Device {
    Microsoft::WRL::ComPtr<IDirect3D9> api;
    Microsoft::WRL::ComPtr<IDirect3DDevice9> gpu;
    Microsoft::WRL::ComPtr<IDirect3DSurface9> upload;
    UINT width{}, height{};

    HRESULT Configure(HWND window, UINT w, UINT h)
    {
        static const auto create = System_Graphics_Entry<decltype(&::Direct3DCreate9)>(
            L"d3d9.dll", "Direct3DCreate9");
        if (!create) return D3DERR_NOTAVAILABLE;
        if (!api) api.Attach(create(D3D_SDK_VERSION));
        if (!api) return D3DERR_NOTAVAILABLE;
        D3DPRESENT_PARAMETERS params{};
        params.Windowed = TRUE;
        params.hDeviceWindow = window;
        params.BackBufferWidth = w;
        params.BackBufferHeight = h;
        params.BackBufferFormat = D3DFMT_X8R8G8B8;
        params.BackBufferCount = 1;
        // COPY preserves pixels not touched by a cursor-only paint.
        params.SwapEffect = D3DSWAPEFFECT_COPY;
        params.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
        upload.Reset();
        const HRESULT result = gpu ? gpu->Reset(&params) :
            api->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE, &params, &gpu);
        if (FAILED(result)) return result;
        width = w;
        height = h;
        return gpu->CreateOffscreenPlainSurface(w, h, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &upload, nullptr);
    }

    HRESULT Show(HWND window, const ScreenshotFrame& image, RECT area)
    {
        if (image.width != width || image.height != height) {
            const auto result = Configure(window, image.width, image.height);
            if (FAILED(result)) return result;
            area = {0, 0, LONG(width), LONG(height)};
        }
        if (!IsRectEmpty(&area)) {
            D3DLOCKED_RECT lock{};
            auto hr = upload->LockRect(&lock, &area, 0);
            if (FAILED(hr)) return hr;
            const auto* row = static_cast<const std::byte*>(image.pixels) + image.pitch * area.top + 4 * area.left;
            const auto bytes = std::size_t(area.right - area.left) * 4;
            auto* destination = static_cast<std::byte*>(lock.pBits);
            // Driver pitch is independent of both the primary surface and our DIB.
            if (bytes == image.pitch && bytes == std::size_t(lock.Pitch))
                std::memcpy(destination, row, bytes * (area.bottom - area.top));
            else for (LONG y = 0; y < area.bottom - area.top; ++y)
                std::memcpy(destination + std::ptrdiff_t(y) * lock.Pitch, row + image.pitch * y, bytes);
            hr = upload->UnlockRect();
            if (FAILED(hr)) return hr;
            Microsoft::WRL::ComPtr<IDirect3DSurface9> back;
            hr = gpu->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
            if (FAILED(hr)) return hr;
            const POINT offset{area.left, area.top};
            hr = gpu->UpdateSurface(upload.Get(), &area, back.Get(), &offset);
            if (FAILED(hr)) return hr;
        }
        return gpu->Present(nullptr, nullptr, nullptr, nullptr);
    }
};

CpuPresenter::CpuPresenter() = default;
CpuPresenter::~CpuPresenter() = default;

HRESULT CpuPresenter::Initialize(HWND target)
{
    if (!target || !IsWindow(target) || window) return E_INVALIDARG;
    window = target;
    RECT r{};
    GetClientRect(window, &r);
    device.reset(new (std::nothrow) Device);
    const auto result = device ? device->Configure(window, (std::max)(1L, r.right),
        (std::max)(1L, r.bottom)) : E_OUTOFMEMORY;
    if (FAILED(result)) device.reset();
    return result;
}

void CpuPresenter::Reset() noexcept
{
    window = nullptr;
    retryAt = 0;
    device.reset();
    frame = {};
}

HRESULT CpuPresenter::Present()
{
    if (!window || presenting) return E_UNEXPECTED;
    const auto image = frame.View();
    if (!image.pixels) return E_INVALIDARG;
    struct Scope { bool& busy; ~Scope() { busy = false; } } scope{presenting};
    presenting = true;
    RECT area = frame.Dirty();
    if (retryAt && GetTickCount64() >= retryAt) {
        retryAt = 0;
        device.reset(new (std::nothrow) Device);
        area = {0, 0, LONG(image.width), LONG(image.height)};
    }
    if (device) {
        const auto hr = device->Show(window, image, area);
        if (SUCCEEDED(hr)) return S_OK;
        // A lost device can survive a focus or display change. Drop all its
        // resources before the next attempt. Never spin on an absent runtime.
        device.reset();
        if (hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICENOTRESET || hr == D3DERR_DRIVERINTERNALERROR)
            retryAt = GetTickCount64() + 2000;
    }
    BITMAPINFO info{};
    auto& h = info.bmiHeader;
    h.biSize = sizeof h;
    h.biWidth = LONG(image.width);
    h.biHeight = -LONG(image.height);
    h.biPlanes = 1;
    h.biBitCount = 32;
    h.biCompression = BI_RGB;
    const auto dc = GetDC(window);
    if (!dc) return E_FAIL;
    const auto lines = SetDIBitsToDevice(dc, 0, 0, image.width, image.height, 0, 0, 0,
        image.height, image.pixels, &info, DIB_RGB_COLORS);
    ReleaseDC(window, dc);
    return lines ? S_OK : E_FAIL;
}

} // namespace YR::Display
