// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/phobos_ai.h"
#include "game/map_unit_rows.h"
#include "logic.h"
#include "script.h"
#include "taskforc.h"
#include "aitrig.h"
#include "cell.h"
#include "map.h"
#include "_map.h"
#include "zone.hh"

int __fastcall Find_Compatible_Passability_Row(int, int);
namespace YR::Tests {
struct AIReachability {
    static void Run(void (*check)(bool, const char *))
    {
        HouseTypeClass country("PHOBOSENEMY");
        HouseClass owner(&country), farEnemy(&country), nearEnemy(&country), equal(&country);
        {
            UnitTypeClass type("PHOBOSSCAN");
            struct Probe final : UnitClass {
                mutable int requests = 0;
                int Threat_Range(int) const override { ++requests; return 1; }
                ~Probe() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
            } probe;
            probe.Class = &type;
            probe.House = &owner;
            probe.IsScanLimited = true;
            const Coord position(1024, 1024, 0);
            const int before = TargetScan;
            auto *found = probe.Greatest_Threat(THREAT_RANGE, position, false);
            check(!found && !probe.requests && TargetScan == before + 1 && !probe.IsScanLimited,
                "O04 unarmed vehicle skips range work and consumes its scan limit");
            probe.requests = 0;
            probe.Greatest_Threat(ThreatType(THREAT_RANGE | THREAT_VEHICLES), position, false);
            check(probe.requests == 1, "O04 explicit targeting requests still run");
            WeaponTypeClass repair("SCANSUPPORT");
            repair.Attack = -20;
            type.Weapons[1].Weapon = &repair;
            probe.requests = 0;
            probe.Greatest_Threat(THREAT_RANGE, position, false);
            check(probe.requests == 1, "O04 secondary-only repair weapon retains target search");
            type.Weapons[1].Weapon = nullptr;
            probe.requests = 0;
            type.OpenTopped = true;
            probe.Greatest_Threat(THREAT_RANGE, position, false);
            check(probe.requests == 1, "O04 open-topped carrier keeps its target query");
            type.OpenTopped = false;
            type.TurretCount = 2;
            probe.CurrentWeaponNumber = 0;
            check(!probe.Greatest_Threat(THREAT_RANGE, position, false),
                "O04 empty active turret has no threats");
        }
        {
            BuildingTypeClass depot("PHOBOSREPAIR");
            depot.Cost = 101;
            const bool separate = Rule->IsSeparate;
            Rule->IsSeparate = false;
            AircraftTypeClass plane("PHOBOSPAD");
            plane.Cost = 20;
            Rule->PadAircraft.Add(&plane);
            check(depot.Raw_Cost() == 101, "D306 single pad type cannot supply a pair price");
            Rule->PadAircraft.Add(&plane);
            check(depot.Raw_Cost() == 101, "D306 missing dock keeps normal base cost");
            plane.Dock.Add(&depot);
            check(depot.Raw_Cost() == 81, "D306 valid pad pair retains original adjustment");
            Rule->PadAircraft.Clear();
            Rule->IsSeparate = separate;
            const int step = Rule->RepairStep;
            const double percent = Rule->RepairPercent;
            Rule->RepairStep = 5;
            Rule->RepairPercent = 0.5;
            depot.MaxStrength = 4;
            check(depot.Repair_Cost() == 50, "D306 under one repair step costs one installment");
            depot.MaxStrength = 14;
            check(depot.Repair_Cost() == 25, "D306 valid repair cost keeps both integer truncations");
            Rule->RepairStep = 0;
            check(depot.Repair_Cost() == 50, "D306 invalid zero repair step cannot divide by zero");
            depot.Cost = 0;
            check(depot.Repair_Cost() == 1, "D306 zero price retains minimum charge");
            Rule->RepairStep = step;
            Rule->RepairPercent = percent;
        }
        {
            LogicClass layer;
            struct Runner final : UnitClass {
                LogicClass *layer = nullptr;
                Runner *first = nullptr, *second = nullptr, *append = nullptr;
                int calls = 0;
                void AI() override {
                    if (++calls > 1) return;
                    if (first) layer->Remove(first);
                    if (second) layer->Remove(second);
                    if (append) layer->Submit(append);
                }
            } a, b, c, d, e;
            a.layer = b.layer = c.layer = d.layer = e.layer = &layer;
            layer.Submit(&a);
            layer.Submit(&b);
            layer.Submit(&c);
            layer.Submit(&d);
            b.first = &a;
            b.second = &b;
            c.first = &d;
            c.append = &e;
            e.first = e.append = &e;
            layer.Update_Objects();
            check(a.calls == 1 && b.calls == 1 && c.calls == 1 && !d.calls && e.calls == 1,
                "D279 removing previous, current and future objects keeps the next live update");
            check(layer.Count() == 2 && layer[0] == &c && layer[1] == &e,
                "D279 same-frame additions run once and self-resubmission waits");
            layer.Update_Objects();
            check(c.calls == 2 && e.calls == 2, "D279 the next frame restarts at the first object");
            layer.Remove(&c);
            layer.Remove(&e);
        }
        {
            UnitClass engine, passenger, car, missing, invalid, cycle;
            std::vector<YR::MapUnitRow> rows{{&engine, 2}, {}, {&car}, {&missing, 1},
                {&invalid, 6}, {&cycle, 5}};
            YR::MapUnitRow::Link(rows);
            check(engine.FollowingMe == &car && car.IsFollowing && !car.FollowingMe &&
                !passenger.IsFollowing && !passenger.FollowingMe,
                "D163 failed map rows retain indices and generated passengers take no slot");
            check(!missing.FollowingMe && !invalid.FollowingMe && !cycle.FollowingMe,
                "D163 missing, out-of-range and circular follower references are rejected");
        }
        {
            struct CargoProbe final : UnitClass {
                TechnoClass *credit = nullptr;
                int deaths = 0;
                bool Limbo() override { return true; }
                void RegisterDestruction(TechnoClass *killer) override { credit = killer; }
                void Delete_Me() override { ++deaths; }
            } source, carrier, nested, passenger;
            carrier.Cargo.Attach(&nested);
            nested.Cargo.Attach(&passenger);
            carrier.Kill_Cargo(&source);
            check(nested.credit == &source && passenger.credit == &source &&
                passenger.deaths == 1 && nested.deaths == 1,
                "D77 nested cargo keeps the original destruction credit");
            carrier.Cargo.Attach(&nested);
            nested.Cargo.Attach(&passenger);
            carrier.Kill_Cargo(nullptr);
            check(!nested.credit && !passenger.credit && passenger.deaths == 2,
                "D77 source-free destruction cannot award credit to a transport");
        }
        const auto arrayLength = Map.Array.Length();
        const Cell coords[] = {Cell(10,10), Cell(30,30), Cell(12,12), Cell(12,12)};
        CellClass cells[3];
        CellClass *saved[3];
        const int slots[] = {10+10*MAP_CELL_H, 30+30*MAP_CELL_H, 12+12*MAP_CELL_H};
        Map.Array.Resize(MAX(arrayLength, slots[1]+1));
        for (int i=0;i<3;++i) {
            saved[i] = slots[i] < arrayLength ? Map.Array[slots[i]] : nullptr;
            cells[i].CellID = coords[i];
            Map.Array[slots[i]] = &cells[i];
        }
        owner.BaseCenter=coords[0];farEnemy.BaseCenter=coords[1];
        nearEnemy.BaseCenter=equal.BaseCenter=coords[2];
        owner.Allies=1u<<owner.HeapID;
        check(YR::AI::Closest_Enemy(owner)==&nearEnemy,
            "Phobos A01 actual candidate centers prefer the nearer enemy and registration-order ties");
        owner.Allies |= 1u << nearEnemy.HeapID;
        check(YR::AI::Closest_Enemy(owner)==&equal,
            "Phobos A01 an allied nearest house cannot consume enemy selection");
        equal.IsDefeated=true;
        check(YR::AI::Closest_Enemy(owner)==&farEnemy,
            "Phobos A01 defeated candidates are skipped");
        farEnemy.BaseCenter=farEnemy.BaseSpawnCell=CELL_NONE;
        check(!YR::AI::Closest_Enemy(owner),
            "Phobos A01 enemy without a base center is not a candidate");
        nearEnemy.IsDefeated=equal.IsDefeated=true;
        farEnemy.BaseCenter=coords[1];
        std::swap(owner.BaseCenter,farEnemy.BaseCenter);
        check(YR::AI::Closest_Enemy(owner)==&farEnemy,
            "Phobos A01 swapping base positions keeps the remaining valid opponent selectable");
        {
            // Keep the real building admission rules, bypass only locomotion and order dispatch.
            struct Site final : BuildingClass {
                using BuildingClass::BuildingClass;
                Coord Center_Coord() const override { return PositionCoord; }
                int people = 0;
                int GetOccupantCount() const override { return people; }
                CellClass *Get_Cell_Ptr() const override { return nullptr; }
            };
            struct Recruit final : InfantryClass {
                Recruit() : InfantryClass(nullptr, nullptr) {}
                ~Recruit() override { NavCom = TarCom = nullptr; Class = nullptr; House = nullptr; }
                const ObjectClass *blocked = nullptr;
                int orders = 0;
                bool idle = false;
                Coord Center_Coord() const override { return PositionCoord; }
                void Assign_Destination(AbstractClass *dest, bool) override { NavCom = dest; }
                void QueueMission(MissionType mission, bool) override { if (mission == MISSION_CAPTURE) ++orders; }
                bool Enter_Idle_Mode(bool, bool) override { idle = true; return true; }
                bool Is_In_Same_Zone_As(ObjectClass const *site) const override { return blocked != site; }
            };
            auto local = Map.LocalRect, area = Map.PlayRect;
            Map.LocalRect = Map.PlayRect = Rect(0,0,16,16);
            InfantryTypeClass guard("A03GUARD");
            guard.Occupier = true;
            BuildingTypeClass type("A03FORT");
            type.MaxNumberOccupants = 1;
            type.MaxStrength = 100;
            type.CanBeOccupied = true;
            Site first(&type,&owner), second(&type,&owner);
            first.Position = Coord(coords[0]);
            second.Position = Coord(coords[2]);
            first.IsActive = second.IsActive = true;
            first.IsInLimbo = second.IsInLimbo = false;
            first.Strength = second.Strength = 100;
            first.CurrentMission = second.CurrentMission = MISSION_GUARD;
            Recruit guardUnit;
            guardUnit.Class = &guard;
            guardUnit.House = &owner;
            guardUnit.Position = first.PositionCoord;
            guardUnit.CurrentMission = MISSION_CAPTURE;
            guardUnit.NavCom = &first;
            guardUnit.ShouldGarrisonStructure = true;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &first && !guardUnit.orders, "Phobos A03 valid garrison order stays intact");
            first.people = 1;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &second && guardUnit.orders == 1, "Phobos A03 full garrison redirects before arrival");
            guardUnit.NavCom = &first;
            guardUnit.ShouldGarrisonStructure = false;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &first, "Phobos A03 manual capture does not seek another building");
            guardUnit.ShouldGarrisonStructure = true;
            guardUnit.TarCom = &first;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &first, "Phobos A03 explicit capture target is not replaced");
            guardUnit.TarCom = nullptr;
            first.people = 0;
            first.House = &farEnemy;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &second, "Phobos A03 newly hostile garrison redirects");
            first.House = &owner;
            guardUnit.blocked = &first;
            check(guardUnit.GarrisonStructure() && guardUnit.NavCom == &second,
                "Phobos A03 nearest disconnected garrison is skipped");
            owner.Occupiables.Add(&first);
            owner.Occupiables.Add(&second);
            guardUnit.ShouldGarrisonStructure = false;
            guardUnit.ShouldEnterOccupiable = true;
            guardUnit.NavCom = &first;
            first.people = 1;
            guardUnit.Do_MISSION_CAPTURE();
            check(guardUnit.NavCom == &second && guardUnit.ShouldEnterOccupiable,
                "Phobos A03 bunker redirects within owned sites");
            guardUnit.NavCom = &second;
            first.people = 0;
            second.people = 1;
            guardUnit.Do_MISSION_CAPTURE();
            check(!guardUnit.NavCom && guardUnit.idle && !guardUnit.ShouldEnterOccupiable,
                "Phobos A03 no reachable bunker clears the destination and resumes idle");
            owner.Occupiables.Delete(&first);
            owner.Occupiables.Delete(&second);
            first.IsInLimbo = second.IsInLimbo = true;
            Map.LocalRect = local;
            Map.PlayRect = area;
        }
        for(int i=0;i<3;++i) Map.Array[slots[i]]=saved[i];
        Map.Array.Resize(arrayLength);

        ScriptTypeClass script("PHOBOSSCRIPT");
        TaskForceClass task("PHOBOSTASK");
        TeamTypeClass team("PHOBOSTEAM");
        UnitTypeClass transport("PHOBOSTRANSPORT"), passenger("PHOBOSPASSENGER");
        transport.Naval=true;
        transport.MaxPassengers=2;
        transport.MZone=MZONE_AMPHIBIOUS;
        passenger.MZone=MZONE_NORMAL;
        task.ClassCount=1;
        task.Members[0]=EnlistedMemberClass(1,&transport);
        team.TaskForce=&task;
        team.Script=&script;
        script.MissionCount=1;
        script.MissionList[0]=TeamMissionClass(TMISSION_GUARD,0);
        team.Process_Task_Force();
        check(!team.field_F0,
            "Phobos A02 a local guard script does not require a route to an enemy base");
        script.MissionList[0]=TeamMissionClass(TMISSION_DO,MISSION_GUARD);
        check(!YR::AI::Requires_Target_Reachability(&script),
            "Phobos A02 a guard mission assignment stays local");
        script.MissionList[0]=TeamMissionClass(TMISSION_DO,MISSION_ATTACK);
        check(YR::AI::Requires_Target_Reachability(&script),
            "Phobos A02 an attack mission assignment retains reachability checks");
        script.MissionList[0]=TeamMissionClass(TMISSION_LOOP,0);
        check(YR::AI::Requires_Target_Reachability(&script),
            "Phobos A02 jumps conservatively preserve the original route requirement");
        script.MissionList[0]=TeamMissionClass(static_cast<TeamMissionType>(999),0);
        check(YR::AI::Requires_Target_Reachability(&script),
            "Phobos A02 unknown actions preserve route checks");
        script.MissionList[0]=TeamMissionClass(TMISSION_ATTACK,0);
        team.Process_Task_Force();
        const auto emptyZone=team.field_EC;
        transport.InitialPayload.Types.Add(&passenger);
        team.Process_Task_Force();
        check(team.field_EC==Find_Compatible_Passability_Row(passenger.MZone,emptyZone) && team.field_F0,
            "Phobos A02 initial passengers contribute movement constraints at task force processing");
        transport.InitialPayload.Counts.Add(0);
        team.Process_Task_Force();
        check(team.field_EC==emptyZone,
            "Phobos A02 an explicit zero initial passenger count adds no movement constraint");

        AITriggerTypeClass trigger("PHOBOSREACH");
        const auto play=Map.PlayRect;
        auto *oldCells=Map.CellZones;
        const int oldCount=Map.CellZoneCount;
        unsigned short *oldZones[MZONE_COUNT];
        CellZoneStruct zoneCells[32];
        for(auto &cell:zoneCells) cell.ZoneID=0;
        zoneCells[10].ZoneID=1;zoneCells[20].ZoneID=2;
        unsigned short zones[MZONE_COUNT][3]{};
        for(int i=0;i<MZONE_COUNT;++i) {
            oldZones[i]=Map.Zones[i];Map.Zones[i]=zones[i];
            zones[i][1]=1;zones[i][2]=1;
        }
        Map.PlayRect=Rect(0,0,4,4);Map.CellZones=zoneCells;Map.CellZoneCount=32;
        owner.BaseCenter=Cell(1,1);farEnemy.BaseCenter=Cell(2,2);
        team.field_F0=true;team.field_F1=true;
        bool amphibious=true;
        for(auto zone:{MZONE_AMPHIBIOUS,MZONE_AMPHIBIOUS_CRUSHER,MZONE_AMPHIBIOUS_DESTROYER,MZONE_FLYER}) {
            team.field_EC=zone;
            amphibious &= trigger.FUN_0041FEE0(&team,&owner,&farEnemy);
        }
        check(amphibious,
            "Phobos A02 connected amphibious and flying transport teams bypass the sea-transfer branch");
        team.field_EC=MZONE_NORMAL;
        check(!trigger.FUN_0041FEE0(&team,&owner,&farEnemy),
            "Phobos A02 ordinary naval transport gating retains its same-land-zone behavior");
        zones[MZONE_NORMAL][2]=2;
        check(trigger.FUN_0041FEE0(&team,&owner,&farEnemy),
            "Phobos A02 separated land zones can use a connected amphibious transport route");
        zones[MZONE_AMPHIBIOUS][2]=2;
        check(!trigger.FUN_0041FEE0(&team,&owner,&farEnemy),
            "Phobos A02 disconnected transport routes remain rejected");
        Map.PlayRect=play;Map.CellZones=oldCells;Map.CellZoneCount=oldCount;
        for(int i=0;i<MZONE_COUNT;++i) Map.Zones[i]=oldZones[i];
    }
};
}
