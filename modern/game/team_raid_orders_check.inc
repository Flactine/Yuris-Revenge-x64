// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_raid_orders.h"
#include "ground.hh"
#include "taskforc.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "team.h"
#include "unit.h"
#include "unittype.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "builtype.h"

static void CheckTeamRaidOrders(HouseClass& player)
{
    namespace Raid = GameExtensions::TeamRaidOrders;
    struct Truck final : UnitClass {
        int orders{}, paths{};
        bool flying{};
        bool In_Air() const override { return flying; }
        void Assign_Destination(AbstractClass* dest, bool) override { NavCom=dest; ++paths; }
        void QueueMission(MissionType mission, bool) override { MissionQueue=mission; ++orders; }
    };
    struct Engineer final : InfantryClass {
        // The off-map fixture has no locomotor for InfantryClass::Limbo.
        bool Limbo() override { return FootClass::Limbo(); }
        int orders{}, paths{};
        void Assign_Destination(AbstractClass* dest, bool) override { NavCom=dest; ++paths; }
        void Assign_Target(AbstractClass* dest) override { TarCom=dest; }
        void QueueMission(MissionType mission, bool) override { MissionQueue=mission; ++orders; }
    };

    const Rect play=Map.PlayRect, local=Map.LocalRect;
    auto* oldCells=Map.CellZones;
    auto* oldZone=Map.Zones[MZONE_NORMAL];
    const int oldCount=Map.CellZoneCount;
    const auto cost=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
    Map.PlayRect=Map.LocalRect=Rect(0,0,12,12);
    CellZoneStruct zoneData[400];
    unsigned short zones[]{0,1,2};
    Map.CellZoneCount=400;
    Map.CellZones=zoneData;
    Map.Zones[MZONE_NORMAL]=zones;
    // A sparse map with a carrier at 3,11 and a blocked site at 12,11.
    const int length=Map.Array.Length();
    const int last=15+14*MAP_CELL_H;
    if (length<=last) Map.Array.Resize(last+1);
    CellClass cells[51];
    CellClass* saved[51]{};
    for (int i=0; i<51; ++i) {
        auto& tile=cells[i];
        tile.CellID=i<49 ? Cell(9+i%7,8+i/7) : Cell(i==49 ? 3 : 7,11);
        const int index=tile.CellID.X+tile.CellID.Y*MAP_CELL_H;
        if (index<length) saved[i]=Map.Array[index];
        Map.Array[index]=&tile;
        zoneData[Map.Get_Cell_Zone_Index(tile.CellID)].ZoneID=1;
        tile.Land=LAND_CLEAR;
        tile.Overlay=OVERLAY_NONE;
        tile.Flag.Composite=0;
        tile.Flag.Occupy.Building=i==24;
    }
    auto& center=cells[24];
    auto& closest=cells[21];
    UnitTypeClass hull("P5RDCAR");
    InfantryTypeClass soldier("P5RDENG");
    BuildingTypeClass factory("P5RDSITE");
    hull.MZone=MZONE_NORMAL;
    hull.Speed=SPEED_TRACK;
    hull.MaxPassengers=1;
    soldier.IsEngineer=true;
    BuildingClass site;
    site.Class=&factory;
    site.ObjectClass::Set_Coord(Coord(center.CellID));
    Truck truck;
    truck.Class=&hull;
    truck.House=&player;
    truck.IsActive=truck.IsDown=truck.IsInitiated=true;
    truck.IsInLimbo=truck.IsSinking=truck.IsInTransport=truck.Absorbed=false;
    truck.CurrentMission=MISSION_GUARD;
    truck.MissionQueue=MISSION_NONE;
    truck.Strength=100;
    truck.ObjectClass::Set_Coord(Coord(cells[49].CellID));
    Engineer passenger;
    passenger.Class=&soldier;
    passenger.House=&player;
    passenger.IsActive=passenger.IsInitiated=true;
    passenger.IsInLimbo=passenger.IsInTransport=true;
    passenger.IsSinking=passenger.Absorbed=passenger.IsDown=false;
    passenger.Strength=100;
    passenger.CurrentMission=MISSION_GUARD;
    passenger.MissionQueue=MISSION_NONE;
    TeamClass team(nullptr,&player);
    team.Member=&truck;
    truck.Member=&passenger;
    Verify(!Raid::Leader(team,false) && !Raid::Leader(team,true),"raid requires cargo or a dismounted engineer");
    truck.Cargo.Attach(&passenger);
    Verify(Raid::Leader(team,false)==&truck && !Raid::Leader(team,true),"raid uses laden transport for approach only");
    zoneData[Map.Get_Cell_Zone_Index(center.CellID)].ZoneID=2;
    Verify(!Raid::Reachable(truck,site),"raid land carrier rejects disconnected zone");
    truck.flying=true;
    Verify(Raid::Reachable(truck,site),"raid airborne transport can cross zones");
    truck.flying=false;
    zoneData[Map.Get_Cell_Zone_Index(center.CellID)].ZoneID=1;
    Verify(Raid::Reachable(truck,site) && !Raid::Approach(team,site,5) &&
        truck.NavCom==&closest && truck.MissionQueue==MISSION_MOVE,"raid routes to nearest reachable neighbor");
    Verify(!Raid::Approach(team,site,5) && truck.orders==1 && truck.paths==1,
        "raid keeps valid move without path restart");
    closest.Flag.Occupy.Building=true;
    Verify(!Raid::Approach(team,site,5) && truck.NavCom==&cells[14] && truck.paths==2 && truck.orders==1,
        "S9 raid replans to first equal-distance endpoint without duplicating move");
    Raid::Stop(team,&site,false);
    Verify(!truck.NavCom && truck.MissionQueue==MISSION_GUARD,"raid timeout clears matching move");
    truck.NavCom=&cells[49];
    truck.MissionQueue=MISSION_MOVE;
    Raid::Stop(team,&site,false);
    Verify(truck.NavCom==&cells[49],"raid timeout leaves unrelated movement intact");
    truck.ObjectClass::Set_Coord(Coord(center.CellID));
    truck.flying=true;
    Verify(!Raid::Approach(team,site,5) && truck.NavCom && truck.NavCom!=&center,
        "raid waits for airborne carrier to clear building before 8,2");
    truck.ObjectClass::Set_Coord(Coord(cells[50].CellID));
    Verify(Raid::Approach(team,site,5),"raid approach completes at radius boundary");
    truck.Cargo.Detach_Object();
    passenger.IsInLimbo=passenger.IsInTransport=false;
    passenger.IsDown=true;
    passenger.ObjectClass::Set_Coord(Coord(Cell(25,11)));
    Verify(Raid::Leader(team,true)==&passenger && Raid::Capture(team,site,12) && !passenger.orders,
        "raid ignores distant engineer");
    passenger.ObjectClass::Set_Coord(Coord(Cell(24,11)));
    Verify(!Raid::Capture(team,site,12) && passenger.NavCom==&site && passenger.TarCom==&site &&
        passenger.MissionQueue==MISSION_CAPTURE,"raid issues capture with both native references");
    Verify(!Raid::Capture(team,site,12) && passenger.orders==1 && passenger.paths==1,
        "raid stable capture avoids restarting mission");
    Raid::Stop(team,&site,true);
    Verify(!passenger.NavCom && !passenger.TarCom && passenger.MissionQueue==MISSION_GUARD,
        "raid releases invalid capture");
    passenger.House=nullptr;
    Verify(!Raid::Leader(team,true) && Raid::Capture(team,site,12),"raid skips engineer no longer owned");
#include "team_raid_check.inc"
    team.Member=truck.Member=nullptr;
    truck.NavCom=nullptr;
    truck.House=nullptr;
    truck.IsDown=passenger.IsDown=false;
    truck.IsInLimbo=passenger.IsInLimbo=true;
    truck.Class=nullptr;
    passenger.Class=nullptr;
    site.Class=nullptr;
    for (int i=0; i<51; ++i) {
        const auto pos=cells[i].CellID;
        Map.Array[pos.X+pos.Y*MAP_CELL_H]=saved[i];
    }
    if (length<=last) Map.Array.Resize(length);
    Map.CellZones=oldCells;
    Map.CellZoneCount=oldCount;
    Map.Zones[MZONE_NORMAL]=oldZone;
    Map.PlayRect=play;
    Map.LocalRect=local;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=cost;
}
