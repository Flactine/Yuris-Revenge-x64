// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class ShapeSet;

namespace GameExtensions::SWBar {
void RegisterCommands();
void CancelInput();
void Draw();
bool Hit(int x, int y);
bool Mouse(int x, int y, int button, bool down);
void Reset();
void Changed();

// Native command and shared artwork accessors in sidebar.cpp.
void Activate(int spc);
const ShapeSet* Effect(bool clock);
}
