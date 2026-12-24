// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_payload.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/unit_spawn.h"
#include "ares_drop.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "house.h"
#include "globals.h"
#include "infantry.h"
#include "swizzle.h"
#include <climits>
#include <cstdlib>

bool TechnoTypeClass::Has_Room(CargoClass const &cargo, TechnoTypeClass const *candidate) const
{
    if (!Passengers.Permits(candidate) || MaxPassengers <= 0) return false;
    // Aircraft retain their original seat-only admission check.
    const auto kind = Fetch_RTTI();
    if (kind != RTTI_AIRCRAFTTYPE && candidate->Size > SizeLimit) return false;
    if (kind != RTTI_UNITTYPE || !PassengersBySize) return cargo.How_Many() < MaxPassengers;
    return cargo.GetTotalSize() + candidate->Size <= MaxPassengers;
}

namespace AresPayload {
bool Boarding::Permits(TechnoTypeClass const *candidate) const
{
    return candidate && (!Allowed.Any() || Allowed.ContainsType(*candidate))
        && (!Disallowed.Any() || !Disallowed.ContainsType(*candidate));
}

void Boarding::Read(CCINIClass const &ini, char const *section)
{
    Allowed.Read(ini, section, "Passengers.Allowed", true);
    Disallowed.Read(ini, section, "Passengers.Disallowed", true);
}

HRESULT Boarding::Load(IStream *stream)
{
    auto hr = Allowed.Words.Load(stream);
    return FAILED(hr) ? hr : Disallowed.Words.Load(stream);
}

HRESULT Boarding::Save(IStream *stream) const
{
    auto hr = Allowed.Words.Save(stream);
    return FAILED(hr) ? hr : Disallowed.Words.Save(stream);
}

int SelfHeal::Frames(double minutes)
{
    const double frames = minutes * TICKS_PER_MINUTE;
    if (!(frames >= 1)) return 1;
    return frames >= INT_MAX ? INT_MAX : int(frames);
}

static double Fraction(CCINIClass const &ini, char const *section, char const *key, double fallback)
{
    // Keep double precision when converting minutes to whole frames and percentages to HP.
    char value[64];
    if (!ini.Get_String(section, key, "", value, sizeof(value))) return fallback;
    char *end;
    const double parsed = strtod(value, &end);
    if (end == value || !(parsed >= 0)) return end == value ? fallback : 0.;
    return *end == '%' ? parsed / 100. : parsed;
}

void SelfHeal::Read(CCINIClass const &ini, char const *section)
{
    if (ini.Is_Present(section, "SelfHealing.Rate"))
        Interval = Frames(Fraction(ini, section, "SelfHealing.Rate", 0));
    CombatDelay = ini.Get_Int(section, "SelfHealing.CombatDelay", CombatDelay);
    if (CombatDelay < 0) CombatDelay = 0;
    static char const *const amounts[] = {"SelfHealing.RookieAmount", "SelfHealing.VeteranAmount", "SelfHealing.EliteAmount"};
    static char const *const limits[] = {"SelfHealing.RookieMax", "SelfHealing.VeteranMax", "SelfHealing.EliteMax"};
    const bool commonAmount = ini.Is_Present(section, "SelfHealing.Amount");
    const bool commonLimit = ini.Is_Present(section, "SelfHealing.Max");
    for (int i = 0; i < 3; ++i) {
        const int n = ini.Get_Int(section, commonAmount ? "SelfHealing.Amount" : amounts[i], Amount[i]);
        Amount[i] = n > 0 ? n : 0;
        const double limit = Fraction(ini, section, commonLimit ? "SelfHealing.Max" : limits[i], Limit[i]);
        Limit[i] = limit < 1. ? limit : 1.;
    }
}

void Manifest::Read(CCINIClass const &ini, TechnoTypeClass const &type)
{
    // Infantry use the same ordered manifest. A later map layer may add
    // capacity without repeating the list, so defer admission until placement.
    if (ini.Is_Present(type.Name(), "InitialPayload.Types")) {
        AresDrop::ReadUnits(ini, type.Name(), "InitialPayload.Types", Types);
        if (Types.Count() == 1 && !Types[0]) Types.Clear();
    }
    if (ini.Is_Present(type.Name(), "InitialPayload.Nums"))
        Counts = ini.Get_IntList(type.Name(), "InitialPayload.Nums", TypeList<int>());
}

void Manifest::Detach(AbstractClass const *target)
{
    if (!Types.Count() || (target->Fetch_RTTI() != RTTI_INFANTRYTYPE && target->Fetch_RTTI() != RTTI_UNITTYPE)) return;
    for (int i = 0; i < Types.Count(); ++i) if (Types[i] == target) Types[i] = nullptr;
}

void Manifest::Apply(TechnoClass &host) const
{
    if (host.InitialPayloadApplied || !Types.Count() || !host.House) return;
    host.InitialPayloadApplied = true;
    const auto kind = host.Fetch_RTTI();
    if (kind != RTTI_BUILDING && kind != RTTI_UNIT && kind != RTTI_AIRCRAFT && kind != RTTI_INFANTRY) return;
    auto *building = kind == RTTI_BUILDING ? static_cast<BuildingClass *>(&host) : nullptr;
    const bool garrison = building && building->Class->CanBeOccupied;
    if (building && !garrison && !building->Class->InfantryAbsorb) return;
    const auto *carrier = host.Techno_Type_Class();
    const int capacity = garrison ? building->Class->MaxNumberOccupants : carrier->MaxPassengers;
    const int used = garrison ? building->Occupants.Count() : host.Cargo.How_Many();
    if (capacity <= used) return;

    // InitialPayload counts objects. Manual boarding performs the separate size checks.
    int room = capacity - used;
    int slot=used;
    if (kind==RTTI_INFANTRY) {
        room=GameExtensions::Battle::InfantrySeats(host,room);
        if (!room) return;
    }
    FootClass *head = nullptr, *first = nullptr;
    for (int i = 0; i < Types.Count() && room; ++i) {
        auto *type = Types[i];
        if (!type || type==carrier || (type->InitialPayload.Types.Count() &&
            (type->Fetch_RTTI()!=RTTI_INFANTRYTYPE || type->MaxPassengers>0))) continue;
        if (type->Fetch_RTTI() != RTTI_INFANTRYTYPE && (building || type->Fetch_RTTI() != RTTI_UNITTYPE)) continue;
        const int n = Counts.Count() ? Counts[i < Counts.Count() ? i : Counts.Count() - 1] : 1;
        if (n<=0) continue;
        const int limit=(std::min)(room,n);
        const int amount=GameExtensions::Battle::UnitRule(YR_B_RULE_LOAD_COUNT,host,nullptr,
            limit,0,limit,type->Fetch_Heap_ID(),type->Fetch_RTTI());
        for (int left = amount; left > 0; --left) {
            auto create=[&]() {
                // Spawned infantry payload is not another scenario entry.
                struct Placement {
                    int saved;
                    explicit Placement(bool nested) : saved(ScenarioInit) { if (nested) ScenarioInit=0; }
                    ~Placement() { ScenarioInit=saved; }
                } placement(kind==RTTI_INFANTRY);
                return static_cast<FootClass *>(type->Create_One_Of(host.House));
            };
            auto* passenger=create();
            if (!passenger) break;
            if (!passenger->IsInLimbo && !passenger->Limbo()) {
                delete passenger;
                break;
            }
            if (garrison) {
                if (!building->Occupants.Add(static_cast<InfantryClass *>(passenger))) {
                    delete passenger;
                    return;
                }
            } else {
                if (building) {
                    passenger->Absorbed = true;
                    if (passenger->CountedAsOwnedSpecial) {
                        --host.House->CurInfantry;
                        passenger->CountedAsOwnedSpecial = false;
                    }
                } else {
                    // Preloaded riders never entered the map under their own movement zone.
                    passenger->IsInPlayfield = true;
                    passenger->Transporter = &host;
                    if (kind==RTTI_INFANTRY) passenger->IsInTransport=true;
                    GameExtensions::Units::InitialRider(host,*passenger,slot++);
                    if (carrier->OpenTopped) {
                        passenger->Set_Coord(host.PositionCoord);
                        host.EnteredOpenTopped(passenger);
                    }
                }
                if (!first) first = passenger;
                passenger->Next = head;
                head = passenger;
            }
            --room;
        }
    }
    // One attach preserves the stock LIFO order without recounting the cargo for every entry.
    if (!head) return;
    host.Cargo.Attach(head);
    if (building) {
        if (building->Class->ExtraPower > 0) host.House->RecalcPower = true;
    } else if (carrier->Gunner && !used) {
        static_cast<FootClass &>(host).ReceiveGunner(first);
    }
}

void Manifest::CRC(CRCEngine &crc) const
{
    crc(Types.Count());
    for (int i = 0; i < Types.Count(); ++i) {
        crc(Types[i] ? int(Types[i]->Fetch_RTTI()) : -1);
        crc(Types[i] ? Types[i]->Fetch_Heap_ID() : -1);
    }
    crc(Counts.Count());
    for (int i = 0; i < Counts.Count(); ++i) crc(Counts[i]);
}

HRESULT Manifest::Load(IStream *stream)
{
    auto hr = Types.Load(stream);
    if (FAILED(hr) || FAILED(hr = Counts.Load(stream))) return hr;
    for (int i = 0; i < Types.Count(); ++i) Swizzle_Pointer(&Types[i]);
    return S_OK;
}

HRESULT Manifest::Save(IStream *stream) const
{
    auto hr = Types.Save(stream);
    return FAILED(hr) ? hr : Counts.Save(stream);
}
}
