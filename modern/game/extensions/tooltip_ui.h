// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
class TechnoTypeClass;
class AbstractTypeClass;
class TechnoClass;
class Surface;

namespace GameExtensions::Tips {
bool Available();
int TimerRate();
bool Begin(const YR_SidebarConfigV2& cfg);
void Apply(const YR_SidebarConfigV2& cfg, const AbstractTypeClass& type);
// Game thread. Result is borrowed until the next object tooltip query.
const wchar_t* CargoText(const TechnoClass&,const wchar_t* name,int* displayed=nullptr) noexcept;
void Clear();
bool Draw(bool sidebar, int id);
bool DrawNative(Surface&, int x, int y, int width, int height, const wchar_t* text);
void FinishFrame(bool showing);
bool Cameo(int slot, const TechnoTypeClass*& type, int& special);
}
