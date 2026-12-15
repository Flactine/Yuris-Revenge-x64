// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game_page.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <bit>

namespace YR::Display {

class Dx11Page {
    template<class T> using ComPtr = Microsoft::WRL::ComPtr<T>;

    struct Plane {
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11UnorderedAccessView> target;
        ComPtr<ID3D11ShaderResourceView> view;

        bool Create(ID3D11Device& device, unsigned count)
        {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = count * 4;
            desc.StructureByteStride = 4;
            desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
            return SUCCEEDED(device.CreateBuffer(&desc, nullptr, buffer.GetAddressOf()))
                && SUCCEEDED(device.CreateUnorderedAccessView(buffer.Get(), nullptr, target.GetAddressOf()))
                && SUCCEEDED(device.CreateShaderResourceView(buffer.Get(), nullptr, view.GetAddressOf()));
        }
    };

    struct Input {
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11ShaderResourceView> view;
        UINT capacity{};

        template<class T>
        bool Upload(ID3D11Device& device, ID3D11DeviceContext& context, const std::vector<T>& data)
        {
            const auto count = (std::max)(size_t(1), data.size());
            if (count > (1u << 26) / sizeof(T)) return false;
            if (count > capacity) {
                const UINT elements = std::bit_ceil(UINT(count));
                D3D11_BUFFER_DESC desc{};
                desc.ByteWidth = elements * sizeof(T);
                desc.StructureByteStride = sizeof(T);
                desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                Input next;
                if (FAILED(device.CreateBuffer(&desc, nullptr, next.buffer.GetAddressOf()))
                    || FAILED(device.CreateShaderResourceView(next.buffer.Get(), nullptr, next.view.GetAddressOf()))) return false;
                next.capacity = elements;
                *this = std::move(next);
            }
            if (!data.empty()) {
                const D3D11_BOX area{0, 0, 0, UINT(data.size() * sizeof(T)), 1, 1};
                context.UpdateSubresource(buffer.Get(), 0, &area, data.data(), 0, 0);
            }
            return true;
        }
    };

public:
    bool Begin(ID3D11Device& device, SIZE logical, const Dx11Page* shared = nullptr)
    {
        Reset_Page();
        if (logical.cx <= 0 || logical.cy <= 0 || logical.cx > 8192 || logical.cy > 8192
            || device.GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0) return false;
        if (shared && shared->shader) {
            shader = shared->shader;
            constants = shared->constants;
        }
        if (!shader) {
            ComPtr<ID3DBlob> code;
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = 16;
            desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            if (FAILED(D3DCompile(Source, sizeof(Source) - 1, "Game page", nullptr, nullptr,
                    "CS", "cs_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, code.GetAddressOf(), nullptr))
                || FAILED(device.CreateBuffer(&desc, nullptr, constants.ReleaseAndGetAddressOf()))
                || FAILED(device.CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(),
                    nullptr, shader.GetAddressOf()))) return false;
        }
        if (!background.Create(device, logical.cx * logical.cy)) return false;
        size = logical;
        return true;
    }

    bool Panel(ID3D11Device& device, ID3D11DeviceContext& context, SIZE logical,
        const PageCommands& commands, Dx11Page& shared)
    {
        if (size.cx != logical.cx || size.cy != logical.cy || !background.target) {
            if (!Begin(device, logical, &shared)) return false;
            shared.shader = shader;
            shared.constants = constants;
        }
        // Preserve transparency with a value outside RGB565, including for
        // solid black artwork. No menu background copy is required.
        constexpr UINT clear[4]{65536, 65536, 65536, 65536};
        context.ClearUnorderedAccessViewUint(background.target.Get(), clear);
        built = Draw(context, device, background, commands);
        return built;
    }

    void Reset_Page()
    {
        background = {};
        composite = {};
        ops = {};
        data = {};
        size = {};
        built = hasOverlay = false;
    }

    bool Render(ID3D11Device& device, ID3D11DeviceContext& context, const GamePage& page)
    {
        if (size.cx != page.size.cx || size.cy != page.size.cy || !background.target) return false;
        if (page.type == PageType::Credits) {
            if (!page.scroll) {
                built = Draw(context, device, background, page.background);
                return built;
            }
            if (!built || size.cy <= 66 || (!composite.buffer && !composite.Create(device, size.cx * size.cy))
                || !Draw(context, device, composite, page.background)) return false;
            // The original copies rows [34,h-32) to [32,h-34) after
            // painting the top band. The old bottom's first two rows
            // enter the middle without being dimmed a second time.
            const unsigned pitch = size.cx * 4;
            const D3D11_BOX rows{34 * pitch, 0, 0, (size.cy - 32) * pitch, 1, 1};
            context.CopySubresourceRegion(composite.buffer.Get(), 0, 32 * pitch, 0, 0,
                background.buffer.Get(), 0, &rows);
            std::swap(composite, background);
            return true;
        }
        if (!built) {
            if (!Draw(context, device, background, page.background)) return false;
            built = true;
        }
        hasOverlay = !page.overlay.ops.empty();
        if (!hasOverlay) return true;
        if (!composite.buffer && !composite.Create(device, size.cx * size.cy)) return false;
        context.CopyResource(composite.buffer.Get(), background.buffer.Get());
        return Draw(context, device, composite, page.overlay);
    }

    ID3D11ShaderResourceView* View() const noexcept
    {
        return built ? (hasOverlay ? composite.view.Get() : background.view.Get()) : nullptr;
    }

private:
    bool Draw(ID3D11DeviceContext& context, ID3D11Device& device, Plane& plane, const PageCommands& list)
    {
        if (!ops.Upload(device, context, list.ops) || !data.Upload(device, context, list.storage)) return false;
        ID3D11ShaderResourceView* sources[]{ops.view.Get(), data.view.Get()};
        context.CSSetShader(shader.Get(), nullptr, 0);
        context.CSSetShaderResources(0, 2, sources);
        context.CSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context.CSSetUnorderedAccessViews(0, 1, plane.target.GetAddressOf(), nullptr);
        // Ordered runs are necessary for transparency and for shades that
        // read the preceding result. The background executes once per device.
        for (const auto& run : list.runs) {
            const unsigned args[]{unsigned(size.cx), unsigned(size.cy), run.first, 0};
            context.UpdateSubresource(constants.Get(), 0, nullptr, args, 0, 0);
            context.Dispatch((run.width + 7) / 8, (run.height + 7) / 8, run.count);
        }
        ID3D11UnorderedAccessView* none{};
        ID3D11ShaderResourceView* empty[2]{};
        ID3D11Buffer* noBuffer{};
        context.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
        context.CSSetShaderResources(0, 2, empty);
        context.CSSetConstantBuffers(0, 1, &noBuffer);
        context.CSSetShader(nullptr, nullptr, 0);
        return true;
    }

    SIZE size{};
    bool built{}, hasOverlay{};
    Plane background, composite;
    Input ops, data;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> constants;
    static constexpr char Source[] = R"(
struct Op {
    int2 origin;
    uint2 extent;
    uint kind, ink, offset, pitch;
    uint2 sourceSize;
    uint palette, skip;
};
StructuredBuffer<Op> ops : register(t0);
StructuredBuffer<uint> data : register(t1);
RWStructuredBuffer<uint> pixels : register(u0);
cbuffer Region : register(b0) { uint2 size; uint first; uint unused; };

uint ByteAt(uint pos) { return (data[pos >> 2] >> ((pos & 3u) * 8u)) & 255u; }
uint WordAt(uint pos) { return (data[pos >> 2] >> ((pos & 2u) * 8u)) & 65535u; }

[numthreads(8, 8, 1)]
void CS(uint3 id : SV_DispatchThreadID) {
    Op op = ops[first + id.z];
    uint2 p = uint2(op.origin) + id.xy;
    if (any(id.xy >= op.extent) || any(p >= size)) return;
    uint dest = p.y * size.x + p.x;
    uint color = op.ink;
    if (op.kind == 1) {
        if (all(id.xy > 0u) && all(id.xy + 1u < op.extent)) return;
    } else if (op.kind == 2 || op.kind == 6) {
        if (op.kind == 6) color = min(255u, 256u - 8u * min(p.y, size.y - 1u - p.y));
        uint old = pixels[dest];
        uint3 rgb = uint3(old >> 11, (old >> 5) & 63u, old & 31u);
        rgb = (rgb * (255u - color)) >> 8;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
    } else if (op.kind == 3) {
        uint2 src = id.xy * op.sourceSize / op.extent;
        color = WordAt(op.offset + src.y * op.pitch + src.x * 2u);
        if (color == op.ink) return;
    } else if (op.kind == 4) {
        uint index = ByteAt(op.offset + id.y * op.pitch + id.x);
        if (!index) return;
        color = WordAt(op.palette + index * 2u);
    } else if (op.kind == 7) {
        uint a = ByteAt(op.offset + id.y * op.pitch + op.skip + id.x);
        uint3 shift = uint3(11, 5, 0), mask = uint3(31, 63, 31);
        uint3 under = (pixels[dest] >> shift) & mask;
        uint3 ink = (color >> shift) & mask;
        uint3 rgb = (ink * a + under * (255u - a) + 127u) / 255u;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
    } else if (op.kind == 5) {
        uint bit = op.skip + id.x;
        if (!(ByteAt(op.offset + id.y * op.pitch + (bit >> 3)) & (128u >> (bit & 7u)))) return;
    }
    pixels[dest] = color;
}
)";
};

} // namespace YR::Display
