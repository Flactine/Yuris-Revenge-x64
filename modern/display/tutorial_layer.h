// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_hud_frame.h"

namespace YR::Display {
// Optional, presentation-thread only. Prepare before borrowing the surface:
// locating a dialog control can send a synchronous Win32 message. The result
// owns no game pointers and is borrowed only until the next presentation.
using TutorialProvider = BattleHudView (*)(HWND window,SIZE last,bool loading,bool movie) noexcept;
inline thread_local TutorialProvider prepareTutorial{};
inline bool TutorialFits(const BattleHudView& view,SIZE logical) noexcept {
    return view.mask && view.logical.cx==logical.cx && view.logical.cy==logical.cy;
}
}
