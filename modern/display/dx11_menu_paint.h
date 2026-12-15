// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "menu_paint.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <bit>
#include <memory>
#include <unordered_map>

namespace YR::Display {

class Dx11MenuPaint {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Settled : MenuHandoff {
        Ptr<ID3D11Texture2D> mask;
        Ptr<ID3D11ShaderResourceView> view;

        ~Settled()
        {
            if (current == this) current = nullptr;
        }

        bool Attach(ID3D11DeviceContext& context, MenuHandoff& end)
        {
            if (!end.surface || IsRectEmpty(&end.bounds) || end.bounds.left < 0 || end.bounds.top < 0
                || end.bounds.right > end.size.cx || end.bounds.bottom > end.size.cy
                || end.size.cx > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
                || end.size.cy > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION) return false;
            // Two bits per covered pixel. Allocate once at handoff so the
            // software fallback remains available if the device refuses it.
            end.pitch = (end.bounds.right - end.bounds.left + 15) / 16;
            const auto height = UINT(end.bounds.bottom - end.bounds.top);
            end.released.resize(end.pitch * height);
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = end.pitch;
            desc.Height = height;
            desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
            desc.Format = DXGI_FORMAT_R32_UINT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            const D3D11_SUBRESOURCE_DATA zero{end.released.data(), end.pitch * 4, 0};
            Ptr<ID3D11Device> device;
            context.GetDevice(device.GetAddressOf());
            if (FAILED(device->CreateTexture2D(&desc, &zero, mask.GetAddressOf()))
                || FAILED(device->CreateShaderResourceView(mask.Get(), nullptr, view.GetAddressOf()))) return false;
            static_cast<MenuHandoff&>(*this) = std::move(end);
            current = this;
            return true;
        }

        void Bind(ID3D11DeviceContext& context)
        {
            if (!IsRectEmpty(&upload)) {
                const D3D11_BOX box{UINT(upload.left - bounds.left) / 16, UINT(upload.top - bounds.top), 0,
                    (UINT(upload.right - bounds.left) + 15) / 16, UINT(upload.bottom - bounds.top), 1};
                context.UpdateSubresource(mask.Get(), 0, &box, released.data() + box.top * pitch + box.left, pitch * 4, 0);
                upload = {};
                masked = true;
            }
            if (masked) context.PSSetShaderResources(1, 1, view.GetAddressOf());
        }
    };
    struct Batch {
        Ptr<ID3D11Buffer> data;
        Ptr<ID3D11ShaderResourceView> view;
        unsigned capacity{}, count{}, uploaded{};
        Batch *prev{}, *next{};
        MenuPlane plane{};
        std::unique_ptr<Settled> settled;
    };
    struct Chain { Batch *head{}, *tail{}; };
    struct Geometry {
        SIZE logical, extent;
        POINT origin;
        unsigned plane, first;
        RECT cover[2], mask;
    };
    static_assert(sizeof(Geometry) == 80);

    std::unordered_map<HWND, Batch> batches;
    Chain controls[5]{};
    Ptr<ID3D11VertexShader> vertex;
    Ptr<ID3D11PixelShader> pixel;
    Ptr<ID3D11Buffer> geometry;
    Ptr<ID3D11BlendState> coverage;

    void Unlink(Batch& b) noexcept
    {
        auto& chain = controls[unsigned(b.plane)];
        if (b.prev) b.prev->next = b.next;
        else chain.head = b.next;
        if (b.next) b.next->prev = b.prev;
        else chain.tail = b.prev;
    }

    bool Initialize(ID3D11Device& device)
    {
        if (geometry) return true;
        Ptr<ID3DBlob> vs, ps;
        if (FAILED(D3DCompile(Shader, sizeof Shader - 1, "menu paint", nullptr, nullptr, "VS", "vs_4_0",
                D3DCOMPILE_ENABLE_STRICTNESS, 0, vs.GetAddressOf(), nullptr))
            || FAILED(D3DCompile(Shader, sizeof Shader - 1, "menu paint", nullptr, nullptr, "PS", "ps_4_0",
                D3DCOMPILE_ENABLE_STRICTNESS, 0, ps.GetAddressOf(), nullptr))
            || FAILED(device.CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr,
                vertex.ReleaseAndGetAddressOf()))
            || FAILED(device.CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr,
                pixel.ReleaseAndGetAddressOf()))) return false;
        D3D11_BLEND_DESC blend{};
        auto& rt = blend.RenderTarget[0];
        rt.BlendEnable = TRUE;
        rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        rt.BlendOp = rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE;
        rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(device.CreateBlendState(&blend, coverage.ReleaseAndGetAddressOf()))) return false;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Geometry);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(device.CreateBuffer(&desc, nullptr, geometry.GetAddressOf()));
    }

public:
    // Intrusive links refer to the map's nodes. Only a move may transfer
    // the device resources, since copying the links would alias the old UI.
    Dx11MenuPaint() = default;
    Dx11MenuPaint(const Dx11MenuPaint&) = delete;
    Dx11MenuPaint& operator=(const Dx11MenuPaint&) = delete;
    Dx11MenuPaint(Dx11MenuPaint&&) = default;
    Dx11MenuPaint& operator=(Dx11MenuPaint&&) = default;

    bool Empty() const noexcept { return batches.empty(); }
    bool Has_Backdrop() const noexcept { return controls[3].head != nullptr; }
    bool Has_Transition() const noexcept { return controls[4].head != nullptr; }
    bool Replace(ID3D11DeviceContext& context, HWND window, const MenuPaint& paint, MenuPlane plane)
    {
        // A dialog change keeps the same device. Share its compiled shaders
        // and constants until the replacement upload has committed.
        Dx11MenuPaint next;
        next.vertex = vertex;
        next.pixel = pixel;
        next.geometry = geometry;
        next.coverage = coverage;
        if (!next.Set(context, window, paint, plane)) return false;
        *this = std::move(next);
        return true;
    }
    void Clear() noexcept
    {
        batches.clear();
        controls[0] = controls[1] = controls[2] = controls[3] = controls[4] = {};
    }

    bool Remove(HWND window) noexcept
    {
        const auto it = batches.find(window);
        if (it == batches.end()) return false;
        Unlink(it->second);
        batches.erase(it);
        return true;
    }

    bool Set(ID3D11DeviceContext& context, HWND window, const MenuPaint& paint, MenuPlane plane)
    {
        if (!window || paint.failed || unsigned(plane) > unsigned(MenuPlane::Transition)
            || paint.alpha < -1 || paint.alpha > 255
            || paint.quads.size() > MenuPaint::MaxQuads
            || paint.bytes.size() > MenuPaint::MaxBytes) return false;
        if (plane == MenuPlane::Transition) {
            if (!paint.transitionCount) return false;
            if (paint.quads.empty()) {
                // Loss of the batch (including device recreation) must
                // trigger software recovery, never a successful empty draw.
                auto it = batches.find(window);
                if (it == batches.end() || it->second.plane != plane
                    || it->second.settled || paint.transitionCount > it->second.uploaded) return false;
                if (paint.finish) {
                    auto& batch = it->second;
                    auto& end = *paint.finish;
                    if (end.item != window || end.first != batch.count || end.first != paint.transitionCount
                        || end.first >= batch.uploaded || end.source.quads.size() != batch.uploaded) return false;
                    auto next = std::make_unique<Settled>();
                    if (!next->Attach(context, end)) return false;
                    batch.settled = std::move(next);
                    return true;
                }
                it->second.count = paint.transitionCount;
                return true;
            }
            if (paint.finish || paint.transitionCount > paint.quads.size()) return false;
            if (Has_Transition()) {
                const auto it = batches.find(window);
                if (it == batches.end() || it->second.plane != plane) return false;
            }
        }
        if (paint.quads.empty()) {
            Remove(window);
            return true;
        }
        auto it = batches.find(window);
        if (it == batches.end() && batches.size() >= 128) return false;
        const UINT header = 24 + UINT(paint.quads.size() * sizeof(MenuPaint::Quad));
        const UINT required = header + UINT(paint.bytes.size());
        Batch fresh;
        auto& destination = it == batches.end() ? fresh : it->second;
        auto& upload = destination.capacity < required ? fresh : destination;
        if (!upload.capacity) {
            Ptr<ID3D11Device> device;
            context.GetDevice(device.GetAddressOf());
            if (!Initialize(*device.Get())) return false;
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = std::bit_ceil(required);
            desc.Usage = D3D11_USAGE_DYNAMIC;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
            srv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            srv.Format = DXGI_FORMAT_R32_UINT;
            srv.Buffer.NumElements = desc.ByteWidth / 4;
            if (FAILED(device->CreateBuffer(&desc, nullptr, fresh.data.GetAddressOf()))
                || FAILED(device->CreateShaderResourceView(fresh.data.Get(), &srv, fresh.view.GetAddressOf()))) return false;
            fresh.capacity = desc.ByteWidth;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(upload.data.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        *static_cast<UINT*>(mapped.pData) = header;
        static_cast<UINT*>(mapped.pData)[1] = UINT(paint.alpha + 1);
        std::memcpy(static_cast<char*>(mapped.pData) + 8, &paint.dim, 16);
        std::memcpy(static_cast<char*>(mapped.pData) + 24, paint.quads.data(), header - 24);
        if (!paint.bytes.empty()) std::memcpy(static_cast<char*>(mapped.pData) + header, paint.bytes.data(), paint.bytes.size());
        context.Unmap(upload.data.Get(), 0);
        if (it == batches.end()) it = batches.try_emplace(window).first;
        else Unlink(it->second);
        auto& batch = it->second;
        if (&upload == &fresh) batch = std::move(fresh);
        batch.settled.reset();
        batch.uploaded = UINT(paint.quads.size());
        batch.count = plane == MenuPlane::Transition ? paint.transitionCount : batch.uploaded;
        batch.plane = plane;
        auto& chain = controls[unsigned(plane)];
        batch.prev = chain.tail;
        batch.next = nullptr;
        if (batch.prev) batch.prev->next = &batch;
        else chain.head = &batch;
        chain.tail = &batch;
        // A successful new page supersedes just the transient background.
        if (plane == MenuPlane::Backdrop && controls[4].head && controls[4].head->settled)
            Remove(controls[4].head->settled->item);
        return true;
    }

    unsigned Draw(ID3D11DeviceContext& context, SIZE logical, RECT viewport, const RECT (&cover)[2],
        bool backdrop = false) const
    {
        if (backdrop ? (!Has_Backdrop() && !Has_Transition())
            : (!controls[0].head && !controls[1].head && !controls[2].head)) return 0;
        Ptr<ID3D11BlendState> savedBlend;
        float factors[4];
        UINT sampleMask;
        context.OMGetBlendState(savedBlend.GetAddressOf(), factors, &sampleMask);
        context.OMSetBlendState(coverage.Get(), nullptr, ~0u);
        Ptr<ID3D11VertexShader> restore;
        context.VSGetShader(restore.GetAddressOf(), nullptr, nullptr);
        context.VSSetShader(vertex.Get(), nullptr, 0);
        context.PSSetShader(pixel.Get(), nullptr, 0);
        context.VSSetConstantBuffers(0, 1, geometry.GetAddressOf());
        context.PSSetConstantBuffers(0, 1, geometry.GetAddressOf());
        Geometry g{logical, {viewport.right - viewport.left, viewport.bottom - viewport.top},
            {viewport.left, viewport.top}, 0, 0, {cover[0], cover[1]}};
        // Present only submitted controls, in paint order. A batch owns one
        // independently replaceable SRV. Repacking every unchanged glyph on
        // each paint to combine the draws would also require a full UI walk.
        auto draw = [&](unsigned plane) {
            if (!controls[plane].head) return;
            g.plane = backdrop ? 0 : plane;
            auto* end = controls[plane].head->settled.get();
            if (end) {
                if (end->size.cx != logical.cx || end->size.cy != logical.cy) return;
                end->Bind(context);
                if (end->masked) g.mask = end->bounds;
                if (end->published) g.first = end->first;
            }
            context.UpdateSubresource(geometry.Get(), 0, nullptr, &g, 0, 0);
            for (auto* b = controls[plane].head; b; b = b->next) {
                context.VSSetShaderResources(0, 1, b->view.GetAddressOf());
                context.PSSetShaderResources(0, 1, b->view.GetAddressOf());
                context.DrawInstanced(6, g.first ? b->uploaded - g.first : b->count, 0, 0);
            }
            if (end && end->masked) {
                ID3D11ShaderResourceView* none{};
                context.PSSetShaderResources(1, 1, &none);
                g.mask = {};
            }
            g.first = 0;
        };
        if (backdrop) {
            draw(3);
            draw(4);
        } else {
            draw(0);
            draw(1);
            draw(2);
        }
        ID3D11ShaderResourceView* noView{};
        ID3D11Buffer* noBuffer{};
        context.VSSetShaderResources(0, 1, &noView);
        context.PSSetShaderResources(0, 1, &noView);
        context.VSSetConstantBuffers(0, 1, &noBuffer);
        context.PSSetConstantBuffers(0, 1, &noBuffer);
        context.VSSetShader(restore.Get(), nullptr, 0);
        context.OMSetBlendState(savedBlend.Get(), factors, sampleMask);
        return backdrop && Has_Backdrop() ? MenuBackdropDrawn : MenuPaintDrawn;
    }

private:
    static constexpr char Shader[] = R"(
Buffer<uint> src : register(t0);
Texture2D<uint> released : register(t1);
cbuffer Geometry : register(b0) {
    uint2 logical, extent;
    uint2 origin;
    uint plane, first;
    int4 drop, tip, maskBounds;
};
struct Vertex {
    float4 position : SV_POSITION;
    nointerpolation int4 bounds : TEXCOORD0;
    nointerpolation uint4 image : TEXCOORD1;
    nointerpolation uint4 style : TEXCOORD2;
};
Vertex VS(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
    Vertex o;
    uint i = 6 + 12 * (instance + first);
    o.bounds = int4(src[i], src[i+1], src[i+2], src[i+3]);
    o.image = uint4(src[i+4], src[0] + src[i+5], src[i+6], src[i+7]);
    o.style = uint4(src[i+8], src[i+9], src[i+10], src[i+11]);
    bool right = vertex == 1 || vertex == 4 || vertex == 5;
    bool bottom = vertex == 2 || vertex == 3 || vertex == 5;
    int2 corner = int2(right ? o.bounds.z : o.bounds.x, bottom ? o.bounds.w : o.bounds.y);
    uint2 edge = uint2(clamp(corner, int2(0,0), int2(logical)));
    uint2 target = (2u * edge * extent + logical - 1u) / (2u * logical);
    o.position = float4(float2(target) / float2(extent) * float2(2,-2) + float2(-1,1), 0, 1);
    return o;
}
bool Inside(int2 p, int4 r) { return all(p >= r.xy) && all(p < r.zw); }
uint ByteAt(uint address) { return (src[address >> 2] >> ((address & 3u) * 8u)) & 255u; }
uint Tint(uint pixel, uint color, uint alpha) {
    uint3 mask = uint3(0xf800,0x07e0,0x001f);
    uint3 result = ((((pixel & mask) * (255u - alpha))
        + ((color & mask) * alpha)) >> 8) & mask;
    return result.r | result.g | result.b;
}
float4 PS(Vertex v) : SV_TARGET {
    uint2 client = uint2(v.position.xy) - origin;
    int2 p = int2(((client * 2u + 1u) * logical) / (2u * extent));
    if ((plane == 0 && Inside(p,drop)) || (plane < 2 && Inside(p,tip))) discard;
    uint2 q = uint2(p - v.bounds.xy);
    uint2 size = uint2(v.bounds.zw - v.bounds.xy);
    uint color = v.style.x;
    float opacity = 1.0f;
    if (v.image.x == 10) {
        opacity = ByteAt(v.image.y + v.image.z * q.y + q.x + v.image.w) / 255.0f;
    } else if (v.image.x == 1) {
        uint x = q.x + v.image.w;
        uint bits = ByteAt(v.image.y + v.image.z * q.y + (x >> 3));
        if (!(bits & (128u >> (x & 7u)))) discard;
    } else if (v.image.x == 2 || v.image.x == 3 || (v.image.x >= 5 && v.image.x <= 7)) {
        uint2 wh = v.style.yz;
        uint2 xy = v.image.x != 3 ? q * wh / size : (q + (max(size, wh) - size) / 2u) % wh;
        if (v.image.x == 5) {
            xy = q * uint2(v.image.w & 65535u, v.image.w >> 16) / size;
            if (any(xy >= wh)) discard;
        }
        uint address = v.image.y + xy.y * v.image.z + 2u * xy.x;
        color = ByteAt(address) | (ByteAt(address + 1u) << 8);
        if (v.image.x <= 3 && color == v.style.w) discard;
        if (v.image.x != 5 && v.image.w != 0) color = Tint(color,v.style.x,v.image.w - 1u);
        if (v.image.x == 6) {
            uint2 d = size - q - 1u;
            uint i = min(min(q.x,q.y),min(d.x,d.y));
            uint light = v.style.w & 256u ? 0u : 65535u;
            uint alpha = v.style.w & 255u;
            if (i < 2) {
                if (q.y == i && d.x > i) color = Tint(color,light,alpha);
                if (d.y == i) color = Tint(color,65535u - light,alpha);
                if (q.x == i && q.y > i) color = Tint(color,light,alpha);
                if (d.x == i && d.y > i) color = Tint(color,65535u - light,alpha);
            }
        } else if (v.image.x == 7) {
            if (v.style.w > 1) color = Tint(color,0,v.image.w - 1u);
            if (v.style.w > 2) color = Tint(color,0,v.image.w - 1u);
        }
    } else if (v.image.x == 9) {
        if (q.y < 3u || q.y >= 9u) {
            uint under = v.style.w;
            if (under == 0xffffffffu) {
                uint address = v.image.y + q.y * v.image.z + 2u * q.x;
                under = ByteAt(address) | (ByteAt(address + 1u) << 8);
                if (v.image.w != 0) under = Tint(under,0,v.image.w - 1u);
            }
            color = Tint(under,color,((255u * (q.x + 1u)) / 32u) & 255u);
        }
    } else if (v.image.x == 8) {
        [branch] if (maskBounds.z) {
            int2 m = p - maskBounds.xy;
            if (released.Load(int3(m.x >> 4, m.y, 0)) & (65536u << (m.x & 15))) discard;
        }
        uint index = ByteAt(v.image.y + q.y * v.image.z + q.x);
        if (!index) discard;
        uint address = v.image.y - v.image.w + index * 2u;
        color = ByteAt(address) | (ByteAt(address + 1u) << 8);
    } else if (v.image.x == 4) {
        uint2 d = size - q - 1u;
        uint i = min(min(q.x,q.y),min(d.x,d.y));
        if (i >= 2 || (q.y == i && q.x >= v.image.z && q.x < v.image.w && d.x > i)) discard;
        if ((q.x == i && d.y == i) || (q.y == i && d.x == i)) color = v.style.z;
        else color = ((q.x == i || q.y == i) == (i == 0)) ? v.style.x : v.style.y;
    }
    uint3 rgb = uint3(color >> 11, (color >> 5) & 63u, color & 31u);
    if (src[1] && Inside(p,int4(src[2],src[3],src[4],src[5]))) rgb = (rgb * (256u - src[1])) >> 8;
    rgb = (rgb << uint3(3,2,3)) | (rgb >> uint3(2,4,2));
    return float4(float3(rgb) / 255.0f, opacity);
}
)";
};

} // namespace YR::Display
