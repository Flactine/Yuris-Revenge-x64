// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by dx11_sprite_raster.cpp inside YR::Display.
bool Dx11SpriteRaster::State::MotionRaster::PrepareArchive(State& batch, ID3D11DeviceContext& context)
{
    if (!archive.Finish()) return false;
    if (!archive.words) return true;
    auto& device = *batch.device.Get();
    if (!preserve && !CreateRasterProgram<false>(device, "KeepMotionVoxels", preserve.GetAddressOf()))
        return false;
    const UINT n = UINT(archive.packed.size());
    if (!crops.Ensure(device, n, sizeof(MotionProjections::Descriptor)) ||
        !batch.EnsurePlane(indices, std::bit_ceil(archive.words), 4)) return false;
    UploadBuffer(context, *crops.buffer.Get(), 0, archive.packed.data(),
        n * sizeof(MotionProjections::Descriptor));
    return true;
}

// t7 still contains the outgoing native projection. u1 is unused between
// split passes. Capture indices only, without detaching the scene UAVs.
void Dx11SpriteRaster::State::MotionRaster::Preserve(State& batch, ID3D11DeviceContext& context,
    const BatchConstants& constants, unsigned window, UINT slots) const
{
    if (!archive.Keeps(window)) return;
    auto outgoing = constants;
    outgoing.threadOrigin[0] = window;
    context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &outgoing, 0, 0);
    context.CSSetShaderResources(23, 1, crops.srv.GetAddressOf());
    context.CSSetUnorderedAccessViews(1, 1, indices.output.GetAddressOf(), nullptr);
    context.CSSetShader(preserve.Get(), nullptr, 0);
    context.Dispatch(slots, 1, 1);
    ID3D11ShaderResourceView* empty{};
    ID3D11UnorderedAccessView* done{};
    context.CSSetUnorderedAccessViews(1, 1, &done, nullptr);
    context.CSSetShaderResources(23, 1, &empty);
}

MotionTiles Dx11SpriteRaster::State::MotionRaster::Draw(State& batch, ID3D11DeviceContext& context,
    SceneMotion frame, float fraction, MotionResult& info)
{
    auto& device = *batch.device.Get();
    const auto refuse = [&] {
        info.refused = true;
        Retire();
        return MotionTiles{};
    };
    if (!ticket) {
        if (!layout.Build(base.width, base.height, frame)) return refuse();
        info.held = layout.held;
        info.projectionBytes = archive.words * 4u;
        if (layout.offsets.empty()) return refuse();
        ticket = frame.ticket;
    }

    info.changed = layout.Move(fraction);
    info.actors = layout.actors;
    if (!info.actors) return {};
    const auto active = [&](unsigned bits) { return (base.nativePlanes & bits) != 0; };
    const bool wet = active(16), casts = active(32), glow = active(8), shadows = active(128);
    const bool external = base.worldEnd != 0;
    const auto world = external ? MotionWorld{batch.sceneView.Get(),
        indexed ? batch.indexedColor.view.Get() : nullptr,
        batch.visible.view.Get(), batch.overlay.view.Get()} : MotionWorld{};
    const auto borrow = [&] {
        return MotionTiles{pages.view.Get(), normal.view.Get(), indexed ? high.view.Get() : nullptr,
            wet ? water.view.Get() : nullptr, glow ? light.view.Get() : nullptr,
            casts ? mirrors.view.Get() : nullptr, active(4) ? nullptr : resources[10].Get(), world};
    };
    info.tiles = layout.tiles;
    info.refs = UINT(layout.entries.size()) - layout.tiles;
    if (live && !info.changed) {
        info.reused = true;
        return borrow();
    }
    const unsigned receiverWords = external ?
        Dx11WorldPlanes::Words(batch.extension->Inputs(), indexed) : unsigned(indexed);
    const UINT positions = UINT(layout.offsets.size());
    auto& shader = shaders[indexed];
    if (!live) {
        if (!shader && !CreateRasterProgram<false>(device, indexed ? "RasterMotion888" : "RasterMotion",
                shader.GetAddressOf())) return refuse();
        // Avoid a resource replacement for each additional unit in view.
        const auto pixels = std::bit_ceil(layout.tiles) * 128u;
        const UINT pageCount = base.binsX * ((base.height + 7u) / 8u);
        if (!lists.Ensure(device, UINT(layout.entries.size()), sizeof(MotionBins::Entry)) ||
            !offsets.Ensure(device, positions, sizeof(SceneMove::Offset)) ||
            !batch.EnsurePlane(pages, pageCount, 4) ||
            !batch.EnsurePlane(normal, pixels, 4) ||
            (receiverWords && !batch.EnsurePlane(high, normal.capacity * receiverWords, 4)) ||
            (external && batch.extension->Local() && !batch.EnsurePlane(origins, std::bit_ceil(layout.tiles), 4)) ||
            (shadows && (!batch.EnsurePlane(sun, pixels, 4) ||
                (indexed && !batch.EnsurePlane(prior, pixels, 4)))) ||
            (wet && !batch.EnsurePlane(water, pixels, 4)) ||
            (glow && !batch.EnsurePlane(light, pixels, 8)) ||
            (casts && !batch.EnsurePlane(mirrors, pixels, 4))) return refuse();
        // One uint per screen bin, once per moving logical step. No color,
        // depth, material or projection is ever copied from the scene.
        constexpr UINT zero[4]{};
        context.ClearUnorderedAccessViewUint(pages.output.Get(), zero);
        if (external) {
            base.terrainBytes = normal.capacity;
            if (batch.extension->Local()) context.ClearUnorderedAccessViewUint(origins.output.Get(), zero);
        }
        info.bytes = UINT(layout.entries.size() * sizeof(MotionBins::Entry));
        UploadBuffer(context, *lists.buffer.Get(), 0, layout.entries.data(), info.bytes);
    }
    if (casts) {
        constexpr UINT zero[4]{};
        context.ClearUnorderedAccessViewUint(mirrors.output.Get(), zero);
        base.terrainRows = mirrors.capacity / 2u - 1u;
    }
    const UINT size = positions * sizeof(SceneMove::Offset);
    info.bytes += size;
    UploadBuffer(context, *offsets.buffer.Get(), 0, layout.offsets.data(), size);
    context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &base, 0, 0);

    ID3D11ShaderResourceView* reads[25]{};
    for (unsigned i = 0; i < ARRAYSIZE(resources); ++i) reads[i] = resources[i].Get();
    reads[21] = lists.srv.Get();
    reads[22] = offsets.srv.Get();
    if (archive.words) {
        reads[23] = crops.srv.Get();
        reads[24] = indices.view.Get();
    }
    ID3D11UnorderedAccessView* writes[]{
        normal.output.Get(), pages.output.Get(), glow ? light.output.Get() : nullptr,
        wet ? water.output.Get() : nullptr, shadows ? sun.output.Get() : nullptr,
        casts ? mirrors.output.Get() : nullptr, shadows && indexed ? prior.output.Get() : nullptr,
        receiverWords ? high.output.Get() : nullptr};
    context.CSSetConstantBuffers(0, 1, batch.constants.GetAddressOf());
    context.CSSetShaderResources(0, ARRAYSIZE(reads), reads);
    context.CSSetUnorderedAccessViews(0, ARRAYSIZE(writes), writes, nullptr);
    context.CSSetShader(shader.Get(), nullptr, 0);
    context.Dispatch(1, 1, layout.tiles);
    ID3D11ShaderResourceView* nullReads[ARRAYSIZE(reads)]{};
    ID3D11UnorderedAccessView* nullWrites[ARRAYSIZE(writes)]{};
    ID3D11Buffer* nullBuffer{};
    context.CSSetUnorderedAccessViews(0, ARRAYSIZE(writes), nullWrites, nullptr);
    context.CSSetShaderResources(0, ARRAYSIZE(reads), nullReads);
    context.CSSetConstantBuffers(0, 1, &nullBuffer);
    context.CSSetShader(nullptr, nullptr, 0);
    // These streams were used again after the ordinary submission fence.
    batch.uploads.Submitted(device, context);
    if (external) {
        if (!batch.extension->Replay(context, batch.visible, normal.view.Get(), high.view.Get(),
                lists.srv.Get(), layout.tiles, batch.overlay.output.Get(), origins.output.Get(), origins.view.Get())) {
            info.worldBlocked = true;
            return refuse();
        }
        info.localWorld = batch.extension->Local();
        info.regionalWorld = batch.extension->Regional();
        // Indirect dispatch counts remain on the GPU. Report the conservative
        // source-pixel budget, not a guessed cost or a synchronous readback.
        info.worldPixels = info.localWorld ? layout.tiles * 128u : base.width * base.height;
    }
    live = true;
    return borrow();
}

MotionTiles Dx11SpriteRaster::Sample_Motion(ID3D11DeviceContext& context, SceneMotion frame,
    float fraction, MotionResult& result) noexcept
{
    result = {};
    auto* cache = state ? state->motion.get() : nullptr;
    const bool active = state && state->visible.ready;
    const bool captured = cache && cache->source && cache->base.worldEnd;
    const bool blocked = active != captured || (active && (!state->extension ||
        !state->extension->Replayable() || !state->extension->Current()));
    if (!frame || !cache || cache->immediate != &context || cache->source != frame.source ||
        (cache->ticket && (cache->ticket != frame.ticket || cache->layout.offsets.size() + cache->layout.held != frame.moves.size())) ||
        !(fraction > 0.f && fraction < 1.f) || blocked) {
        result.worldBlocked = blocked;
        result.refused = true;
        return {};
    }
    try {
        return cache->Draw(*state, context, frame, fraction, result);
    } catch (const std::bad_alloc&) {
        cache->Retire();
        result.refused = true;
        return {};
    }
}
