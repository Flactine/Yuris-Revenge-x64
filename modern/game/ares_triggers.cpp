// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_triggers.h"
#include "extensions/phase3_rules.h"
#include "ares_status.h"
#include "game/engine_combat.h"
#include "game/engine_lifetime.h"
#include "ares_requirements.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "scenario.h"
#include "suprtype.h"
#include "tevent.h"
#include "tag.h"
#include "techno.h"
#include "techtype.h"
#include "builtype.h"
#include "unittype.h"
#include "foot.h"
#include "weapon.h"
#include "temporal.h"
#include "anim.h"
#include "animtype.h"
#include "capmgr.h"
#include "warhead.h"
#include "spawnmgr.h"
#include "slavemgr.h"
#include "unit.h"
#include "aircraft.h"
#include "infantry.h"
#include "team.h"
#include <climits>
#include "common_counts.h"
#include "extensions/yrpp_b3_abduct.inc"

void Set_EVA_Index(int);
extern HouseClass * __fastcall FUN_00510ED0(int);
namespace AresTriggers {
namespace {
// The native Spring interface only carries a Techno source. Scope extra data
// to a single synchronous dispatch, restoring it after nested trigger actions.
struct Payload {
    HouseClass *Actor;
    TechnoTypeClass const *Original;
    int SuperIndex;
    Cell Location;
    Payload const *Previous;
    static Payload const *Current;
    Payload(HouseClass *actor, TechnoTypeClass const *original = nullptr, int super = -1, Cell location = CELL_NONE)
        : Actor(actor), Original(original), SuperIndex(super), Location(location), Previous(Current) { Current = this; }
    ~Payload() { Current = Previous; }
};
Payload const *Payload::Current = nullptr;

TechnoTypeClass const *Lookup(TEventClass &entry)
{
    if (!entry.TypeLookedUp) {
        entry.TypeLookedUp = true;
        for (int i = TechnoTypes.Count() - 1; i >= 0; --i)
            if (entry.String == TechnoTypes[i]->IniName) {
                entry.ResolvedType = TechnoTypes[i];
                break;
            }
    }
    return entry.ResolvedType;
}

}

int Count(HouseClass const &owner, TechnoTypeClass const &type)
{
    return YR::Common::TriggerCount(owner, type);
}

namespace {
HouseClass *House(int value)
{
    if (value >= 4475 && value <= 4482) return FUN_00510ED0(value);
    return value < 0 ? nullptr : HouseClass::FindByCountryIndex(value);
}
}

void Track(HouseClass &owner, TechnoTypeClass const &type, int delta)
{
    bool unscored = type.DontScore || type.IsInsignificant;
    bool building = type.Fetch_RTTI() == RTTI_BUILDINGTYPE;
    // Mirror the native building/vehicle distinction in Tracking_Add.
    bool keep = type.KeepAlive > 0;
    if (type.KeepAlive < 0 && building && !unscored) {
        auto const &structure = static_cast<BuildingTypeClass const &>(type);
        keep = !structure.IsVehicle() && !(structure.UndeploysInto && structure.UndeploysInto->ResourceGatherer);
    }
    keep=GameExtensions::Phase3Rules::KeepsAlive(type,keep);
    type.AresOwnedCount += delta;
    if (keep) {
        owner.KeepAliveCount += delta;
        if (building) owner.KeepAliveBuildings += delta;
    }
    if (!unscored) return;
    int key = YR::Common::TypeKey::From(type).UnscoredIndex();
    auto &values = owner.UnscoredTypes;
    if (key < 0 || (key >= values.Count() && delta < 0)) return;
    if (key >= values.Length() && !values.Resize(key + 16)) return;
    while (key >= values.Count()) if (!values.Add(0)) return;
    values[key] += delta;
}

bool Event(TEventClass &entry, int raised, HouseClass const *owner, ObjectClass const *,
    HouseClass const *parameter, TechnoClass *source)
{
    const int id = entry.Event;
    if (entry.Is_Time_Based() && raised != id) return false;
    auto context = Payload::Current;
    switch (id) {
    case 68: case 70: case 72: case 74: case 84: case 85:
        return parameter && parameter == (context ? context->Actor : source ? source->House : nullptr);
    case 75: case 76:
        return context && owner && owner == context->Actor && context->SuperIndex == entry.Data.Value;
    case 77: {
        int waypoint = entry.Data.Value;
        if (!context || !Scen || context->Location == CELL_NONE || waypoint < 0 || waypoint >= WAYPT_COUNT ||
            context->SuperIndex < 0 || context->SuperIndex >= SuperWeaponTypes.Count() ||
            !SuperWeaponTypes[context->SuperIndex] ||
            _stricmp(entry.String, SuperWeaponTypes[context->SuperIndex]->IniName)) return false;
        Cell point = Scen->Get_Waypoint_Cell(waypoint);
        int dx = point.X - context->Location.X, dy = point.Y - context->Location.Y;
        return point != CELL_NONE && abs(dx) <= 5 && abs(dy) <= 5 && dx*dx + dy*dy <= 25;
    }
    case 78: {
        auto *type = Lookup(entry);
        return type && owner && AresRequirements::Reversed(*owner, *type);
    }
    case 80: return context && context->Original && context->Original == Lookup(entry);
    case 81: case 82: {
        auto *type = Lookup(entry);
        if (!type || !owner) return false;
        int count = Count(*owner, *type);
        return id == 81 ? count >= entry.Data.Value : count < entry.Data.Value;
    }
    case 60: case 61: case 86: {
        auto *type = Lookup(entry);
        if (!type) return false;
        if (id == 61) return type->AresOwnedCount == 0;
        return id == 60 ? type->AresOwnedCount >= entry.Data.Value : type->AresOwnedCount <= entry.Data.Value;
    }
    case 87: return parameter && parameter->KeepAliveCount <= 0;
    case 88: return parameter && parameter->KeepAliveBuildings <= 0;
    default: return raised == id;
    }
}

void Pair(TechnoClass &subject, int specific, HouseClass *actor, TechnoClass *source)
{
    Payload context(actor);
    if (actor) subject.Spring_Tag(TEventType(specific), &subject, CELL_NONE, false, source);
    if (subject.IsActive) subject.Spring_Tag(TEventType(specific - 1), &subject);
}

void Damage(ObjectClass &subject, TechnoClass *source, HouseClass *killer, bool fatal)
{
    auto *actor = source ? source->House : nullptr;
    const YR::Common::Combat::Engine::Identity victim(&subject), attacker(source);
    Payload hit(actor);
    if (actor) subject.Spring_Tag(TEventType(84), &subject, CELL_NONE, false, source);
    if (!victim.Matches(&subject)) return;
    if (subject.IsActive) subject.Spring_Tag(TEventType(83), &subject);
    if (!victim.Matches(&subject)) return;
    if (source && !attacker.Matches(source)) source = nullptr;
    if (subject.IsActive && fatal && (killer || actor) && subject.Strength <= 0) {
        Payload context(killer ? killer : actor);
        subject.Spring_Tag(TEventType(85), &subject, CELL_NONE, false, source);
    }
}

bool Abduct(TechnoClass &victim, TechnoClass &abductor, WeaponTypeClass const &weapon, bool temporal)
{
    if (!weapon.Abductor || temporal != weapon.AbductorTemporal || !victim.Is_Foot() ||
        !victim.IsActive || victim.IsInLimbo || victim.Strength <= 0 || victim.Transporter ||
        &victim == &abductor || !abductor.IsActive || abductor.Strength <= 0 || abductor.IsInLimbo ||
        !abductor.House || !victim.House || victim.IsIronCurtained() ||
        (weapon.WarheadPtr && !weapon.WarheadPtr->Affects_House(abductor.House, victim.House))) return false;
    const auto &type = *victim.Techno_Type_Class();
    const auto &carrier = *abductor.Techno_Type_Class();
    if (type.ImmuneToAbduction || victim.HealthRatio > weapon.AbductorBelow ||
        (weapon.AbductorMaxHealth > 0 && victim.Strength > weapon.AbductorMaxHealth) ||
        carrier.MaxPassengers <= 0 || type.Size > carrier.SizeLimit ||
        type.Size > carrier.MaxPassengers - abductor.Cargo.GetTotalSize()) return false;
    auto &passenger = static_cast<FootClass &>(victim);
    const YR::Common::Combat::Engine::Identity captive(&victim), host(&abductor);
    const auto live=[&] { return captive.Matches(&victim) && host.Matches(&abductor) &&
        victim.IsActive && abductor.IsActive && !abductor.IsInLimbo; };
    auto *previous = passenger.House;
    const Coord origin = passenger.PositionCoord;
    HouseClass *recipient = nullptr;
    if (passenger.SpawnOwner || passenger.SlaveOwner)
        recipient = House(HouseTypeClass::From_Name("Special"));
    if (passenger.TemporalTargetingMe && passenger.TemporalTargetingMe->Target == &passenger)
        passenger.TemporalTargetingMe->Detach();
    passenger.Assign_Destination(nullptr, true);
    passenger.Assign_Target(nullptr);
    passenger.ArchiveTarget = nullptr;
    if (passenger.Team) passenger.Team->Remove(&passenger);
    if (passenger.MindControlledBy && passenger.MindControlledBy->CaptureManager)
        passenger.MindControlledBy->CaptureManager->FreeUnit(&passenger);
    if (passenger.CaptureManager) passenger.CaptureManager->FreeAll();
    if (passenger.SpawnOwner && passenger.SpawnOwner->SpawnManager) {
        auto &manager = *passenger.SpawnOwner->SpawnManager;
        for (int i = 0; i < manager.SpawnedNodes.Count(); ++i) {
            auto &slot = *manager.SpawnedNodes[i];
            if (slot.Unit != &passenger) continue;
            slot.Unit = nullptr;
            slot.Status = SPAWN_DEAD;
            slot.SpawnTimer = manager.RegenRate;
            break;
        }
        passenger.SpawnOwner = nullptr;
    }
    if (passenger.SlaveOwner && passenger.SlaveOwner->SlaveManager && passenger.Fetch_RTTI() == RTTI_INFANTRY)
        passenger.SlaveOwner->SlaveManager->LostSlave(static_cast<InfantryClass *>(&passenger));
    if (passenger.SpawnManager) {
        passenger.SpawnManager->KillNodes();
        passenger.SpawnManager->ResetTarget();
    }
    if (passenger.SlaveManager) passenger.SlaveManager->Killed(&abductor);
    if (weapon.AbductorChangeOwner && !type.ImmuneToPsionics && !passenger.Has_Ability(ABILITY_PSIONICS_IMMUNE))
        recipient = abductor.House;
    // Ignore only suppresses the ownership change. Boarding is independent.
    // A denied capture must not supply a driver to the previous owner.
    if (!live()) return true;
    if (!GameExtensions::B3::TransferCaptive(abductor, passenger, recipient, weapon, live)) return true;
    if (!passenger.Limbo()) return false;
    if (!live()) return true;
    passenger.IsOnBridge = false;
    passenger.Next = nullptr;
    passenger.QueueMission(MISSION_SLEEP, true);
    passenger.Transporter = &abductor;
    if (carrier.OpenTopped) abductor.EnteredOpenTopped(&passenger);
    if (!live()) return true;
    abductor.AddPassenger(&passenger);
    if (!live()) return true;
    if (weapon.AbductorAnim) new AnimClass(weapon.AbductorAnim, origin);
    if (passenger.Tag) Pair(passenger, 72, abductor.House, &abductor);
    if (live() && abductor.Tag) Pair(abductor, 74, previous, &passenger);
    return true;
}

void Reverse(TechnoClass &building, TechnoTypeClass const &original)
{
    Payload context(building.House, &original);
    building.Spring_Tag(TEventType(80), &building);
    if (building.IsActive) building.Spring_Tag(TEventType(79), &building);
}

void Super(HouseClass &owner, int superIndex, Cell location, bool active)
{
    if (superIndex < 0 || superIndex >= SuperWeaponTypes.Count()) return;
    Payload context(&owner, nullptr, superIndex, location);
    const YR::Common::Engine::SuperActivation activation(owner, superIndex);
    auto dispatch = [&activation](DynamicVectorClass<TagClass *> &tags, int id) {
        for (int i = tags.Count() - 1; i >= 0; --i)
            if (i < tags.Count() && tags[i] && tags[i]->Spring(TEventType(id))) {
                // One notice per handled tag, after legacy actions and detach.
                // Never touch the tag again or spring it from a notification.
                activation.Handled(id);
            }
    };
    dispatch(owner.HouseTags, active ? 75 : 76);
    if (active) dispatch(LogicTags, 77);
}

void AddPower(HouseClass &owner, int amount)
{
    long long sum = (long long)owner.AuxiliaryPower + amount;
    owner.AuxiliaryPower = int((std::max)(-2147483647LL, (std::min)(sum, 2147483647LL)));
    owner.RecalcPower = true;
}

bool Action(int action, int value, int extra, ObjectClass *subject, TriggerClass *trigger)
{
    switch (action) {
    case 146:
        if (auto *owner = House(value)) {
            AddPower(*owner, extra);
            return true;
        }
        return false;
    case 147: {
        if (!trigger) return false;
        auto *owner = House(value);
        if (!owner && value != -1) return false;
        // Only vehicle and aircraft drivers can be removed. Capture may
        // detach a unit or remove linked units; recheck tag membership.
        auto process = [&](auto &units) {
            for (int i = units.Count() - 1; i >= 0; --i) {
                if (i >= units.Count()) continue;
                auto *unit = units[i];
                if (unit && unit->Tag && unit->Tag->Is_Trigger_Attached(trigger))
                    AresStatus::RemoveDriver(*unit, owner);
            }
        };
        process(Units);
        process(Aircraft);
        return true;
    }
    case 148: Set_EVA_Index(value); return true;
    case 149:
        if (!subject || !subject->Is_Techno()) return false;
        static_cast<TechnoClass *>(subject)->Group = value;
        return true;
    }
    return false;
}
}
