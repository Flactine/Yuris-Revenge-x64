// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display_program.h"
#include "game_page.h"
#include <d3d11.h>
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
            Programs::Code code;
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = 16;
            desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            if (FAILED(code.Load(Programs::PageCS))
                || FAILED(device.CreateBuffer(&desc, nullptr, constants.ReleaseAndGetAddressOf()))
                || FAILED(device.CreateComputeShader(code.data(), code.size(),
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
        const bool high = requestRgb888 && EnsureColor(device,background888);
        if (high) {
            constexpr UINT zero[4]{};
            context.ClearUnorderedAccessViewUint(background888.target.Get(),zero);
        }
        built = Draw(context,device,background,commands,high ? &background888 : nullptr);
        backgroundReady = built && high;
        overlayReady = false;
        hasOverlay = false;
        return built;
    }

    void Reset_Page()
    {
        background = {};
        composite = {};
        background888 = {};
        composite888 = {};
        backgroundReady = overlayReady = false;
        ops = {};
        data = {};
        art888 = {};
        size = {};
        built = hasOverlay = false;
    }

    bool Render(ID3D11Device& device, ID3D11DeviceContext& context, const GamePage& page)
    {
        if (size.cx != page.size.cx || size.cy != page.size.cy || !background.target) return false;
        if (page.type == PageType::Credits) {
            if (!page.scroll) {
                const bool high = requestRgb888 && EnsureColor(device,background888);
                built = Draw(context,device,background,page.background,high ? &background888 : nullptr);
                backgroundReady = built && high;
                overlayReady = false;
                return built;
            }
            if (!built || size.cy <= 66 || (!composite.buffer && !composite.Create(device,size.cx*size.cy))) return false;
            const bool high = requestRgb888 && backgroundReady && EnsureColor(device,composite888);
            if (!Draw(context,device,composite,page.background,high ? &composite888 : nullptr)) return false;
            // The original copies rows [34,h-32) to [32,h-34) after
            // painting the top band. The old bottom's first two rows
            // enter the middle without being dimmed a second time.
            const unsigned pitch = size.cx * 4;
            const D3D11_BOX rows{34 * pitch, 0, 0, (size.cy - 32) * pitch, 1, 1};
            context.CopySubresourceRegion(composite.buffer.Get(), 0, 32 * pitch, 0, 0,
                background.buffer.Get(), 0, &rows);
            if (high) {
                context.CopySubresourceRegion(composite888.buffer.Get(),0,32*pitch,0,0,background888.buffer.Get(),0,&rows);
                std::swap(composite888,background888);
            }
            // If an optional allocation failed, future scrolls cannot invent
            // high precision history. A fresh credits background restores it.
            backgroundReady = high;
            std::swap(composite, background);
            return true;
        }
        if (!built) {
            const bool high = requestRgb888 && EnsureColor(device,background888);
            if (!Draw(context,device,background,page.background,high ? &background888 : nullptr)) return false;
            backgroundReady = high;
            built = true;
        }
        hasOverlay = !page.overlay.ops.empty();
        if (!hasOverlay) return true;
        if (!composite.buffer && !composite.Create(device, size.cx * size.cy)) return false;
        context.CopyResource(composite.buffer.Get(), background.buffer.Get());
        const bool high = requestRgb888 && backgroundReady && EnsureColor(device,composite888);
        if (high) context.CopyResource(composite888.buffer.Get(),background888.buffer.Get());
        const bool drawn = Draw(context,device,composite,page.overlay,high ? &composite888 : nullptr);
        overlayReady = drawn && high;
        return drawn;
    }

    ID3D11ShaderResourceView* View() const noexcept
    {
        return built ? (hasOverlay ? composite.view.Get() : background.view.Get()) : nullptr;
    }

    // View() always remains the RGB565/65536 compatibility plane. Consumers
    // must keep using it for transparency, or for a fallback/CPU readback.
    ID3D11ShaderResourceView* ColorView() const noexcept
    {
        return built && requestRgb888 && (hasOverlay ? overlayReady : backgroundReady)
            ? (hasOverlay ? composite888.view.Get() : background888.view.Get()) : nullptr;
    }

private:
    bool EnsureColor(ID3D11Device& device,Plane& plane)
    {
        if (plane.buffer) return true;
        // Bound both retained page planes together to 64 MiB. Normal pages
        // are 800x600 and a 3840x2160 background plus overlay still fits.
        constexpr std::size_t maxPixels = 64u * 1024 * 1024 / (2 * sizeof(BGRA8));
        if (std::size_t(size.cx) * size.cy > maxPixels) return false;
        if (plane.Create(device,unsigned(size.cx)*unsigned(size.cy))) return true;
        plane = {};
        return false; // Optional high precision output never prevents old pages.
    }
    bool Draw(ID3D11DeviceContext& context, ID3D11Device& device, Plane& plane, const PageCommands& list,
        Plane* precise = nullptr)
    {
        if (!ops.Upload(device, context, list.ops) || !data.Upload(device, context, list.storage)) return false;
        // A missing optional upload must not bind the previous page's data.
        // 0 disables the second output, 1 promotes native art, n+1 bounds it.
        const bool hasArt = precise && !list.storage888.empty() && art888.Upload(device, context, list.storage888);
        const unsigned limit = hasArt ? unsigned(list.storage888.size()) + 1u : precise ? 1u : 0u;
        ID3D11ShaderResourceView* sources[]{ops.view.Get(), data.view.Get(), hasArt ? art888.view.Get() : nullptr};
        context.CSSetShader(shader.Get(), nullptr, 0);
        context.CSSetShaderResources(0, 3, sources);
        context.CSSetConstantBuffers(0, 1, constants.GetAddressOf());
        ID3D11UnorderedAccessView* targets[]{plane.target.Get(),precise ? precise->target.Get() : nullptr};
        context.CSSetUnorderedAccessViews(0,2,targets,nullptr);
        // Ordered runs are necessary for transparency and for shades that
        // read the preceding result. The background executes once per device.
        for (const auto& run : list.runs) {
            const unsigned args[]{unsigned(size.cx),unsigned(size.cy),run.first,limit};
            context.UpdateSubresource(constants.Get(), 0, nullptr, args, 0, 0);
            context.Dispatch((run.width + 7) / 8, (run.height + 7) / 8, run.count);
        }
        ID3D11UnorderedAccessView* none[2]{};
        ID3D11ShaderResourceView* empty[3]{};
        ID3D11Buffer* noBuffer{};
        context.CSSetUnorderedAccessViews(0,2,none,nullptr);
        context.CSSetShaderResources(0, 3, empty);
        context.CSSetConstantBuffers(0, 1, &noBuffer);
        context.CSSetShader(nullptr, nullptr, 0);
        return true;
    }

    SIZE size{};
    bool built{}, hasOverlay{};
    Plane background, composite;
    Plane background888, composite888;
    bool backgroundReady{},overlayReady{};
    Input ops, data, art888;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11Buffer> constants;
};

} // namespace YR::Display
