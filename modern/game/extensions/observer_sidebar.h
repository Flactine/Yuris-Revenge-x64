// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct YR_SidebarConfigV2;
class TechnoClass;
class TechnoTypeClass;
class HouseClass;

namespace GameExtensions::ObserverCards {
bool RosterObserver();
bool Configure(const YR_SidebarConfigV2* config);
bool ReadGroupAlias(const YR_SidebarConfigV2&,const char* section,char (&value)[128]);
void Type(const YR_SidebarConfigV2& config, const TechnoTypeClass& type);
void Placed(const HouseClass& owner, const TechnoClass& object);
void Removed(const TechnoClass& object);
bool Hit(int x,int y);
const wchar_t* Tip(int x,int y);
bool Wheel(int x,int y,bool up);
bool Mouse(int x,int y,bool left);
bool Draw();
void Hide();
}
