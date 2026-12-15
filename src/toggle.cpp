// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "toggle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/sidebar_scale.h"
#endif
#include "_xmouse.h"

// SYNTHETIC: GAMEMD 0x00723E40 SYMBOL
// _$E2
// FUNCTION: GAMEMD 0x00723E60
ToggleClass::ToggleClass(unsigned id, int x, int y, int w, int h) :
	BASECLASS(id, x, y, w, h, LEFTPRESS|LEFTRELEASE, true),
	IsPressed(false),
	IsOn(false),
	IsToggleType(0)
{
}

// FUNCTION: GAMEMD 0x00723EA0
void ToggleClass::Turn_On(void)
{
	IsOn = true;
	Flag_To_Redraw();
}

// FUNCTION: GAMEMD 0x00723EB0
void ToggleClass::Turn_Off(void)
{
	IsOn = false;
	Flag_To_Redraw();
}

// FUNCTION: GAMEMD 0x00723EC0
int ToggleClass::Action(unsigned flags, KeyNumType &key, int modifier)
{
	int mousex = Get_Mouse_X();
	int mousey = Get_Mouse_Y();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Uses_Sidebar_Space()) {
		int designx;
		int designy;
		YR::Display::Sidebar_Screen_To_Design(mousex, mousey, designx, designy);
		mousex = designx;
		mousey = designy;
	}
#endif
	bool overbutton = ((unsigned)(mousex - X) < (unsigned)Width && (unsigned)(mousey - Y) < (unsigned)Height);
	if (!flags) {
		if (overbutton) {
			if (!IsPressed) {
				IsPressed = true;
				Flag_To_Redraw();
			}
		} else {
			if (IsPressed) {
				IsPressed = false;
				Flag_To_Redraw();
			}
		}
	}

	Sticky_Process(flags);

	if (flags & (LEFTPRESS|RIGHTPRESS)) {
		IsPressed = true;
		Flag_To_Redraw();
		flags &= ~(LEFTPRESS|RIGHTPRESS);
		BASECLASS::Action(flags, key, 0);
		key = KN_NONE;
		return true;
	}

	if (flags & (LEFTRELEASE|RIGHTRELEASE)) {
		if (IsPressed) {
			if (overbutton) {
				if (IsToggleType == 1) {
					IsOn = (IsOn == false);
					IsPressed = false;
					Flag_To_Redraw();
					return BASECLASS::Action(flags, key, 0);
				}
				if (IsToggleType == 2 && !IsOn) {
					IsOn = true;
				}
			}
			IsPressed = false;
			Flag_To_Redraw();
		} else {
			flags &= ~(LEFTRELEASE|RIGHTRELEASE);
		}
	}

	return BASECLASS::Action(flags, key, 0);
}
