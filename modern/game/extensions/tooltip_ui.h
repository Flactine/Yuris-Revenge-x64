// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
class TechnoTypeClass;
class Surface;

namespace GameExtensions::Tips {
bool Available();
int TimerRate();
bool Begin(const YR_SidebarConfigV2& cfg);
void Apply(const YR_SidebarConfigV2& cfg, const char* name);
void Clear();
bool Draw(bool sidebar, int id);
bool DrawNative(Surface&, int x, int y, int width, int height, const wchar_t* text);
void FinishFrame(bool showing);
bool Cameo(int slot, const TechnoTypeClass*& type, int& special);
}
