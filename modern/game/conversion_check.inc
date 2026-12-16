// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/ares_conversion.h"
#include "aircraft.h"
#include "cell.h"
#include "alphashp.h"
#include "_tactica.h"
#include "tactical.h"

static void CheckTypeConversion(HouseClass &owner)
{
    UnitTypeClass base("CV_BASE"), veteran("CV_VET"), elite("CV_ELITE");
    InfantryTypeClass foot("CV_INF"), scout("CV_SCOUT");
    AircraftTypeClass air("CV_AIR"), jet("CV_JET");
    CCINIClass ini;
    ini.Put_String(base.Name(), "Promote.VeteranType", veteran.Name());
    ini.Put_String(base.Name(), "Promote.EliteType", elite.Name());
    ini.Put_String(base.Name(), "Promote.VeteranExperience", "-1.0");
    ini.Put_String(base.Name(), "Promote.EliteExperience", "-1.0");
    ini.Put_String(base.Name(), "Convert.Deploy", veteran.Name());
    ini.Put_String(base.Name(), "Convert.Water", elite.Name());
    ini.Put_String(base.Name(), "Convert.Script", foot.Name());
    ini.Put_Int(base.Name(), "TurretROT", 12);
    ini.Put_Int(base.Name(), "DeployDir", 3);
    ini.Put_String(elite.Name(), "Convert.Land", base.Name());
    ini.Put_String(elite.Name(), "Promote.VeteranType", veteran.Name());
    ini.Put_String(veteran.Name(), "Convert.Script", base.Name());
    ini.Put_String(foot.Name(), "Convert.Script", scout.Name());
    ini.Put_String(air.Name(), "Convert.Script", jet.Name());
    Check(base.TechnoTypeClass::Read_INI(ini) && base.Conversion.Veteran == &veteran &&
        base.Conversion.Elite == &elite && !base.Conversion.Script && base.Turret_Rate() == 12 &&
        base.Deploy_Direction(0) == 96, "conversion targets resolve only within category and apply facing overrides");
    veteran.Conversion.Read(ini, veteran);
    elite.Conversion.Read(ini, elite);
    foot.Conversion.Read(ini, foot);
    air.Conversion.Read(ini, air);
    base.MaxStrength = 200;
    veteran.MaxStrength = 100;
    elite.MaxStrength = 400;
    veteran.MaxAmmo = 3;
    veteran.IsCloakable = true;
    base.MaxAmmo = elite.MaxAmmo = 8;
    base.BuildLimit = 1;
    veteran.BuildLimit = 0;
    base.IsSimpleDeployer = true;
    base.DeploySound = -1;
    const auto cap = Rule->VeteranCap;
    Rule->VeteranCap = 2;
    struct TestUnit final : UnitClass {
        CellClass *Get_Cell_Ptr() const override { return CellUnder; }
        int Get_Height_AGL() const override { return 0; }
        CellClass *CellUnder = nullptr;
    } unit;
    CellClass tile;
    unit.CellUnder = &tile;
    unit.Class = &base;
    unit.House = &owner;
    unit.Strength = 100;
    unit.Ammo = 7;
    unit.IsInLimbo = true;
    unit.IsActive = true;
    owner.Tracking_Add(&unit);
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    Check(!YR::Common::Reference(unit).generation, "initialization hides construction");
    start.Commit();
    const auto ref = YR::Common::Reference(unit);
    auto wrong = ref;
    wrong.kind = RTTI_AIRCRAFT;
    Check(YR::Common::Resolve(ref).object == &unit &&
        YR::Common::Resolve(wrong).status == YR::Common::LookupStatus::WrongKind,
        "registered vehicle resolves only under its expected kind");
    wrong.kind = RTTI_CELL;
    Check(YR::Common::Resolve(wrong).status == YR::Common::LookupStatus::Invalid,
        "cell encoding is not a techno identity");
    owner.IsRecalcNeeded = false;
    AresStatus::Promotion(unit);
    Check(unit.CurrentRanking == 2 && unit.Class == &base, "first rank observation does not promote");
    unit.Veterancy.Experience = 1.25f;
    AresStatus::Promotion(unit, true);
    Check(unit.CurrentRanking == 2 && unit.Class == &veteran && unit.Veterancy.Experience == 0.25f &&
        unit.Strength == 50 && unit.EstimatedHealth == 50 && unit.Ammo == 3 && unit.IsCloakable,
        "veteran conversion preserves health fraction, clips ammo and applies the original experience offset");
    Check(owner.IsRecalcNeeded && !owner.FUN_0050B370(&base) && owner.UQuantity.Peek(veteran.HeapID) == 1 &&
        !owner.AUQuantity.Peek(veteran.HeapID), "limbo conversion releases original build limit without adding active units");
    Check(YR::Common::Resolve(ref).object == &unit &&
        YR::Common::Owned(owner, YR::Common::TypeKey::From(veteran)) == 1 &&
        YR::Common::Active(owner, YR::Common::TypeKey::From(veteran)) == 0,
        "conversion preserves identity and updates only the owned counter in limbo");
    const auto locomotor = base.Locomotor;
    base.Locomotor.Data1 ^= 1;
    Check(!Ares_Convert_Script(unit) && unit.Class == &veteran && owner.UQuantity.Peek(veteran.HeapID) == 1,
        "script conversion cannot replace a locomotor or disturb the old counters on failure");
    base.Locomotor = locomotor;
    Check(Ares_Convert_Script(unit) && unit.Class == &base && unit.Ammo == 3 && !unit.IsCloakable &&
        owner.FUN_0050B370(&base), "script conversion restores ownership without replenishing ammunition");
    unit.Veterancy.Experience = 2;
    unit.CrateCloakable = true;
    Check(Ares_Convert_Promotion(unit) && unit.Class == &elite && unit.Veterancy.Is_Veteran() &&
        unit.Strength == 200 && unit.IsCloakable, "direct elite preserves crate cloak and skips cascading promotions");
    tile.Land = LAND_WATER;
    unit.IsInLimbo = false;
    owner.Tracking_Active_Add(&unit, false);
    unit.IsOnBridge = true;
    Check(Ares_Convert_Terrain(unit) && unit.Class == &base && !owner.AUQuantity.Peek(elite.HeapID) &&
        owner.AUQuantity.Peek(base.HeapID) == 1, "a bridge over water selects land and moves active ownership");
    tile.Land = LAND_BEACH;
    unit.IsOnBridge = false;
    Check(Ares_Convert_Terrain(unit) && unit.Class == &elite && !Ares_Convert_Terrain(unit),
        "beach selects water and leaves an already converted object unchanged");
    tile.Land = LAND_CLEAR;
    Ares_Convert_Terrain(unit);
    const auto oldCost = Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    veteran.Speed = SPEED_TRACK;
    veteran.MZone = MZONE_NORMAL;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 0;
    unit.Deploy();
    Check(!unit.Deployed && !unit.Deploying && unit.Class == &base,
        "Phobos B01 simple deploy refuses a destination type blocked on this cell");
    unit.Deployed = false;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
    unit.WarpingOut = true;
    unit.Deploy();
    Check(!unit.Deployed && unit.WarpingOut, "Phobos B01 warp-in retains the active locomotor until the delay ends");
    unit.WarpingOut = false;
    unit.Deployed = false;
    const int detectors = BombListInstance.Detectors.Count();
    veteran.BombSight = 3;
    veteran.FireAngle = 8;
    unit.IsMoveSoundPlaying = true;
    unit.MoveSoundDelay = 3;
    base.MoveSound.Add(1);
    struct Rider final : InfantryClass {
        void Guard() override { CurrentMission = MISSION_GUARD; }
        void Assign_Target(AbstractClass *target) override { TarCom = target; }
        bool Limbo() override { return true; }
        ~Rider() override { Class = nullptr; House = nullptr; }
    } rider;
    rider.Class = &foot;
    rider.House = &owner;
    rider.IsInLimbo = true;
    rider.Transporter = &unit;
    unit.Cargo.Attach(&rider);
    veteran.OpenTopped = true;
    unit.Deploy();
    Check(Ares_Convert_Deploy(unit) && unit.Class == &veteran && !unit.Deployed,
        "instant simple deployment converts despite a zero build limit and releases movement");
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = oldCost;
    Check(unit.BarrelPitch.Current().Facing == 0x3800 && !Ares_Convert_Deploy(unit),
        "Phobos B01 deployment resets FireAngle and cannot convert twice");
    Check(!unit.IsMoveSoundPlaying && unit.MoveSoundDelay == 0, "Phobos B01 old movement loop is stopped");
    Check(BombListInstance.Detectors.Count() == detectors + 1 && BombListInstance.Detectors[detectors] == &unit,
        "Phobos B01 active conversion registers BombSight");
    Check(rider.InOpenToppedTransport && rider.IsSubmittedToLayer && rider.Transporter == &unit,
        "Phobos B01 opening the transport activates the passenger");
    auto *oldTactical = TacticalMap;
    auto view = std::make_unique<Tactical>();
    const bool emptyDirtyList = !Tactical::DirtyAreas.Count();
    SHPFile alpha{};
    alpha.Width = alpha.Height = 16;
    alpha.Count = 1;
    veteran.AlphaImageData = &alpha;
    const int lights = AlphaShapes.Count();
    auto *light = new AlphaShapeClass(&unit, 0, 0);
    AlphaShapeClass::Update_All();
    const int dirty = Tactical::DirtyAreas.Count();
    AlphaShapeClass::Update_All();
    Check(light->LightFrame == 0 && light->ImageData == &alpha &&
        AlphaShapes.Count() == lights + 1 && Tactical::DirtyAreas.Count() == dirty,
        "Phobos O03 static alpha keeps its owner and frame");
    unit.CurrentTube = 0;
    AlphaShapeClass::Update_All();
    Check(light->LightFrame < 0, "Phobos O03 tube hides alpha before changing height");
    unit.CurrentTube = -1;
    AlphaShapeClass::Update_All();
    Check(light->LightFrame == 0 && AlphaShapes.Count() == lights + 1,
        "Phobos O03 tube exit reuses the existing light");
    rider.TarCom = rider.NavCom = &unit;
    Check(Ares_Convert_Script(unit) && !rider.InOpenToppedTransport && !rider.IsSubmittedToLayer &&
        !rider.TarCom && !rider.NavCom && rider.Transporter == &unit && BombListInstance.Detectors.Count() == detectors,
        "Phobos B01 closing the transport clears passenger orders, logic membership and detector registration");
    AlphaShapeClass::Update_All();
    Check(light->LightFrame < 0 && !light->ImageData, "Phobos O03 conversion clears the previous alpha image");
    light->Detach(&unit, true);
    AlphaShapeClass::Update_All();
    Check(AlphaShapes.Count() == lights, "Phobos O03 owner release removes the light");
    veteran.AlphaImageData = nullptr;
    if (emptyDirtyList) Tactical::DirtyAreas.Delete_All();
    view.reset();
    TacticalMap = oldTactical;
    unit.Cargo.Detach_Object();
    rider.TarCom = rider.NavCom = rider.Transporter = nullptr;
    veteran.BombSight = 0;
    veteran.OpenTopped = false;
    unit.Deployed = true;
    Ares_Convert_Deploy(unit);
    owner.Tracking_Active_Remove(&unit, false);
    unit.IsInLimbo = true;
    owner.Tracking_Remove(&unit);
    Check(TargetTracker.Remove_Index(ref.id) &&
        YR::Common::Resolve(ref).status == YR::Common::LookupStatus::NotRegistered &&
        !YR::Common::Reference(unit).generation, "removed registration closes reference lookup");
    YR::Common::Engine::Transition reload(YR::Common::Phase::Loading);
    reload.Begin(GAME_NORMAL);
    Check(TargetTracker.Add_Index(unit.Fetch_ID(), &unit) &&
        YR::Common::Resolve(ref).status == YR::Common::LookupStatus::WrongPhase, "restore hides registered objects");
    reload.Commit();
    Check(YR::Common::Resolve(ref).status == YR::Common::LookupStatus::Expired &&
        YR::Common::Resolve(YR::Common::Reference(unit)).object == &unit, "same ID after restore expires old reference");
    Check(!owner.UQuantity.Peek(veteran.HeapID) && !owner.AUQuantity.Peek(veteran.HeapID),
        "removing the converted unit releases its final counters");
    Ares_Convert_Script(unit);
    unit.Veterancy.Experience = 2;
    base.Conversion.EliteExperience = -3;
    Check(Ares_Convert_Promotion(unit) && unit.Veterancy.Experience == 0 && !unit.CountedAsOwned,
        "a large negative experience adjustment stops at rookie without registering an untracked unit");
    unit.Class = nullptr;
    Rule->VeteranCap = cap;

    InfantryClass soldier;
    AircraftClass plane;
    foot.MaxStrength = air.MaxStrength = 100;
    scout.MaxStrength = jet.MaxStrength = 10;
    soldier.Class = &foot;
    plane.Class = &air;
    soldier.House = plane.House = &owner;
    soldier.IsInLimbo = plane.IsInLimbo = true;
    soldier.Strength = plane.Strength = 1;
    const auto footRef = YR::Common::Reference(soldier);
    const auto airRef = YR::Common::Reference(plane);
    YR::Common::TechnoRef buildingRef;
    {
        BuildingTypeClass type("CV_REF");
        BuildingClass site(&type, &owner);
        buildingRef = YR::Common::Reference(site);
        Check(YR::Common::Resolve(buildingRef).object == &site, "live building identity");
    }
    Check(YR::Common::Resolve(buildingRef).status == YR::Common::LookupStatus::NotRegistered,
        "building destructor retires its identity");
    soldier.Member = &plane;
    AresStatus::TeamAction(&soldier, 69, 40);
    AresStatus::TeamAction(&soldier, 70, 55);
    AresStatus::TeamAction(&soldier, 69, 10);
    Check((int)soldier.SonarLock == 40 && (int)plane.SonarLock == 40 && (int)plane.WeaponLock == 55,
        "team sonar and weapon locks are independent and do not shorten active effects");
    AresStatus::TeamAction(&soldier, 69, 0);
    AresStatus::TeamAction(&soldier, 70, 0);
    Check(!(int)soldier.SonarLock && !(int)plane.WeaponLock, "zero duration cancels a team lock");
    AresStatus::TeamAction(&soldier, 68, 0);
    soldier.Member = nullptr;
    Check(soldier.Class == &scout && soldier.Strength == 1 &&
        plane.Class == &jet && plane.Strength == 1 && !plane.CountedAsOwned,
        "infantry and aircraft keep at least one health and do not gain ownership registration");
    Check(YR::Common::Resolve(footRef).object == &soldier && YR::Common::Resolve(airRef).object == &plane,
        "infantry and aircraft retain identity after conversion");
    { YR::Common::Engine::ClearingScope clear; }
    soldier.Class = nullptr;
    plane.Class = nullptr;

    auto saved = base.Conversion;
    saved.Swizzle();
    Check(SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&veteran), &elite)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&elite), &veteran)) &&
        SUCCEEDED(Swizzler.Reset()) && saved.Veteran == &elite && saved.Deploy == &elite &&
        saved.Elite == &veteran && saved.Water == &veteran, "conversion links remap to restored type identities");
    Swizzler.Discard();
    base.Detach(&veteran);
    Check(!base.Conversion.Veteran && !base.Conversion.Deploy && base.Conversion.Elite == &elite,
        "type invalidation removes every matching conversion link and preserves the rest");
    CCINIClass layer;
    layer.Put_String(base.Name(), "Convert.Water", "<none>");
    base.Conversion.Read(layer, base);
    Check(!base.Conversion.Water && base.Conversion.Elite == &elite,
        "map override clears an explicit conversion without changing inherited links");
}
