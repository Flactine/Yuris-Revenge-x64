// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::SelectedDisplay {
void Draw();
void Changed();
void Reset();
void CancelInput();
bool Input(int x, int y, int action, bool shift, bool ctrl);
}
