// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "parasite.h"
#include "walk.h"
#include "game/observer_visibility.h"
#include "win.h"

static void CloakChecks(RulesClass &rules)
{
    const int hover = rules.HoverHeight, height = rules.CloakHeight, stages = rules.CloakingStages;
    const bool hasHeight = rules.HasCloakHeight;
    const auto cloak = rules.CloakSound, decloak = rules.DecloakSound;
    HouseTypeClass side("CLHOUSE");
    side.Side = static_cast<SideType>(0); // Keep the fixture independent of an unregistered Civilian side.
    HouseClass owner(&side);
    InfantryTypeClass type("CLINF");
    CCINIClass ini;
    ini.Put_Int("General", "HoverHeight", 85);
    ini.Put_Int("General", "CloakingStages", 7);
    ini.Put_String(type.Name(), "Cloakable", "yes");
    ini.Put_String(type.Name(), "CloakStop", "yes");
    ini.Put_String(type.Name(), "Cloakable.Deployed", "yes");
    rules.General(ini);
    Check(type.TechnoTypeClass::Read_INI(ini) && type.CloakAllowed && type.CloakDeployed &&
        type.Cloaking_Stages() == 7 && !rules.HasCloakHeight, "cloak defaults follow the global stage count and hover height");
    rules.CloakSound = static_cast<VocType>(10);
    Check(type.Cloaking_Sound(true) == rules.CloakSound, "decloaking falls back to the global cloak sound");
    rules.DecloakSound = static_cast<VocType>(11);
    type.CloakSound = static_cast<VocType>(12);
    Check(type.Cloaking_Sound(false) == type.CloakSound && type.Cloaking_Sound(true) == rules.DecloakSound,
        "type cloak sound does not replace the global decloak sound");
    type.DecloakSound = static_cast<VocType>(13);
    Check(type.Cloaking_Sound(true) == type.DecloakSound, "type decloak sound wins over the global sound");

    struct TestInfantry final : InfantryClass {
        TestInfantry(InfantryTypeClass &type, HouseClass &owner) : InfantryClass(nullptr, nullptr)
        {
            Class = &type;
            House = &owner;
            Strength = 100;
            Position = Coord(128, 128, 0);
            IsCloakable = type.IsCloakable;
        }
        ~TestInfantry() override { Class = nullptr; House = nullptr; }
        int Get_Height_AGL() const override { return Elevation; }
        int Elevation = 0;
    };
    type.Deployer = true;
    TestInfantry unit(type, owner);
    CellClass tile;
    tile.CellID = Cell(0, 0);
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto *saved = length ? Map.Array[0] : nullptr;
    Map.Array[0] = &tile;
    {
        HouseClass viewer(&side);
        const auto savedPlayer = PlayerPtr;
        const auto savedWindow = MainWindow;
        const auto savedSession = Session.Type;
        const auto savedObserver = Session.MultiplayerObserver;
        const auto savedDebug = Debug_Map;
        const auto savedOwned = unit.IsOwnedByPlayer;
        MainWindow = reinterpret_cast<HWND>(1); // Exercise the non-headless visual branch.
        PlayerPtr = &viewer;
        Debug_Map = false;
        Session.Type = GAME_SKIRMISH;
        Session.MultiplayerObserver = false;
        unit.IsOwnedByPlayer = false;
        unit.Cloak = CLOAKED;
        ++ScenarioInit;
        viewer.Make_Ally(&owner, false);
        --ScenarioInit;
        Check(viewer.Is_Ally(&owner) && !owner.Is_Ally(&viewer) &&
            !YR::View::VisibleToPointer(unit) && unit.Visual_Character(false) == VISUAL_HIDDEN,
            "one-way ally cannot reveal a cloaked unit");
        tile.Sensed_By(viewer.HeapID);
        Check(YR::View::VisibleToPointer(unit) && unit.Visual_Character(false) == VISUAL_SHADOWY,
            "real sensors still allow player inspection");
        tile.Unsensed_By(viewer.HeapID);
        ++ScenarioInit;
        owner.Make_Ally(&viewer, false);
        --ScenarioInit;
        Check(owner.Is_Ally(&viewer) && YR::View::VisibleToPointer(unit) &&
            unit.Visual_Character(false) == VISUAL_SHADOWY,
            "mutual allies can inspect the cloak they see");
        HouseClass spectator(&side);
        PlayerPtr = &spectator;
        Session.MultiplayerObserver = true;
        Check(YR::View::VisibleToPointer(unit) && unit.Visual_Character(false) == VISUAL_SHADOWY &&
            !unit.Is_Sensed_By_Player() && !unit.Is_Sensed_By_House(&spectator) &&
            unit.Visual_Character(true, &spectator) == VISUAL_HIDDEN,
            "observer vision does not provide combat detection");
        type.IsInvisible = true;
        Check(!YR::View::VisibleToPointer(unit) && unit.Visual_Character(false) == VISUAL_HIDDEN,
            "intrinsically invisible objects stay hidden");
        {
            AnimTypeClass marker("CLBEHIND");
            marker.End = marker.LoopEnd = 16;
            const auto oldMarker = rules.Behind;
            rules.Behind = &marker;
            const int count = Anims.Count();
            unit.FUN_0070F1D0(Point2D(0, 0), Rect());
            Check(!unit.BehindAnim && Anims.Count() == count, "invisible type skips behind marker for spectator");
            PlayerPtr = &owner;
            Session.MultiplayerObserver = false;
            unit.IsOwnedByPlayer = true;
            unit.FUN_0070F1D0(Point2D(0, 0), Rect());
            Check(unit.Visual_Character(false) == VISUAL_NORMAL && !unit.BehindAnim && Anims.Count() == count,
                "invisible type skips behind marker even when normal to owner");
            type.IsInvisible = false;
            unit.Cloak = UNCLOAKED;
            unit.FUN_0070F1D0(Point2D(0, 0), Rect());
            Check(unit.BehindAnim && Anims.Count() == count + 1, "visible type still creates the behind marker");
            if (unit.BehindAnim) {
                unit.BehindAnim->Delete_Me();
                unit.BehindAnim = nullptr;
            }
            rules.Behind = oldMarker;
            unit.IsOwnedByPlayer = false;
            PlayerPtr = &spectator;
            Session.MultiplayerObserver = true;
        }
        unit.IsSelected = true;
        unit.Do_Cloak(true);
        Check(unit.IsSelected, "observer retains selection as cloaking starts");
        unit.Cloak = CLOAKED;
        unit.Sensed();
        Check(unit.IsSelected, "observer retains selection outside detection");
        YR::View::DetachForCloak(unit);
        Check(unit.IsSelected, "observer keeps a unit through final cloak detach");
        unit.Detach_All(false);
        Check(!unit.IsSelected, "unrelated detach still deselects an observed unit");
        unit.Cloak = UNCLOAKED;
        unit.IsOwnedByPlayer = savedOwned;

        InfantryTypeClass mask("CLMASK");
        const auto savedName = type.UIName;
        type.UIName = L"Real";
        mask.UIName = L"Cover";
        unit.Disguise = &mask;
        unit.Disguised = true;
        unit.DisguiseCreationFrame = Frame;
        Check(unit.IsClearlyVisibleTo(&spectator) && unit.Full_Name() == type.UIName &&
            unit.IsDisguisedAs(&spectator), "observer sees real name without removing the disguise");
        Session.MultiplayerObserver = false;
        Check(unit.Full_Name() == mask.UIName && !unit.IsClearlyVisibleTo(&spectator),
            "enemy sees the disguise again outside observer mode");
        Session.MultiplayerObserver = true;
        unit.Disguised = false;
        unit.Disguise = nullptr;
        type.UIName = savedName;

        BuildingTypeClass kind("CLVIEW");
        BuildingClass site(&kind, &owner);
        site.IsOwnedByPlayer = false;
        site.TranslucencyLevel = 15;
        Check(YR::View::VisibleToPointer(site) && site.Visual_Character(false) == VISUAL_SHADOWY &&
            site.Visual_Character(true, &spectator) == VISUAL_HIDDEN, "observer can inspect a translucent building");
        kind.IsInvisibleInGame = true;
        Check(!YR::View::VisibleToPointer(site), "hidden building helpers are not clickable");
        kind.IsInvisibleInGame = false;
        Session.MultiplayerObserver = false;
        Check(!YR::View::VisibleToPointer(site) && site.Visual_Character(false) == VISUAL_HIDDEN,
            "leaving observation restores normal building visibility");
        Session.MultiplayerObserver = savedObserver;
        Session.Type = savedSession;
        PlayerPtr = savedPlayer;
        MainWindow = savedWindow;
        Debug_Map = savedDebug;
    }
    type.VeteranAbilities[ABILITY_CLOAK] = true;
    unit.Veterancy.Experience = 1;
    Check(!unit.Is_Ready_To_Cloak(), "undeployed infantry cannot self-cloak even with veteran cloak");
    unit.Doing = static_cast<DoType>(0x1c);
    unit.Elevation = 1000;
    Check(unit.Is_Ready_To_Cloak() && !unit.Should_Uncloak(), "deployed infantry can self-cloak at any elevation");
    WalkLocomotionClass walk;
    walk.Link_To_Object(&unit);
    unit.Locomotion.Attach(&walk);
    walk.Move_To(Coord(150, 150, 0));
    unit.Veterancy.Experience = 0;
    Check(unit.Should_Uncloak() && !walk.Is_Moving_Now(), "CloakStop responds before the first movement step");
    unit.Veterancy.Experience = 1;
    Check(!unit.Should_Uncloak(), "veteran cloak bypasses CloakStop");
    unit.Locomotion.Detach();
    unit.Doing = DO_NOTHING;
    Check(unit.Should_Uncloak(), "undeploying reveals infantry outside generator range");
    tile.Cloaked_By(owner.HeapID);
    unit.Elevation = 85;
    Check(unit.Is_Ready_To_Cloak(), "generator covers undeployed infantry at the hover height boundary");
    unit.Elevation = 86;
    Check(unit.Should_Uncloak(), "generator loses coverage above hover height");
    CCINIClass layer;
    layer.Put_Int("General", "CloakHeight", 0);
    layer.Put_Int(type.Name(), "Cloakable.Stages", 12);
    rules.General(layer);
    type.TechnoTypeClass::Read_INI(layer);
    unit.Elevation = 1;
    Check(unit.Should_Uncloak() && type.CloakDeployed, "explicit zero height overrides hover height across INI layers");
    unit.Elevation = 0;
    unit.Doing = static_cast<DoType>(0x1c);
    unit.Deactivated = true;
    Check(!unit.Can_Cloak(false) && unit.Is_Ready_To_Cloak(), "deactivation permits only generator coverage");
    unit.Deactivated = false;
    unit.SonarLock = 10;
    Check(unit.Should_Uncloak() && !unit.Is_Ready_To_Cloak(), "sonar prevents both passive and active cloak");
    unit.SonarLock = 0;
    layer.Put_String(type.Name(), "Cloakable.Allowed", "no");
    type.TechnoTypeClass::Read_INI(layer);
    Check(unit.Should_Uncloak() && !unit.Is_Ready_To_Cloak(), "cloak veto applies to both veteran and generator cloak");
    unit.Cloak = CLOAKED;
    unit.Do_Uncloak(true);
    Check(unit.Cloak == UNCLOAKING && unit.CloakingDevice.Fetch_Stage() == 11,
        "decloaking starts at the last type-specific stage");
    unit.CloakingDevice.Set_Stage(2);
    Check(unit.Visual_Character(true) == VISUAL_INDISTINCT, "visual progression uses the type-specific stage count");

    TestInfantry attacker(type, owner);
    {
        VehicleOrder carrier("CLTRUCK");
        carrier.OpenTopped = true;
        Product truck(carrier, owner, RTTI_UNIT);
        truck.Cloak = CLOAKED;
        BulletTypeClass round("CLRND");
        round.IsAntiGround = true;
        WarheadTypeClass impact("CLWH");
        WeaponTypeClass shot("CLSHOT");
        shot.Bullet = &round;
        shot.WarheadPtr = &impact;
        shot.DecloakToFire = shot.FireInTransport = true;
        attacker.Ammo = -1;
        attacker.InOpenToppedTransport = true;
        attacker.Transporter = &truck;
        attacker.Cloak = UNCLOAKED;
        type.Weapons[0].Weapon = &shot;
        tile.Land = LAND_CLEAR;
        Check(attacker.TechnoClass::Can_Fire(&tile, 0, false) == FIRE_OK && truck.Cloak == CLOAKED,
            "cloaked transport permits passenger fire and a firing query never reveals it");
        attacker.Cloak = CLOAKED;
        Check(attacker.TechnoClass::Can_Fire(&tile, 0, false) == FIRE_CLOAKED,
            "an independently cloaked passenger still has to decloak");
        attacker.Cloak = UNCLOAKED;
        TemporalClass parked(&truck);
        attacker.TemporalImUsing = &parked;
        impact.Temporal = true;
        Check(attacker.TechnoClass::Can_Fire(&tile, 0, false) == FIRE_ILLEGAL,
            "open-topped gunner cannot use the parked vehicle temporal controller");
        attacker.TemporalImUsing = nullptr;
        attacker.Transporter = nullptr;
        attacker.InOpenToppedTransport = false;
        type.Weapons[0].Weapon = nullptr;
    }
    ParasiteClass infection(&attacker);
    attacker.ParasiteImUsing = &infection;
    infection.Victim = &unit;
    unit.ParasiteEatingMe = &attacker;
    unit.Detach(&unit, false);
    Check(unit.ParasiteEatingMe == &attacker && infection.Victim == &unit, "cloak detach preserves both parasite links");
    const auto scenarioActive = ScenarioActive;
    ScenarioActive = false;
    unit.Detach(&unit, true);
    ScenarioActive = scenarioActive;
    Check(!unit.ParasiteEatingMe && !infection.Victim, "real removal clears both parasite links");
    attacker.ParasiteImUsing = nullptr;
    Map.Array[0] = saved;
    if (!length) Map.Array.Resize(0);

    BuildingTypeClass tower("CLTOWER");
    layer.Put_String(tower.Name(), "Cloakable.Powered", "yes");
    tower.TechnoTypeClass::Read_INI(layer);
    BuildingClass building(&tower, &owner);
    building.IsCloakable = true;
    building.Strength = 100;
    building.IsPoweredOn = false;
    Check(!building.Can_Cloak(false), "powered self-cloak stops on manual shutdown");
    building.IsPoweredOn = true;
    building.IsOn = true;
    Check(building.Can_Cloak(false), "powered self-cloak returns when online");
    rules.HoverHeight = hover;
    rules.CloakHeight = height;
    rules.HasCloakHeight = hasHeight;
    rules.CloakingStages = stages;
    rules.CloakSound = cloak;
    rules.DecloakSound = decloak;
}
