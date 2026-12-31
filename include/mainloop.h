// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "keyboard.h"

bool Main_Loop(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
namespace YR::Display { class BattlePresentTail; }
// Only the outer match loop owns a continuation. Dialog and nested ticks
// use Main_Loop and return all display resources before they unwind.
bool Main_Battle_Loop(YR::Display::BattlePresentTail* previous);
#endif
void Keyboard_Process(KeyNumType & input);
void Message_Input(KeyNumType & input);
void Sync_Delay(void);
void Motion_Capture(void);
void Multiplayer_Debug_Print(bool noframecheck = false);
