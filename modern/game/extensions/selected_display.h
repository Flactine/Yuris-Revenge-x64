// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TechnoTypeClass;
namespace GameExtensions::SelectedDisplay {
void Draw();
void Changed();
const TechnoTypeClass* HoveredType(int x, int y);
void Reset();
void CancelInput();
bool Input(int x, int y, int action, bool shift, bool ctrl);
}
