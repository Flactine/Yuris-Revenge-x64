// SPDX-License-Identifier: GPL-3.0-or-later
#include "../game_cursor_clip.h"

#include <cstdio>
#include <stdexcept>

namespace {
// Exercise production state transitions without moving the desktop user's pointer.
struct Cursor {
    static inline RECT client{100, 150, 1101, 770};
    static inline RECT clip{};
    static inline bool active{true}, fail{};
    static inline int writes{};

    static bool Active(HWND) { return active; }
    static bool Client_Bounds(HWND, RECT& out) { out = client; return true; }
    static bool Get_Clip(RECT& out) { out = clip; return true; }
    static bool Set_Clip(RECT* next)
    {
        ++writes;
        if (fail && next) return false;
        clip = next ? *next : RECT{};
        return true;
    }
};

void Require(bool ok, const char* why)
{
    if (!ok) throw std::runtime_error(why);
}

void Check()
{
    WindowPresentation::BasicGameCursorClip<Cursor> state;
    const auto window = reinterpret_cast<HWND>(&state);
    const SIZE game{800, 600};
    auto update = [&]() { state.Update(window, game, true); };
    auto message = [&](UINT msg, WPARAM w = 0) {
        if (state.On_Message(window, msg, w)) update();
    };
    auto empty = []() { return IsRectEmpty(&Cursor::clip); };
    state.Update(window, game, false);
    Cursor::active = false;
    update();
    Require(!Cursor::writes, "menu or background window clipped the desktop");
    Cursor::active = true;
    update();
    const RECT expected{187, 150, 1013, 770};
    Require(EqualRect(&expected, &Cursor::clip), "letterbox columns must be excluded");
    update();
    Require(Cursor::writes == 1, "duplicate clip for an unchanged viewport");
    message(WM_ENTERSIZEMOVE);
    Cursor::client = {-1100, 50, -300, 750};
    message(WM_MOVE);
    Require(empty(), "window drag was clipped");
    message(WM_EXITSIZEMOVE);
    const RECT moved{-1100, 100, -300, 700};
    Require(EqualRect(&moved, &Cursor::clip), "negative desktop origin or horizontal bars");
    message(WM_ENTERMENULOOP);
    update();
    Require(empty(), "system menu was clipped");
    message(WM_EXITMENULOOP);
    Require(!empty(), "system menu never restored clipping");
    for (auto key : {VK_LWIN, VK_RWIN}) {
        message(WM_KEYDOWN, key);
        Require(empty(), "Win must free the pointer before the shell takes focus");
        Cursor::active = false;
        message(WM_KEYUP, key);
        Require(empty(), "Win release over the shell clipped the pointer");
        Cursor::active = true;
        message(WM_SETFOCUS);
        Require(!empty(), "returning from Start did not restore the clip");
    }
    message(WM_KEYDOWN, VK_RIGHT);
    Require(!empty(), "ordinary key interrupted pointer input");
    message(WM_KILLFOCUS);
    Require(empty(), "keyboard focus loss");
    message(WM_SETFOCUS);
    Require(!empty(), "keyboard focus restoration");
    message(WM_ACTIVATEAPP, FALSE);
    Require(empty(), "app switch");
    message(WM_ACTIVATEAPP, TRUE);
    Require(!empty(), "app reactivation");
    message(WM_SIZE, SIZE_MINIMIZED);
    Require(empty(), "minimizing the window");
    Cursor::client = {0, 0, 1600, 1200};
    message(WM_SIZE, SIZE_RESTORED);
    Require(EqualRect(&Cursor::client, &Cursor::clip), "resize after restore");
    state.Update(window, game, false);
    Require(empty(), "pause or end of match");
    const int pausedWrites = Cursor::writes;
    Cursor::client = {233, 227, 873, 747};
    if (state.On_Message(window, WM_MOVE, 0)) state.Update(window, game, false);
    Require(empty() && Cursor::writes == pausedWrites, "moving a paused match must not recapture");
    update();
    const RECT resumed{233, 247, 873, 727};
    Require(EqualRect(&Cursor::clip, &resumed), "resume at the new position without the top and bottom bars");
    Cursor::clip = {32, 32, 120, 120};
    const RECT foreign = Cursor::clip;
    message(WM_ACTIVATE, WA_INACTIVE);
    Require(EqualRect(&foreign, &Cursor::clip), "cleared another application's clip");
    update();
    Cursor::client.left += 10;
    Cursor::fail = true;
    message(WM_DPICHANGED);
    Require(empty(), "failed reclip left a stale restriction");
    Cursor::fail = false;
    message(WM_DISPLAYCHANGE);
    Require(!empty(), "display change");
    message(WM_DESTROY);
    Require(empty(), "destruction");
}
} // namespace

int main()
{
    try {
        Check();
        std::puts("PASS: gameplay cursor bounds and focus transitions");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
