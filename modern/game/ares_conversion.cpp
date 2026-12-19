// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/sea_coverage.h"
#endif
#include "geometry.h"
#include "ares_conversion.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "ccini.h"
#include "house.h"
#include "aircraft.h"
#include "airctype.h"
#include "infantry.h"
#include "infatype.h"
#include "unit.h"
#include "unittype.h"
#include "ilocos.h"
#include "cell.h"
#include "bomblist.h"
#include "_logic.h"
#include "logic.h"
#include "temporal.h"
#include "swizzle.h"
#include "crc.h"
#include "game/engine_conversion.h"
#include "game/production_index.h"
#include "game/ares_sw.h"

namespace {
// Resolve only explicit entries in the source category's registry at INI load.
// Missing keys inherit earlier layers. Invalid or cleared entries remove the link.
void ReadTarget(CCINIClass const &ini, TechnoTypeClass const &from, char const *key, TechnoTypeClass *&to)
{
    char name[128];
    if (!ini.Get_String(from.Name(), key, "", name, sizeof(name))) return;
    to = nullptr;
    switch (from.Fetch_RTTI()) {
    case RTTI_UNITTYPE:
        if (int id = UnitTypeClass::From_Name(name); id >= 0) to = UnitTypes[id];
        break;
    case RTTI_INFANTRYTYPE:
        if (int id = InfantryTypeClass::From_Name(name); id >= 0) to = InfantryTypes[id];
        break;
    case RTTI_AIRCRAFTTYPE:
        if (int id = AircraftTypeClass::From_Name(name); id >= 0) to = AircraftTypes[id];
        break;
    }
}

// Match the ordered sound choices. DynamicVector's comparison does not compare entries.
bool SameMoveSounds(TechnoTypeClass const &from, TechnoTypeClass const &to)
{
    if (from.MoveSound.Count() != to.MoveSound.Count()) return false;
    for (int i = 0; i < from.MoveSound.Count(); ++i)
        if (from.MoveSound[i] != to.MoveSound[i]) return false;
    return true;
}

void SyncPassengers(FootClass &transport, bool open)
{
    auto *rider = transport.Cargo.Attached_Object();
    for (int left = transport.Cargo.How_Many(); rider && left > 0; --left) {
        auto *next = rider->Next;
        rider->Transporter = &transport;
        if (open && !rider->InOpenToppedTransport) {
            rider->Set_Coord(transport.PositionCoord);
            transport.EnteredOpenTopped(rider);
        } else if (!open && rider->InOpenToppedTransport) {
            rider->Assign_Target(nullptr);
            rider->AbortMotion();
            rider->Set_Current_Weapon(0);
            transport.ExitedOpenTopped(rider);
            Logic.Remove(rider);
        }
        rider = next && next->Is_Foot() ? static_cast<FootClass *>(next) : nullptr;
    }
}

bool Convert(TechnoClass &object, TechnoTypeClass *to, bool deploying = false)
{
    if (!to || !object.House || object.Strength <= 0 || !object.Is_Foot()) return false;
    auto const *from = object.Techno_Type_Class();
    if (!from || from == to || from->MaxStrength <= 0 || to->MaxStrength <= 0) return false;
    const auto category = to->Fetch_RTTI();
    const auto kind = object.Fetch_RTTI();
    if (from->Fetch_RTTI() != category ||
        !((kind == RTTI_UNIT && category == RTTI_UNITTYPE) ||
          (kind == RTTI_INFANTRY && category == RTTI_INFANTRYTYPE) ||
          (kind == RTTI_AIRCRAFT && category == RTTI_AIRCRAFTTYPE))) return false;

    // Only a stationary simple deploy may replace the locomotor. Complete the
    // fallible COM work before changing any ownership or tactical state.
    auto &foot = static_cast<FootClass &>(object);
    ILocomotionPtr replacement;
    if (from->Locomotor != to->Locomotor) {
        if (!deploying || kind != RTTI_UNIT || foot.IsAttackedByLocomotor || foot.LocomotorSource ||
            FAILED(replacement.CreateInstance(to->Locomotor, nullptr, CLSCTX_ALL))) return false;
        // Jumpjet and Hover read their initial motion parameters from Class in
        // Link_To_Object. Restore the old identity before touching its counters.
        auto &unit = static_cast<UnitClass &>(foot);
        auto *original = unit.Class;
        unit.Class = static_cast<UnitTypeClass *>(to);
        const HRESULT linked = replacement->Link_To_Object(&foot);
        unit.Class = original;
        if (FAILED(linked)) return false;
    }
    if (object.TemporalImUsing && object.TemporalImUsing->Target) object.TemporalImUsing->LetGo();
    auto &owner = *object.House;
    const bool tracked = object.CountedAsOwned;
    const bool active = !object.IsInLimbo;
    const YR::Common::Conversion::Change change{object, object, *from};
    const bool sensorChanged = active && change.previous.SensorsSight != to->SensorsSight;
    if (sensorChanged && from->SensorsSight > 0) foot.RemoveSensorsAt(CELL_NONE);
    if (active) owner.Tracking_Active_Remove(&object, false);
    if (tracked) owner.Tracking_Remove(&object);
    switch (kind) {
    case RTTI_UNIT:
        static_cast<UnitClass &>(object).Class = static_cast<UnitTypeClass *>(to);
        object.BarrelPitch.Set(DirType(0x4000 - to->FireAngle * 256));
        break;
    case RTTI_INFANTRY:
        static_cast<InfantryClass &>(object).Class = static_cast<InfantryTypeClass *>(to);
        break;
    case RTTI_AIRCRAFT:
        static_cast<AircraftClass &>(object).Class = static_cast<AircraftTypeClass *>(to);
        break;
    }
    ProductionIndex::Converted(object);
    AresSW::ResetHover();
    // Integer scaling avoids losing a point to floating-point roundoff.
    const auto scaled = static_cast<long long>(object.Strength) * to->MaxStrength / from->MaxStrength;
    object.EstimatedHealth = object.Strength = scaled < 1 ? 1 : scaled > to->MaxStrength ? to->MaxStrength : int(scaled);
    if (object.Ammo < 0 || object.Ammo > to->MaxAmmo) object.Ammo = to->MaxAmmo;
    object.IsCloakable = to->IsCloakable || object.CrateCloakable;
    YR::Common::Conversion::Engine::CommitLinks(change);
    object.PrimaryFacing.Set_ROT(to->ROT);
    object.SecondaryFacing.Set_ROT(to->Turret_Rate());
    if (object.CurrentWeaponNumber >= to->WeaponCount || object.CurrentWeaponNumber < 0) object.CurrentWeaponNumber = 0;
    if (from->IsGattling || to->IsGattling) {
        object.GattlingValue = 0;
        object.CurrentGattlingStage = 0;
    }
    if (to->Gunner) object.Set_Current_Weapon(object.CurrentWeaponNumber);
    else if (object.CurrentTurretNumber >= to->TurretCount) object.CurrentTurretNumber = -1;
    if (replacement != nullptr) {
        foot.Locomotion = replacement;
        if (to->BalloonHover && to->DeployToLand && to->Locomotor == CLSID_JumpjetLocomotion)
            foot.Locomotion->Move_To(foot.PositionCoord);
    }
    // The normal Foot AI picks the replacement sound only if still moving.
    if (foot.IsMoveSoundPlaying && (deploying || !SameMoveSounds(*from, *to))) {
        foot.MoveSoundAudioController.End();
        foot.IsMoveSoundPlaying = false;
        foot.MoveSoundDelay = 0;
    }
    if (from->OpenTopped != to->OpenTopped && object.Cargo.Is_Something_Attached())
        SyncPassengers(foot, to->OpenTopped);
    if (tracked) owner.Tracking_Add(&object);
    if (GameExtensions::Sea::enabled) GameExtensions::Sea::Update(object);
    if (object.IsSelected) GameExtensions::SelectionChanged();
    if (active) {
        if (!from->BombSight && to->BombSight) BombListInstance.AddDetector(&object);
        else if (from->BombSight && !to->BombSight) BombListInstance.RemoveDetector(&object);
        AresDefence::SyncLight(object);
        owner.Tracking_Active_Add(&object, true);
        if (sensorChanged && to->SensorsSight > 0) foot.AddSensorsAt(CELL_NONE);
        if (GameActive && object.IsDown) object.Mark(MARK_CHANGE);
    }
    owner.IsRecalcNeeded = true;
    return true;
}
}

void AresConversion::Read(CCINIClass const &ini, TechnoTypeClass const &type)
{
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE) return;
    ReadTarget(ini, type, "Promote.VeteranType", Veteran);
    ReadTarget(ini, type, "Promote.EliteType", Elite);
    VeteranExperience = ini.Get_Float(type.Name(), "Promote.VeteranExperience", VeteranExperience);
    EliteExperience = ini.Get_Float(type.Name(), "Promote.EliteExperience", EliteExperience);
    if (type.Fetch_RTTI() == RTTI_UNITTYPE) ReadTarget(ini, type, "Convert.Deploy", Deploy);
    ReadTarget(ini, type, "Convert.Water", Water);
    ReadTarget(ini, type, "Convert.Land", Land);
    ReadTarget(ini, type, "Convert.Script", Script);
}

void AresConversion::Detach(AbstractClass const *target)
{
    if (Veteran == target) Veteran = nullptr;
    if (Elite == target) Elite = nullptr;
    if (Deploy == target) Deploy = nullptr;
    if (Water == target) Water = nullptr;
    if (Land == target) Land = nullptr;
    if (Script == target) Script = nullptr;
}

void AresConversion::Swizzle()
{
    Swizzle_Pointer(&Veteran);
    Swizzle_Pointer(&Elite);
    Swizzle_Pointer(&Deploy);
    Swizzle_Pointer(&Water);
    Swizzle_Pointer(&Land);
    Swizzle_Pointer(&Script);
}

void AresConversion::CRC(CRCEngine &crc) const
{
    crc(Veteran ? Veteran->Fetch_Heap_ID() : -1);
    crc(Elite ? Elite->Fetch_Heap_ID() : -1);
    crc(Deploy ? Deploy->Fetch_Heap_ID() : -1);
    crc(Water ? Water->Fetch_Heap_ID() : -1);
    crc(Land ? Land->Fetch_Heap_ID() : -1);
    crc(Script ? Script->Fetch_Heap_ID() : -1);
    crc(VeteranExperience);
    crc(EliteExperience);
}

bool Ares_Convert_Promotion(TechnoClass &object)
{
    auto const *from = object.Techno_Type_Class();
    if (!from) return false;
    auto const &settings = from->Conversion;
    const int rank = object.Veterancy.Remaining_Levels();
    if (rank > 1 || !Convert(object, rank ? settings.Veteran : settings.Elite)) return false;
    const double delta = rank ? settings.VeteranExperience : settings.EliteExperience;
    if (delta != 0.0) {
        const double value = object.Veterancy.Experience + delta;
        object.Veterancy.Experience = static_cast<float>(value <= 0 ? 0 : value < Rule->VeteranCap ? value : Rule->VeteranCap);
    }
    return true;
}

bool Ares_Convert_Script(TechnoClass &object)
{
    auto const *from = object.Techno_Type_Class();
    return from && Convert(object, from->Conversion.Script);
}

bool Ares_Convert_Deploy(UnitClass &unit)
{
    if (!unit.Deployed || !unit.Class || !unit.Class->IsSimpleDeployer || !Convert(unit, unit.Class->Conversion.Deploy, true)) return false;
    unit.Deployed = false;
    return true;
}

bool Ares_Convert_Terrain(FootClass &object)
{
    auto const &settings = object.Techno_Type_Class()->Conversion;
    if (object.IsInLimbo || (!settings.Water && !settings.Land)) return false;
    auto *cell = object.Get_Cell_Ptr();
    if (!cell) return false;
    const auto land = cell->Land_Type();
    const bool water = !object.IsOnBridge && (land == LAND_WATER || land == LAND_BEACH);
    return Convert(object, water ? settings.Water : settings.Land);
}
