// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class SuperWeaponTypeClass;
class HouseClass;
class AircraftClass;
class AbstractClass;
class Cell;
class EventClass;
struct YR_SidebarConfigV2;
struct YR_AirRouteV1;
namespace GameExtensions::Heading {
bool Begin();
void BindRoute(const SuperWeaponTypeClass&,const YR_AirRouteV1&);
const YR_AirRouteV1* RouteOptions(int typeIndex);
void ConfigureFormation(const YR_SidebarConfigV2&);
bool BeginFormation(const Cell&,int x,int y);
bool EndFormation(const Cell&,int x,int y);
void FormationSelectionChanged();
bool Forming();
void IssueFormation();
void SupersedeFormation();
void Cancel();
void Press(const Cell& cell,int action);
void Release();
double GuideScale(const char* text);
void Guide(int x,int y);
void Type(const YR_SidebarConfigV2&,const SuperWeaponTypeClass&);
bool Aim(EventClass&);
void Dispatch(HouseClass&,const EventClass&);
bool Route(AircraftClass&,int lane,int count,Cell& entry,AbstractClass*& target);
}
