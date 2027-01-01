// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "display_program.h"
#include "dx11_world_regions.h"
#include "render_pass.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace YR::Display {

// One structured UAV fits the D3D11 slot budget even with native RGB888,
// water, depth, emissive and sun all active. The shader only receives
// restricted subviews of the filtered data. Private light positions and
// the untouched native targets are never bound during a plugin dispatch.
struct Dx11WorldPlanes {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Layout {
        UINT inputBase, layerBase, shadowBase, options;
        bool operator==(const Layout&) const = default;
    } layout{};
    Ptr<ID3D11Buffer> storage;
    Ptr<ID3D11UnorderedAccessView> output;
    Ptr<ID3D11ShaderResourceView> view, details, high;
    UINT capacity{};
    bool ready{}, privatePairs{};

    static constexpr unsigned Words(unsigned inputs, bool indexed) noexcept
    {
        return 1u + unsigned(indexed) + ((inputs & YR_RENDER_LOCAL_LIGHT) ? 1u : 0u) +
            ((inputs & YR_RENDER_SURFACES) ? 2u : 0u) + ((inputs & YR_RENDER_SHADOWED_LIGHT) ? 4u : 0u);
    }

    bool Ensure(ID3D11Device& device, UINT pixels, unsigned inputs, bool indexed, bool preserve = false)
    {
        const UINT base = indexed ? pixels : 0u;
        const UINT mainCount = inputs & YR_RENDER_LOCAL_LIGHT ? 2u : 1u;
        const UINT layers = inputs & YR_RENDER_SURFACES ? 2u : 0u;
        const UINT shadow = inputs & YR_RENDER_SHADOWED_LIGHT ? 4u : 0u;
        preserve &= shadow != 0;
        const UINT count = Words(inputs,indexed) + (preserve ? 2u : 0u);
        if (!pixels || pixels > UINT_MAX / (4u * count) || (shadow && (!layers || mainCount != 2))) return false;
        const UINT layerBase = layers ? base + pixels * mainCount : 0;
        const Layout next{base, layerBase, shadow ? layerBase + 2*pixels : 0u, inputs};
        if (pixels == capacity && next == layout && (!preserve || privatePairs)) return true;
        *this = {};
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = count * pixels * 4u;
        desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(UINT);
        const auto range = [&](UINT first, UINT words, Ptr<ID3D11ShaderResourceView>& srv) {
            D3D11_SHADER_RESOURCE_VIEW_DESC v{};
            v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            v.Buffer.FirstElement = first;
            v.Buffer.NumElements = words;
            return SUCCEEDED(device.CreateShaderResourceView(storage.Get(), &v, &srv));
        };
        if (FAILED(device.CreateBuffer(&desc, nullptr, &storage)) ||
            FAILED(device.CreateUnorderedAccessView(storage.Get(), nullptr, &output)) ||
            !range(base, mainCount * pixels, view) ||
            (layers && !range(layerBase, (shadow ? 4u : 2u) * pixels, details)) ||
            (indexed && !range(0, pixels, high))) {
            *this = {};
            return false;
        }
        layout = next;
        capacity = pixels;
        privatePairs = preserve;
        return true;
    }

    // Retained bars need the previous unmodified page. Copy the high-color
    // prefix only; the native page remains available on revocation or failure.
    void CopyHigh(ID3D11DeviceContext& ctx, ID3D11ShaderResourceView* native, bool toScratch) const
    {
        Ptr<ID3D11Resource> page;
        native->GetResource(&page);
        const D3D11_BOX box{0, 0, 0, capacity * 4u, 1, 1};
        ctx.CopySubresourceRegion(toScratch ? storage.Get() : page.Get(), 0, 0, 0, 0,
            toScratch ? page.Get() : storage.Get(), 0, &box);
    }
};

// Owned by exactly one raster/device. No presentation-thread DLL calls and
// no staging textures or readback. The two UAVs are allocated by the raster.
class Dx11VisibleWorld {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Slot {
        std::shared_ptr<RenderProgram> program;
        Ptr<ID3D11ComputeShader> shader, impacts;
        unsigned dispatch{};
        bool triedImpacts{};
    };
    std::array<Slot, YR_RENDER_MAX_PASSES> slots;
    std::array<unsigned, YR_RENDER_MAX_PASSES> order{};
    unsigned count{}, inputs{};
    std::uint64_t generation{}, scenario{}, world{};
    // There is at most one weather provider. Its slot already owns the
    // host program, and is not recycled before the next Begin.
    std::uint64_t flash{};
    unsigned flashSlot{};

    bool ValidWorld() const noexcept
    {
        return world == ECS::WorldLifetime() && scenario && scenario == renderScenario.load(std::memory_order_acquire) &&
            generation && generation == RenderDevicePublication::Read().generation;
    }
    Ptr<ID3D11ComputeShader> filter, shadow, stack, resolve;
    // Only for a sealed single pass. The game keeps a complete, immutable
    // composed native scene. Filtered inputs and ink can then be patched in
    // place. Neither is exposed through the capture/retained redraw APIs.
    Ptr<ID3D11ComputeShader> patch, trace, retain, gather, clearPages;
    Dx11WorldRegions regions;
    Dx11WorldPlanes composed;
    UINT groupsX{}, groupsY{};
    bool replayable{}, local{}, regional{};
    static_assert(YR_RENDER_PIXEL_LOCAL == 1024u && YR_RENDER_REGIONAL == 2048u);
    Ptr<ID3D11Buffer> frame, parameters, layout, impactBuffer;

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
        replayable = local = regional = false;
        flash = 0;
        world = input.world;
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
            // A missing optional particle shader never suppresses the world pass.
            if (!p->impactDxbc.empty() && !slot.impacts && !slot.triedImpacts && input.passes[i].impactCount) {
                slot.triedImpacts = true;
                if (Constant(device,sizeof(ImpactBatch),impactBuffer))
                    device.CreateComputeShader(p->impactDxbc.data(),p->impactDxbc.size(),nullptr,&slot.impacts);
            }
            slot.dispatch = i;
            order[count++] = p->cacheSlot;
            inputs |= input.passes[i].Inputs();
        }
        for (unsigned i = 0; i < slots.size(); ++i) {
            auto& slot = slots[i];
            if (!(used & (1u << i)) && slot.program && !slot.program->active.load(std::memory_order_acquire))
                slot = {};
        }
        if (!count) return false;
        if (!Load(device, Programs::VisibleWorldCS, filter) || !Load(device, Programs::ResolveWorldCS, resolve) ||
            ((inputs & YR_RENDER_SHADOWED_LIGHT) && !Load(device, Programs::ShadowWorldCS, shadow)) ||
            !Constant(device, sizeof(Dx11WorldPlanes::Layout), layout) ||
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

    // The cap bounds both the worst full DXBC replay and the private planes.
    // At most two output words and two private light words per scene pixel.
    static constexpr UINT MaxReplayPixels = 4u * 1024u * 1024u;
    bool PrepareReplay(ID3D11Device& device, const RenderSubmission& input,
        UINT pixels, bool indexed) noexcept
    {
        if (!Current() || count != 1 || input.count != 1 || pixels > MaxReplayPixels ||
            input.passes[0].impactCount || input.passes[0].flash ||
            (input.frame.device.capabilities & YR_RENDER_WARP)) return false;
        const bool traces = inputs & YR_RENDER_SHADOWED_LIGHT;
        if (!Load(device, Programs::PatchWorldCS, patch) ||
            !Load(device, Programs::RetainWorldCS, retain) ||
            (traces && !Load(device, Programs::TraceWorldCS, trace)) ||
            !composed.Ensure(device, pixels, 0, indexed)) return false;
        groupsX = (input.frame.width + 7u) / 8u;
        groupsY = (input.frame.height + 7u) / 8u;
        // A single changed blocker can affect distant light receivers.
        const auto& program = *slots[order[0]].program;
        local = !traces && program.pixelLocal;
        // A regional shader works unchanged on the full grid. If indirect
        // dispatch storage is unavailable, never truncate its input reach.
        regional = program.margins && Load(device, Programs::GatherWorldCS, gather) &&
            Load(device, Programs::ClearWorldCS, clearPages) &&
            regions.Ensure(device, input.frame.width, input.frame.height, program.margins);
        replayable = true;
        return true;
    }
    void DropReplay() noexcept
    {
        replayable = local = regional = false;
        composed = {};
        regions = {};
    }
    bool Replayable() const noexcept { return replayable; }
    bool Local() const noexcept { return local; }
    bool Regional() const noexcept { return regional; }
    const Dx11WorldPlanes& Output(const Dx11WorldPlanes& planes) const noexcept
    {
        return replayable ? composed : planes;
    }

    bool Execute(ID3D11DeviceContext& context, const RenderSubmission& input, ID3D11ShaderResourceView* native,
        Dx11WorldPlanes& planes, ID3D11ShaderResourceView* native888,
        ID3D11ShaderResourceView* ink, ID3D11UnorderedAccessView* output) noexcept
    {
        if (!Current()) return false;
        // Never expose tail coordinates from a different publication to t3.
        if (regional) {
            constexpr UINT zero[4]{};
            context.ClearUnorderedAccessViewUint(regions.pages.output.Get(), zero);
        }
        context.UpdateSubresource(frame.Get(), 0, nullptr, &input.frame, 0, 0);
        context.UpdateSubresource(layout.Get(), 0, nullptr, &planes.layout, 0, 0);
        ID3D11Buffer* constants[]{frame.Get(), parameters.Get(), layout.Get()};
        auto* result = planes.output.Get();
        context.CSSetConstantBuffers(0, 3, constants);
        const auto dispatch = [&](ID3D11ComputeShader* shader, ID3D11ShaderResourceView* source,
            ID3D11ShaderResourceView* extra, ID3D11ShaderResourceView* high, ID3D11UnorderedAccessView* dest) {
            ID3D11ShaderResourceView* views[]{source, extra, high};
            context.CSSetShaderResources(0, 3, views);
            context.CSSetUnorderedAccessViews(0, 1, &dest, nullptr);
            context.CSSetShader(shader, nullptr, 0);
            context.Dispatch((input.frame.width + 7) / 8, (input.frame.height + 7) / 8, 1);
            ID3D11ShaderResourceView* empty[3]{};
            ID3D11UnorderedAccessView* none{};
            context.CSSetShaderResources(0, 3, empty);
            context.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
        };
        dispatch(filter.Get(), native, nullptr, nullptr, result);
        if (planes.layout.shadowBase)
            dispatch(replayable ? trace.Get() : shadow.Get(), nullptr, nullptr, nullptr, result);
        for (unsigned i = 0; i < count; ++i) {
            const auto index = order[i];
            const auto& pass = input.passes[slots[index].dispatch];
            constexpr UINT zero[4]{};
            context.ClearUnorderedAccessViewUint(output, zero);
            context.UpdateSubresource(parameters.Get(), 0, nullptr, &pass.parameters, 0, 0);
            if (slots[index].impacts && pass.impacts && pass.impactCount && pass.impactCount<=YR_MAX_IMPACTS) {
                // Reuse the cleared output as a sparse overlay. The following
                // dispatch reads only its own pixel. No screen-sized scratch
                // target, sorting readback or per-particle CPU vertices.
                auto* events=impactBuffer.Get();
                auto* view=planes.view.Get();
                context.UpdateSubresource(events,0,nullptr,pass.impacts.get(),0,0);
                context.CSSetConstantBuffers(3,1,&events);
                context.CSSetShaderResources(0,1,&view);
                context.CSSetUnorderedAccessViews(0,1,&output,nullptr);
                context.CSSetShader(slots[index].impacts.Get(),nullptr,0);
                context.Dispatch(pass.impactCount,1,1);
                events=nullptr;
                ID3D11UnorderedAccessView* emptyOutput{};
                context.CSSetConstantBuffers(3,1,&events);
                context.CSSetUnorderedAccessViews(0,1,&emptyOutput,nullptr);
            }
            dispatch(slots[index].shader.Get(), planes.view.Get(), planes.details.Get(), planes.high.Get(), output);
            const bool final = i + 1 == count;
            if (replayable) {
                context.CSSetUnorderedAccessViews(1, 1, composed.output.GetAddressOf(), nullptr);
                dispatch(retain.Get(), native, ink, native888, result);
                ID3D11UnorderedAccessView* none{};
                context.CSSetUnorderedAccessViews(1, 1, &none, nullptr);
            } else {
                dispatch(final ? resolve.Get() : stack.Get(), final ? native : nullptr, ink,
                    final ? native888 : nullptr, result);
            }
            pass.program->status.store(YR_RENDER_SUBMITTED, std::memory_order_relaxed);
            if (pass.flash) {
                flash = pass.flash;
                flashSlot = index;
            }
        }
        ID3D11Buffer* empty[3]{};
        context.CSSetConstantBuffers(0, 3, empty);
        context.CSSetShader(nullptr, nullptr, 0);
        return Current();
    }

    // b0/b1 are still the frame and values of the single successful native
    // submission. Nothing in this method prepares a plugin, submits events,
    // updates its status or touches the native composed image.
    bool Replay(ID3D11DeviceContext& context, const Dx11WorldPlanes& planes,
        ID3D11ShaderResourceView* colors, ID3D11ShaderResourceView* receiverPages,
        ID3D11ShaderResourceView* lists, UINT pages, ID3D11UnorderedAccessView* ink,
        ID3D11UnorderedAccessView* origins, ID3D11ShaderResourceView* originView) noexcept
    {
        if (!replayable || !planes.ready || !Current() || !pages || !colors || !receiverPages ||
            !lists || !ink || (local && (!origins || !originView))) return false;
        auto filtered = planes.layout;
        if (regional) {
            constexpr UINT clear[4]{};
            origins = regions.changes.output.Get();
            context.ClearUnorderedAccessViewUint(origins, clear);
            originView = regions.pages.view.Get();
        }
        if (local || regional) {
            filtered.options |= regional ? YR_RENDER_REGIONAL : YR_RENDER_PIXEL_LOCAL;
            context.UpdateSubresource(layout.Get(), 0, nullptr, &filtered, 0, 0);
        } else {
            constexpr UINT clear[4]{};
            context.ClearUnorderedAccessViewUint(ink, clear);
        }
        ID3D11Buffer* cb[]{frame.Get(), parameters.Get(), layout.Get()};
        ID3D11ShaderResourceView* raw[]{colors, receiverPages, nullptr, lists};
        ID3D11UnorderedAccessView* out[]{planes.output.Get(), ink, local || regional ? origins : nullptr};
        ID3D11Buffer* emptyCB[3]{};
        ID3D11ShaderResourceView* empty[4]{};
        ID3D11UnorderedAccessView* none[3]{};
        context.CSSetConstantBuffers(0, 3, cb);
        context.CSSetShaderResources(0, 4, raw);
        context.CSSetUnorderedAccessViews(0, 3, out, nullptr);
        context.CSSetShader(patch.Get(), nullptr, 0);
        context.Dispatch(2, 1, pages);
        context.CSSetShaderResources(0, 4, empty);
        if (filtered.shadowBase) {
            context.CSSetUnorderedAccessViews(1, regional ? 1 : 2, none, nullptr);
            context.CSSetShader(trace.Get(), nullptr, 0);
            context.Dispatch(groupsX, groupsY, 1);
        }
        context.CSSetUnorderedAccessViews(0, 3, none, nullptr);
        if (regional) regions.Gather(context, gather.Get(), clearPages.Get(), ink);
        // These are the same restricted subviews as Execute. t3 contains
        // only the public page origins when the program opted into them.
        ID3D11ShaderResourceView* visible[]{planes.view.Get(), planes.details.Get(), planes.high.Get(),
            local || regional ? originView : nullptr};
        context.CSSetShaderResources(0, 4, visible);
        context.CSSetUnorderedAccessViews(0, 1, &ink, nullptr);
        context.CSSetShader(slots[order[0]].shader.Get(), nullptr, 0);
        if (regional) context.DispatchIndirect(regions.arguments.Get(), 0);
        else if (local) context.Dispatch(2, 1, pages);
        else context.Dispatch(groupsX, groupsY, 1);
        context.CSSetUnorderedAccessViews(0, 1, none, nullptr);
        context.CSSetShaderResources(0, 4, empty);
        context.CSSetConstantBuffers(0, 3, emptyCB);
        context.CSSetShader(nullptr, nullptr, 0);
        return Current();
    }

    void Presented() noexcept
    {
        if (!flash || !Current()) return;
        slots[flashSlot].program->submittedFlash.store(flash, std::memory_order_release);
        flash = 0;
    }
};
} // namespace YR::Display
