// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise a real device cache loan, not just an empty mask's epoch. Keep
// the actual target generation: the CPU-only transition fixtures also use
// this include, but must never acquire a D3D dependency through this check.
int CheckWorldFrameFogReturn(Device& owner)
{
    constexpr auto stage = "world fog device return";
    constexpr unsigned w = 7, h = 3;
    const Rect area(0, 0, w, h);
    const auto target = WorldFrameTarget::Current(w, h);
    ABuffer ring(area);
    struct RestoreCapture {
        ABuffer& ring;
        ABuffer* alpha = AlphaBuffer;
        bool active = batch.frameActive;
        ~RestoreCapture()
        {
            Shroud_Flush(ring);
            Shroud_Reset(ring, false);
            AlphaBuffer = alpha;
            batch.frameActive = active;
        }
    } restore{ring};
    AlphaBuffer = &ring;
    const auto capture = [&](PublishedShroud& mask, unsigned char value) {
        if (!ring.Fill(127)) return false;
        batch.frameActive = true;
        {
            auto scope = Capture_Shroud(&ring, area);
            auto* output = Raster::Active_Shroud_Mask(ring);
            if (!scope || !output) return false;
            std::array<unsigned char, w * h> ink;
            ink.fill(value);
            output->Stamp({area, {0, 0}, w, ink, Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::Replace});
        }
        batch.frameActive = false;
        return mask.Capture(area, area);
    };
    Scene expected(w, h, 0x2345);
    expected.alpha.assign(w * h, 17);
    PublishedScene scene;
    scene.width = w;
    scene.height = h;
    scene.worldCopy = scene.mapped = area;
    scene.commands.push_back(expected.command);
    scene.rows.assign(rows.begin(), rows.end());
    scene.bytes.assign(bytes.begin(), bytes.end());
    scene.tables.assign(tables.begin(), tables.end());
    scene.depth = expected.depth;
    // Explicit A is retained for CPU fallback, but the loaned fog wins on GPU.
    scene.alpha.assign(w * h, 63);
    scene.depthContent = {0, 0, w, h};
    scene.hudStart = scene.render.worldEnd = 1;
    scene.uploaded = true;
    scene.changes = {71, 70, {0, 0, w, h}, {0, 0, w, h}, {0, 0, w, h}};
    YR::ECS::ActorSources actors;
    actors.Include({{target.world, 2}, 81, 71, 0, 0, w, h});
    scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 0);
    scene.actors.Bind(actors, scene.publication.Version());
    if (!capture(scene.shroud, 17)) return Fail(stage, "capture initial fog");
    ComPtr<ID3D11ShaderResourceView> oldMask = scene.shroud.Resolve(*owner.device.Get(), *owner.context.Get(), w, h);
    if (!oldMask) return Fail(stage, "resolve initial nonempty device cache");
    std::vector<unsigned short> source = expected.color;
    const Rgb565FrameView frame{source.data(), w, h, expected.stride * sizeof(unsigned short)};
    WorldFrameSlot slot;
    if (!slot.Seal(scene, frame, false, target)) return Fail(stage, "seal real fog cache loan");
    const auto ticket = slot.Ticket();
    if (!scene.depth.empty() || !scene.alpha.empty()) return Fail(stage, "planes not detached with fog");
    // Changes to the live bottom picture cannot alter the sealed color seed.
    std::fill(source.begin(), source.end(), 0xdead);
    auto raster = std::make_unique<Dx11SpriteRaster>();
    ComPtr<ID3D11ShaderResourceView> freshMask;
    const HRESULT drawn = slot.Consume(ticket, target, [&](const SpriteRasterInput& input, const SceneColors888*) {
        if (!input.planes.alphaSource || !input.planes.alpha.empty() || input.planes.depth.empty() ||
            input.planes.alphaSource->Resolve(*owner.device.Get(), *owner.context.Get(), w, h) != oldMask.Get()) return E_FAIL;
        allocationCount = uploadCount = 0;
        auto* output = raster->Render(*owner.device.Get(), *owner.context.Get(), input);
        if (!output || CheckPixels(owner, *output, expected, stage)) return E_FAIL;
        // Invalidate all planes at one frame boundary while the old cache is
        // loaned. Rebuild the publisher's fog before the old receipt arrives.
        slot.Reset();
        raster.reset();
        scene.shroud.Release_Device();
        if (!capture(scene.shroud, 0)) return E_FAIL;
        freshMask = scene.shroud.Resolve(*owner.device.Get(), *owner.context.Get(), w, h);
        return freshMask && freshMask.Get() != oldMask.Get() ? S_OK : E_FAIL;
    });
    if (drawn != E_ABORT || slot.ReturnTo(scene, ticket, drawn) != WorldReturn::Retry ||
        scene.publication.Detached() || slot.Ticket() || scene.depth != expected.depth ||
        scene.alpha != std::vector<unsigned short>(w * h, 63) || scene.uploaded || scene.changes.previousRevision ||
        scene.shroud.Resolve(*owner.device.Get(), *owner.context.Get(), w, h) != freshMask.Get())
        return Fail(stage, "invalid loan accepted or replaced fresh device cache");
    std::vector<unsigned short> replay(w * h, 0xffff);
    scene.shroud.Replay(replay, w);
    if (replay != std::vector<unsigned short>(w * h, 0)) return Fail(stage, "fresh CPU fog polluted by old loan");
    // Retry must independently seed changed color and Z, and consume the new
    // fog rather than explicit A or the stale GPU cache. Check packed Z/color.
    expected.color.assign(expected.stride * h, 0x3456);
    expected.depth.assign(w * h, 700);
    expected.alpha.assign(w * h, 0);
    source = expected.color;
    scene.depth = expected.depth;
    scene.alpha.assign(w * h, 91);
    scene.changes = {72, 0, {0, 0, w, h}, {0, 0, w, h}, {0, 0, w, h}};
    raster = std::make_unique<Dx11SpriteRaster>();
    HRESULT retried = E_UNEXPECTED;
    if (!slot.TrySubmit(scene, {source.data(), w, h, expected.stride * sizeof(unsigned short)}, false,
            target, retried, [&](const SpriteRasterInput& input, const SceneColors888*) {
                allocationCount = uploadCount = 0;
                auto* output = raster->Render(*owner.device.Get(), *owner.context.Get(), input);
                return output && !CheckPixels(owner, *output, expected, stage) ? S_OK : E_FAIL;
            }) || retried != S_OK || scene.publication.Detached() || slot.Ticket() ||
        slot.CopiedBytes() != w * h * sizeof(unsigned short) ||
        scene.depth != expected.depth || scene.alpha != std::vector<unsigned short>(w * h, 91) ||
        scene.shroud.Resolve(*owner.device.Get(), *owner.context.Get(), w, h) != freshMask.Get() ||
        slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Ignored)
        return Fail(stage, "retry did not reconstruct the independent planes and fog");
    std::puts("PASS nonempty fog loan: old GPU cache rejected, independent RGB/Z/A retry and CPU replay.");
    return 0;
}

// Exercise the actual publication immediately after both ring snapshots.
// Overwrite the visible surface before consuming A, then return its stream
// for the subsequent pan, readback failure and software replay checks.
int CheckWorldFrame(Device& owner, DSurface& dest, const Scene& expected)
{
    constexpr auto stage = "sealed world";
    const auto target = WorldFrameTarget::Current(expected.width, expected.height);
    const SpriteLockScope suppress(&dest);
    const auto* base = dest.Lock();
    if (!base) return Fail(stage, "lock published base");
    const auto saved = published.changes;
    published.changes = {1};
    const auto* commands = published.commands.data();
    const auto* depth = published.depth.data();
    const auto* alpha = published.alpha.data();
    const Rgb565FrameView view{base, expected.width, expected.height, std::size_t(dest.Stride())};
    WorldFrameSlot slot;
    const bool captured = slot.Seal(published, view, false, target);
    dest.Unlock();
    if (!captured || !published.commands.empty() || !published.depth.empty() || !published.alpha.empty() ||
        slot.CopiedBytes() != expected.PlaneBytes()) return Fail(stage, "incomplete ownership transfer");

    auto* replacement = static_cast<unsigned short*>(dest.Lock());
    if (!replacement) return Fail(stage, "relock published base");
    for (unsigned y = 0; y < expected.height; ++y)
        std::fill_n(replacement + y * (dest.Stride() / 2), expected.width, 0xdead);
    dest.Unlock();
    Dx11SpriteRaster raster;
    allocationCount = uploadCount = 0;
    const auto draw = [&](const SpriteRasterInput& input, const SceneColors888*) {
        if (input.commands.data() != commands || input.planes.color == base ||
            input.planes.depth.data() != depth || input.planes.alpha.data() != alpha ||
            input.planes.changes.revision != 1) return E_FAIL;
        auto* result = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        return result && !CheckPixels(owner, *result, expected, stage) ? S_OK : E_FAIL;
    };
    const HRESULT drawn = slot.Consume(slot.Ticket(), target, draw);
    if (slot.ReturnTo(published, slot.Ticket(), drawn) != WorldReturn::Confirmed)
        return Fail(stage, "published stream return");
    published.changes = saved;
    if (drawn != S_OK || commands != published.commands.data() || published.depth != expected.depth ||
        published.alpha != expected.alpha) return Fail(stage, "render or return after pixel overwrite");
    auto* pixels = static_cast<unsigned short*>(dest.Lock());
    if (!pixels) return Fail(stage, "restore published base");
    for (unsigned y = 0; y < expected.height; ++y)
        std::copy_n(expected.color.data() + y * expected.stride, expected.width, pixels + y * (dest.Stride() / 2));
    dest.Unlock();
    return CheckWorldFrameFogReturn(owner);
}

// Exercise the real detached buffers as well as the publication state. A
// replacement deliberately keeps the same dimensions and attempt revision.
int CheckWorldFrameReturns()
{
    constexpr auto stage = "world frame returns";
    constexpr unsigned w = 7, h = 3;
    std::array<unsigned short, w * h> pixels{};
    const Rgb565FrameView view{pixels.data(), w, h, w * 2};
    const auto target = WorldFrameTarget::Current(w, h);
    YR::ECS::ActorSources actors;
    actors.Include({{target.world, 2}, 71, 31, 0, 0, w, h});
    const auto seed = [&](PublishedScene& scene) {
        scene.width = w;
        scene.height = h;
        scene.Dispatch_Base(0, 0);
        scene.hudStart = 1;
        scene.changes = {31, 30};
        scene.render.worldEnd = 1;
        scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 0);
        scene.actors.Bind(actors, scene.publication.Version());
    };
    const auto replace = [&](PublishedScene& scene) {
        scene.publication.Replace(); // Before even a failed first append.
        scene.Dispatch_Base(2, 1);
        scene.rows.push_back({});
        scene.bytes.assign(3, 0x12345678);
        scene.tables.assign(256, 0x07e0);
        scene.indexed.Capture(scene.tables, 0, SceneColors888::Role::Hud);
        scene.depth.assign(w * h, 53);
        scene.alpha.assign(w * h, 19);
        scene.changes = {31, 29, {1, 1, 3, 2}};
        scene.changes.scroll = {{1, 0, w, h}, 0, 0, ScenePlaneScroll::All};
        scene.bar.emplace();
        scene.bar->resident = true;
        scene.uploaded = true;
        scene.water.tick = 83;
        scene.prefix.id = 47;
        scene.incomplete = {1, 1, 2, 1};
        scene.render.worldEnd = 0;
        scene.actors = {};
        scene.actors.Append(YR::ECS::ActorPass::Status, 0, 1, 0);
        scene.actors.Bind(actors, scene.publication.Version());
    };
    const auto accept = [](const auto&, const auto*) { return S_OK; };
    for (unsigned mode = 0; mode != 5; ++mode) {
        PublishedScene scene;
        seed(scene);
        WorldFrameSlot slot;
        if (!slot.Seal(scene, view, false, target)) return Fail(stage, "seal replacement source");
        const auto ticket = slot.Ticket();
        replace(scene);
        const auto* commands = scene.commands.data();
        const auto* rows = scene.rows.data();
        const auto* bytes = scene.bytes.data();
        const auto* tables = scene.tables.data();
        const auto* depth = scene.depth.data();
        const auto* alpha = scene.alpha.data();
        const auto unchanged = [&] {
            return scene.commands.data() == commands && scene.commands.size() == 1 &&
                scene.rows.data() == rows && scene.rows.size() == 2 &&
                scene.bytes.data() == bytes && scene.bytes.size() == 3 && scene.bytes.front() == 0x12345678 &&
                scene.tables.data() == tables && scene.indexed.Matches(scene.tables) &&
                scene.depth.data() == depth && scene.depth.front() == 53 &&
                scene.alpha.data() == alpha && scene.alpha.front() == 19 &&
                scene.changes.revision == 31 && scene.changes.previousRevision == 29 &&
                scene.changes.color == ScenePlaneRect{1, 1, 3, 2} &&
                scene.changes.scroll.planes == ScenePlaneScroll::All &&
                scene.bar && scene.bar->resident && scene.uploaded &&
                scene.water.tick == 83 && scene.prefix.id == 47 && scene.incomplete == Rect(1, 1, 2, 1) &&
                scene.actors.Has(YR::ECS::ActorPass::Status) && !scene.actors.Has(YR::ECS::ActorPass::Body) &&
                scene.actors.CanDetach(target.world, scene.publication.Version(), 0, 0, 1, 0, 0);
        };
        HRESULT status = E_ABORT;
        if (mode == 1) slot.Reset();
        if (mode != 2) {
            status = slot.Consume(ticket, target, [&](const auto&, const auto*) -> HRESULT {
                if (slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Ignored ||
                    slot.Consume(ticket, target, accept) != E_ABORT || !unchanged()) return E_FAIL;
                if (mode == 4) slot.Reset();
                if (mode == 3) return E_OUTOFMEMORY;
                return S_OK;
            });
            if (status != ((mode == 1 || mode == 4) ? E_ABORT : mode == 3 ? E_OUTOFMEMORY : S_OK))
                return Fail(stage, "replacement consume or reentry");
        }
        if (slot.ReturnTo(scene, ticket, status) != WorldReturn::Superseded || !unchanged() ||
            slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Ignored || !unchanged())
            return Fail(stage, "old return changed replacement");
        // A late A ticket must also leave the next in-flight publication alone.
        scene.incomplete = {0, 0, 0, 0};
        if (!slot.Seal(scene, view, false, target)) return Fail(stage, "seal replacement");
        const auto next = slot.Ticket();
        if (next == ticket || slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Ignored ||
            !slot.Owns(next) || slot.Consume(ticket, target, accept) != E_ABORT ||
            slot.ReturnTo(scene, next, E_ABORT) != WorldReturn::Retry ||
            !scene.actors.Has(YR::ECS::ActorPass::Status) || scene.actors.Has(YR::ECS::ActorPass::Body))
            return Fail(stage, "late ticket disturbed next flight");
    }
    {
        PublishedScene scene;
        seed(scene);
        WorldFrameSlot slot;
        if (!slot.Seal(scene, view, false, target)) return Fail(stage, "seal before empty replacement");
        const auto ticket = slot.Ticket();
        scene.publication.Replace(); // No append completed; size and revision still match A.
        scene.uploaded = false;
        if (slot.Consume(ticket, target, accept) != S_OK ||
            slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Superseded ||
            !scene.commands.empty() || !scene.rows.empty() || !scene.depth.empty() ||
            !scene.actors.Empty() || scene.changes.revision != 31 || scene.uploaded || scene.publication.Detached())
            return Fail(stage, "empty replacement resurrected old stream");
    }
    // No new commands yet, but the old target is no longer the same
    // placement. Neither the detached stream nor its depth may return.
    {
        std::unique_ptr<DSurface> first(DSurface::Create_Memory_Surface(w, h));
        std::unique_ptr<DSurface> second(DSurface::Create_Memory_Surface(w, h));
        if (!first || !second) return Fail(stage, "replacement surfaces");
        for (int i = 0; i != 5; ++i) {
            PublishedScene scene;
            seed(scene);
            scene.surface = first.get();
            scene.worldCopy = scene.mapped = {0, 0, w, h};
            scene.depthContent = {0, 0, w, h};
            scene.depth.assign(w * h, 50);
            scene.alpha.assign(w * h, 61);
            scene.uploaded = true;
            WorldFrameSlot slot;
            if (!slot.Seal(scene, view, false, target)) return Fail(stage, "seal before remap");
            const auto ticket = slot.Ticket();
            if (slot.Consume(ticket, target, accept) != S_OK) return Fail(stage, "draw before remap");
            if (i == 0) scene.surface = second.get();
            if (i == 1) --scene.worldCopy.Width;
            if (i == 2) --scene.mapped.Width;
            if (i == 3) --scene.depthContent.right;
            if (i == 4) scene.outsideMapping = true;
            if (slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Superseded ||
                scene.publication.Detached() || !scene.commands.empty() || !scene.depth.empty() ||
                !scene.alpha.empty() || !scene.uploaded || scene.changes.previousRevision != 30)
                return Fail(stage, "same-sized remap inherited old plane data");
        }
    }
    // Successful raster completion is not a receipt. An output transition
    // before return must reset every incremental plane and keep CPU data.
    for (int i = 0; i != 3; ++i) {
        PublishedScene scene;
        seed(scene);
        scene.depth.assign(w * h, 47);
        scene.alpha.assign(w * h, 51);
        scene.bar.emplace();
        scene.bar->resident = scene.uploaded = true;
        scene.changes.scroll = {{1, 0, w, h}, 0, 0, ScenePlaneScroll::All};
        WorldFrameSlot slot;
        const auto current = WorldFrameTarget::Current(w, h);
        if (!slot.Seal(scene, view, false, current)) return Fail(stage, "seal before display switch");
        const auto ticket = slot.Ticket();
        if (!slot.Dispatch(ticket, [](const auto&, const auto*) noexcept { return true; }) ||
            !slot.FinishDispatch(ticket, true)) return Fail(stage, "dispatch before display switch");
        RenderDevicePublication device;
        if (i == 0) device.Publish(true, true);
        if (i == 1) renderScenario.store(current.scenario + 1);
        if (i == 2) requestRgb888.store(!current.rgb888);
        const auto returned = slot.ReturnTo(scene, ticket, S_OK);
        device.Revoke();
        renderScenario.store(current.scenario);
        requestRgb888.store(current.rgb888);
        if (returned != WorldReturn::Retry || scene.publication.Detached() ||
            scene.changes.previousRevision || scene.changes.scroll.planes || scene.uploaded ||
            scene.bar->resident || scene.changes.revision != 31 || scene.commands.size() != 1 ||
            scene.depth != std::vector<unsigned short>(w * h, 47) ||
            scene.alpha != std::vector<unsigned short>(w * h, 51))
            return Fail(stage, "late display switch retained a stale plane");
        HRESULT retry = E_FAIL;
        if (!slot.TrySubmit(scene, view, false, WorldFrameTarget::Current(w, h), retry, accept) ||
            retry != S_OK || slot.CopiedBytes() != sizeof(pixels))
            return Fail(stage, "late display switch did not reseed");
    }
    // The producer may resume after the view is handed off. Refusal must
    // leave these exact bytes available to the in-paint fallback, whereas
    // acceptance pins the packet until the owner acknowledges the join.
    for (unsigned mode = 0; mode != 4; ++mode) {
        PublishedScene scene;
        seed(scene);
        WorldFrameSlot slot;
        const auto* stream = scene.commands.data();
        pixels[0] = 29;
        if (!slot.Seal(scene, view, false, target)) return Fail(stage, "seal for handoff");
        const auto ticket = slot.Ticket();
        SpriteRasterInput held{};
        const auto begin = [&](const SpriteRasterInput& packet, const SceneColors888*) noexcept {
            held = packet;
            return mode != 0;
        };
        if (slot.Dispatch(ticket, begin) != (mode != 0) || held.commands.data() != stream ||
            held.planes.color == view.pixels || !held.planes.color || held.stagedBins || !scene.actors.Empty())
            return Fail(stage, "wrong handoff stream");
        pixels[0] = 61;
        if (mode == 0) {
            if (slot.FinishDispatch(ticket, true) || slot.Consume(ticket, target,
                    [&](const SpriteRasterInput& packet, const SceneColors888*) {
                        return packet.commands.data() == stream && packet.planes.color == held.planes.color &&
                            static_cast<const unsigned short*>(packet.planes.color)[0] == 29 ? S_OK : E_FAIL;
                    }) != S_OK || slot.ReturnTo(scene, ticket, S_OK) != WorldReturn::Confirmed)
                return Fail(stage, "declined handoff lost the synchronous draw");
            if (!scene.actors.Has(YR::ECS::ActorPass::Body)) return Fail(stage, "declined handoff lost actor layers");
            continue;
        }
        if (slot.FinishDispatch({}, true) || slot.Dispatch(ticket, begin) ||
            slot.Consume(ticket, target, accept) != E_ABORT ||
            slot.ReturnTo(scene, ticket, E_ABORT) != WorldReturn::Ignored)
            return Fail(stage, "premature release of in-flight view");
        if (mode == 2) replace(scene);
        if (mode == 3) slot.Reset();
        if (held.commands.data() != stream || static_cast<const unsigned short*>(held.planes.color)[0] != 29 ||
            slot.FinishDispatch(ticket, mode != 2) != (mode == 1) || slot.FinishDispatch(ticket, true))
            return Fail(stage, "handoff mutated or completed twice");
        const auto result = slot.ReturnTo(scene, ticket, mode == 1 ? S_OK : E_ABORT);
        if (slot.Ticket() || scene.publication.Detached() ||
            (mode == 1 && (result != WorldReturn::Confirmed || scene.commands.data() != stream ||
                !scene.actors.Has(YR::ECS::ActorPass::Body))) ||
            (mode == 2 && (result != WorldReturn::Superseded || scene.bytes.size() != 3 || !scene.uploaded ||
                !scene.actors.Has(YR::ECS::ActorPass::Status) || scene.actors.Has(YR::ECS::ActorPass::Body))) ||
            (mode == 3 && (result != WorldReturn::Retry || scene.commands.data() != stream ||
                !scene.actors.Has(YR::ECS::ActorPass::Body))))
            return Fail(stage, "wrong owner on handoff return");
    }
    pixels[0] = 0;
    // TrySubmit must apply the same rule on normal, failed and throwing callbacks.
    for (unsigned mode = 0; mode != 3; ++mode) {
        PublishedScene scene;
        seed(scene);
        WorldFrameSlot slot;
        HRESULT status = E_UNEXPECTED;
        bool threw = false;
        try {
            if (!slot.TrySubmit(scene, view, false, target, status, [&](const auto&, const auto*) -> HRESULT {
                    replace(scene);
                    if (mode == 2) throw std::bad_alloc();
                    return mode == 1 ? E_OUTOFMEMORY : S_OK;
                })) return Fail(stage, "TrySubmit rejected source");
        } catch (const std::bad_alloc&) { threw = true; }
        if (threw != (mode == 2) || (mode != 2 && status != (mode == 1 ? E_OUTOFMEMORY : E_ABORT)) ||
            slot.Ticket() || scene.publication.Detached() || scene.commands.size() != 1 ||
            scene.depth.size() != w * h || scene.depth.front() != 53 ||
            scene.alpha.front() != 19 || scene.changes.revision != 31 || scene.changes.previousRevision != 29 ||
            !scene.uploaded || !scene.bar || !scene.bar->resident || scene.incomplete != Rect(1, 1, 2, 1) ||
            !scene.actors.Has(YR::ECS::ActorPass::Status) || scene.actors.Has(YR::ECS::ActorPass::Body))
            return Fail(stage, "TrySubmit changed replacement or stranded ticket");
    }
    // Independent publishers can issue consecutive revisions at the same
    // resolution. Their color histories are not interchangeable.
    {
        PublishedScene first, second;
        seed(first);
        seed(second);
        WorldFrameSlot slot;
        HRESULT status = E_UNEXPECTED;
        if (!slot.TrySubmit(first, view, false, target, status, accept) || status != S_OK)
            return Fail(stage, "seed first publisher");
        second.changes = {32, 31};
        pixels.front() = 77;
        if (!slot.TrySubmit(second, view, false, target, status, [](const SpriteRasterInput& input, const SceneColors888*) {
                return static_cast<const unsigned short*>(input.planes.color)[0] == 77 ? S_OK : E_FAIL;
            }) || status != S_OK || slot.CopiedBytes() != w * h * sizeof(unsigned short))
            return Fail(stage, "reused color from another publisher");
    }
    // A CPU-only geometry job is not a claim on the original surface or
    // on the complete command stream. Claim it at the actual seal only.
    if (YR::Workers::AllowedHelpers()) {
        PublishedScene scene;
        seed(scene);
        RenderDevicePublication device;
        device.Publish(true, false);
        const auto current = WorldFrameTarget::Current(w, h);
        RasterBins::PreparationSlot storage;
        WorldGeometry prepared(storage);
        WorldFrameSlot slot;
        if (!prepared.Begin(scene.publication, current.device, 30, w, h, scene.commands) ||
            scene.publication.Detached() || scene.commands.size() != 1)
            return Fail(stage, "geometry took live scene");
        if (!slot.Seal(scene, view, false, current, &prepared) || prepared.Ticket())
            return Fail(stage, "geometry handoff at seal");
        const auto result = slot.Consume(slot.Ticket(), current,
            [&](const SpriteRasterInput& input, const SceneColors888*) {
                return input.stagedBins && input.stagedBins->Matches(w, h, 1) ? S_OK : E_FAIL;
            });
        if (result != S_OK || slot.ReturnTo(scene, slot.Ticket(), result) != WorldReturn::Confirmed)
            return Fail(stage, "geometry receipt");
        storage.Drain();
        if (!prepared.Begin(scene.publication, current.device, 30, w, h, scene.commands))
            return Fail(stage, "geometry not released after submit");
        scene.publication.Replace();
        // A fresh dynamic layer on the replacement publication. Only the
        // earlier geometry job still carries the previous source version.
        scene.actors = {};
        scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 0);
        scene.actors.Bind(actors, scene.publication.Version());
        if (!slot.Seal(scene, view, false, current, &prepared) || prepared.Ticket())
            return Fail(stage, "replacement geometry seal");
        const auto retry = slot.Consume(slot.Ticket(), current,
            [&](const SpriteRasterInput& input, const SceneColors888*) {
                scene.shroud.Release_Device();
                return input.stagedBins ? E_FAIL : S_OK;
            });
        if (retry != S_OK || slot.ReturnTo(scene, slot.Ticket(), retry) != WorldReturn::Retry ||
            scene.commands.size() != 1)
            return Fail(stage, "stale geometry or mask accepted");
    }
    return 0;
}

// The renderer consumes the original contiguous arrays, even if a producer
// has already recycled the previous idle storage and appended another HUD.
int CheckTerrainVersions()
{
    constexpr auto stage = "terrain versions";
    constexpr unsigned w = 13, h = 4;
    std::array<unsigned short, w * h> pixels{};
    const Rgb565FrameView view{pixels.data(), w, h, w * 2};
    const auto target = WorldFrameTarget::Current(w, h);
    const Rect area(0, 0, w, h);
    const TerrainStreamPrefix original{11, 2, 2, 256, 2, 77};
    const auto seed = [&](PublishedScene& s) {
        s.width = w;
        s.height = h;
        s.worldCopy = area;
        s.commands.reserve(6);
        s.rows.reserve(6);
        s.bytes.reserve(6);
        s.tables.reserve(768);
        s.Dispatch_Base(1, 0);
        s.commands.push_back(SpriteRasterCommand::Base_Update(2, 0, 1));
        s.rows.push_back({});
        s.rows[1].baseZ = 42;
        s.bytes.assign({9u, 8u});
        s.tables.assign(256, 0x07e0);
        s.indexed.Capture(s.tables, 0, SceneColors888::Role::Hud);
        s.hudStart = 2;
        s.commands.push_back(SpriteRasterCommand::Base_Update(3, 0, 2));
        s.rows.push_back({});
        s.bytes.push_back(7);
        s.tables.resize(512, 0xf800);
        s.indexed.AppendHud(s.tables, 256);
        s.prefix = original;
        s.prefix.snapshotRows = 3;
        s.prefix.rowSnapshotId = 83;
        s.prefix.previousRowSnapshotId = 82;
        s.prefix.matchingRows = 2;
        s.prefix.tableSnapshotId = 84;
        s.prefix.snapshotTables = 512;
        s.changes = {14, 13};
    };
    const auto clean = [](const TerrainStreamPrefix& p) {
        return !p.snapshotRows && !p.rowSnapshotId && !p.previousRowSnapshotId &&
            !p.matchingRows && !p.tableSnapshotId && !p.snapshotTables;
    };
    {
        PublishedScene s;
        seed(s);
        const auto* c = s.commands.data();
        const auto* r = s.rows.data();
        const auto* b = s.bytes.data();
        const auto* t = s.tables.data();
        const auto* rgb = s.indexed.Colors().data();
        s.Clear_Commands(true);
        if (!s.commands.empty() || !s.rows.empty() || !s.tables.empty() || s.prefix.id ||
            !s.terrainVersions.HasIdle() || s.terrainVersions.IdleBytes() > TerrainVersions::MaxIdleBytes)
            return Fail(stage, "replay did not relinquish the live stream");
        auto added = original;
        ++added.rows;
        ++added.words;
        if (s.Begin_Streams(true, area, added, 1) || s.terrainVersions.HasIdle() ||
            s.commands.data() != c || s.rows.data() != r || s.bytes.data() != b || s.tables.data() != t ||
            s.commands.size() != 1 || s.rows.size() != 2 || s.bytes.size() != 2 || s.tables.size() != 256 ||
            s.indexed.Colors().data() != rgb || !s.indexed.Matches(s.tables) || !clean(s.prefix))
            return Fail(stage, "partial command prefix or stale foreground proof");
        // New backing data has a different suffix. Reuse the proven prefix
        // even when the source variable no longer owns the old allocation.
        std::array<SpriteRasterRow, 3> sourceRows{};
        sourceRows[1].baseZ = 42;
        sourceRows[2].baseZ = 51;
        const std::array sourceWords{9u, 8u, 37u};
        std::array<unsigned, 512> colors{};
        colors.fill(0x07e0);
        colors.back() = 0x001f;
        SceneColors888 high;
        high.Capture(std::span(colors).first(256), 0, SceneColors888::Role::Hud);
        high.AppendHud(colors, 256);
        s.PublishInputs(sourceRows, sourceWords, colors, high, s.prefix, added, true);
        if (s.rows.data() != r || s.bytes.data() != b || s.tables.data() != t ||
            s.rows[1].baseZ != 42 || s.rows[2].baseZ != 51 || s.bytes.back() != 37 ||
            s.tables.back() != 0x001f || !s.indexed.Matches(s.tables) ||
            std::memcmp(s.indexed.Colors().data(), high.Colors().data(), high.Colors().size_bytes()))
            return Fail(stage, "append, fresh color binding or mutable suffix");
    }
    {
        PublishedScene s;
        seed(s);
        WorldFrameSlot slot;
        const auto* firstStorage = s.commands.data();
        const auto* firstRows = s.rows.data();
        const auto* firstTables = s.tables.data();
        if (!slot.Seal(s, view, false, target) || !s.terrainVersions.Borrowed())
            return Fail(stage, "initial terrain loan");
        const auto first = slot.Ticket();
        // A material pan preserves offsets but moves a command. A second
        // delivery must still consume the old coordinates, old HUD and RGB.
        if (s.Begin_Streams(true, area, original, 1) || s.commands.size() != 1 || s.commands[0].x != 1 ||
            !s.rows.empty() || s.prefix.rows || s.prefix.words || s.prefix.tables || !clean(s.prefix))
            return Fail(stage, "first overlap assumed unowned inputs");
        s.commands.push_back(SpriteRasterCommand::Base_Update(8, 0, 1));
        s.rows.resize(2);
        s.rows[1].baseZ = 42;
        s.bytes.assign({9u, 8u});
        s.tables.assign(256, 0x07e0);
        s.indexed.Capture(s.tables, 0, SceneColors888::Role::Hud);
        s.hudStart = 2;
        s.prefix = original;
        s.prefix.commandId = 78;
        s.changes = {15};
        const auto result = slot.Consume(first, target, [&](const SpriteRasterInput& input,
            const SceneColors888* high) {
            return input.commands.data() == firstStorage && input.commands.size() == 3 &&
                input.commands[1].x == 2 && input.rows.data() == firstRows && input.rows[1].baseZ == 42 &&
                input.bytes.size() == 3 && input.bytes.back() == 7 && input.tables.data() == firstTables &&
                input.tables.size() == 512 && input.tables.back() == 0xf800 &&
                high && high->Matches(input.tables) ? S_OK : E_FAIL;
        });
        if (result != S_OK || slot.ReturnTo(s, first, result) != WorldReturn::Superseded ||
            !s.terrainVersions.HasIdle() || s.terrainVersions.CanResume() || s.commands.back().x != 8)
            return Fail(stage, "superseded draw overwrote its successor");
        if (!slot.Seal(s, view, false, target)) return Fail(stage, "second terrain loan");
        const auto second = slot.Ticket();
        if (s.Begin_Streams(true, area, original, 2) || s.commands.data() != firstStorage ||
            s.commands.size() != 2 || s.commands[1].x != 8 || s.prefix.commandId != 78 ||
            s.rows.data() != firstRows || s.prefix.rows != 2 || s.tables.data() != firstTables ||
            s.tables.size() != 256 || !s.indexed.Matches(s.tables))
            return Fail(stage, "old landing or full copy after overlapping pan");
        s.changes = {16};
        if (slot.ReturnTo(s, second, E_ABORT) != WorldReturn::Superseded || !s.terrainVersions.HasIdle() ||
            !slot.Seal(s, view, false, target) || slot.ReturnTo(s, slot.Ticket(), E_ABORT) != WorldReturn::Retry ||
            s.commands.data() != firstStorage || s.terrainVersions.Borrowed() || !s.indexed.Matches(s.tables))
            return Fail(stage, "retry failed to recover exact publication");
        s.Clear_Commands();
        if (s.terrainVersions.HasIdle() || s.terrainVersions.IdleBytes())
            return Fail(stage, "retired storage survived invalidation");
    }
    for (unsigned mode = 0; mode != 7; ++mode) {
        PublishedScene s;
        seed(s);
        if (mode == 5) s.prefix.words = 100;
        s.Clear_Commands(true);
        if (mode == 6) s.publication.Replace(); // Same owner and size, no first append.
        auto incoming = original;
        if (mode == 0) incoming.id++;
        if (mode == 1) incoming.rows--;
        if (mode == 2) YR::ECS::RetireWorldViews();
        auto place = area;
        if (mode == 3) ++place.X;
        if (s.Begin_Streams(mode != 4, place, incoming, 2) || !s.commands.empty() ||
            s.terrainVersions.HasIdle() || s.prefix.id)
            return Fail(stage, "stale stream, world, target, placement or invalid extent");
    }
    std::puts("PASS terrain versions: replay, append, overlapping pan, retry, RGB888 and retirement.");
    return 0;
}

int CheckSidebarReturns()
{
    constexpr auto stage = "sidebar replacement";
    constexpr unsigned w = 13, h = 4;
    std::array<unsigned short, w * h> pixels{};
    const Rgb565FrameView view{pixels.data(), w, h, w * 2};
    const auto target = WorldFrameTarget::Current(w, h);
    PublishedScene s;
    s.width = w;
    s.height = h;
    s.worldCopy = {0, 0, 8, h};
    s.Dispatch_Base(1, 0);
    s.rows.push_back({});
    s.commands.push_back(SpriteRasterCommand::Base_Update(2, 0, 1));
    s.bytes.assign({1, 2});
    s.tables.assign(256, 0x07e0);
    s.indexed.Capture(s.tables, 0, SceneColors888::Role::Hud);
    s.prefix = {3, 1, 1, 0, 1, 7};
    s.changes = {51, 50, {2, 0, 4, 1}};
    s.Close_Foreground();
    RadarWriter terrain, dots;
    terrain.Start(2, 2, 6);
    dots.Start(2, 2, 1, RadarMap::Ink | 0x7c09);
    const auto append = [&](unsigned word) {
        const auto pos = s.tables.size();
        s.tables.resize(pos + 256, 0xf800);
        s.indexed.AppendHud(s.tables, pos);
        s.bytes.push_back(word);
        s.commands.push_back({9, 0, 2, 2, unsigned(s.rows.size()), 0, 0, 0, 0, SceneRasterMode::Radar, 0});
        s.rows.push_back({});
        RadarMap map{terrain.Freeze(), dots.Freeze()};
        s.layers.Bind(&map);
    };
    append(3);
    const auto* commandStorage = s.commands.data();
    const auto* rowStorage = s.rows.data();
    const auto* byteStorage = s.bytes.data();
    const auto* tableStorage = s.tables.data();
    const auto world = s.publication.Version();
    s.uploaded = true;
    WorldFrameSlot slot;
    s.prefix.snapshotRows = 3;
    if (slot.Seal(s, view, false, target)) return Fail(stage, "overlapping proof");
    s.prefix.snapshotRows = 0;
    if (!slot.Seal(s, view, false, target)) return Fail(stage, "seal A");
    const auto a = slot.Ticket();
    s.Drop_Sidebar();
    dots.Change(0, 0, 2, 2).words[0] = RadarMap::Black;
    const auto old = slot.Consume(a, target, [](const SpriteRasterInput& input, const SceneColors888* high) {
        return input.commands.size() == 3 && input.rows.size() == 3 && input.bytes.back() == 3 &&
            input.tables.size() == 512 && high && high->Matches(input.tables) &&
            input.radar && input.radar->Resolve(0) == 0x7c09 ? S_OK : E_FAIL;
    });
    if (old != S_OK || slot.ReturnTo(s, a, old) != WorldReturn::Retry ||
        s.publication.Version() != world || s.publication.Detached() || s.uploaded ||
        s.prefix.id != 3 || s.changes.color.left != 2 || s.changes.color.right != 4 ||
        s.commands.data() != commandStorage || s.rows.data() != rowStorage ||
        s.bytes.data() != byteStorage || s.tables.data() != tableStorage ||
        s.Sidebar_Radar() || s.hudStart != 2 || s.commands.size() != 2 || s.rows.size() != 2 ||
        s.bytes.size() != 2 || s.tables.size() != 256 || !s.indexed.Matches(s.tables) ||
        !s.layers.EndsAt(s, 2)) return Fail(stage, "keep world and drop A");

    append(4);
    s.changes.revision = 52;
    if (!slot.Seal(s, view, false, target) || slot.ReturnTo(s, a, S_OK) != WorldReturn::Ignored)
        return Fail(stage, "late A after B");
    const auto b = slot.Ticket();
    const auto now = slot.Consume(b, target, [](const SpriteRasterInput& input, const SceneColors888* high) {
        return input.commands.size() == 3 && input.bytes.back() == 4 && high && high->Matches(input.tables) &&
            input.radar && input.radar->Resolve(0) == 0 ? S_OK : E_FAIL;
    });
    if (now != S_OK || slot.ReturnTo(s, b, now) != WorldReturn::Confirmed || !s.Sidebar_Radar())
        return Fail(stage, "B after retry");

    // Bar commands are rotated before the HUD. Their table and row offsets
    // still point beyond the original HUD and must survive its removal.
    auto& art = s.bar.emplace().art;
    s.bar->attached = false;
    art.bounds = {3, 3, 2, 1};
    art.commands.push_back(SpriteRasterCommand::Base_Update(3, 3, 0));
    art.rows.push_back({});
    art.bytes.push_back(17);
    art.tables.assign(256, 123);
    s.Attach_Bar();
    s.Drop_Sidebar();
    if (s.commands.size() != 3 || s.commands[2].firstRow != 3 || s.rows.size() != 4 ||
        s.bytes.back() != 17 || s.tables.back() != 123 || !s.indexed.Matches(s.tables) ||
        !s.layers.EndsAt(s, 3)) return Fail(stage, "late bar");
    append(5);
    s.Drop_Sidebar();
    if (s.bytes.size() != 4 || s.rows.size() != 4 || s.tables.size() != 768 ||
        !s.indexed.Matches(s.tables) || !s.layers.EndsAt(s, 3)) return Fail(stage, "bounded replacement");
    std::puts("PASS sidebar replacement: radar COW, rejected overlap, late return, late bar, RGB888 and bounded storage.");
    return 0;
}

int CheckWorldFrameTransitions()
{
    if (const auto result = CheckWorldFrameReturns()) return result;
    if (const auto result = CheckTerrainVersions()) return result;
    if (const auto result = CheckSidebarReturns()) return result;
    constexpr auto stage = "world frame revisions";
    constexpr unsigned w = 67, h = 13, stride = w + 3, full = w * h * 2;
    std::array<unsigned short, stride * h> base{};
    const Rgb565FrameView view{base.data(), w, h, stride * 2};
    const auto target = WorldFrameTarget::Current(w, h);
    PublishedScene scene;
    scene.width = w;
    scene.height = h;
    scene.Dispatch_Base(0, 0);
    scene.hudStart = scene.commands.size();
    scene.tables.assign(256, 0x07e0);
    scene.indexed.Capture(scene.tables, 0, SceneColors888::Role::Hud);
    {
        // Model-backed body, copied turret, shared palette, overflow layers
        // and a first-shadow contour. Drop every original owner before Seal.
        auto model = VoxelModel::Read(4, [](auto* p) { std::fill_n(p, 4, 7); return true; });
        std::array<std::uint8_t, 4> turret{11, 2, 3, 4}, shades{31}, palette{52}, remap{83};
        std::array<VoxelProjectionPart, 2> parts{};
        parts[0].layer.bytes = model->Bytes();
        parts[0].layer.model = &model;
        parts[1].layer.bytes = turret;
        for (auto& part : parts) {
            part.layer.lighting = true;
            part.layer.normalShades = shades;
            part.layer.palette = palette;
        }
        std::array<VoxelLayerTransform, 3> extra{};
        extra.back().stepX = 1234;
        if (!parts[0].extra.Assign(extra)) return Fail(stage, "extra layers");
        VoxelProjectionInput projection{};
        projection.parts = parts;
        projection.indexTranslation = remap;
        const Rect bounds(0, 0, 1, 1);
        auto pose = std::make_shared<OwnedVoxelProjection>(projection, bounds, OwnedVoxelProjection::Raw_Bytes(projection));
        scene.voxels.push_back(pose);
        scene.projections.push_back(pose->projection);
        auto shadow = std::make_shared<VoxelShadowProjection>();
        shadow->contour = std::shared_ptr<const VoxelProjectionInput>(pose, &pose->projection);
        VoxelProjectionInput shade{};
        shade.shadow = shadow;
        scene.voxels.emplace_back(std::make_shared<OwnedVoxelProjection>(shade, bounds, 0));
        scene.projections.push_back(scene.voxels.back()->projection);
        turret.fill(0);
        remap.fill(0);
        palette.fill(0);
        shades.fill(0);
    }
    scene.water.tick = 265;
    scene.prefix.id = 73;
    scene.changes = {1};
    YR::ECS::ActorSources actorSources;
    actorSources.Include({{target.world, 2}, 71, 265, 0, 0, w, h});
    scene.render.worldEnd = 1;
    scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, scene.projections.size());
    scene.actors.Bind(actorSources, scene.publication.Version());
    const auto* stream = scene.commands.data();
    WorldFrameSlot slot;
    // Exercise rejection at the real detach boundary. None of these proofs
    // may move the commands or their immutable model/shadow owners away from
    // the native fallback, and a failed attempt must not claim a ticket.
    const auto boundActors = scene.actors;
    const auto rejectedActors = [&](auto mutate) {
        const auto prefix = scene.prefix;
        const auto worldEnd = scene.render.worldEnd;
        const auto* projections = scene.projections.data();
        mutate();
        const bool accepted = slot.Seal(scene, view, false, target);
        const bool intact = !accepted && !slot.Ticket() && !scene.publication.Detached() &&
            scene.commands.data() == stream && scene.commands.size() == 1 &&
            scene.projections.data() == projections && scene.projections.size() == 2;
        if (accepted) slot.ReturnTo(scene, slot.Ticket(), E_ABORT);
        scene.actors = boundActors;
        scene.prefix = prefix;
        scene.render.worldEnd = worldEnd;
        return intact;
    };
    if (!rejectedActors([&] { scene.prefix.commands = 1; }) ||
        !rejectedActors([&] { scene.render.worldEnd = 0; }) ||
        !rejectedActors([&] { scene.actors.Append(YR::ECS::ActorPass::Status, 0, 1, 2); }) ||
        !rejectedActors([&] { scene.actors.Append(YR::ECS::ActorPass::Body, 0, 2, 2); }) ||
        !rejectedActors([&] { scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 3); }) ||
        !rejectedActors([&] {
            scene.actors = {};
            scene.actors.Append(YR::ECS::ActorPass::Body, 1, 1, 2);
            scene.actors.Bind(actorSources, scene.publication.Version());
        })) return Fail(stage, "actor command, terrain, status or projection range detached");
    if (!rejectedActors([&] { scene.actors.Bind(actorSources, scene.publication.Version() + 1); }) ||
        !rejectedActors([&] {
            auto stale = actorSources;
            ++stale.frame.view.world;
            scene.actors.Bind(stale, scene.publication.Version());
        }) || !rejectedActors([&] {
            auto mixed = actorSources;
            auto next = mixed.frame;
            ++next.tick;
            mixed.Include(next);
            scene.actors = {};
            scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 2);
            scene.actors.Bind(mixed, scene.publication.Version());
        }) || !rejectedActors([&] {
            scene.actors = {};
            scene.actors.Append(YR::ECS::ActorPass::Body, 0, 1, 2);
        })) return Fail(stage, "unbound, mixed or stale actor publication detached");
    auto missingOwner = scene.voxels.back();
    scene.voxels.pop_back();
    const bool refusedMissingOwner = rejectedActors([] {});
    scene.voxels.push_back(std::move(missingOwner));
    if (!refusedMissingOwner) return Fail(stage, "actor projection detached without its owner");
    unsigned calls = 0;
    const auto draw = [&](const SpriteRasterInput& input, const SceneColors888* colors) {
        ++calls;
        if (input.commands.data() != stream || !colors || !colors->Matches(input.tables) ||
            input.voxels.size() != 2 || input.voxels.front().parts.size() != 2 ||
            input.water.tick != 265 || input.planes.terrain.id != 73 || input.planes.pitch != w * 2 ||
            !scene.actors.Empty())
            return E_FAIL;
        const auto& pose = input.voxels.front();
        const auto layers = pose.parts[0].extra.View();
        const auto& shadow = input.voxels.back().shadow;
        if (!pose.parts[0].layer.SourceModel() || pose.parts[0].layer.bytes.front() != 7 ||
            pose.parts[1].layer.bytes.front() != 11 || pose.parts[1].layer.normalShades.front() != 31 ||
            pose.parts[0].layer.palette.front() != 52 || pose.indexTranslation.front() != 83 ||
            layers.size() != 3 || layers.back().stepX != 1234 || !shadow || !shadow->contour ||
            shadow->contour->parts.data() != pose.parts.data()) return E_FAIL;
        const auto* pixels = static_cast<const unsigned short*>(input.planes.color);
        for (unsigned y = 0; y < h; ++y)
            if (std::memcmp(pixels + y * w, base.data() + y * stride, w * 2)) return E_FAIL;
        return S_OK;
    };
    HRESULT status = E_FAIL;
    const auto check = [&](std::size_t copied) {
        return slot.TrySubmit(scene, view, false, target, status, draw) && status == S_OK && slot.CopiedBytes() == copied &&
            scene.commands.data() == stream && scene.indexed.Matches(scene.tables) &&
            scene.actors.Has(YR::ECS::ActorPass::Body) &&
            scene.actors.CanDetach(target.world, scene.publication.Version(), scene.prefix.commands,
                scene.render.worldEnd, scene.hudStart, scene.voxels.size(), scene.projections.size());
    };
    base[0] = 13;
    if (!check(full)) return Fail(stage, "seed or resource binding");
    scene.changes = {2, 1};
    if (!check(0)) return Fail(stage, "unchanged color copied");
    scene.changes = {3, 2};
    scene.colorPatches.SetSize(w, h);
    scene.colorPatches.Add(scene.changes.color, {0, 0, 1, 1});
    scene.colorPatches.Add(scene.changes.color, {w - 1, h - 1, w, h});
    base[0] = 19;
    base[(h - 1) * stride + w - 1] = 53;
    if (!slot.Seal(scene, view, false, target) || slot.CopiedBytes() != 4) return Fail(stage, "sparse edits");
    scene.colorPatches = {};
    scene.water.tick = 5;
    scene.prefix.id = 9;
    const auto sparse = [&](const SpriteRasterInput& input, const SceneColors888* colors) {
        const auto& damage = input.planes.changes.color;
        unsigned count = 0;
        if (!damage.patches || damage.patches == &scene.colorPatches ||
            !damage.patches->SubmitSparse(damage, [&](ScenePlaneRect r) { count += r.Area(); }) || count != 2)
            return E_FAIL;
        return draw(input, colors);
    };
    status = slot.Consume(slot.Ticket(), target, sparse);
    if (slot.Consume(slot.Ticket(), target, draw) != E_ABORT) return Fail(stage, "double consumption");
    if (slot.ReturnTo(scene, slot.Ticket(), status) != WorldReturn::Confirmed)
        return Fail(stage, "confirmed stream return");
    scene.water.tick = 265;
    scene.prefix.id = 73;
    if (status != S_OK || !scene.actors.Has(YR::ECS::ActorPass::Body))
        return Fail(stage, "producer changed sealed metadata or actor layers");

    // An unmatched predecessor or a failed submit always needs a fresh seed.
    scene.changes = {5, 4};
    base[7] = 50;
    if (!check(full)) return Fail(stage, "skipped source revision");
    scene.changes = {6, 5, {7, 0, 8, 1}};
    base[7] = 60;
    const auto fail = [](const auto&, const auto*) { return E_OUTOFMEMORY; };
    if (!slot.TrySubmit(scene, view, false, target, status, fail) || status != E_OUTOFMEMORY ||
        slot.CopiedBytes() != 2 || scene.commands.data() != stream || scene.changes.previousRevision ||
        scene.changes.color.right != 8 || !check(full)) return Fail(stage, "failed submission or retry");
    scene.changes = {7, 6};
    try {
        slot.TrySubmit(scene, view, false, target, status, [](const auto&, const auto*) -> HRESULT { throw std::bad_alloc(); });
        return Fail(stage, "exception not propagated");
    } catch (const std::bad_alloc&) {
        if (scene.commands.data() != stream || !check(full)) return Fail(stage, "unwind did not return storage");
    }
    scene.changes = {8, 7};
    const auto stale = [&](WorldFrameTarget changed) {
        if (!slot.Seal(scene, view, false, target) || slot.Seal(scene, view, false, target)) return false;
        const auto before = calls;
        const auto result = slot.Consume(slot.Ticket(), changed, draw);
        if (slot.ReturnTo(scene, slot.Ticket(), result) != WorldReturn::Retry) return false;
        return result == E_ABORT && calls == before && scene.commands.data() == stream;
    };
    auto other = target;
    ++other.device;
    if (!stale(other)) return Fail(stage, "stale device");
    other = target;
    ++other.scenario;
    if (!stale(other)) return Fail(stage, "stale scenario");
    other = target;
    ++other.width;
    if (!stale(other)) return Fail(stage, "stale viewport");
    other = target;
    other.rgb888 = !other.rgb888;
    if (!stale(other) || !check(full)) return Fail(stage, "stale color mode");
    scene.changes = {9, 8};
    other = target;
    other.bloom.enabled = !other.bloom.enabled;
    if (!stale(other)) return Fail(stage, "stale lighting");
    if (!slot.Seal(scene, view, false, target)) return Fail(stage, "capture before reset");
    slot.Reset();
    if (slot.Consume(slot.Ticket(), target, draw) != E_ABORT) return Fail(stage, "revoked frame consumed");
    if (slot.ReturnTo(scene, slot.Ticket(), E_ABORT) != WorldReturn::Retry)
        return Fail(stage, "revoked stream return");
    if (!check(full)) return Fail(stage, "reset");
    scene.changes = {10, 9};
    const auto skip = [&](bool paused = false) {
        return !slot.TrySubmit(scene, view, paused, target, status, draw) && scene.commands.data() == stream;
    };
    if (!skip(true)) return Fail(stage, "pause");
    scene.bar.emplace();
    scene.bar->attached = false;
    if (!skip()) return Fail(stage, "unavailable command bar");
    scene.bar.reset();
    scene.chrono = std::make_shared<FrozenScene>();
    if (!skip()) return Fail(stage, "chrono");
    scene.chrono.reset();
    scene.render.count = 1;
    if (!skip()) return Fail(stage, "incomplete extension");
    scene.render.count = YR_RENDER_MAX_PASSES + 1;
    if (!skip()) return Fail(stage, "extension count");
    scene.render.count = 0;
    scene.changes.scroll.planes = ScenePlaneScroll::All;
    if (!skip()) return Fail(stage, "invalid pan");
    scene.changes.scroll = {};
    scene.hudStart = 2;
    if (!skip()) return Fail(stage, "invalid HUD boundary");
    scene.hudStart = 1;
    scene.window.active = true;
    if (!skip()) return Fail(stage, "color window");
    scene.window.active = false;
    scene.outsideMapping = true;
    if (!skip()) return Fail(stage, "outside mapping");
    scene.outsideMapping = false;
    scene.incomplete = {1, 1, 1, 1};
    if (!skip()) return Fail(stage, "incomplete repair");
    scene.incomplete = {0, 0, 0, 0};
    if (slot.Seal(scene, {base.data(), w, h, w * 2 - 1}, false, target) ||
        slot.Seal(scene, {base.data(), w - 1, h, stride * 2}, false, target) ||
        slot.Seal(scene, {nullptr, w, h, stride * 2}, false, target)) return Fail(stage, "invalid source");
    if (!check(0)) return Fail(stage, "skip changed prior");
    scene.changes = {11, 10, {0, 0, w + 1, 1}};
    if (!skip()) return Fail(stage, "unbounded damage");
    scene.width = scene.height = 4096;
    if (slot.Seal(scene, {base.data(), 4096, 4096, 8192}, false, WorldFrameTarget::Current(4096, 4096)) ||
        scene.commands.data() != stream) return Fail(stage, "color memory limit");
    std::puts("PASS sealed world: delayed pixels, sparse copy, actor layers, resource ownership, retry, generation and fallback.");
    return 0;
}

int CheckFrameOverlays(Device& owner)
{
    constexpr auto stage = "sealed overlays";
    constexpr unsigned w = 29, h = 17;
    // Publish the test device and presentation settings as an actual
    // window would. Return checks the live output after the callback.
    RenderDevicePublication device;
    device.Publish(true, false);
    struct RestoreSettings {
        std::uint64_t scenario = renderScenario.exchange(42);
        bool rgb = requestRgb888.exchange(true);
        bool bloom = bloomSettings.enabled.exchange(true);
        float intensity = bloomSettings.intensity.exchange(0.78f);
        ~RestoreSettings()
        {
            renderScenario.store(scenario);
            requestRgb888.store(rgb);
            bloomSettings.enabled.store(bloom);
            bloomSettings.intensity.store(intensity);
        }
    } restore;
    const auto target = WorldFrameTarget::Current(w, h);
    Scene reference(w, h, 0x118);
    reference.command = SpriteRasterCommand::Base_Update(0, 0, 0);
    auto source = reference.color;
    const Rgb565FrameView view{source.data(), w, h, reference.stride * sizeof(unsigned short)};
    PublishedScene scene;
    scene.width = w;
    scene.height = h;
    scene.mapped = {0, 0, w, h};
    scene.Dispatch_Base(0, 0);
    scene.Close_Foreground();
    scene.commands.push_back({1, 2, 2, 2, 0, 0, 0, 0, 0, SceneRasterMode::Radar, 0});
    scene.depth = reference.depth;
    scene.depthContent = {0, 0, w, h};
    scene.alpha = reference.alpha;
    scene.bar.emplace();
    scene.changes = {1};
    RadarWriter terrain, dots;
    terrain.Start(2, 2, 6);
    dots.Start(2, 2, 1, RadarMap::Ink | 0x7c09);
    dots.Change(0, 0, 2, 2).words[1] = RadarMap::Black;
    RadarMap radar{terrain.Freeze(), dots.Freeze()};
    radar.Replay(reference.color.data() + 2 * reference.stride + 1, reference.stride);

    auto& extension = scene.render;
    scene.water = {107, -28, 2.f, 0.5f, 0.25f, true, 81};
    scene.water.screenWidth = 2 * w;
    scene.water.daylight = 0xcceeffu;
    scene.water.surface.clouds = 0.25f;
    scene.water.cloudTime = 3.5f;
    scene.water.rayX = -0.5f;
    scene.water.sunStrength = 0.75f;
    extension.world = target.world;
    extension.worldEnd = extension.count = 1;
    extension.frame = CaptureWorldView(scene).ExtensionFrame(
        {sizeof(YR_RenderDeviceInfoV1), YR_RENDER_DX11 | YR_RENDER_VISIBLE_WORLD, target.device});
    extension.frame.scenario = target.scenario;
    extension.passes[0] = {std::make_shared<RenderProgram>(), {}};
    extension.passes[0].parameters.words[23] = 0x11223344;
    std::weak_ptr<RenderProgram> program = extension.passes[0].program;
    // The producer may clear its weather submission while the sealed scene
    // still needs the immutable impacts and the flash token for this frame.
    auto impacts = std::make_shared<ImpactBatch>();
    impacts->events[0].tick = 81;
    std::weak_ptr<const ImpactBatch> weather = impacts;
    extension.passes[0].impacts = std::move(impacts);
    extension.passes[0].impactCount = 1;
    extension.passes[0].flash = 0x100000001ull;
    extension.passes[0].inputs = YR_RENDER_SURFACES;
    WorldFrameSlot slot;
    const auto priorShake = nativeShake;
    nativeShake = {{w, h}, {w, h}, {0,0,w,h}, {0,0,w,h}};
    nativeShake.shake = {4, -3};
    scene.layers.Bind(&radar);
    const auto original = extension.frame;
    const auto rejected = [&](auto change) {
        auto changed = target;
        change(extension.frame, changed);
        const bool accepted = slot.Seal(scene, view, false, changed);
        extension.frame = original;
        return !accepted && !scene.publication.Detached() && scene.commands.size() == 2;
    };
    if (!rejected([](auto&, auto& t) { ++t.device; }) ||
        !rejected([](auto&, auto& t) { ++t.scenario; }) ||
        !rejected([](auto& f, auto&) { ++f.tick; }) ||
        !rejected([](auto& f, auto&) { ++f.origin_y; }) ||
        !rejected([](auto& f, auto&) { --f.right; }) ||
        !rejected([](auto& f, auto&) { ++f.screen_width; }) ||
        !rejected([](auto& f, auto&) { f.native_effects ^= YR_RENDER_WATER; }) ||
        !rejected([](auto& f, auto&) { f.sunlight = 0.f; }) ||
        !rejected([](auto& f, auto&) { f.cloud_seconds = 0.f; }))
        return Fail(stage, "mismatched extension view detached stream");
    ++extension.world;
    if (slot.Seal(scene, view, false, target)) return Fail(stage, "stale extension world accepted");
    extension.world = target.world;
    const bool sealed = slot.Seal(scene, view, false, target);
    nativeShake = priorShake;
    const auto& settings = slot.Presentation();
    if (!sealed || settings.layout.shake.x != 4 || settings.layout.shake.y != -3 ||
        settings.bloom != target.bloom || !settings.rgb888) return Fail(stage, "capture composite");
    // Publish a different map and revoke the effect while the consumer owns A.
    dots.Change(0, 0, 2, 2).words[0] = RadarMap::Black;
    radar = {};
    extension.passes[0].program->active = false;
    extension.Clear();
    extension.frame.tick = 90;
    scene.water = {};
    scene.water.tick = 90;
    extension.passes[0].parameters.words[23] = 0;
    std::fill(source.begin(), source.end(), 0xdead);
    Dx11SpriteRaster raster;
    const auto draw = [&](const SpriteRasterInput& input, const SceneColors888*) {
        if (!input.radar || input.radar == &radar || input.radar->Resolve(0) != 0x7c09 ||
            input.commands.size() != 2 || input.commands.back().mode != SceneRasterMode::Radar ||
            !input.render || input.render == &extension || input.render->world != target.world || input.render->count != 1 ||
            input.render->worldEnd != 1 || input.render->frame.tick != 81 ||
            input.water.tick != 81 || !input.water.enabled || input.water.x != 107 || input.water.y != -28 ||
            input.render->frame.origin_x != input.water.x || input.render->frame.origin_y != input.water.y ||
            input.render->frame.screen_width != 2 * w || input.render->frame.screen_height != h ||
            input.render->frame.daylight_rgb != 0xcceeffu || input.water.daylight != 0xcceeffu ||
            input.render->frame.sun_ray_x != -0.5f || input.water.sunStrength != 0.75f ||
            input.water.cloudTime != 3.5f || input.render->frame.cloud_seconds != input.water.cloudTime ||
            input.planes.world != ScenePlaneRect{0,0,w,h} ||
            input.render->passes[0].parameters.words[23] != 0x11223344 ||
            weather.expired() || input.render->passes[0].impacts != weather.lock() ||
            input.render->passes[0].impactCount != 1 || input.render->passes[0].impacts->events[0].tick != 81 ||
            input.render->passes[0].flash != 0x100000001ull || input.render->passes[0].Inputs() != YR_RENDER_SURFACES ||
            program.expired() || input.render->passes[0].program != program.lock() ||
            input.render->passes[0].program->active) return E_FAIL;
        auto* pixels = raster.Render(*owner.device.Get(), *owner.context.Get(), input);
        return pixels && !CheckPixels(owner, *pixels, reference, stage) ? S_OK : E_FAIL;
    };
    const auto status = slot.Consume(slot.Ticket(), target, draw);
    if (slot.ReturnTo(scene, slot.Ticket(), status) != WorldReturn::Confirmed)
        return Fail(stage, "confirmed stream return");
    if (status != S_OK || !program.expired() || !weather.expired())
        return Fail(stage, "delayed radar pixels, program or weather submission lifetime");

    scene.Drop_Sidebar();
    scene.bar->attached = false;
    scene.bar->resident = true;
    scene.bar->art.bounds = {6, 12, 7, 3};
    scene.changes = {2, 1};
    scene.changes.scroll = {{1, 0, w, h}, 0, 0, ScenePlaneScroll::All};
    auto& window = scene.window;
    window.active = true;
    if (!window.Seed(w, h, {0, 0, w, h}, {reference.color.data(), int(reference.stride)}, {0, 0}))
        return Fail(stage, "initialize pan window");
    const auto active = window.Input(view, {});
    if (slot.Seal(scene, view, false, target) || !slot.Seal(scene, active, false, target) ||
        slot.CopiedBytes() != reference.PlaneBytes()) return Fail(stage, "capture current window");
    scene.bar.reset();
    window.storage.reset();
    const auto pan = [&](const SpriteRasterInput& input, const SceneColors888*) {
        const auto& scroll = input.planes.changes.scroll;
        if (input.radar || input.render || input.planes.keepColor != ScenePlaneRect{6, 12, 13, 15} ||
            scroll.planes != ScenePlaneScroll::All || scroll.source.left != 1 ||
            static_cast<const unsigned short*>(input.planes.color)[2 * w + 1] != 0x7c09) return E_FAIL;
        return S_OK;
    };
    const auto moved = slot.Consume(slot.Ticket(), target, pan);
    if (slot.ReturnTo(scene, slot.Ticket(), moved) != WorldReturn::Confirmed)
        return Fail(stage, "pan stream return");
    if (moved != S_OK) return Fail(stage, "retained command bar or stale attachments");
    std::puts("PASS sealed overlays: delayed radar pixels, HUD order, revocation, retained bar and pan window.");
    return 0;
}
