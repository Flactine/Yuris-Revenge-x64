// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "ares_delivery.h"
#include "_map.h"
#include "_rules.h"
#include "airctype.h"
#include "building.h"
#include "builtype.h"
#include "ccini.h"
#include "cell.h"
#include "foot.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infatype.h"
#include "infantry.h"
#include "map.h"
#include "mission.h"
#include "rules.h"
#include "scenario.h"
#include "side.h"
#include "super.h"
#include "suprtype.h"
#include "swizzle.h"
#include "unittype.h"
#include "inline.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>

int __fastcall Create_Spy_Planes(HouseClass *, int, int, MissionType, AbstractClass *, AbstractClass *);

namespace AresDelivery {
namespace {
AircraftTypeClass const *Aircraft(char const *name)
{
    int id = AircraftTypeClass::From_Name(name);
    return id >= 0 && id < AircraftTypes.Count() ? AircraftTypes[id] : nullptr;
}

void ReadUnits(CCINIClass const &ini, char const *section, char const *key, AresDrop::Units &units, bool pods)
{
    units.Clear();
    char text[INIClass::MAX_LINE_LENGTH], *ctx = nullptr;
    ini.Get_String(section, key, "", text, sizeof(text));
    for (auto name = strtok_s(text, ", \t", &ctx); name; name = strtok_s(nullptr, ", \t", &ctx)) {
        int inf = InfantryTypeClass::From_Name(name);
        if (inf >= 0 && inf < InfantryTypes.Count()) units.Add(InfantryTypes[inf]);
        else if (!pods) {
            int id = UnitTypeClass::From_Name(name);
            if (id >= 0 && id < UnitTypes.Count()) units.Add(UnitTypes[id]);
            else if (auto air = Aircraft(name)) units.Add(air);
            else {
                int b = BuildingTypeClass::From_Name(name);
                if (b >= 0 && b < BuildingTypes.Count()) units.Add(BuildingTypes[b]);
            }
        }
    }
}

using Key = std::pair<int, int>;
Key Index(Plane const &p) { return { p.Scope, p.Number }; }

Plane const *Find(Config const &data, int scope, int n)
{
    int lo = 0, hi = data.Planes.Count();
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        if (Index(data.Planes[mid]) < Key{scope, n}) lo = mid + 1;
        else hi = mid;
    }
    return lo < data.Planes.Count() && Index(data.Planes[lo]) == Key{scope, n} ? &data.Planes[lo] : nullptr;
}

bool ParseKey(char const *key, int &scope, int &number, char const *&field)
{
    if (_strnicmp(key, "ParaDrop.", 9)) return false;
    scope = 0;
    number = 1;
    field = key + 9;
    if (auto dot = std::strchr(field, '.')) {
        if (_strnicmp(field, "Plane", 5) || field[5] < '0' || field[5] > '9') {
            char id[128];
            auto len = dot - field;
            if (!len || len >= sizeof(id)) return false;
            std::memcpy(id, field, len);
            id[len] = 0;
            int country = HouseTypeClass::From_Name(id);
            if (country >= 0) scope = country + 1;
            else {
                int side = SideClass::From_Name(id);
                if (side < 0) return false;
                scope = -(side + 1);
            }
            field = dot + 1;
        }
        if (!_strnicmp(field, "Plane", 5)) {
            if (field[5] < '1' || field[5] > '9') return false;
            char *end = nullptr;
            auto value = std::strtol(field + 5, &end, 10);
            if (*end != '.' || value < 2 || value == LONG_MAX) return false;
            number = int(value);
            field = end + 1;
        }
    }
    return !_stricmp(field, "Aircraft") || !_stricmp(field, "Types") ||
        (number == 1 && !_stricmp(field, "Count"));
}

void ReadPlanes(Config &data, CCINIClass &ini, char const *section)
{
    auto sec = ini.Find_Section(section);
    if (!sec) return;
    std::map<Key, Plane> defs;
    for (int i = 0; i < data.Planes.Count(); ++i) defs.emplace(Index(data.Planes[i]), data.Planes[i]);
    // Process only keys actually present. Never expand a count into an array of overrides.
    for (auto e = sec->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
        int scope, number;
        char const *field;
        if (!e->Entry || !ParseKey(e->Entry, scope, number, field)) continue;
        auto &p = defs.try_emplace({scope, number}, Plane{scope, number, -1, 0, 0, nullptr}).first->second;
        if (!_stricmp(field, "Aircraft")) {
            char name[128];
            ini.Get_String(section, e->Entry, "", name, sizeof(name));
            p.Aircraft = Aircraft(name);
        } else if (!_stricmp(field, "Count")) {
            p.Count = ini.Get_Int(section, e->Entry, p.Count);
        } else {
            char num[256];
            std::snprintf(num, sizeof(num), "%.*sNum", int(field - e->Entry), e->Entry);
            if (!ini.Is_Present(section, num)) continue;
            AresDrop::Units units;
            AresDrop::ReadUnits(ini, section, e->Entry, units);
            auto counts = ini.Get_IntList(section, num, TypeList<int>());
            if (units.Count() != counts.Count()) continue;
            p.First = data.Payload.Count();
            p.Size = units.Count();
            for (int i = 0; i < p.Size; ++i) {
                data.Payload.Add(units[i]);
                data.Counts.Add(counts[i]);
            }
        }
    }
    // Compact after map overrides. No stale payloads in saves or network CRC.
    AresDrop::Units types;
    TypeList<int> counts;
    data.Planes.Clear();
    for (auto const &item : defs) {
        auto p = item.second;
        int start = types.Count();
        for (int i = 0; i < p.Size; ++i) {
            types.Add(data.Payload[p.First + i]);
            counts.Add(data.Counts[p.First + i]);
        }
        p.First = start;
        data.Planes.Add(p);
    }
    data.Payload = types;
    data.Counts = counts;
}
}

Config::Config() : Spy(nullptr), Mission(MISSION_SPYPLANE_APPROACH), Minimum(-1), Maximum(-1),
    Owner(0), Veterancy(2), BaseNormal(true), OwnPods(false), OwnSpy(false) {}

void Config::Read(CCINIClass &ini, SuperWeaponTypeClass &type)
{
    auto name = type.Name();
    char text[128];
    switch (type.Type) {
    case SUPER_PARA_DROP:
    case SUPER_AMER_PARA_DROP:
        ReadPlanes(*this, ini, name);
        break;
    case SUPER_SPY_PLANE:
        if (ini.Is_Present(name, "SpyPlane.Type")) {
            ini.Get_String(name, "SpyPlane.Type", "", text, sizeof(text));
            Spy = Aircraft(text);
            OwnSpy = true;
        } else if (!OwnSpy) Spy = Aircraft("SPYP");
        if (ini.Get_String(name, "SpyPlane.Mission", "", text, sizeof(text))) {
            auto mission = MissionClass::Mission_From_Name(text);
            if (mission != MISSION_NONE) Mission = mission;
        }
        break;
    case SUPER_DROP_POD:
        Minimum = ini.Get_Int(name, "DropPod.Minimum", Minimum);
        Maximum = ini.Get_Int(name, "DropPod.Maximum", Maximum);
        Veterancy = ini.Get_Float(name, "DropPod.Veterancy", Veterancy);
        if (ini.Is_Present(name, "DropPod.Types")) {
            OwnPods = true;
            ReadUnits(ini, name, "DropPod.Types", Pods, true);
        }
        break;
    case SUPER_UNIT_DELIVERY:
        if (ini.Is_Present(name, "Deliver.Types")) ReadUnits(ini, name, "Deliver.Types", Delivery, false);
        BaseNormal = ini.Get_Bool(name, "Deliver.BaseNormal", BaseNormal);
        if (ini.Get_String(name, "Deliver.Owner", "", text, sizeof(text)))
            Owner = !_stricmp(text, "civilian") ? 1 : !_stricmp(text, "neutral") ? 2 :
                !_stricmp(text, "special") ? 3 : 0;
        break;
    default: break;
    }
}

void Config::Clear()
{
    Planes.Clear();
    Payload.Clear();
    Counts.Clear();
    Pods.Clear();
    Delivery.Clear();
}

void Config::Detach(AbstractClass const *target)
{
    if (!target) return;
    if (Spy == target) Spy = nullptr;
    if (target->Fetch_RTTI() == RTTI_AIRCRAFTTYPE)
        for (int i = 0; i < Planes.Count(); ++i) if (Planes[i].Aircraft == target) Planes[i].Aircraft = nullptr;
    auto clear = [target](AresDrop::Units &list) {
        for (int i = 0; i < list.Count(); ++i) if (list[i] == target) list[i] = nullptr;
    };
    clear(Payload);
    clear(Pods);
    clear(Delivery);
}

void Config::CRC(CRCEngine &crc) const
{
    crc(Spy ? int(Spy->HeapID) : -1);
    crc(Mission); crc(Minimum); crc(Maximum); crc(Owner); crc(Veterancy);
    crc(BaseNormal); crc(OwnPods); crc(OwnSpy);
    crc(Planes.Count());
    for (int i = 0; i < Planes.Count(); ++i) {
        auto &p = Planes[i];
        crc(p.Scope); crc(p.Number); crc(p.Count); crc(p.First); crc(p.Size);
        crc(p.Aircraft ? int(p.Aircraft->HeapID) : -1);
    }
    auto hash = [&](AresDrop::Units const &list) {
        crc(list.Count());
        for (int i = 0; i < list.Count(); ++i) {
            crc(list[i] ? int(list[i]->Fetch_RTTI()) : -1);
            crc(list[i] ? list[i]->Fetch_Heap_ID() : -1);
        }
    };
    hash(Payload); hash(Pods); hash(Delivery);
    for (int i = 0; i < Counts.Count(); ++i) crc(Counts[i]);
}

HRESULT Config::Save(IStream *stream) const
{
    auto hr = Planes.Save(stream);
    if (FAILED(hr) || FAILED(hr = Payload.Save(stream)) || FAILED(hr = Counts.Save(stream))
        || FAILED(hr = Pods.Save(stream))) return hr;
    return Delivery.Save(stream);
}

HRESULT Config::Load(IStream *stream)
{
    new (&Planes) TypeList<Plane>();
    new (&Payload) AresDrop::Units();
    new (&Counts) TypeList<int>();
    new (&Pods) AresDrop::Units();
    new (&Delivery) AresDrop::Units();
    auto hr = Planes.Load(stream);
    if (FAILED(hr) || FAILED(hr = Payload.Load(stream)) || FAILED(hr = Counts.Load(stream)) ||
        FAILED(hr = Pods.Load(stream)) || FAILED(hr = Delivery.Load(stream))) return hr;
    if (Payload.Count() != Counts.Count()) return E_FAIL;
    int start = 0;
    for (int i = 0; i < Planes.Count(); ++i) {
        auto &p = Planes[i];
        if (p.First != start || p.Size < 0 || p.Size > Counts.Count() - start || p.Number <= 0 ||
            (i && Index(Planes[i - 1]) >= Index(p))) return E_FAIL;
        start += p.Size;
    }
    if (start != Counts.Count()) return E_FAIL;
    Swizzle_Pointer(&Spy);
    for (int i = 0; i < Planes.Count(); ++i) Swizzle_Pointer(&Planes[i].Aircraft);
    auto fix = [](AresDrop::Units &list) {
        for (int i = 0; i < list.Count(); ++i) Swizzle_Pointer(&list[i]);
    };
    fix(Payload); fix(Pods); fix(Delivery);
    return S_OK;
}

int Config::Number(HouseClass const &owner) const
{
    if (!owner.Class) return 0;
    const int scopes[] = {int(owner.Class->House) + 1, -int(owner.Class->Side) - 1, 0};
    for (int scope : scopes) {
        auto p = Find(*this, scope, 1);
        if (p && p->Count >= 0) return p->Count;
    }
    return 1;
}

AircraftTypeClass const *Config::Resolve(HouseClass const &owner, int number, bool american, AresDrop::Manifest &cargo) const
{
    cargo = {};
    if (!owner.Class || number < 1) return nullptr;
    const int scopes[] = {int(owner.Class->House) + 1, -int(owner.Class->Side) - 1, 0};
    AircraftTypeClass const *air = nullptr;
    for (int n = number; ; n = 1) {
        for (int scope : scopes) {
            auto p = Find(*this, scope, n);
            if (!p) continue;
            if (!air) air = p->Aircraft;
            if (!cargo.Counts && p->Size) cargo = {&Payload, nullptr, &Counts, p->First, p->Size};
            if (air && cargo.Counts) return air;
        }
        if (n == 1) break;
    }
    if (!cargo.Counts) cargo = AresDrop::Resolve(owner, american);
    return air ? air : AresDrop::Plane(owner);
}


namespace {
HouseClass *Recipient(HouseClass &owner, int choice)
{
    if (!choice) return &owner;
    auto civilian = choice == 1 ? SideClass::From_Name("Civilian") : SIDE_NONE;
    auto country = choice == 1 ? HOUSE_NONE : HouseTypeClass::From_Name(choice == 2 ? "Neutral" : "Special");
    for (int i = 0; i < Houses.Count(); ++i) {
        auto h = Houses[i];
        if (!h || !h->Class) continue;
        if (choice == 1 ? civilian >= 0 && h->Class->Side == civilian : country >= 0 && h->Class->House == country)
            return h;
    }
    return &owner;
}

bool Deliver(Config const &data, HouseClass &owner, Cell const &target)
{
    auto house = Recipient(owner, data.Owner);
    bool placed = false;
    Cell squad = target;
    for (int i = 0; i < data.Delivery.Count(); ++i) {
        auto type = data.Delivery[i];
        if (!type) continue;
        bool infantry = type->Fetch_RTTI() == RTTI_INFANTRYTYPE;
        bool air = type->Fetch_RTTI() == RTTI_AIRCRAFTTYPE;
        auto b = type->Fetch_RTTI() == RTTI_BUILDINGTYPE ? static_cast<BuildingTypeClass const *>(type) : nullptr;
        const Point2D dims = b ? Point2D(b->Width(), b->Height(true)) : Point2D(1, 1);
        auto speed = air || (b && type->Speed != SPEED_FLOAT) ? SPEED_TRACK : type->Speed;
        auto zone = b || air ? MZONE_NORMAL : type->MZone;
        Cell loc = infantry ? squad : target - Cell(dims.X / 2, dims.Y / 2);
        Coord pos = COORD_NONE;
        // Reuse an infantry cell while a free subspot remains.
        if (infantry && Map.In_Radar(loc) && Map[loc].Is_Clear_To_Move(speed, true, false, -1, zone))
            pos = Map[loc].Closest_Free_Spot(Map[loc].Center_Coord());
        if (pos == COORD_NONE) {
            if (!b || !b->IsCanPlaceAnywhere)
                loc = Map.Nearby_Location(loc, speed, -1, zone, false, dims, true, false, false,
                    false, CELL_NONE, false, b && speed != SPEED_FLOAT);
            if (loc == CELL_NONE || !Map.In_Radar(loc) || (b && !b->Legal_Placement(loc, house))) continue;
            pos = Map[loc].Center_Coord();
            if (infantry) pos = Map[loc].Closest_Free_Spot(pos);
            if (pos == COORD_NONE) continue;
        }
        auto obj = static_cast<TechnoClass *>(type->Create_One_Of(house));
        if (!obj) continue;
        if (b) {
            auto& site = *static_cast<BuildingClass *>(obj);
            site.DeliveryNoBase = !data.BaseNormal;
            // Match the construction-enabled map action. Start before Unlimbo
            // so entry callbacks see the construction mission, not a guard.
            if (site.HasBuildupData && !b->ToOverlay && !b->IsWall) {
                site.QueueMission(MISSION_CONSTRUCTION, false);
                site.Commence();
            } else site.QueueMission(MISSION_GUARD, false);
        } else obj->QueueMission(house->Is_Human_Player() ? MISSION_GUARD_AREA : MISSION_HUNT, false);
        if (!obj->Unlimbo(pos, DIR_N)) {
            obj->Delete_Me();
            continue;
        }
        placed = true;
        if (infantry) squad = loc;
        if (!b && (type->BalloonHover || type->JumpJet)) obj->Scatter(COORD_NONE, true, false);
    }
    return placed;
}

bool DropPods(Config const &data, HouseClass &owner, Cell cell)
{
    int count = data.OwnPods ? data.Pods.Count() : Rule->DropPodTypes.Count();
    int low = data.Minimum >= 0 ? data.Minimum : Rule->DropPodMinimum;
    int high = data.Maximum >= 0 ? data.Maximum : Rule->DropPodMaximum;
    if (!count || low < 0 || high < low || high > MAP_CELL_TOTAL) return false;
    int remaining = Scen->RandomNumber(low, high);
    int requested = remaining;
    const float rank = float(data.Veterancy < Rule->VeteranCap ? data.Veterancy : Rule->VeteranCap);
    for (int tries = 3 * requested; tries && remaining; --tries) {
        int i = Scen->RandomNumber(0, count - 1);
        auto type = data.OwnPods ? data.Pods[i] : Rule->DropPodTypes[i];
        if (!type || type->Fetch_RTTI() != RTTI_INFANTRYTYPE) continue;
        Cell landing = Map.Nearby_Location(cell, SPEED_WHEEL, -1, MZONE_NORMAL, false, Point2D(1, 1),
            false, false, false, false);
        if (landing != CELL_NONE && Map.In_Radar(landing)) {
            cell = landing;
            auto foot = static_cast<FootClass *>(type->Create_One_Of(&owner));
            if (!foot) break;
            if (rank > foot->Veterancy.Experience) foot->Veterancy.Experience = rank;
            foot->Link_DropPod();
            foot->Locomotion->Move_To(Map[landing].Center_Coord());
            if (foot->IsInLimbo) foot->Delete_Me();
            else if (!--remaining) break;
        }
        int start = Scen->RandomNumber(0, 7);
        for (int j = 0; j < 8; ++j) {
            auto neighbour = Map[cell].Adjacent_Cell(FacingType((start + j) & 7)).CellID;
            if (Map.In_Radar(neighbour) && Map[neighbour].Is_Clear_To_Move(SPEED_FOOT, false, false)) {
                cell = neighbour;
                break;
            }
        }
    }
    return requested > remaining;
}
}

bool Handles(SuperWeaponTypeClass const &type)
{
    return type.Type == SUPER_PARA_DROP || type.Type == SUPER_AMER_PARA_DROP ||
        type.Type == SUPER_SPY_PLANE || type.Type == SUPER_DROP_POD || type.Type == SUPER_UNIT_DELIVERY;
}

bool Launch(SuperClass &sw, Cell const &cell, bool)
{
    if (!sw.Class || !sw.House || !Map.In_Radar(cell)) return false;
    auto &type = *sw.Class;
    auto &data = type.Delivery;
    auto &owner = *sw.House;
    switch (type.Type) {
    case SUPER_SPY_PLANE: {
        if (!data.Spy || type.SpyPlaneCount <= 0) return false;
        auto mission = MissionType(data.Mission);
        AbstractClass *target = &Map[cell], *nav = nullptr;
        if (mission == MISSION_MOVE) {
            nav = target;
            target = nullptr;
        } else if (mission == MISSION_ATTACK) {
            if (auto object = Map[cell].Cell_Techno()) target = object;
        }
        return Create_Spy_Planes(&owner, data.Spy->HeapID, type.SpyPlaneCount, mission, target, nav) > 0;
    }
    case SUPER_PARA_DROP:
    case SUPER_AMER_PARA_DROP: {
        auto target = &Map[cell];
        if (target->Is_Tile_Water()) {
            Cell nearCell = Map.Nearby_Location(cell, SPEED_FOOT);
            if (nearCell != CELL_NONE && Map.In_Radar(nearCell) && !Map[nearCell].Is_Tile_Water()) target = &Map[nearCell];
        }
        bool sent = false;
        int total = data.Number(owner);
        if (total > MAP_CELL_TOTAL) return false;
        for (int i = 1; i <= total; ++i) {
            AresDrop::Manifest cargo;
            auto plane = data.Resolve(owner, i, type.Type == SUPER_AMER_PARA_DROP, cargo);
            if (plane && cargo.Size() && AresDrop::Send(owner, *target, plane, cargo)) sent = true;
        }
        return sent;
    }
    case SUPER_UNIT_DELIVERY: return Deliver(data, owner, cell);
    case SUPER_DROP_POD: return DropPods(data, owner, cell);
    default: return false;
    }
}

int Distance(RulesClass const &rules, int offset, bool friendly)
{
    int base = friendly && rules.AIFriendlyDistance != INT_MIN ? rules.AIFriendlyDistance : rules.AISafeDistance;
    auto cells = static_cast<long long>(base) + offset;
    return cells < -MAP_CELL_W ? -MAP_CELL_W : cells > MAP_CELL_W ? MAP_CELL_W : int(cells);
}

bool Iron(HouseClass &owner, Cell const &cell, int group)
{
    bool wait = false;
    for (int i = 0; i < owner.SuperWeapon.Count(); ++i) {
        auto sw = owner.SuperWeapon[i];
        if (!sw || !sw->Is_Present() || sw->Class->SW.Group != group || !AresSW::IronTarget(*sw->Class)) continue;
        if (sw->Is_Ready() && !sw->IsSuspended && (!sw->Class->IsPowered || owner.Power_Fraction() >= 1.0)) {
            if (AresSW::Fire(*sw, cell, false)) return true;
            continue;
        }
        int duration = sw->GetRechargeTime();
        if (duration > 0 && duration - sw->Control.Value() >= Rule->AIMinorSuperReadyPercent * duration) wait = true;
    }
    return !wait;
}
}
