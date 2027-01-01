// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class ShapeSet;
class CommandClass;

namespace GameExtensions::SWBar {
void RegisterCommands();
void ClearHotkeys();
void BindingChanged(const CommandClass* command, int key);
// Read the last prepared layout only. Returns -1 for decoration or stale slots.
int HoveredSpecial(int x, int y, int* anchorX = nullptr, int* anchorY = nullptr);
void CancelInput();
void Draw();
bool BlocksBattleTip(int x,int y) noexcept;
bool Hit(int x, int y);
bool Mouse(int x, int y, int button, bool down);
void Reset();
void Changed();
// Synchronize the native strip filter with the last capacity-limited layout.
bool SyncRouting();
bool Routed(int index);

// Native command and shared artwork accessors in sidebar.cpp.
void Activate(int spc);
const ShapeSet* Effect(bool clock);
}
