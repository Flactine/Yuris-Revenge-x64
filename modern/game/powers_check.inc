// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "combat.h"
static void PowersChecks(RulesClass &rules)
{
    SuperWeaponTypeClass battery("PCBAT"), pulse("PCEMP"), sphere("PCSPH"), warp("PCWARP");
    SuperWeaponTypeClass storm("PCSTORM"), dom("PCDOM"), nuke("PCNUKE"), hunter("PCHUNT");
    SuperWeaponTypeClass backup("PCBACK");
    BuildingTypeClass pad("PCPAD");
    CCINIClass ini;
    ini.Put_String(battery.Name(), "Type", "Battery");
    ini.Put_String(battery.Name(), "Battery.Power", "190");
    ini.Put_String(battery.Name(), "Battery.KeepOnline", pad.Name());
    ini.Put_String(battery.Name(), "Battery.Overpower", pad.Name());
    ini.Put_String(pulse.Name(), "Type", "EMPulse");
    ini.Put_String(pulse.Name(), "EMPulse.Cannons", pad.Name());
    ini.Put_String(pulse.Name(), "EMPulse.TargetSelf", "yes");
    ini.Put_String(pulse.Name(), "EMPulse.PulseDelay", "0");
    ini.Put_String(warp.Name(), "Type", "ChronoWarp");
    ini.Put_String(sphere.Name(), "Type", "ChronoSphere");
    ini.Put_String(sphere.Name(), "SW.PostDependent", warp.Name());
    ini.Put_String(sphere.Name(), "Chronosphere.KillCargo", "yes");
    ini.Put_String(storm.Name(), "Type", "LightningStorm");
    ini.Put_String(storm.Name(), "Lightning.RadarOutageAffects", "allies,owner");
    ini.Put_String(storm.Name(), "Lightning.ScatterCount", "5");
    ini.Put_String(storm.Name(), "Lightning.Clouds", "none");
    ini.Put_String(dom.Name(), "Type", "PsychicDominator");
    ini.Put_String(dom.Name(), "Dominator.Capture", "no");
    ini.Put_String(dom.Name(), "Dominator.FirstAnimHeight", "933");
    ini.Put_String(nuke.Name(), "Type", "MultiMissile");
    ini.Put_String(nuke.Name(), "Nuke.SiloLaunch", "no");
    ini.Put_String(hunter.Name(), "Type", "HunterSeeker");
    ini.Put_String(hunter.Name(), "HunterSeeker.RandomOnly", "yes");
    ini.Put_String(hunter.Name(), "HunterSeeker.Buildings", pad.Name());
    Check(battery.Read_INI(ini) && battery.Type == SUPER_BATTERY && battery.UseChargeDrain &&
        battery.Powers.Online.Contains(pad.HeapID), "battery charge mode and online list");
    Check(pulse.Read_INI(ini) && pulse.Type == SUPER_EMPULSE && pulse.Powers.Self &&
        !pulse.Powers.Delay && pulse.Powers.Cannons.Contains(pad.HeapID), "EMP self targeting and delay override");
    Check(warp.Read_INI(ini) && sphere.Read_INI(ini) && sphere.Powers.Warp == warp.HeapID &&
        sphere.Powers.KillCargo, "chronosphere post-click association and cargo option");
    Check(storm.Read_INI(ini) && storm.Powers.OutageHouse == 3 && storm.Powers.ScatterCount == 5 &&
        (storm.Powers.CustomLists & 2) && !storm.Powers.Clouds.Count(), "storm owner filters and explicit empty cloud list");
    Check(dom.Read_INI(ini) && !dom.Powers.Capture && dom.Powers.FirstHeight == 933 &&
        nuke.Read_INI(ini) && !nuke.Powers.Silo && hunter.Read_INI(ini) && hunter.Powers.RandomOnly &&
        hunter.Powers.Launchers.Contains(pad.HeapID), "dominator, missile and seeker options");
    Check(sphere.SW.AffectsTarget == 24 && dom.SW.AffectsTarget == 24 && hunter.SW.AffectsHouse == 4,
        "default capture and shift exclude buildings, seekers exclude allies");
    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    AresPowers::Config copy;
    bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(battery.Powers.Save(stream)) && SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(copy.Load(stream));
    if (stream) stream->Release();
    Check(loaded && copy.Online.Contains(pad.HeapID) && copy.Overpower.Contains(pad.HeapID),
        "battery building masks round trip through IStream");
    copy.Detach(&pad);
    Check(!copy.Online.Contains(pad.HeapID) && !copy.Overpower.Contains(pad.HeapID),
        "deleting a building type removes its battery associations");
    ini.Put_String(backup.Name(), "Type", "Battery");
    ini.Put_Int(backup.Name(), "Battery.Power", 90);
    ini.Put_String(backup.Name(), "Battery.KeepOnline", pad.Name());
    backup.Read_INI(ini);
    HouseTypeClass country("PCTEST");
    HouseClass owner(&country);
    {
        struct Station final : BuildingClass {
            using BuildingClass::BuildingClass;
            CellClass cell;
            CellClass *Get_Cell_Ptr() const override { return const_cast<CellClass *>(&cell); }
            LightConvertClass *GetRemapColour() const override { return nullptr; }
        };
        BuildingTypeClass station("SWART");
        station.MaxStrength = 100;
        station.ChargedAnimTime = 1;
        Station b(&station, &owner);
        b.IsActive = true;
        b.Strength = 100;
        b.CurrentMission = MISSION_GUARD;
        station.SuperWeapon = dom.HeapID;
        auto &primary = *owner.SuperWeapon[dom.HeapID];
        auto &duplicate = *owner.SuperWeapon[backup.HeapID];
        const auto oldType = backup.Type;
        // A separate entry with a zero timer happens to have the matching behavior ID.
        const auto oldPrimaryType = dom.Type;
        dom.Type = backup.Type = dom.HeapID;
        auto tick = [&](BAnimType slot) {
            b.Anims[slot] = new AnimClass;
            b.Animation_AI();
            const bool retained = b.Anim_Active(slot);
            b.End_Anim(slot);
            return retained;
        };
        Check(tick(BANIM_SUPER_ONE), "super art stays idle before the first grant");
        primary.IsPresent = true;
        primary.Control = 9000;
        Check(tick(BANIM_SUPER_ONE), "super art ignores an ungranted duplicate behavior with a zero timer");
        primary.Control = 901;
        Check(tick(BANIM_SUPER_ONE), "super art stays idle above the configured threshold");
        primary.Control = 900;
        Check(!tick(BANIM_SUPER_ONE), "super art opens at the configured minute");
        primary.Control = 0;
        primary.IsReady = true;
        duplicate.IsPresent = true;
        duplicate.Control = 9000;
        Check(tick(BANIM_SUPER_THREE), "super art ignores another entry recharging while ready");
        primary.IsReady = false;
        primary.Control = 9000;
        duplicate.Control = 0;
        Check(!tick(BANIM_SUPER_THREE), "super art closes after use despite an unrelated zero timer");
        b.CurrentMission = MISSION_DECONSTRUCTION;
        Check(tick(BANIM_SUPER_THREE), "super art does not restart during sale");
        station.SuperWeapon = SUPER_NONE;
        dom.Type = oldPrimaryType;
        backup.Type = oldType;
        duplicate.IsPresent = primary.IsPresent = false;
        primary.Control = 0;
    }
    {
        struct Emitter final : BuildingClass {
            using BuildingClass::BuildingClass;
            Coord Fire_Coord(int, Point3D) const override { return Coord(1300, 1700, 480); }
            Coord Turret_Coord(int) const override { return Coord(1300, 1300, 0); }
        };
        BulletTypeClass shell("PCSHOT");
        WeaponTypeClass gun("PCGUN");
        gun.Bullet = &shell;
        gun.IsLobber = true;
        pad.Weapons[0].Weapon = &gun;
        pad.IsEMPulseCannon = true;
        Emitter cannon(&pad, &owner);
        const auto savedGravity = rules.Gravity;
        rules.Gravity = 6;
        const int slot = 8 + 8 * MAP_CELL_H;
        const int length = Map.Array.Length();
        CellClass cell;
        cell.CellID = Cell(8, 8);
        auto saved = slot < length ? Map.Array[slot] : nullptr;
        Map.Array.Resize(MAX(length, slot + 1));
        Map.Array[slot] = &cell;
        auto expectedPitch = [&](bool floater) {
            shell.IsFloater = floater;
            const auto delta = cell.Center_Coord() - cannon.Fire_Coord(0, Coord(0,0,0));
            double gravity = floater ? 3.0 : 6.0;
            DirType pitch;
            return Calculate_Projectile_Pitch(true, Calculate_Projectile_Speed(delta.Length(), gravity),
                Point2D(delta).Length(), delta.Z, gravity, pitch) && cannon.Barrel_Pitch(&cell) == pitch;
        };
        Check(expectedPitch(false), "B04 EMPulse aims from actual FLH instead of turret base");
        Check(expectedPitch(true), "B04 EMPulse aims with Floater gravity");
        Map.Array[slot] = saved;
        Map.Array.Resize(length);
        rules.Gravity = savedGravity;
        pad.Weapons[0].Weapon = nullptr;
        pad.IsEMPulseCannon = false;
    }
    BuildingClass site(&pad, &owner);
    site.IsActive = site.IsOn = site.IsPoweredOn = true;
    site.Strength = 100;
    site.IsInLimbo = false;
    owner.Buildings.Add(&site);
    auto &sw = *owner.SuperWeapon[battery.HeapID];
    const int start = owner.AuxiliaryPower;
    sw.ChargeDrainState = SuperClass::FIRESTORM_ON;
    AresPowers::Battery(sw, true);
    Check(owner.AuxiliaryPower == start + 190 && site.BatteryOnline && site.IsOverpowered,
        "activating a battery applies extra power and refreshes eligible buildings");
    auto &reserve = *owner.SuperWeapon[backup.HeapID];
    reserve.ChargeDrainState = SuperClass::FIRESTORM_ON;
    AresPowers::Battery(reserve, true);
    sw.ChargeDrainState = SuperClass::CHARGING;
    AresPowers::Battery(sw, false);
    Check(site.BatteryOnline && !site.IsOverpowered && owner.AuxiliaryPower == start + 90 &&
        owner.ActiveBatteryCount == 1, "overlapping batteries expire independently");
    reserve.ChargeDrainState = SuperClass::CHARGING;
    AresPowers::Battery(reserve, false);
    Check(owner.AuxiliaryPower == start && !site.BatteryOnline && !site.IsOverpowered,
        "stopping a battery restores normal power and overpower conditions");
    owner.Buildings.Delete(&site);
    site.IsInLimbo = true;
    auto &source = *owner.SuperWeapon[sphere.HeapID];
    auto &destination = *owner.SuperWeapon[warp.HeapID];
    Check(!AresPowers::ChronoSource(destination) && AresPowers::Launch(source, Cell(8,8), false) &&
        AresPowers::ChronoSource(destination) == &source && source.ChronoMapCoords == Cell(8,8),
        "first click stores the initiating sphere on the firing house");
    Check(!AresPowers::Launch(*owner.SuperWeapon[storm.HeapID], Cell(8,8), false),
        "empty cloud lists refuse activation");
}
