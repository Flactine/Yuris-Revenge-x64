// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display_program.h"
#include "../bink/video_planes.h"
#include "scene_color.h"
#include "window_viewport.h"
#include "vqa_plane.h"

#include <array>
#include <d3d11.h>
#include <utility>
#include <wrl/client.h>

namespace YR::Display {

// Each movie has exactly one live frame. Upload raw decoder planes only
// when the frame changes. The PS samples at the same pixel centres as the UI.
class Dx11MovieLayer {
    using Texture = Microsoft::WRL::ComPtr<ID3D11Texture2D>;
    using View = Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>;
    struct Geometry {
        SIZE logical;
        POINT origin;
        SIZE extent;
        POINT position;
        RECT occlusion[2];
        UINT fullRange;
        UINT format;
        SIZE source;
        SIZE destination;
        UINT transparent;
        UINT hasOverlay;
        RECT caption;
        RECT overlay[2];
    };
    static_assert(sizeof(Geometry) == 144);

    bool Initialize(ID3D11Device& device, int width, int height, UINT sourceFormat = 0)
    {
        // Retain a compatible shader even when a movie starts in high color.
        // An output change can happen with the same device and decoded frame.
        Programs::Code code;
        if (FAILED(code.Load(Programs::MoviePS)) || FAILED(device.CreatePixelShader(
            code.data(), code.size(), nullptr, shader.GetAddressOf()))) return false;
        D3D11_BUFFER_DESC cb{};
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        cb.ByteWidth = sizeof(Geometry);
        if (FAILED(device.CreateBuffer(&cb, nullptr, geometry.GetAddressOf()))) return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Format = DXGI_FORMAT_R8_UINT;
        desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        // Allocate exactly the planes sampled by this format, once per
        // movie/device: YUV, index + palette, or a single hicolor plane.
        const int count = !sourceFormat ? 3 : sourceFormat == UINT(VqaPlane::Format::Indexed) ? 2 : 1;
        if (count == 1) desc.Format = DXGI_FORMAT_R16_UINT;
        for (int i = 0; i < count; ++i) {
            desc.Width = !i ? width : sourceFormat ? 768 : width / 2;
            desc.Height = !i ? height : sourceFormat ? 1 : height / 2;
            if (FAILED(device.CreateTexture2D(&desc, nullptr, planes[i].GetAddressOf())) ||
                FAILED(device.CreateShaderResourceView(planes[i].Get(), nullptr, views[i].GetAddressOf()))) return false;
        }
        format = sourceFormat;
        destination = size = {width, height};
        return true;
    }

    ID3D11PixelShader* MovieShader(ID3D11DeviceContext& context) const
    {
        if (!requestRgb888) return shader.Get();
        // A failed optional program falls back until the layer is recreated.
        if (!tried888) {
            tried888 = true;
            Microsoft::WRL::ComPtr<ID3D11Device> device;
            context.GetDevice(&device);
            Programs::Code code;
            if (FAILED(code.Load(Programs::Movie888PS)) || FAILED(device->CreatePixelShader(
                code.data(), code.size(), nullptr, shader888.GetAddressOf()))) return shader.Get();
        }
        return shader888 ? shader888.Get() : shader.Get();
    }

    static LONG Edge(LONG edge, LONG display, LONG source)
    {
        if (edge <= 0) return 0;
        if (edge >= source) return display;
        return LONG((2LL * edge * display + source - 1) / (2LL * source));
    }

public:
    bool Upload(ID3D11Device& device, ID3D11DeviceContext& context,
        const LegacyBink::VideoPlanes& frame, POINT origin)
    {
        if (frame.width <= 0 || frame.height <= 0 || ((frame.width | frame.height) & 1)
            || frame.width > 8192 || frame.height > 8192) return false;
        for (int i = 0; i < 3; ++i) {
            if (!frame.data[i] || frame.pitch[i] < (i ? frame.width / 2 : frame.width)) return false;
        }
        if (format || size.cx != frame.width || size.cy != frame.height) {
            Dx11MovieLayer next;
            if (!next.Initialize(device, frame.width, frame.height)) return false;
            *this = std::move(next);
        }
        if (!ready || frame.serial != serial) {
            for (int i = 0; i < 3; ++i) {
                context.UpdateSubresource(planes[i].Get(), 0, nullptr, frame.data[i], frame.pitch[i], 0);
            }
            serial = frame.serial;
            fullRange = frame.fullRange;
            ready = true;
        }
        position = origin;
        return true;
    }

    bool Upload_Vqa(ID3D11Device& device, ID3D11DeviceContext& context, const VqaPlane& frame,
        POINT origin, SIZE target)
    {
        const bool indexed = frame.format == VqaPlane::Format::Indexed;
        if (!frame.pixels || (indexed && !frame.palette) || frame.width <= 0 || frame.height <= 0
            || frame.width > 8192 || frame.height > 8192 || frame.pitch < frame.width * (indexed ? 1 : 2)
            || target.cx <= 0 || target.cy <= 0 || target.cx > 65535 || target.cy > 65535
            || UINT(frame.format) < 1 || UINT(frame.format) > UINT(VqaPlane::Format::RGB565)) return false;
        if (format != UINT(frame.format) || size.cx != frame.width || size.cy != frame.height) {
            Dx11MovieLayer next;
            if (!next.Initialize(device, frame.width, frame.height, UINT(frame.format))) return false;
            *this = std::move(next);
        }
        context.UpdateSubresource(planes[0].Get(), 0, nullptr, frame.pixels, frame.pitch, 0);
        if (indexed && (!ready || frame.paletteChanged)) {
            context.UpdateSubresource(planes[1].Get(), 0, nullptr, frame.palette, 768, 0);
        }
        transparent = indexed && frame.transparent;
        destination = target;
        position = origin;
        ready = true;
        return true;
    }

    void Clear_Caption() noexcept { caption = {}; }

    // Only the changed glyph rectangle is borrowed, synchronously. Keep a
    // single texture at the subtitle canvas capacity across cue changes.
    bool Set_Caption(ID3D11Device& device, ID3D11DeviceContext& context,
        RECT area, SIZE canvas, const void* pixels, int pitch)
    {
        const LONG w = area.right - area.left, h = area.bottom - area.top;
        if (!ready || !pixels || w <= 0 || h <= 0 || canvas.cx < w || canvas.cy < h
            || canvas.cx > 8192 || canvas.cy > 8192 || pitch < w * 2) return false;
        if (capacity.cx != canvas.cx || capacity.cy != canvas.cy) {
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = canvas.cx;
            desc.Height = canvas.cy;
            desc.Format = DXGI_FORMAT_R16_UINT;
            desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            Texture texture;
            View view;
            if (FAILED(device.CreateTexture2D(&desc, nullptr, &texture))
                || FAILED(device.CreateShaderResourceView(texture.Get(), nullptr, &view))) return false;
            subtitle = std::move(texture);
            subtitleView = std::move(view);
            capacity = canvas;
        }
        const D3D11_BOX box{0, 0, 0, UINT(w), UINT(h), 1};
        context.UpdateSubresource(subtitle.Get(), 0, &box, pixels, pitch, 0);
        caption = area;
        return true;
    }

    bool Draw(ID3D11DeviceContext& context, SIZE client, SIZE logical, const RECT (&cover)[2],
        POINT shift = {}, const RECT* clip = nullptr, const RECT (*overlay)[2] = nullptr) const
    {
        const RECT viewport = WindowPresentation::Fit_Viewport(client, logical);
        if (!ready || IsRectEmpty(&viewport)) return false;
        const SIZE extent{viewport.right - viewport.left, viewport.bottom - viewport.top};
        const POINT origin{position.x + shift.x, position.y + shift.y};
        RECT image{origin.x, origin.y, origin.x + destination.cx, origin.y + destination.cy};
        if (clip && !IntersectRect(&image, &image, clip)) return false;
        const LONG left = viewport.left + Edge(image.left, extent.cx, logical.cx);
        const LONG top = viewport.top + Edge(image.top, extent.cy, logical.cy);
        const LONG right = viewport.left + Edge(image.right, extent.cx, logical.cx);
        const LONG bottom = viewport.top + Edge(image.bottom, extent.cy, logical.cy);
        if (left >= right || top >= bottom) return false;
        const D3D11_VIEWPORT area{float(left), float(top), float(right - left), float(bottom - top), 0, 1};
        const Geometry data{logical, {viewport.left, viewport.top}, extent, origin,
            {cover[0], cover[1]}, UINT(fullRange), format, size, destination, UINT(transparent),
            UINT(overlay != nullptr), caption, {overlay ? (*overlay)[0] : RECT{}, overlay ? (*overlay)[1] : RECT{}}};
        context.UpdateSubresource(geometry.Get(), 0, nullptr, &data, 0, 0);
        ID3D11ShaderResourceView* sources[]{views[0].Get(), views[1].Get(), views[2].Get(), subtitleView.Get()};
        context.PSSetShader(MovieShader(context), nullptr, 0);
        context.PSSetConstantBuffers(0, 1, geometry.GetAddressOf());
        context.PSSetShaderResources(0, 4, sources);
        context.RSSetViewports(1, &area);
        context.Draw(3, 0);
        const D3D11_VIEWPORT restore{float(viewport.left), float(viewport.top),
            float(extent.cx), float(extent.cy), 0, 1};
        context.RSSetViewports(1, &restore);
        ID3D11ShaderResourceView* empty[4]{};
        ID3D11Buffer* unbound = nullptr;
        context.PSSetShaderResources(0, 4, empty);
        context.PSSetConstantBuffers(0, 1, &unbound);
        return true;
    }

private:
    std::array<Texture, 3> planes;
    std::array<View, 3> views;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    mutable Microsoft::WRL::ComPtr<ID3D11PixelShader> shader888;
    mutable bool tried888{};
    Microsoft::WRL::ComPtr<ID3D11Buffer> geometry;
    Texture subtitle;
    View subtitleView;
    RECT caption{};
    SIZE capacity{};
    SIZE size{}, destination{};
    UINT format{};
    POINT position{};
    std::uint64_t serial{};
    bool ready{}, fullRange{}, transparent{};
};

} // namespace YR::Display
