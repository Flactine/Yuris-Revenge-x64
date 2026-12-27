// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "screenshot_frame.h"
#include <d3d11.h>
#include <wrl/client.h>
namespace YR::Display {
// A fully copied frame is still valid if Present reports an occluded
// window. Never accept a skipped draw, a failed copy or a device change.
constexpr bool ScreenshotComplete(HRESULT status, bool copied) noexcept
{
    return copied && (status == S_OK || status == DXGI_STATUS_OCCLUDED);
}

// Screenshot-only: one staging allocation/copy/map per explicit request.
// No retained GPU resource or borrowed pointer survives the callback.
inline bool ReadScreenshotTexture(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11Texture2D& source,
                                  const ScreenshotConsumer& consume)
{
    if (!consume || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) return false;
    Microsoft::WRL::ComPtr<ID3D11Device> owner, immediate;
    source.GetDevice(owner.GetAddressOf());
    context.GetDevice(immediate.GetAddressOf());
    if (owner.Get() != &device || immediate.Get() != &device || FAILED(device.GetDeviceRemovedReason())) return false;
    D3D11_TEXTURE2D_DESC desc{};
    source.GetDesc(&desc);
    if (!desc.Width || !desc.Height || desc.MipLevels != 1 || desc.ArraySize != 1 || desc.SampleDesc.Count != 1 ||
        desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || std::size_t(desc.Width) * desc.Height > (128u * 1024 * 1024) / 4)
        return false;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()))) return false;
    context.CopyResource(staging.Get(), &source);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
    struct Unmap {
        ID3D11DeviceContext& context;
        ID3D11Texture2D* texture;
        ~Unmap() { context.Unmap(texture, 0); }
    } unmap{context, staging.Get()};
    if (!mapped.pData || mapped.RowPitch < std::size_t(desc.Width) * 4 || FAILED(device.GetDeviceRemovedReason()))
        return false;
    return consume({mapped.pData, desc.Width, desc.Height, mapped.RowPitch});
}
} // namespace YR::Display
