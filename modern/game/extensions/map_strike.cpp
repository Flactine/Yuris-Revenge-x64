// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "map_strike.h"
#include "strike_api.h"
#include "map_rules.h"
#include "map_events.h"
#include "service_lookup.h"
#include "game/engine_super.h"
#include "game/spawn.h"
#include "globals.h"
#include "_map.h"
#include "map.h"
#include "scenario.h"
#include "house.h"
#include "houstype.h"
#include "super.h"
#include "suprtype.h"
#include "taction.h"
#include <algorithm>

HouseClass* __fastcall FUN_00510ED0(int index);

namespace GameExtensions::MapStrike {
namespace {
const PhobosMapStrikeV1* Api()
{
    const auto* api = Lookup<PhobosMapStrikeV1>(PH_STRIKE_SERVICE, 1);
    return api && api->semantics == 1 && api->plan ? api : nullptr;
}

int32_t __cdecl Resolve(void*, int32_t code)
{
    if (code < 0) return -1;
    const auto* h = code >= 4475 && code <= 4482 ? FUN_00510ED0(code) : HouseClass::FindByCountryIndex(code);
    return h && unsigned(h->HeapID) < unsigned(Houses.Count()) && Houses[h->HeapID] == h ? h->HeapID : -1;
}

int32_t __cdecl Traits(void*, int32_t slot)
{
    auto* h = unsigned(slot) < unsigned(Houses.Count()) ? Houses[slot] : nullptr;
    if (!h || !h->Class) return 0;
    return PH_STRIKE_VALID | (h->Class->IsMultiplayPassive ? PH_STRIKE_NEUTRAL : 0) |
        (h->Is_Human_Player() ? PH_STRIKE_HUMAN : 0) | (h->IsDefeated ? PH_STRIKE_DEFEATED : 0) |
        (YR::Spawn::IsInitialObserver(h) ? PH_STRIKE_OBSERVER : 0);
}

int32_t __cdecl Waypoint(void*, int32_t index, int32_t* x, int32_t* y)
{
    if (!x || !y || !Scen->Is_Valid_Waypoint(index)) return 0;
    const auto cell = Scen->Get_Waypoint_Cell(index);
    if (!Map.Is_Valid(cell)) return 0;
    *x = cell.X;
    *y = cell.Y;
    return 1;
}

int32_t __cdecl Draw(void*, int32_t low, int32_t high, int32_t* out)
{
    if (!out || low > high || int64_t(high) - low >= INT32_MAX ||
        !Scen->RandomNumber.Valid_State() || Scen->RandomNumber.unknown_00) return 0;
    *out = Scen->RandomNumber(low, high);
    return 1;
}
}

bool Available() { return Api() && MapEvents::Available(); }

void Execute(const TActionClass& entry)
{
    if (!MapRules::Active() || !Available()) return;
    const auto& args = entry.TriggerRect;
    const int index = args.X;
    if (unsigned(index) >= unsigned(SuperWeaponTypes.Count()) || !SuperWeaponTypes[index]) return;
    // Intersection of In_Radar and In_Local_Radar(cell, false), in inclusive
    // coordinates. Each difference has equally many sums of matching parity.
    const int width = Map.PlayRect.Width, height = Map.PlayRect.Height;
    const auto& r = Map.LocalRect;
    if (width <= 0 || height <= 0 || r.Width <= 0 || r.Height <= 0 ||
        r.X < 0 || r.Y < 0 || width > MAP_CELL_W || height > MAP_CELL_H ||
        r.X > width || r.Y > height || r.Width > width || r.Height > height) return;
    const PH_StrikeOps ops{nullptr, Houses.Count(), SuperWeaponTypes.Count(),
        width + 2*r.Y + 1, width + 2*(std::min)(height, r.Y + r.Height + 1),
        2*r.X - width + 1, 2*(std::min)(width, r.X + r.Width) - width - 1,
        Resolve, Traits, Waypoint, Draw};
    PH_StrikePlan result{};
    if (Api()->plan(&ops, entry.Action, index, args.Y, args.Width, args.Height, &result) != 1 ||
        unsigned(result.slot) >= unsigned(Houses.Count()) || unsigned(result.x) >= MAP_CELL_W ||
        unsigned(result.y) >= MAP_CELL_H) return;
    const Cell cell(result.x, result.y);
    auto* h = Houses[result.slot];
    if (!h || index >= h->SuperWeapon.Count() || !Map.In_Local_Radar(cell, false)) return;
    auto* sw = h->SuperWeapon[index];
    if (sw && sw->House == h && sw->Class == SuperWeaponTypes[index])
        YR::Common::SuperWeapons::Engine::ExecuteMapStrike(*sw, cell);
}
}
