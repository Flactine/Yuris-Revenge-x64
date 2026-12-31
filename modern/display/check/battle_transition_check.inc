// SPDX-License-Identifier: GPL-3.0-or-later
// Included by present_queue_check.cpp. Exercise the real owner, queue,
// in-memory save preview and both screenshot paths. No saved game is written.
bool CheckBattleTransitions()
{
    auto& p = display.presenter;
    pixels.fill(0xf800);
    compare = compareHud = true;
    PublishHud(0x07e0);
    expectedHud = Green;
    Request_Game_Present();
    Battle(nullptr);
    CHECK(display.presented && !bad && !mismatches);

    // Closing the page before the tail must not make the old flip eligible.
    BattlePresentTail tail;
    const auto oldWorld = YR::ECS::WorldLifetime();
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    const bool queued = p.Has_Queued_Present();
    const auto previous = accepted;
    auto* movie = reinterpret_cast<BinkInfo*>(&tail); // identity only, no decoding
    Register_Fullscreen_Movie(movie, nullptr);
    Unregister_Movie(movie);
    tail.Finish();
    CHECK(!Pending_Battle_Work() && accepted == previous && framePending.load());
    CHECK(YR::ECS::WorldLifetime() == oldWorld && !bad && !mismatches);
    if (!p.Uses_Warp() && probes) CHECK(queued);
    probeStatus = S_OK;

    // A nested page can run *inside* a nonblocking flip, before a ticket
    // exists. Neither its busy retry nor an unsupported fallback may run.
    if (queued) {
        for (const HRESULT fault : {DXGI_ERROR_WAS_STILL_DRAWING, DXGI_ERROR_UNSUPPORTED}) {
            const auto synchronous = syncs;
            coverDuringProbe = true;
            probeStatus = fault;
            Battle(&tail);
            CHECK(!coverDuringProbe && !p.Has_Queued_Present() && !Pending_Battle_Work());
            tail.Finish();
            CHECK(syncs == synchronous && accepted == previous && framePending.load());
        }
        std::puts("PASS interrupted nonblocking flip: no delayed or synchronous retry.");
    }

    // An owner whose input callback opened a dialog cannot submit after
    // that same callback closes it. The next independent frame is valid.
    const auto before = reads;
    {
        BattlePresentScope opened(true);
        CHECK(opened.Local());
        Cover_Battle_Presentation();
        opened.Present(&tail);
    }
    CHECK(!Pending_Battle_Work() && reads == before);
    Set_Loading_Presentation(true);
    expectedHud = Red;
    Battle(nullptr);
    CHECK(!mismatches && reads == before + 1 && !bad);
    Set_Loading_Presentation(false);
    expectedHud = Green;
    Battle(nullptr);
    CHECK(!mismatches && !bad && reads == before + 2);

    // The reader releases the source AFTER drawing. Interruption there
    // covers both sealed and synchronous captures before the swap.
    const auto sent = accepted;
    replacePageAfterBorrow = true;
    Battle(nullptr);
    CHECK(accepted == sent && !replacePageAfterBorrow && framePending.load());
    CHECK(!display.overlayFrame.Active() && !Pending_Battle_Work());
    requestRgb888 = true;
    CHECK(Capture_Game_Screenshot(window, Match));
    bool sampled = false;
    CHECK(!Capture_Game_Screenshot(window, [&](const ScreenshotFrame& frame) {
        sampled = Match(frame);
        Cover_Battle_Presentation();
        return sampled;
    }));
    CHECK(sampled && !display.screenshot && !bad && !mismatches);
    requestRgb888 = false;

    if (YR::Workers::AllowedHelpers()) {
        RasterBins::SharedPreparation().Drain();
        WorldPublication scene;
        const std::array commands{SpriteRasterCommand::Base_Update(0, 0, 0)};
        CHECK(display.geometry.Begin(scene, RenderDevicePublication::Read().generation, 0, Width, Height, commands));
        CHECK(display.overlayFrame.Stage(OverlayEpoch(), {Width, Height}, BattleHudView::Current()));
        const auto old = Pending_Battle_Work();
        CHECK(old.stage == BattleStage::Geometry);
        const auto start = reads;
        Cover_Battle_Presentation();
        End_Battle_Work(old, BattleEnd::Complete);
        CHECK(!display.geometry.Ticket() && !display.overlayFrame.Pending() && reads == start);
    }
    Clear_Battle_Hud();
    compare = compareHud = false;
    std::printf("PASS presentation ownership: flip=%d, Bink, dialog, loading HUD, geometry and interrupted BGRA capture.\n", queued);
    return true;
}

bool CheckFrameSources()
{
    using namespace YR::Common;
    auto map = std::make_unique<Tactical>();
    std::unique_ptr<DSurface> scene(DSurface::Create_Memory_Surface(Width, Height));
    std::unique_ptr<DSurface> screen(DSurface::Create_Memory_Surface(Width, Height));
    CHECK(scene && screen && TacticalMap == map.get());
    const auto oldRect = TacticalRect;
    const auto oldSettings = SavePreview::config;
    struct Cleanup {
        Rect view;
        SavePreview::Settings settings;
        ~Cleanup() {
            Clear_Batch();
            Reset_Chrono();
            chronoCut = {};
            TacticalRect = view;
            SavePreview::config = settings;
            VisibleSurface = CompositeSurface = nullptr;
        }
    } cleanup{oldRect, oldSettings};
    TacticalRect = {0, 0, Width, Height};
    CompositeSurface = scene.get();
    VisibleSurface = screen.get();
    SavePreview::config.Set(true, Width, Width);
    const auto open = [&] {
        const auto draw = battleCapture.Begin();
        CHECK(!SavePreview::Capture().pixels);
        CHECK(battleCapture.Complete(draw, scene.get()));
        CHECK(!battleCapture.Visible(screen.get()));
        battleCapture.Copied(scene.get(), screen.get());
        CHECK(battleCapture.Visible(screen.get()));
        return true;
    };
    const auto thumb = [&] {
        auto image = SavePreview::Capture();
        return image.pixels ? int(image.pixels[Sample * 2] | unsigned(image.pixels[Sample * 2 + 1]) << 8) : -1;
    };
    const auto raw = [&] {
        const SpriteLockScope suppress(scene.get());
        const auto* p = static_cast<const unsigned short*>(scene->Lock({X, Y}));
        if (!p) return -1;
        const int pixel = *p;
        return scene->Unlock() ? pixel : -1;
    };
    CHECK(scene->Fill(0xf800) && open());
    const Rect sample(X, Y, 1, 1);
    Append_Solid(*scene, sample, 0x07e0);
    CHECK(raw() == 0xf800 && batch.pending.size() == 1);
    Cover_Battle_Presentation();
    CHECK(!battleCapture.Visible(screen.get()) && battleCapture.Preview(scene.get()));
    const auto stable = battleCapture.Read();
    { Engine::Transition rejected(Phase::Loading); } // preflight only
    CHECK(stable == battleCapture.Read() && thumb() == 0x07e0 && batch.pending.empty());
    CHECK(!scene->Is_Locked() && !pixelBorrows.Exposed(scene.get()));

    // A timer may paint twice after a seek. The second timer sees no
    // pending job, but the raw primary is still from the retired world.
    CHECK(open());
    const auto before = reads;
    const auto oldStamp = battleCapture.Read();
    YR::ECS::RetireWorldViews();
    Request_Game_Present();
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && Handle_Game_Present_Timer(window, presentTimer));
    CHECK(Paint() && reads == before && framePending.load() && !battleCapture.Complete(oldStamp, scene.get()));
    requestRgb888 = true;
    CHECK(!Capture_Game_Screenshot(window, Match) && reads == before);
    requestRgb888 = false;
    const auto draw = battleCapture.Begin();
    CHECK(Paint() && reads == before && battleCapture.Complete(draw, scene.get()));
    CHECK(thumb() == 0x07e0 && Paint() && reads == before);
    battleCapture.Copied(scene.get(), screen.get());
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == before + 1 && !framePending.load());
    YR::ECS::RetireWorldViews();
    Set_Loading_Presentation(true);
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == before + 2);
    Set_Loading_Presentation(false);
    CHECK(open());
    std::puts("PASS repeated timer, WM_PAINT and capture wait for the new primary; loading pages remain live.");

    // A retired producer must not restore its delayed terrain translation
    // or replay the old unit onto a page the loader has already repurposed.
    unsigned short prior = 0x4444, tile = 0x3333, composite = 0x2222;
    Append_Solid(*scene, sample, 0x001f);
    auto& base = batch.base;
    base.tile = screen.get();
    base.composite = scene.get();
    base.deferred.prior = {&prior, 1};
    base.deferred.tile = {&tile, 1};
    base.deferred.composite = {&composite, 1};
    base.deferred.view = Rect(0, 0, 1, 1);
    {
        Engine::Transition loading(Phase::Loading);
        CHECK(loading.Begin(0) && !SavePreview::Capture().pixels && !battleCapture.Visible(screen.get()));
        const auto* pixel = static_cast<const unsigned short*>(Lock_Frame_Copy(*scene, {X, Y}));
        CHECK(pixel && *pixel == 0x07e0 && scene->Unlock());
        CHECK(batch.pending.empty() && !base.deferred && !base.tile &&
            tile == 0x3333 && composite == 0x2222 && !pixelBorrows.Exposed(scene.get()));
        CHECK(open() && thumb() == 0x07e0);
        Append_Solid(*scene, sample, 0x001f);
    } // failed after starting, second retirement
    Flush_Before_Plane_Release();
    CHECK(batch.pending.empty() && raw() == 0x07e0 && thumb() == -1);
    CHECK(open() && thumb() == 0x07e0);
    CHECK(!battleCapture.Complete(stable, scene.get()));

    // A failed optional GPU screenshot normally falls back to RGB565.
    // A world/page transition in the preferred callback must skip that read.
    AresScreenshot::Image copy;
    CHECK(AresScreenshot::Capture(window, *screen, copy, +[](HWND, AresScreenshot::Image&) { return false; }));
    CHECK(copy.pixels);
    CHECK(!AresScreenshot::Capture(window, *screen, copy, +[](HWND, AresScreenshot::Image&) {
        Cover_Battle_Presentation();
        return false;
    }) && !copy.pixels);
    CHECK(!AresScreenshot::Capture(window, *screen, copy, +[](HWND, AresScreenshot::Image& out) {
        unsigned value{};
        YR::ECS::RetireWorldViews();
        return AresScreenshot::CopyBGRA(out, &value, 1, 1, 4);
    }) && !copy.pixels);
    CHECK(open());
    Forget_Sprite_Surface(scene.get());
    CHECK(thumb() == -1 && battleCapture.Visible(screen.get()));
    Forget_Sprite_Surface(screen.get());
    CHECK(!battleCapture.Visible(screen.get()) && !scene->Is_Locked() && !screen->Is_Locked());
    std::puts("PASS same surfaces: pause thumbnail, rejected load, begun load, rollback, deferred terrain and screenshot fallback.");
    return true;
}

bool CheckCinemaSource()
{
    CinemaTextSource cache;
    wchar_t message[] = L"alpha\nbeta";
    YR_CinemaFrameV1 original{};
    original.title = L"brief";
    original.subtitle = message;
    original.subtitle_opacity = 330;
    const auto first = cache.Capture(original, 7);
    CHECK(first.Current(7) && !first.Current(8) && first.value.subtitle != message);
    message[0] = L'X';
    CHECK(!std::wcscmp(first.value.subtitle, L"alpha\nbeta"));
    original.subtitle_opacity = 770;
    original.full_bar_height = 40;
    const auto fade = cache.Capture(original, 7);
    CHECK(fade.storage == first.storage && fade.content == first.content &&
        fade.value.subtitle_opacity == 770 && first.value.subtitle_opacity == 330);
    ++original.revision;
    const auto nested = cache.Capture(original, 7);
    CHECK(nested.storage != first.storage && nested.value.subtitle[0] == L'X' && first.value.subtitle[0] == L'a');
    const auto service = cache.Capture(original, 8);
    CHECK(service.content != nested.content);
    YR::ECS::RetireWorldViews();
    CHECK(!service.Current(8));
    message[0] = L'Y';
    const auto loaded = cache.Capture(original, 8);
    CHECK(loaded.value.subtitle[0] == L'Y' && loaded.content != service.content && loaded.Current(8));
    CHECK(!cache.Capture({}, 8).storage);
    std::puts("PASS owned cinema strings, nested text replacement, opacity, service and same-revision world change.");

    FixtureFormat::Set565();
    const Rect full(0, 0, Width, Height);
    ZBuffer depth(full);
    ABuffer light(full);
    std::unique_ptr<DSurface> source(DSurface::Create_Memory_Surface(Width, Height));
    CHECK(source);
    struct Cleanup {
        ~Cleanup() {
            batch.frameActive = false;
            Reset_Chrono();
            chronoCut = {};
            Clear_Batch();
            CompositeSurface = nullptr;
            DepthBuffer = nullptr;
            AlphaBuffer = nullptr;
        }
    } cleanup;
    DepthBuffer = &depth;
    AlphaBuffer = &light;
    CompositeSurface = source.get();
    CHECK(depth.Fill(65535) && light.Fill(127));
    Flush_Sprite_Batch();
    CHECK(source->Fill(0xf800));
    batch.frameActive = true;
    Append_Solid(*source, Rect(X, Y, 1, 1), 0x07e0);
    CHECK(Freeze_Chrono(*source, 0) && chronoCue.frozen && chronoCue.frozen->scene.commands.size() == 1);
    auto held = chronoCue.frozen;
    Clear_Batch();
    CHECK(held->Resolve(display.presenter).source);
    CHECK(held->Software() && held->Software()[Sample] == 0x07e0);
    CHECK(Set_Chrono_White());
    chronoCut = {YR::ECS::WorldLifetime(), Width, Height, true};
    CHECK(chronoCut.Fits(Width, Height) && !chronoCut.Fits(Width + 1, Height));
    YR::ECS::RetireWorldViews();
    CHECK(!chronoCut.Current() && !chronoCut.Fits(Width, Height));
    Draw_Chrono(*source, full);
    CHECK(!chronoCue.frozen && batch.pending.empty() && !Restore_Chrono(*source));
    CHECK(!held->Resolve(display.presenter).source && !held->Software());
    CHECK(!Set_Chrono_Rotation(0.1f, 42) && !Set_Chrono_White());
    batch.frameActive = false;
    CHECK(source->Get_Pixel({X, Y}) == 0xf800 && !source->Is_Locked());
    std::puts("PASS chrono: embedded shader, CPU replay, stale white/rotate/restore and retained GPU/CPU views.");
    return true;
}
