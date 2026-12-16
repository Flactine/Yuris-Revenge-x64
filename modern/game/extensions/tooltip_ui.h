// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
class TechnoTypeClass;

namespace GameExtensions::Tips {
bool Available();
bool Begin(const YR_SidebarConfigV2& cfg);
void Apply(const YR_SidebarConfigV2& cfg, const char* name);
void Clear();
bool Draw(bool sidebar, int id);
bool Cameo(int slot, const TechnoTypeClass*& type, int& special);
}
