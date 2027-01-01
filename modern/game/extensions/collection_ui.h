// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_collections.h"
class TechnoTypeClass;

namespace GameExtensions::Collections {
bool Available();
bool Configure(const YR_SidebarConfigV2*);
void Bind(const TechnoTypeClass&);
void Draw();
void Cancel();
void ClearTab(int tab);
bool Escape();
bool Hit(int x,int y);
bool Press(int x,int y,bool right,bool shift);
bool Tip(const TechnoTypeClass*& type,int& left,int& right);
}
