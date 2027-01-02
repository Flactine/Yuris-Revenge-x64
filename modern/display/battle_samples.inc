// SPDX-License-Identifier: GPL-3.0-or-later
// Included once by game_display.cpp in YR::Display.

static unsigned Read_Sample_Rate() noexcept
{
    wchar_t text[8]{};
    const auto count = GetEnvironmentVariableW(L"YR_X64_RENDER_HZ", text, 8);
    if (!count || count >= 8) return 0;
    unsigned value{};
    for (unsigned i = 0; i < count; ++i) {
        if (text[i] < L'0' || text[i] > L'9') return 0;
        value = value * 10 + unsigned(text[i] - L'0');
        if (value > Timing::RenderClock::MaximumHz) return 0;
    }
    return value;
}

unsigned Battle_Sample_Rate() noexcept
{
    if (!Display_Thread() || !display.samples.rate || !BattleOwnsPresent() ||
        !CanDelayBattlePaint() || stopPending || stopping || !display.window) return 0;
    return display.samples.rate;
}

std::uint64_t Arm_Battle_Samples(unsigned tick) noexcept
{
    if (!Battle_Sample_Rate() || displayOperations) return 0;
    static std::uint64_t next{};
    auto& s = display.samples;
    s.epoch = OverlayEpoch();
    s.revision = battleCapture.Read().revision + 1;
    s.tick = tick;
    s.layers = {};
    s.scene = {};
    s.fixedActors = false;
    if (!++next) ++next;
    ++s.armed;
    return s.ticket = next;
}

void Retire_Battle_Samples(std::uint64_t ticket) noexcept
{
    if (ticket && Display_Thread() && display.samples.ticket == ticket)
        display.samples.ticket = 0;
}

bool Battle_Samples_Ready(std::uint64_t ticket) noexcept
{
    const auto& s = display.samples;
    if (!ticket || !Display_Thread() || displayOperations || stopping || stopPending ||
        ticket != s.ticket || !s.scene || !s.layers || !display.window || s.epoch != OverlayEpoch() ||
        !CanDelayBattlePaint() || !UncoveredBattle() || display.overlap.raster || display.overlap.finishing ||
        display.presenter.Has_Queued_Present() || display.presenter.Presenting() ||
        display.overlayFrame.Active() || display.overlayFrame.Pending() || display.overlayFrame.Retained() ||
        battleCapture.Waiting() || battleCapture.Read().revision != s.revision ||
        battleCapture.PresentedPixels() != battleCapture.Read() ||
        display.presentedClient.cx != s.client.cx || display.presentedClient.cy != s.client.cy ||
        display.presentedLogical.cx != s.logical.cx || display.presentedLogical.cy != s.logical.cy)
        return false;
    return s.width || s.scene.waves || s.scene.clouds || (!s.fixedActors && ECS::renderMotion &&
        (ECS::RenderMotion::active || ECS::renderMotion->Scene(ticket)));
}

bool Draw_Battle_Sample(std::uint64_t ticket, float fraction) noexcept
{
    if (!Battle_Samples_Ready(ticket) || !(fraction > 0 && fraction < 1)) return false;
    const DisplayOperation operation;
    auto& game = display;
    auto& s = game.samples;
    const auto cancel = [&] {
        ++s.interrupted;
        s.ticket = 0;
        return false;
    };
    RECT bounds{};
    if (IsIconic(game.window) || !GetClientRect(game.window, &bounds) ||
        bounds.right - bounds.left != s.client.cx || bounds.bottom - bounds.top != s.client.cy)
        return cancel();

    // Borrow only the cursor coordinates. The palette and SHP image belong
    // to the sealed HUD. Release the mouse before doing any D3D work.
    int x = s.x, y = s.y;
    if (s.width) {
        const WindowPresentation::FrameMutex mouse(DAT_00B78168);
        if (!mouse) return cancel();
        const auto now = Get_Game_Cursor();
        if (now.width != s.width || now.height != s.height) return cancel();
        x = now.x;
        y = now.y;
    }
    const auto poses = !s.fixedActors && ECS::renderMotion ? ECS::renderMotion->Scene(ticket) : SceneMotion{};
    const bool force = x != s.x || y != s.y || s.scene.waves || s.scene.clouds;
    if (!force && !poses) {
        ++s.unchanged;
        return true;
    }
    const auto layers = game.overlayFrame.Sample(s.layers, s.epoch, s.logical);
    if (!layers) return cancel();
    MotionResult movement{};
    HRESULT result{};
    try {
        result = game.overlayFrame.Submit(layers, s.epoch, [&](const BattleHudView& hud,
            const CursorView& original, SIZE logical) {
            auto pointer = original;
            pointer.x = x;
            pointer.y = y;
            return game.presenter.Present_Sample(s.scene, fraction, hud, pointer, logical,
                poses, &movement, force);
        });
    } catch (const std::bad_alloc&) {
        return cancel();
    }
    s.held += movement.held;
    s.worldBlocked += movement.worldBlocked;
    if (movement.worldPixels) {
        ++s.worldReplays;
        s.localReplays += movement.localWorld;
        s.regionalReplays += movement.regionalWorld;
        s.worldPixels += movement.worldPixels;
    }
    s.projectionBytes += movement.projectionBytes;
    if (movement.refused) {
        ++s.refused;
        s.fixedActors = true;
    } else if (movement.changed && movement.actors) {
        s.pages += movement.tiles;
        s.refs += movement.refs;
        s.uploads += movement.bytes;
    }
    if (result == S_FALSE && movement.skipped) {
        ++s.unchanged;
        return true;
    }
    ++s.attempted;
    if (result == S_OK && !stopPending && s.epoch == OverlayEpoch() &&
        s.revision == battleCapture.Read().revision) {
        s.x = x;
        s.y = y;
        ++s.shown;
        if (!movement.refused && movement.actors) {
            ++s.moved;
            s.units += movement.actors;
            s.reuse += movement.reused;
        }
        return true;
    }
    if (result == S_FALSE) {
        ++s.busy;
        s.ticket = 0;
        return false;
    }
    if (!stopPending && Lost_Presenter(game, result)) {
        game.recovery.rebuild = true;
        Request_Cursor_Present();
    }
    return cancel();
}
