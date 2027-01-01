// SPDX-License-Identifier: GPL-3.0-or-later
// Included by present_queue_check.cpp. No game, timing benchmark or user input.
// Run a real sidebar button through the normal producer without asking
// the presenter for a context. The button outlives its predecessor's return.
template<class Finish>
bool CheckInputSidebar(bool warp, const Finish& finish)
{
    constexpr int w = 16, h = 12;
    const Rect bounds(0, 0, w, h);
    DSurface side(w, h);
    PaletteClass colors(RGBClass(0, 0, 0));
    colors[1] = RGBClass(248, 32, 120);
    ConvertClass ui(colors, colors, side, 1, false);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    struct Restore {
        DSurface* side;
        ZBuffer* depth;
        ABuffer* alpha;
        ~Restore() {
            SidebarSurface = side;
            DepthBuffer = depth;
            AlphaBuffer = alpha;
        }
    } restore{SidebarSurface, DepthBuffer, AlphaBuffer};
    SidebarSurface = &side;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(side.Fill(0x07e0));
    struct {
        SHPFile file{};
        unsigned char data[4]{1, 0, 0, 1};
    } art;
    art.file.Count = 1;
    art.file.Width = art.file.Height = 2;
    auto& f = art.file.Frames[0];
    f.Width = f.Height = 2;
    f.Flags = 1;
    f.Offset = int(art.data - reinterpret_cast<unsigned char*>(&art));
    const auto* shape = reinterpret_cast<const ShapeSet*>(&art.file);
    const auto ink = static_cast<const unsigned short*>(ui.Get_Translate_Table())[1];
    CHECK(ink != 0x07e0);
    {
        const auto generation = RenderDevicePublication::Read().generation;
        const auto active = Pending_Battle_Work();
        CHECK(generation && active && !Game_Sprite_Capture_Device(false));
        const auto input = SpriteDetail::ProducerCapture::Read(true);
        CHECK(input.device == (warp ? 0 : generation) && input.Current(true) == !warp && !input.Current());
        CHECK(active == Pending_Battle_Work() && published.publication.Detached());
        SidebarInputScope buttons(true);
        CHECK((sidebarInput == &buttons) == !warp);
        CHECK(Try_Queue_Input_Button(side, ui, shape, 0, {2, 3}, bounds) == !warp);
        CHECK(bool(sidebarPips) == !warp && RasterStart::pending && Sprite_Raster_In_Flight());
        CHECK(finish());
        CHECK(!published.publication.Detached() && !Sprite_Raster_In_Flight());
        CHECK(Game_Sprite_Capture_Device(false) == input.device && input.Current() == !warp);
        CHECK((sidebarInput == &buttons) == !warp && bool(sidebarPips) == !warp);
    }
    CHECK(!sidebarInput && !sidebarPips && !side.Is_Locked());
    const auto* raw = static_cast<const unsigned short*>(side.Lock());
    CHECK(raw);
    const auto stride = side.Stride() / 2;
    const bool correct = raw[3 * stride + 2] == (warp ? 0x07e0 : ink) && raw[3 * stride + 3] == 0x07e0;
    CHECK(side.Unlock() && correct);
    return true;
}

// Exercise the same deferred fill, native blit and preflight/commit boundary
// used by the tactical view. The old and new publications share both surfaces.
bool CheckProducerCommit(DSurface& visible)
{
    const auto generation = Game_Sprite_Capture_Device(false);
    CHECK(generation && generation == RenderDevicePublication::Read().generation);
    CHECK(&visible == VisibleSurface && !batch.frameActive && !published.publication.Detached());
    const Rect bounds = visible.Get_Rect(), mark(3, 2, 2, 1);
    DSurface composite(bounds.Width, bounds.Height);
    ZBuffer depth(bounds);
    ABuffer alpha(bounds);
    struct Restore {
        DSurface* old;
        ZBuffer* depth;
        ABuffer* alpha;
        ~Restore() {
            Clear_Batch();
            CompositeSurface = old;
            DepthBuffer = depth;
            AlphaBuffer = alpha;
        }
    } restore{CompositeSurface, DepthBuffer, AlphaBuffer};
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(composite.Fill(0xf800));
    {
        SpriteFrameScope owner(true);
        CHECK(owner && batch.frameActive && batch.capture.device == generation && batch.capture.Current());
        {
            SpriteFrameScope nested(true);
            CHECK(!nested && batch.capture.device == generation);
        }
        CHECK(Try_Queue_Fill(composite, mark, 0x07e0) && batch.pending.size() == 1);
        {
            SpriteCopyScope obsolete(&visible, bounds, &composite, bounds);
            CHECK(obsolete.Copy_Visible_Base());
            const auto base = published.publication.Version();
            {
                SpriteCopyScope replacement(&visible, bounds, &composite, bounds);
                CHECK(replacement.Copy_Visible_Base());
                replacement.Commit();
            }
            const auto newer = published.publication.Version();
            CHECK(newer != base && published.commands.size() == 1);
            obsolete.Commit();
            CHECK(published.publication.Version() == newer && published.commands.size() == 1);
        }
        // Lose the GPU between preparing a new base and publishing its
        // deferred fill. Repair the CPU image without relabelling the draw.
        CHECK(Try_Queue_Fill(composite, mark, 0x001f));
        SpriteCopyScope deviceLoss(&visible, bounds, &composite, bounds);
        CHECK(deviceLoss.Copy_Visible_Base());
        Release_Sprite_Device();
        CHECK(!batch.capture.device && !batch.CanPublish());
        deviceLoss.Commit();
        CHECK(batch.pending.empty() && published.commands.empty() && !published.incomplete.Is_Valid());
    }
    CHECK(!batch.frameActive && !batch.capture.world && !visible.Is_Locked());
    const auto* raw = static_cast<const unsigned short*>(Lock_Frame_Copy(visible, {0,0}));
    CHECK(raw);
    const auto row = mark.Y * (visible.Stride() / 2);
    const bool repaired = raw[row + mark.X] == 0x001f && raw[row + mark.X + 1] == 0x001f &&
        raw[row + mark.X + 2] == 0xf800;
    CHECK(visible.Unlock() && repaired);
    std::puts("PASS CPU producer scope, same-address nested publication and mid-blit device loss pixel repair.");
    return true;
}

template<class Begin, class Released>
bool CheckCrossTick(DSurface& source, BattlePresentTail& tail, const Begin& begin, const Released& released)
{
    auto& p = display.presenter;
    // The presenter intentionally hides device state while it is lent out.
    const bool warp = p.Uses_Warp();
    RasterStart::hold = true;
    const auto clean = [&] {
        return !bad && !mismatches && !RasterStart::pending && !borrowed && !source.Is_Locked() &&
            display.lastFailure == S_OK && released();
    };
    const auto updateBase = [&](unsigned short value) {
        const SpriteLockScope raw(&source);
        auto* base = static_cast<unsigned short*>(source.Lock());
        if (!base) return false;
        base[Y * (source.Stride() / 2) + X + 1] = value;
        return source.Unlock() != 0;
    };
    const auto draw = [&](unsigned color, unsigned neighbor, unsigned hud) {
        expected = color;
        expectedNeighbor = neighbor;
        expectedHud = hud;
        const auto before = accepted;
        published.uploaded = false;
        Battle(&tail);
        // Timestamp samples stay synchronous. Only an actual raster is
        // eligible, and its own job must be retired before editing a plane.
        if (tail.CanContinue()) {
            BattlePresentTail next;
            CHECK(tail.PassTo(next) && !tail);
            next.Finish();
        } else tail.Finish();
        CHECK(accepted == before + 1 && clean() && published.uploaded);
        CHECK(published.changes.previousRevision && !published.changes.revision);
        return true;
    };

    CHECK(begin() && RasterStart::pending && p.World_Raster_Busy() && tail.CanContinue());
    CHECK(published.depth.empty() && published.alpha.empty());
    BattlePresentTail next, extra;
    display.overlap.crossTick = false;
    CHECK(!tail.CanContinue() && !tail.PassTo(next) && tail && !next);
    display.overlap.crossTick = true;
    const auto before = accepted, samples = reads, passed = display.overlap.passed;
    const auto job = Pending_Battle_Work();
    const auto first = published.changes.revision;
    CHECK(tail.PassTo(next) && display.overlap.passed == passed + 1);
    CHECK(!tail && next && !next.CanContinue() && !next.PassTo(extra) && !extra);
    tail.Finish();
    CHECK(p.World_Raster_Busy() && Pending_Battle_Work() == job && !source.Is_Locked());
    // The producer can reuse its raw pixels and publish new HUD input while
    // the old task is still queued. Neither edit may bleed into that image.
    CHECK(updateBase(0x001f));
    PublishHud(0x001f);
    Request_Game_Present({X + 1, Y, X + 2, Y + 1});
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == samples && accepted == before);
    CHECK(!bad && !mismatches && RasterStart::pending && framePending.load());
    next.Finish();
    CHECK(!next && clean() && accepted == before + 1 && framePending.load());
    CHECK(published.uploaded && published.changes.previousRevision == first);
    CHECK(published.depth[Sample] == 0xffff && published.alpha[Sample] == 17);
    std::puts("PASS delayed raster crossed once; output, HUD, damage and exact ticket remained independent.");

    // Successor depends on the confirmed RGB565 base. Change a single raw
    // pixel and one light sample, then Z alone, then only Z on the way back.
    auto& changes = published.changes;
    constexpr ScenePlaneRect sprite{X, Y, X + 1, Y + 1};
    constexpr ScenePlaneRect neighbor{X + 1, Y, X + 2, Y + 1};
    published.colorPatches.Add(changes.color, neighbor);
    published.alpha[Sample] = 127;
    published.alphaPatches.Add(changes.alpha, sprite);
    CHECK(draw(Blue, Blue, Blue) && changes.previousRevision != first);
    published.depth[Sample] = 99;
    published.depthPatches.Add(changes.depth, sprite);
    CHECK(draw(Red, Blue, Blue));
    published.depth[Sample] = 0xffff;
    published.depthPatches.Add(changes.depth, sprite);
    CHECK(draw(Blue, Blue, Blue));
    std::puts("PASS successive sparse base, alpha and Z edits used their last confirmed predecessor.");

    // Move a red base pixel under the blue sprite to its right. The GPU
    // consumes the scroll; its independent CPU fallback needs the moved base.
    CHECK(updateBase(0xf800));
    changes.scroll = {sprite, X + 1, Y, ScenePlaneScroll::Color};
    CHECK(draw(Blue, Red, Blue) && !changes.scroll.planes);

    // Even a new copy on the same surface and in the same world invalidates
    // the old paint. A revoked raster cannot acknowledge the scroll or base.
    for (unsigned attempt = 0; attempt != 64 && !tail.CanContinue(); ++attempt) {
        changes.scroll = {sprite, X + 1, Y, ScenePlaneScroll::Color};
        published.uploaded = false;
        Battle(&tail);
        if (!tail.CanContinue()) tail.Finish(); // synchronous timestamp sample
    }
    CHECK(changes.previousRevision && changes.scroll.planes && tail.PassTo(next));
    const auto old = accepted;
    const auto sameWorld = battleCapture.Read().world;
    const auto started = battleCapture.Begin();
    CHECK(started.world == sameWorld && battleCapture.Complete(started, &source));
    battleCapture.Copied(&source, &source);
    CHECK(!Battle_Work_Current(BattleStage::Raster));
    next.Finish();
    CHECK(clean() && accepted == old && !published.uploaded && !changes.previousRevision && !changes.scroll.planes);
    CHECK(updateBase(0x001f));
    published.alpha[Sample] = 17;
    CHECK(draw(Green, Blue, Blue)); // No damage supplied: must seed all planes.
    std::puts("PASS base scroll, same-view cancellation, cleared scroll and full successor reseed.");

    // An urgent device read discards only the old attempt. The continuation
    // must not collect a replacement posted before the next input boundary.
    CHECK(begin() && tail.PassTo(next));
    const auto beforeDevice = accepted;
    const auto& returns = display.overlap.returns;
    const auto urgent = returns.At(BattleBarrier::CpuAccess);
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    CHECK(Get_Game_D3D11_Device(device, context) && device && context);
    CHECK(clean() && accepted == beforeDevice && !changes.previousRevision && !published.uploaded);
    CHECK(begin());
    const auto replacement = Pending_Battle_Work();
    CHECK(returns.At(BattleBarrier::CpuAccess) == urgent + 1);
    const auto beforeStale = returns.At(BattleBarrier::Scene);
    next.Finish(BattleBarrier::Scene);
    CHECK(returns.At(BattleBarrier::Scene) == beforeStale);
    CHECK(tail.CanContinue() && Pending_Battle_Work() == replacement && RasterStart::pending);
    RasterStart::Release(true);
    CHECK(!p.World_Raster_Busy() && p.World_Raster_Active());
    CHECK(!tail.CanContinue() && !tail.PassTo(next));
    tail.Finish();
    CHECK(clean() && published.uploaded);
    std::puts("PASS device barrier, late completion, stale tail and ready raster cleanup.");

    CHECK(begin() && tail.PassTo(next));
    const auto beforeWorld = accepted;
    YR::ECS::RetireWorldViews();
    next.Finish();
    CHECK(clean() && !published.uploaded && accepted == beforeWorld);
    CHECK(begin() && tail.PassTo(next));
    const auto beforeCover = accepted;
    Cover_Battle_Presentation();
    next.Finish();
    CHECK(clean() && accepted == beforeCover && !display.overlayFrame.Active());
    CHECK(begin());
    const auto last = accepted;
    {
        BattlePresentTail abandoned;
        CHECK(tail.PassTo(abandoned));
    }
    CHECK(clean() && accepted == last + 1);
    std::puts("PASS world retirement, page takeover, abandoned continuation and final recovery.");

    CHECK(begin() && tail.PassTo(next));
    const auto beforeInput = accepted, inputs = display.overlap.inputs;
    {
        BattlePresentScope unrelated(true);
        CHECK(!unrelated.Local());
        BattlePresentScope input(true, &next);
        CHECK(input.Local() && display.overlap.inputs == inputs + 1 && next);
        const auto finishInput = [&]() -> bool {
            CHECK(RasterStart::pending && p.World_Raster_Busy() && Sprite_Raster_In_Flight());
            input.Present(&extra);
            CHECK(!extra && accepted == beforeInput);
            const auto beforeTimer = reads;
            Request_Cursor_Present();
            CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == beforeTimer);
            next.Finish();
            CHECK(clean() && accepted == beforeInput + 1 && framePending.load());
            return true;
        };
        CHECK(CheckInputSidebar(warp, finishInput));
    }
    std::puts("PASS independent CPU command survives old world return without borrowing a D3D context.");
    CHECK(begin() && tail.PassTo(next));
    const auto beforeDrop = accepted;
    Forget_Sprite_Surface(&source);
    CHECK(clean() && accepted == beforeDrop && !published.surface.load());
    next.Finish();
    CHECK(begin() && tail.PassTo(next));
    const auto beforeReady = accepted, readyReturns = returns.notBusy;
    const auto lateInput = returns.At(BattleBarrier::Input);
    RasterStart::Release(true);
    BattlePresentScope input(true, &next);
    CHECK(returns.notBusy == readyReturns + 1 && returns.At(BattleBarrier::Input) == lateInput);
    CHECK(input.Local() && !next && clean() && accepted == beforeReady + 1);
    CHECK(display.overlap.inputs == inputs + 1);
    std::puts("PASS next input scope, sidebar recording/fallback, unrelated surface release, primary destruction and eager return.");
    if (!warp) CHECK(CheckProducerCommit(source));
    return true;
}
