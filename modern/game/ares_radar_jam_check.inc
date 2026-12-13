// SPDX-License-Identifier: GPL-3.0-or-later
#include "ares_radar_jam.h"

namespace YR::Tests::RadarJam {
void Run(void (*check)(bool, const char *))
{
    using namespace AresRadarJam;
    HouseTypeClass country("RJHOUSE");
    HouseClass owner(&country), enemy(&country);
    UnitTypeClass type("RJMOBILE");
    BuildingTypeClass radar("RJSITE"), sat("RJSAT"), plain("RJPLAIN");
    radar.IsRadar = sat.SpySat = true;
    radar.MaxStrength = sat.MaxStrength = plain.MaxStrength = 100;
    CCINIClass rules, overlay;
    rules.Put_Int(type.Name(), "RadarJamRadius", 5);
    overlay.Put_String(type.Name(), "Name", "Radar jammer");
    check(!type.RadarJamRadius && type.TechnoTypeClass::Read_INI(rules) &&
        type.TechnoTypeClass::Read_INI(overlay) && type.RadarJamRadius == 5,
        "RadarJamRadius defaults off and survives a partial map overlay");
    BuildingClass tower(&radar, &enemy), uplink(&sat, &enemy), backup(&radar, &enemy),
        home(&radar, &owner), factory(&plain, &enemy);
    struct Mobile final : UnitClass {
        Mobile(UnitTypeClass &type, HouseClass &owner) {
            Class = &type; House = &owner; IsActive = true; IsInLimbo = false;
            Strength = 100; Position = Coord(1000, 1000, 0);
        }
        ~Mobile() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } first(type, owner), second(type, owner);
    Clear();
    tower.Position = home.Position = factory.Position = Coord(1000 + 3*256, 1000 + 4*256, 0);
    uplink.Position = Coord(1100, 1000, 0);
    backup.Position = Coord(1000 + 5*256 + 1, 1000, 0);
    for (auto *site : {&tower, &uplink, &backup, &home, &factory}) {
        site->IsActive = site->IsDown = site->IsOn = site->IsPoweredOn = true;
        site->IsInLimbo = false;
        site->Strength = 100;
        Synchronize(*site);
    }
    enemy.RecalcRadar = false;
    Synchronize(first);
    check(enemy.RecalcRadar && Jammed(&tower) && Jammed(&uplink) && !Jammed(&backup) &&
        !Jammed(&home) && !Jammed(&factory) && tower.IsOn && tower.IsPoweredOn,
        "jamming includes the exact boundary, excludes friendly and distant sites and leaves power on");
    enemy.RecalcRadar = false;
    Synchronize(first);
    Synchronize(second);
    Remove(&first);
    check(Jammed(&tower) && !enemy.RecalcRadar, "overlapping emitters avoid redundant radar refreshes");
    second.Position.Z = 1;
    Synchronize(second);
    check(!Jammed(&tower) && Jammed(&uplink) && enemy.RecalcRadar, "3D motion releases only out-of-range radars");
    second.Position.Z = 0;
    Synchronize(second);
    tower.House = &owner;
    Synchronize(tower);
    check(!Jammed(&tower) && Jammed(&uplink), "capturing a radar rechecks hostility");
    tower.House = &enemy;
    Synchronize(tower);
    second.Deactivated = true;
    Synchronize(second);
    check(!Jammed(&tower) && !Jammed(&uplink), "deactivated emitter releases all receivers");
    second.Deactivated = false;
    second.EMPLockRemaining = 1;
    Synchronize(second);
    check(!Jammed(&tower), "EMP prevents reactivation of a jammer");
    second.EMPLockRemaining = 0;
    Rebuild();
    Rebuild();
    first.IsInLimbo = true;
    Synchronize(first);
    check(Jammed(&tower), "rebuilding post-load coverage retains the second emitter");
    second.Position.X = 90000;
    Synchronize(second);
    check(!Jammed(&tower) && !Jammed(&uplink), "teleport releases old coverage without duplicate registrations");
    rules.Put_Int(type.Name(), "RadarJamRadius", INT_MAX);
    type.TechnoTypeClass::Read_INI(rules);
    Synchronize(second);
    check(Jammed(&tower), "large jammer radii do not overflow or allocate a coverage map");
    const auto sessionType = Session.Type;
    Session.Type = GAME_NORMAL;
    ++ScenarioInit;
    owner.Make_Ally(&enemy, false);
    --ScenarioInit;
    Session.Type = sessionType;
    Synchronize(second);
    check(!Jammed(&uplink), "a new alliance invalidates even stationary jammer coverage");
    second.House = &enemy;
    Synchronize(second);
    check(Jammed(&home), "ownership transfer updates coverage for both owners");
    Forget(&enemy);
    check(!Jammed(&home), "removing the jammer owner releases coverage");
    Forget(&owner);
    rules.Put_Int(type.Name(), "RadarJamRadius", -4);
    type.TechnoTypeClass::Read_INI(rules);
    check(!type.RadarJamRadius, "negative RadarJamRadius disables jamming");
    Clear();
    for (auto *site : {&tower, &uplink, &backup, &home, &factory}) {
        site->IsDown = false;
        site->IsInLimbo = true;
    }
}
}
