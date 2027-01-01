// SPDX-License-Identifier: GPL-3.0-or-later
// Real hardware, production sprite queue, precompiled shaders and swap chain.
// The old scene must be presented with its own pixel, HUD and input revision.
template<class Begin, class Released>
bool CheckDoubleFrame(DSurface& visible, BattlePresentTail& tail, const Begin& begin, const Released& released)
{
    auto& state = display.overlap;
    auto& p = display.presenter;
    BattlePresentTail previous;
    const bool warp = p.Uses_Warp();
    CHECK(!state.doubleFrame && !state.offer && !batch.frameActive && !batch.independent);
    CHECK(begin() && tail.PassTo(previous));
    {
        BattlePresentScope scope(true, &previous);
        CHECK(scope.Local() && !previous.DeferToRecording() && !state.offer);
        previous.Finish();
        CHECK(released() && !bad && !mismatches);
    }
    state.doubleFrame = true;
    struct Reset {
        ~Reset() { display.overlap.doubleFrame = false; }
    } reset;
    if (warp) {
        CHECK(begin() && tail.PassTo(previous));
        BattlePresentScope scope(true, &previous);
        CHECK(scope.Local() && !previous.DeferToRecording() && !state.offer);
        previous.Finish();
        CHECK(released() && !bad && !mismatches);
        std::puts("PASS double-frame: WARP keeps synchronous producer and returns predecessor.");
        return true;
    }

    DSurface composite(Width, Height);
    ZBuffer depth(visible.Get_Rect());
    ABuffer alpha(visible.Get_Rect());
    struct Restore {
        DSurface* old;
        ZBuffer* z;
        ABuffer* a;
        ~Restore() {
            Clear_Batch();
            CompositeSurface = old;
            DepthBuffer = z;
            AlphaBuffer = a;
        }
    } restore{CompositeSurface, DepthBuffer, AlphaBuffer};
    CompositeSurface = &composite;
    DepthBuffer = &depth;
    AlphaBuffer = &alpha;
    CHECK(depth.Fill(0xffff) && alpha.Fill(17));
    const auto bounds = visible.Get_Rect();
    const Rect mark(X, Y, 1, 1);
    const auto counters = state.recording;
    const auto joins = state.returns.At(BattleBarrier::Primary);

    enum class Path { Normal, Early, Read, Cover, Skip, Ready, PassReady, Reset, Resize };
    for (const auto path : { Path::Normal, Path::Early, Path::Read, Path::Cover, Path::Skip,
                             Path::Ready, Path::PassReady, Path::Reset, Path::Resize }) {
        CHECK(composite.Fill(0xf800));
        CHECK(begin() && tail.PassTo(previous) && RasterStart::pending);
        const auto before = accepted;
        const auto work = Pending_Battle_Work();
        const auto old = battleCapture.Output();
        BattlePresentScope scope(true, &previous);
        CHECK(scope.Local());
        {
            SpriteLockScope borrowedPage(&composite);
            CHECK(!previous.DeferToRecording() && !state.offer);
        }
        CHECK(Check_Battle_Record_Admission(previous, scope, path == Path::Skip));
        if (path == Path::Skip) {
            CHECK(!previous && !state.offer && accepted == before + 1 && released());
            continue;
        }
        CHECK(!previous.DeferToRecording() && state.offer == work && !visible.Is_Locked() && battleCapture.CanRecord());
        if (path == Path::Ready) RasterStart::Release(true);
        BattleCapture::Stamp recorded{};
        {
            SpriteFrameScope owner(true, true);
            CHECK(owner && !state.offer);
            if (path == Path::Ready) {
                CHECK(!owner.Recording() && !batch.independent && released() && accepted == before + 1);
                previous.Finish();
                continue;
            }
            CHECK(owner.Recording() && batch.independent && batch.frameActive && !batch.CanPublish());
            CHECK(!batch.capture.Current() && batch.capture.Current(true));
            recorded = battleCapture.Begin(owner.Recording());
            CHECK(battleCapture.InFlightPixels() == old.pixels && battleCapture.Waiting());
            CHECK(battleCapture.CanPresent(old) && !battleCapture.Visible(&visible));
            CHECK(!battleCapture.Preview(&composite) && recorded != old.pixels);
            {
                SpriteFrameScope nested(true, true);
                CHECK(!nested && !nested.Recording() && owner.Recording());
            }
            // These are actual N+1 commands with native targets. The
            // original launch is still outstanding and owns all N planes.
            PublishHud(0x001f);
            CHECK(Try_Queue_Fill(composite, mark, 0x001f));
            CHECK(batch.pending.size() == 1 && RasterStart::pending && work == Pending_Battle_Work());
            CHECK(published.publication.Detached() && published.commands.empty() && published.depth.empty());
            CHECK(accepted == before && !visible.Is_Locked() && !composite.Is_Locked());
            const auto* command = batch.pending.data();
            Request_Cursor_Present();
            CHECK(Handle_Game_Present_Timer(window, presentTimer) && work == Pending_Battle_Work());
            CHECK(owner.ContinueRecording() && owner.Recording() && work == Pending_Battle_Work());
            if (path == Path::Cover || path == Path::Reset || path == Path::Resize) {
                if (path == Path::Cover) Cover_Battle_Presentation();
                else if (path == Path::Reset) Release_Sprite_Device();
                else battleCapture.ChangeViewport();
                CHECK(!SpriteFrameScope::BeforePrimary() && !battleCapture.CanPresent(old));
                CHECK(!owner.ContinueRecording() && !batch.CanPublish() && Map.IsForceCompleteRedraw);
                if (path == Path::Cover) CHECK(!battleCapture.Complete(recorded, &composite));
                previous.Finish();
                CHECK(accepted == before && released());
                continue;
            }
            if (path == Path::PassReady) {
                RasterStart::Release(true);
                CHECK(owner.ContinueRecording() && !owner.Recording() && !batch.independent);
                CHECK(released() && accepted == before + 1);
            }
            if (path == Path::Read) {
                // A primary read must discard, never Present from Lock().
                const auto* pixels = static_cast<const unsigned short*>(visible.Lock());
                CHECK(pixels && pixels[Y * (visible.Stride()/2) + X] == 0x07e0);
                CHECK(visible.Unlock() && released() && accepted == before);
            }
            if (path == Path::Normal) {
                // Start the real worker before issuing the next native command.
                RasterStart::Release();
                CHECK(Try_Queue_Fill(composite, {X + 2, Y, 1, 1}, 0x07e0));
                CHECK(batch.pending.size() == 2 && !batch.CanPublish() && work == Pending_Battle_Work());
                command = batch.pending.data();
            }
            CHECK(SpriteFrameScope::BeforePrimary(path == Path::Early));
            CHECK(!owner.Recording() && !batch.independent && batch.CanPublish());
            CHECK(batch.pending.data() == command && !battleCapture.InFlightPixels().world && released());
            CHECK(accepted == before + (path != Path::Read) && !bad && !mismatches);
            if (path != Path::Read) CHECK(battleCapture.PresentedPixels() == old.pixels);
            CHECK(battleCapture.PresentedPixels() != recorded && battleCapture.Waiting());
            previous.Finish();
            CHECK(SpriteFrameScope::BeforePrimary() && !previous && !Sprite_Raster_In_Flight());
            CHECK(battleCapture.Complete(recorded, &composite));
            SpriteCopyScope next(&visible, bounds, &composite, bounds);
            CHECK(next.Copy_Visible_Base());
            next.Commit();
            battleCapture.Copied(&composite, &visible);
            CHECK(battleCapture.Visible(&visible) && !published.commands.empty());
        }
        CHECK(!batch.independent && !batch.frameActive && !batch.capture.world);
        expected = expectedHud = Blue;
        expectedNeighbor = Red;
        Request_Game_Present();
        scope.Present();
        CHECK(accepted == before + 1 + (path != Path::Read));
        CHECK(released() && !bad && !mismatches && battleCapture.PresentedPixels() == recorded);
        const auto* raw = static_cast<const unsigned short*>(visible.Lock());
        CHECK(raw && raw[Y * (visible.Stride()/2) + X] == 0x001f && raw[Y * (visible.Stride()/2) + X + 1] == 0xf800);
        CHECK(visible.Unlock());
    }
    CHECK(!state.offer && !previous && !batch.independent && !batch.frameActive);
    CHECK(state.recording.offered == counters.offered + 9 && state.recording.begun == counters.begun + 7);
    CHECK(state.recording.primary == counters.primary + 3 && state.recording.sidebar == counters.sidebar + 1);
    CHECK(state.recording.interrupted == counters.interrupted + 3 && state.recording.queued == counters.queued + 5);
    CHECK(state.returns.At(BattleBarrier::Primary) >= joins + 1);
    std::puts("PASS double-frame: actual N+1 draws during borrowed N, ordered world and HUD pixels, CPU replay, pass/primary join, cover, read, skip, resize and device release.");

    // Use N+1 itself as the next sealed raster, not another seeded input.
    // Timestamp sampling is allowed to break the chain. Never suppress it.
    constexpr unsigned goal = 4;
    unsigned consecutive{}, best{};
    HudInputs<unsigned> buttons;
    for (unsigned turn = 0; turn != 24 && best < goal; ++turn) {
        if (!previous) {
            CHECK(begin() && tail.PassTo(previous));
            consecutive = 0;
        }
        const auto before = accepted;
        const auto old = battleCapture.Output();
        const auto work = Pending_Battle_Work();
        const auto draw = [&]() -> bool {
            SpriteFrameScope frame(true,true);
            CHECK(frame.Recording() && batch.independent && !batch.CanPublish());
            const auto stamp = battleCapture.Begin(true);
            HudPaintScope hud(stamp);
            buttons.Begin() = turn + 1;
            const bool blue = expected != Blue;
            const unsigned short ink = blue ? 0x001f : 0x07e0;
            PublishHud(ink);
            CHECK(Try_Queue_Fill(composite,mark,ink));
            CHECK(accepted == before && RasterStart::pending && Pending_Battle_Work()==work);
            CHECK(SpriteFrameScope::BeforePrimary());
            CHECK(accepted==before+1 && battleCapture.PresentedPixels()==old.pixels);
            if (consecutive) CHECK(buttons.Shown() && *buttons.Shown()==turn);
            CHECK(battleCapture.Complete(stamp,&composite));
            SpriteCopyScope publish(&visible,bounds,&composite,bounds);
            CHECK(publish.Copy_Visible_Base());
            publish.Commit();
            battleCapture.Copied(&composite,&visible);
            expected = expectedHud = blue ? Blue : Green;
            Request_Game_Present();
            return true;
        };
        CHECK(Check_Battle_Record_Turn(previous,draw) && !bad && !mismatches);
        CHECK(!state.offer && !batch.frameActive && !batch.independent);
        if (previous) {
            CHECK(work != Pending_Battle_Work() && accepted==before+1 && RasterStart::pending);
            CHECK(battleCapture.PresentedPixels()==old.pixels && published.publication.Detached());
            best=(std::max)(best,++consecutive);
        } else {
            CHECK(accepted==before+2 && released() && buttons.Shown() && *buttons.Shown()==turn+1);
        }
    }
    previous.Finish();
    CHECK(best==goal && released() && !bad && !mismatches && battleCapture.PresentedPixels()==battleCapture.Read());
    std::puts("PASS double-frame: four consecutive BattleTick submissions, alternating colors and input receipts, one loan only.");
    return true;
}
