// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "display_program.h"
#include "render_pass.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace YR::Display {

// Owned by exactly one raster/device. No presentation-thread DLL calls and
// no staging textures or readback. The two UAVs are allocated by the raster.
class Dx11VisibleWorld {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Slot {
        std::shared_ptr<RenderProgram> program;
        Ptr<ID3D11ComputeShader> shader;
        unsigned dispatch{};
    };
    std::array<Slot, YR_RENDER_MAX_PASSES> slots;
    std::array<unsigned, YR_RENDER_MAX_PASSES> order{};
    unsigned count{}, inputs{};
    std::uint64_t generation{}, scenario{};

    bool ValidWorld() const noexcept
    {
        return scenario && scenario == renderScenario.load(std::memory_order_acquire) &&
            generation && generation == RenderDevicePublication::Read().generation;
    }
    Ptr<ID3D11ComputeShader> filter, stack, resolve;
    Ptr<ID3D11Buffer> frame, parameters;

    static bool Load(ID3D11Device& device, const Programs::Program& code,
        Ptr<ID3D11ComputeShader>& shader)
    {
        if (shader) return true;
        Programs::Code program;
        return SUCCEEDED(program.Load(code)) &&
            SUCCEEDED(device.CreateComputeShader(program.data(), program.size(), nullptr, &shader));
    }

    static bool Constant(ID3D11Device& device, UINT size, Ptr<ID3D11Buffer>& buffer)
    {
        if (buffer) return true;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = size;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(device.CreateBuffer(&desc, nullptr, &buffer));
    }

public:
    bool Begin(ID3D11Device& device, const RenderSubmission& input)
    {
        count = inputs = 0;
        generation = input.frame.device.generation;
        scenario = input.frame.scenario;
        if (!ValidWorld() || !input.count || input.count > slots.size()) return false;
        // The nth active pass can change from frame to frame. Cache by
        // registration slot so a skipped callback never displaces a peer.
        unsigned used = 0;
        for (unsigned i = 0; i < input.count; ++i) {
            const auto& p = input.passes[i].program;
            if (!p || !p->active.load(std::memory_order_acquire)) continue;
            if (p->cacheSlot >= slots.size() || (used & (1u << p->cacheSlot))) continue;
            used |= 1u << p->cacheSlot;
            auto& slot = slots[p->cacheSlot];
            if (slot.program != p) {
                slot = {};
                slot.program = p;
                // Remember rejected programs on this device. Never compile
                // text at runtime or retry a bad container on every frame.
                const HRESULT hr = device.CreateComputeShader(p->dxbc.data(), p->dxbc.size(), nullptr, &slot.shader);
                if (hr == E_OUTOFMEMORY) {
                    slot.program.reset();
                    p->status = YR_RENDER_RESOURCE_FAILURE;
                    continue;
                }
            }
            if (!slot.shader) {
                p->status = YR_RENDER_BAD_SHADER;
                continue;
            }
            slot.dispatch = i;
            order[count++] = p->cacheSlot;
            inputs |= p->inputs;
        }
        for (unsigned i = 0; i < slots.size(); ++i) {
            auto& slot = slots[i];
            if (!(used & (1u << i)) && slot.program && !slot.program->active.load(std::memory_order_acquire))
                slot = {};
        }
        if (!count) return false;
        if (!Load(device, Programs::VisibleWorldCS, filter) || !Load(device, Programs::ResolveWorldCS, resolve) ||
            (count > 1 && !Load(device, Programs::StackWorldCS, stack)) ||
            !Constant(device, sizeof(YR_RenderFrameV1), frame) ||
            !Constant(device, sizeof(YR_RenderParametersV1), parameters)) {
            AllocationFailed();
            return false;
        }
        return true;
    }

    unsigned Inputs() const noexcept { return inputs; }

    void AllocationFailed() noexcept
    {
        for (unsigned i = 0; i < count; ++i) slots[order[i]].program->status = YR_RENDER_RESOURCE_FAILURE;
        count = 0;
    }

    bool Current() const noexcept
    {
        if (!count || !ValidWorld()) return false;
        // Retained frames are all-or-nothing if any contributor was revoked.
        for (unsigned i = 0; i < count; ++i)
            if (!slots[order[i]].program->active.load(std::memory_order_acquire)) return false;
        return true;
    }

    bool Execute(ID3D11DeviceContext& context, const RenderSubmission& input, ID3D11ShaderResourceView* native,
        ID3D11ShaderResourceView* visible, ID3D11UnorderedAccessView* result,
        ID3D11ShaderResourceView* ink, ID3D11UnorderedAccessView* output) noexcept
    {
        if (!Current()) return false;
        context.UpdateSubresource(frame.Get(), 0, nullptr, &input.frame, 0, 0);
        ID3D11Buffer* constants[]{frame.Get(), parameters.Get()};
        context.CSSetConstantBuffers(0, 2, constants);
        const auto dispatch = [&](ID3D11ComputeShader* shader, ID3D11ShaderResourceView* source,
            ID3D11ShaderResourceView* extra, ID3D11UnorderedAccessView* dest) {
            ID3D11ShaderResourceView* views[]{source, extra};
            context.CSSetShaderResources(0, 2, views);
            context.CSSetUnorderedAccessViews(0, 1, &dest, nullptr);
            context.CSSetShader(shader, nullptr, 0);
            context.Dispatch((input.frame.width + 7) / 8, (input.frame.height + 7) / 8, 1);
            ID3D11ShaderResourceView* empty[2]{};
            ID3D11UnorderedAccessView* none{};
            context.CSSetShaderResources(0, 2, empty);
            context.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
        };
        dispatch(filter.Get(), native, nullptr, result);
        for (unsigned i = 0; i < count; ++i) {
            const auto index = order[i];
            const auto& pass = input.passes[slots[index].dispatch];
            constexpr UINT zero[4]{};
            context.ClearUnorderedAccessViewUint(output, zero);
            context.UpdateSubresource(parameters.Get(), 0, nullptr, &pass.parameters, 0, 0);
            dispatch(slots[index].shader.Get(), visible, nullptr, output);
            const bool final = i + 1 == count;
            dispatch(final ? resolve.Get() : stack.Get(), final ? native : nullptr, ink, result);
            pass.program->status.store(YR_RENDER_SUBMITTED, std::memory_order_relaxed);
        }
        ID3D11Buffer* empty[2]{};
        context.CSSetConstantBuffers(0, 2, empty);
        context.CSSetShader(nullptr, nullptr, 0);
        return Current();
    }
};
} // namespace YR::Display
