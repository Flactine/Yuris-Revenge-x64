// SPDX-License-Identifier: GPL-3.0-or-later
// Included after CheckQueue inside present_queue_check.cpp's namespace.
// Run directly after display initialization, without any other fixture.
bool CheckWindowSizeHandoff(bool warp)
{
    using namespace WindowPresentation;
    auto& host = GameWindow;
    auto& presenter = display.presenter;
    auto& sample = YR::PerfHud::presentation;
    struct Cleanup {
        BattlePresentTail tail;
        ~Cleanup()
        {
            // Never let failure cleanup synchronously present a test's old flip.
            End_Battle_Work(Pending_Battle_Work(), BattleEnd::Discard);
            tail.Finish();
            refuseRead = compare = compareHud = false;
            probeStatus = syncStatus = S_OK;
            logicalWidth = Width;
            sizePump = SizePump::None;
            SetWindowPos(window, nullptr, 0, 0, Width, Height,
                SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
            GameWindow.On_Size(window, SIZE_RESTORED);
            YR::PerfHud::presentation.Take();
        }
    } cleanup;
    auto& tail = cleanup.tail;
    CHECK(!display.presented && !Pending_Battle_Work() && !IsWindowVisible(window));
    CHECK(host.Is_Attached(window) && display.deferBattle && !bad);
    pixels.fill(0xf800);
    logicalWidth = Width;
    refuseRead = compare = compareHud = false;
    probeStatus = syncStatus = S_OK;
    Request_Game_Present();
    Battle(nullptr);
    CHECK(display.presented && !Pending_Battle_Work() && !bad);
    sample.Take();

    const auto input = [&](bool ready) -> bool {
        MappedPoint mapped{};
        // Keep the attached route even while new presses are disallowed:
        // returning false would send raw physical coordinates to the map.
        CHECK(host.Map_Client_Point(window, {Width / 2, Height / 2}, mapped));
        CHECK(mapped.inside == ready);
        if (ready) CHECK(mapped.logical.x == Width / 2 && mapped.logical.y == Height / 2);
        return true;
    };
    CHECK(input(true));

    const auto notify = [&](WPARAM reason) -> bool {
        const auto beforeReads = reads, beforeSyncs = syncs, beforeProbes = probes;
        host.On_Size(window, reason); // STATIC's WndProc does not call the game host.
        // Size admission must not borrow the page, wait for DXGI or present.
        CHECK(reads == beforeReads && syncs == beforeSyncs && probes == beforeProbes && !borrowed);
        return true;
    };
    const auto resize = [&](int width, int height) -> bool {
        CHECK(SetWindowPos(window, nullptr, 0, 0, width, height,
            SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE));
        return notify(SIZE_RESTORED);
    };
    const auto fresh = [&]() -> bool {
        const auto before = accepted;
        probeStatus = syncStatus = S_OK;
        Request_Cursor_Present();
        Present_Game_Window(window);
        CHECK(accepted == before + 1 && !Pending_Battle_Work() && !bad);
        CHECK(input(true));
        sample.Take();
        return true;
    };
    const auto begin = [&]() -> bool {
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Battle(&tail);
        CHECK(!bad);
        // Software and legacy chains do not offer the nonblocking flip.
        // Reset the unused injection so recovery cannot inherit this fault.
        if (!presenter.Has_Queued_Present()) probeStatus = S_OK;
        sample.Take();
        return true;
    };

    // A duplicate notification is not a resize. In particular it must not
    // poison a busy flip or close input merely because WM_SIZE was repeated.
    CHECK(begin());
    bool busyFlip = presenter.Has_Queued_Present();
    CHECK(!warp || !busyFlip);
    const auto sameSyncs = syncs, sameAccepted = accepted;
    const auto sameTicket = presenter.Queued_Ticket();
    CHECK(notify(SIZE_RESTORED) && input(true));
    if (busyFlip) CHECK(presenter.Queued_Ticket() == sameTicket && presenter.Queued_Frame_Current());
    tail.Finish();
    CHECK(!Pending_Battle_Work() && syncs == sameSyncs + unsigned(busyFlip) &&
        accepted == sameAccepted + unsigned(busyFlip) && !bad);
    sample.Take();

    // The final dimensions match the queued frame again. Only the actual
    // size-event identity can distinguish it from a never-resized window.
    CHECK(begin());
    const bool queuedABA = presenter.Has_Queued_Present();
    CHECK(queuedABA == busyFlip);
    const auto abaSyncs = syncs, abaAccepted = accepted, abaReads = reads;
    CHECK(resize(Width + 40, Height + 12) && input(false));
    CHECK(resize(Width, Height) && input(false));
    if (queuedABA) CHECK(!presenter.Queued_Frame_Current());
    tail.Finish();
    tail.Finish(); // The retired owner cannot retry or retire a successor.
    CHECK(!Pending_Battle_Work() && syncs == abaSyncs && accepted == abaAccepted && reads == abaReads && !bad);
    CHECK(input(false));

    // A requested repaint which failed to obtain source pixels cannot
    // publish the new input layout or acknowledge the resize barrier.
    refuseRead = true;
    const auto failedAccepted = accepted;
    Request_Cursor_Present();
    Present_Game_Window(window);
    CHECK(accepted == failedAccepted && input(false) && !bad);
    refuseRead = false;
    CHECK(fresh());
    const auto afterFresh = accepted;
    tail.Finish();
    CHECK(accepted == afterFresh && input(true));

    // Supply the real event reasons without making the hidden STATIC
    // visible. Minimize/restore to the same client size is also a boundary.
    CHECK(begin());
    const bool queuedRestore = presenter.Has_Queued_Present();
    CHECK(queuedRestore == busyFlip);
    const auto restoreSyncs = syncs, restoreAccepted = accepted, restoreReads = reads;
    CHECK(notify(SIZE_MINIMIZED) && input(false));
    CHECK(notify(SIZE_RESTORED) && input(false));
    if (queuedRestore) CHECK(!presenter.Queued_Frame_Current());
    tail.Finish();
    CHECK(!Pending_Battle_Work() && syncs == restoreSyncs && accepted == restoreAccepted &&
        reads == restoreReads && input(false) && !bad);
    CHECK(fresh());
    CHECK(notify(SIZE_RESTORED) && input(true));
    // A change on source unlock must prevent the swap altogether. A
    // successful DXGI call can only be rejected for publication afterwards.
    const auto beforeUnlock = accepted;
    sizePump = SizePump::SourceRelease;
    Battle(nullptr);
    CHECK(sizePump == SizePump::None && accepted == beforeUnlock && framePending.load());
    CHECK(input(false) && fresh());
    logicalWidth = Width - 6;
    sizePump = SizePump::Swap;
    const auto beforeSwap = accepted;
    Request_Game_Present();
    Battle(nullptr);
    CHECK(sizePump == SizePump::None && accepted == beforeSwap + 1 && framePending.load());
    CHECK(display.presentedLogical.cx == Width && !battleCapture.FitReady() && input(false));
    logicalWidth = Width;
    CHECK(fresh());

    if (busyFlip) {
        // Neither an unsupported probe nor a busy one may issue a second
        // submit or leave a ticket on a chain that pumped a resize.
        const auto revokedProbe = [&](HRESULT fault) -> bool {
            sizePump = SizePump::Swap;
            const auto synchronizations = syncs, submitted = accepted;
            probeStatus = fault;
            Battle(&tail);
            CHECK(sizePump == SizePump::None && !tail && syncs == synchronizations && submitted == accepted);
            CHECK(!Pending_Battle_Work() && input(false) && framePending.load());
            return fresh();
        };
        CHECK(revokedProbe(DXGI_ERROR_WAS_STILL_DRAWING) && revokedProbe(DXGI_ERROR_UNSUPPORTED));
    }

    // The same boundary also applies to a worker preparing command bins
    // before logic. This path must not touch the frame source on retirement.
    SpriteDetail::WorldPublication scene;
    const std::array commands{SpriteRasterCommand::Base_Update(0, 0, 0)};
    RasterBins::SharedPreparation().Drain();
    Request_Game_Present();
    CHECK(display.geometry.Begin(scene, RenderDevicePublication::Read().generation, 0, Width, Height, commands));
    const auto geometry = Pending_Battle_Work();
    CHECK(geometry.stage == BattleStage::Geometry && Battle_Work_Current(geometry.stage));
    const auto oldReads = reads;
    CHECK(resize(Width + 6, Height) && resize(Width, Height));
    CHECK(!Battle_Work_Current(geometry.stage) && !battleCapture.FitReady() && input(false));
    End_Battle_Work(geometry, BattleEnd::Complete);
    CHECK(!Pending_Battle_Work() && reads == oldReads && framePending.load() && scene.Current());
    CHECK(fresh());
    std::puts("PASS viewport: nested source release and swap, stale mapping, geometry cancelled before source access.");
    CHECK(!mismatches && !borrowed && !presenter.Has_Queued_Present());
    std::printf("PASS window size handoff: ABA, minimize/restore, duplicate size, failed source and input publication (%s).\n",
        busyFlip ? "busy flip revoked without synchronous Present" : "synchronous software/legacy path");
    return true;
}
