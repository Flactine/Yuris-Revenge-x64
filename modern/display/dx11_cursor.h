// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display_program.h"
#include "vxl_benchmark.h"
#include "dx11_cursor_view.h"
#include "window_viewport.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <bit>
#include <cstring>
#include <utility>

namespace YR::Display {

class Dx11Cursor {
public:
    HRESULT Initialize(ID3D11Device& device)
    {
        *this = Dx11Cursor{};
        Programs::Code code;
        HRESULT result = code.Load(Programs::CursorPS);
        if (FAILED(result)) return result;
        result = device.CreatePixelShader(code.data(), code.size(),
            nullptr, shader.GetAddressOf());
        if (FAILED(result)) return result;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return device.CreateBuffer(&desc, nullptr, constants.GetAddressOf());
    }

    // The frame renderer has already set up its full-screen triangle. Draw it only over
    // client pixels whose centers map inside the cursor, preserving the scene and bars.
    HRESULT Draw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
        SIZE client, SIZE logical, const CursorView& cursor)
    {
        if (!cursor.indices || !cursor.palette || !cursor.width || !cursor.height) return S_OK;
        const RECT viewport = WindowPresentation::Fit_Viewport(client, logical);
        if (viewport.right <= viewport.left || viewport.bottom <= viewport.top) return S_OK;
        constexpr LONG limit = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
        if (client.cx > limit || client.cy > limit || logical.cx > limit || logical.cy > limit ||
            cursor.width > limit || cursor.height > limit) return E_INVALIDARG;

        const LONG width = viewport.right - viewport.left;
        const LONG height = viewport.bottom - viewport.top;
        const RECT area{
            viewport.left + Edge(cursor.x, width, logical.cx),
            viewport.top + Edge(cursor.y, height, logical.cy),
            viewport.left + Edge(std::int64_t(cursor.x) + cursor.width, width, logical.cx),
            viewport.top + Edge(std::int64_t(cursor.y) + cursor.height, height, logical.cy),
        };
        if (area.left >= area.right || area.top >= area.bottom) return S_OK;
        if (!constants) return E_UNEXPECTED;
        const HRESULT result = Ensure_Texture(context, cursor.width, cursor.height);
        if (FAILED(result)) return result;

        // The caller can animate both buffers in place. Upload just this frame's tightly
        // packed indices and the 512-byte palette, without retaining CPU pointers.
        const D3D11_BOX region{0, 0, 0, cursor.width, cursor.height, 1};
        context.UpdateSubresource(texture.Get(), 0, &region, cursor.indices, cursor.width, 0);
        Constants data;
        data.logical = logical;
        data.origin = {viewport.left, viewport.top};
        data.extent = {width, height};
        data.position = {cursor.x, cursor.y};
        std::memcpy(data.palette, cursor.palette, sizeof(data.palette));
        context.UpdateSubresource(constants.Get(), 0, nullptr, &data, 0, 0);

        auto* output = &target;
        context.OMSetRenderTargets(1, &output, nullptr);
        const auto clipped = Viewport(area);
        context.RSSetViewports(1, &clipped);
        context.PSSetShader(shader.Get(), nullptr, 0);
        context.PSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context.PSSetShaderResources(0, 1, view.GetAddressOf());
        YR_VXL_ADD(draws,1);
        context.Draw(3, 0);
        ID3D11ShaderResourceView* noView = nullptr;
        ID3D11Buffer* noBuffer = nullptr;
        context.PSSetShaderResources(0, 1, &noView);
        context.PSSetConstantBuffers(0, 1, &noBuffer);
        const auto restored = Viewport(viewport);
        context.RSSetViewports(1, &restored);
        return S_OK;
    }

private:
    // First client pixel whose Map_Viewport_Point result is at least the clipped logical edge.
    static LONG Edge(std::int64_t edge, LONG display, LONG source)
    {
        if (edge <= 0) return 0;
        if (edge >= source) return display;
        return static_cast<LONG>((2 * edge * display + source - 1) / (2 * source));
    }

    static D3D11_VIEWPORT Viewport(RECT area)
    {
        return {float(area.left), float(area.top), float(area.right - area.left),
            float(area.bottom - area.top), 0.0f, 1.0f};
    }

    HRESULT Ensure_Texture(ID3D11DeviceContext& context, UINT width, UINT height)
    {
        if (width <= capacityX && height <= capacityY) return S_OK;
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        context.GetDevice(device.GetAddressOf());
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = (std::max)(capacityX, std::bit_ceil(width));
        desc.Height = (std::max)(capacityY, std::bit_ceil(height));
        desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R8_UINT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> next;
        HRESULT result = device->CreateTexture2D(&desc, nullptr, next.GetAddressOf());
        if (FAILED(result)) return result;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> nextView;
        result = device->CreateShaderResourceView(next.Get(), nullptr, nextView.GetAddressOf());
        if (FAILED(result)) return result;
        texture = std::move(next);
        view = std::move(nextView);
        capacityX = desc.Width;
        capacityY = desc.Height;
        return S_OK;
    }

    struct Constants {
        SIZE logical;
        POINT origin;
        SIZE extent;
        POINT position;
        unsigned short palette[256];
    };
    static_assert(sizeof(Constants) == 32 + 512);

    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    UINT capacityX{}, capacityY{};
};

} // namespace YR::Display
