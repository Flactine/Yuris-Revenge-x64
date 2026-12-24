// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "house_actions.h"
#include "house_actions_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_map.h"
#include "map_rules.h"
#include "map_strike.h"
#include "service_lookup.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "taction.h"

HouseClass* __fastcall FUN_00510ED0(int index);

namespace GameExtensions::HouseActions {
namespace {
const PhobosHouseActionsV1* Api()
{
    const auto* api = Lookup<PhobosHouseActionsV1>(PH_HOUSE_ACTIONS_SERVICE, 1);
    return api && api->semantics == 1 && api->plan && api->edit ? api : nullptr;
}

HouseClass* Resolve(int code)
{
    auto* h = code >= 4475 && code <= 4482 ? FUN_00510ED0(code) : HouseClass::FindByCountryIndex(code);
    return h && unsigned(h->HeapID) < 32 && h->HeapID < Houses.Count() && Houses[h->HeapID] == h ? h : nullptr;
}
}

bool Available() { return Api() && MapStrike::Available(); }

void Execute(const TActionClass& entry, HouseClass* owner)
{
    if (!owner || !MapRules::Active()) return;
    const auto* api = Api();
    PH_HouseOrder order{};
    if (!api || !MapStrike::Available() || api->plan(entry.Action, entry.Data.Value,
        entry.TriggerRect.X, entry.TriggerRect.Y, &order) != 1) return;
    const int code = order.selector;
    if (entry.Action == 609) {
        if (B2::Radar(B2::MapPlan(),owner->Is_Human_Player(),code)) {
            owner->MapRadarMode = code;
            owner->RecalcRadar = true;
        }
        return;
    }
    if (entry.Action == 610) {
        owner->Set_Map_Team_Delay(code);
        return;
    }

    auto* target = code >= 0 ? Resolve(code) : nullptr;
    if (code >= 0 && !target) return;
    if (entry.Action == 608) {
        if (target && (owner->Is_Ally(target) || target->IsDefeated)) return;
        owner->MapForcedEnemy = target ? int(target->HeapID) : code;
        owner->Reconsider_Enemy();
        return;
    }

    if ((entry.Action!=606 && entry.Action!=607) || code < -1) return;
    bool includeAllies=false;
    const int op=B2::Anger(B2::MapPlan(),entry.Action,includeAllies);
    if (op==YR_B2_ANGER_SKIP) return;
    auto& nodes = owner->AngerNodes;
    if (!nodes.Count()) return;
    // One owner only. A targeted node normally lives at its slot minus the
    // missing self entry. Check that invariant before relying on saved order.
    const int slot = target ? int(target->HeapID) - int(target->HeapID > owner->HeapID) : -1;
    const bool direct = unsigned(slot) < unsigned(nodes.Count()) && nodes[slot].House == target;
    for (int i = direct ? slot : 0; i < nodes.Count(); ++i) {
        auto& node = nodes[i];
        if (!node.House || (target && node.House != target)) continue;
        if (!includeAllies && owner->Is_Ally(node.House)) continue;
        if (op==YR_B2_ANGER_CLEAR) node.Level = 0;
        else {
            int32_t result;
            if (api->edit(node.Level, order.operation, order.operand, &result) == 1) node.Level = result;
        }
        if (target) break;
    }
    owner->Reconsider_Enemy();
}
}
