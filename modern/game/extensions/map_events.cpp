// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "map_events.h"
#include "map_events_api.h"
#include "attach_runtime.h"
#include "map_rules.h"
#include "script_lists.h"
#include "service_lookup.h"
#include "globals.h"
#include "tevent.h"
#include "techno.h"
#include "game/common_counts.h"
#include "game/building_index.h"

HouseClass* __fastcall FUN_00510ED0(int index);

namespace GameExtensions::MapEvents {
namespace {
const PhobosMapEventsV1* Api()
{
    const auto* api = Lookup<PhobosMapEventsV1>(PH_MAP_EVENTS_SERVICE, 1);
    return api && api->semantics == 1 && api->evaluate ? api : nullptr;
}

struct Context {
    TEventClass& event;
    const HouseClass* owner;
    const TechnoClass* entrant;
};

const HouseClass* Resolve(int index)
{
    if (index >= 4475 && index <= 4482) return FUN_00510ED0(index);
    return index >= 0 ? HouseClass::FindByCountryIndex(index) : nullptr;
}

int32_t __cdecl Owns(void* data, int32_t house, const char* name)
{
    auto& event = static_cast<Context*>(data)->event;
    // The cached lookup belongs to this event only. A foreign name cannot
    // reuse its positive or negative result (especially for event 602).
    if (!name || !(event.String==name)) return -1;
    // One name resolution per event, including failed lookups. The native
    // event clears the non-owning cache on detach, read and reconstruction.
    if (!event.TypeLookedUp) {
        event.TypeLookedUp = true;
        for (int i = TechnoTypes.Count() - 1; i >= 0; --i) {
            const auto* type = TechnoTypes[i];
            if (type && event.String == type->Name()) {
                event.ResolvedType = type;
                break;
            }
        }
    }
    const auto* type = event.ResolvedType;
    if (!type) return -1;
    const auto* owner = Resolve(house);
    if (!owner) return -1;
    const auto key = YR::Common::TypeKey::From(*type);
    if (key.category == RTTI_BUILDINGTYPE) {
        if (type->DontScore) return BuildingIndex::HasUnscored(owner, key.id);
        return YR::Common::Active(*owner, key) > 0;
    }
    return YR::Common::Owned(*owner, key) > 0;
}

int32_t __cdecl MatchesHouse(void* data, int32_t house)
{
    const auto& ctx = *static_cast<Context*>(data);
    const auto* target = house == -2 ? ctx.owner : Resolve(house);
    return target && ctx.entrant->House == target;
}

int32_t __cdecl MatchesType(void* data, const char* text)
{
    const auto& ctx = *static_cast<Context*>(data);
    if (ctx.event.Event == EffectAttached) return HasPhobosEffect(*ctx.entrant,text);
    const auto* type = ctx.entrant->Techno_Type_Class();
    return type && type->IniName == text;
}

int32_t __cdecl MatchesList(void* data, int32_t index)
{
    const auto* type = static_cast<Context*>(data)->entrant->Techno_Type_Class();
    return ScriptLists::TargetSlot(index, type) >= 0;
}
}

bool Available() { return Api() != nullptr; }

bool Evaluate(TEventClass& event, const HouseClass* owner, const ObjectClass* entrant)
{
    if (!MapRules::Active() || !event.String[0]) return false;
    const auto* api = Api();
    const bool needsObject=Entry(event.Event) || event.Event==EffectAttached;
    if (!api || (needsObject && (!entrant || !entrant->Is_Techno()))) return false;
    Context ctx{event, owner, needsObject ? static_cast<const TechnoClass*>(entrant) : nullptr};
    const PH_MapEventOps ops{&ctx, Owns, MatchesHouse, MatchesType, MatchesList};
    return api->evaluate(&ops, event.Event, event.Data.Value, event.String) == 1;
}
}
