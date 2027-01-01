// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct YR_SidebarConfigV2;
class TechnoTypeClass;
class TechnoClass;
namespace GameExtensions::SelectedDisplay {
bool Experience(TechnoClass& unit,int& current,int& maximum);
void Draw();
bool BlocksBattleTip(int x,int y) noexcept;
void UniqueRestoring(const TechnoClass&,unsigned long long) noexcept;
void UniqueConverted(const TechnoClass&) noexcept;
void UniqueClear();
void UniqueBind(const YR_SidebarConfigV2&,const TechnoTypeClass&);
void UniqueDraw(unsigned slot);
void Changed();
const TechnoTypeClass* HoveredType(int x, int y);
void Reset();
void CancelInput();
bool Input(int x, int y, int action, bool shift, bool ctrl);
}
