// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "map_actions.h"
#include "yrpp_b2_followup_access.h"
#include "map_actions_api.h"
#include "map_rules.h"
#include "techno_policy.h"
#include "service_lookup.h"
#include "globals.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "building.h"
#include "builtype.h"
#include "unit.h"
#include "house.h"
#include "scenario.h"
#include "session.h"
#include "taction.h"
#include "tag.h"
#include "trigger.h"
#include "voc.h"
#include <cstring>

bool __fastcall FUN_00510F60(int index);
HouseClass* __fastcall FUN_00510ED0(int index);

namespace GameExtensions::MapActions {
namespace {
const PhobosMapActionsV1* Api()
{
    const auto* api = Lookup<PhobosMapActionsV1>(PH_MAP_ACTIONS_SERVICE, 1);
    return api && api->semantics == 1 && api->action && api->can_pack ? api : nullptr;
}

struct Context {
    const PhobosMapActionsV1* api;
    TriggerClass* trigger;
};

void __cdecl Redeploy(void*, int32_t enabled)
{
    Session.Options.MCVRedeploy = enabled != 0;
}

void __cdecl Undeploy(void* context, const char* name, int32_t house, int32_t waypoint)
{
    if (house < 0 || !Scen->Is_Valid_Waypoint(waypoint)) return;
    const Cell location = Scen->Get_Waypoint_Cell(waypoint);
    if (!Map.Is_Valid(location)) return;
    auto* owner = FUN_00510F60(house) ? FUN_00510ED0(house) : HouseClass::FindByCountryIndex(house);
    if (!owner) return;

    auto* destination = &Map[location];
    auto* api = static_cast<Context*>(context)->api;
    // One scan per order, including <All>. Sell_Back synchronously commences
    // the mission. Actual conversion/placement stays in the simulation.
    for (int i = 0; i < owner->Buildings.Count(); ++i) {
        BuildingClass* site = owner->Buildings[i];
        if (!site || site->House != owner || !site->IsActive || site->IsInLimbo ||
            site->Strength <= 0 || !site->HasBuildupData || site->UpgradeLevel ||
            site->CurrentMission == MISSION_CONSTRUCTION ||
            site->CurrentMission == MISSION_DECONSTRUCTION ||
            site->MissionQueue == MISSION_DECONSTRUCTION) continue;
        auto* type = site->Class;
        if (!type || !type->UndeploysInto || (name && _stricmp(name, type->Name()))) continue;
        if (!api->can_pack(type->IsConstructionYard, Session.Options.MCVRedeploy,
                           site->MindControlledBy != nullptr &&
                           !TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV))) continue;

        auto* previous = site->ArchiveTarget;
        site->ArchiveTarget = destination;
        {
            // Sell_Back plays GenericClick via VocClass::PlayGlobal. Suppress
            // just that immediate feedback, not the later pack animation.
            struct Mute {
                bool previous = DAT_008464AC;
                Mute() { DAT_008464AC = false; }
                ~Mute() { DAT_008464AC = previous; }
            } mute;
            site->Sell_Back(1);
        }
        if (site->CurrentMission == MISSION_DECONSTRUCTION) site->Status = PackInitial;
        else site->ArchiveTarget = previous; // native Ares guards rejected the order
    }
}

bool Tagged(UnitClass* unit, TriggerClass* trigger)
{
    if (!unit || !unit->Tag) return false;
    // Trigger types are interned. Bound malformed tag chains by the live count.
    int remaining = Triggers.Count();
    for (auto* link = unit->Tag->Trigger; link && remaining-- > 0; link = link->LinkedTo)
        if (link->Class == trigger->Class) return true;
    return false;
}

int32_t __cdecl Attach(void* context, int32_t index)
{
    if (index < 0 || index >= Units.Count() || !Units[index]) return 0;
    auto* trigger = static_cast<Context*>(context)->trigger;
    if (!trigger || !trigger->Class) return 1;
    auto* follower = Units[index];

    // Legacy Mix replaces every matching link in array order. With an
    // explicit selection leave unselected leaders' other cars attached.
    bool selective=false;
    UnitClass* leader = nullptr;
    for (int i = 0; i < Units.Count(); ++i) {
        auto* candidate = Units[i];
        if (candidate==follower || !Tagged(candidate,trigger)) continue;
        const int accept=B2::Choose(YR_B2_ATTACH_LEADER,follower->Fetch_ID(),candidate->Fetch_ID(),
            leader ? leader->Fetch_ID() : -1,0,-1);
        if (accept>=0) selective=true;
        if (accept) leader=candidate;
    }
    if (!leader) return 1;
    int remaining = Units.Count();
    for (UnitClass* car = follower; car; car = car->FollowingMe)
        if (car == leader || --remaining < 0) return 0;
    for (int i = 0; i < Units.Count(); ++i) {
        auto* unit = Units[i];
        if (!unit) continue;
        UnitClass* old = unit->FollowingMe;
        if (old && (old == follower || unit==leader || (!selective && unit != follower && Tagged(unit, trigger)))) {
            old->IsFollowing = false;
            unit->FollowingMe = nullptr;
        }
    }
    leader->FollowingMe = follower;
    follower->IsFollowing = true;
    return 1;
}

void __cdecl Next(void*, const char* filename)
{
    if (!filename || strlen(filename) >= sizeof(Scen->NextScenarioName) ||
        strlen(filename) >= sizeof(Scen->AltNextScenarioName)) return;
    const int mask=B2::Choose(YR_B2_NEXT_BRANCH,611,0,0,0,3,1,3);
    if (mask&1) strcpy_s(Scen->NextScenarioName, filename);
    if (mask&2) strcpy_s(Scen->AltNextScenarioName, filename);
}
}

bool Available() { return Api() != nullptr; }

bool Execute(const TActionClass& entry, TriggerClass* trigger)
{
    if (!MapRules::Active()) return true;
    auto* api = Api();
    if (!api) return true;
    Context context{api, trigger};
    const PH_MapActionOps ops{&context, Redeploy, Undeploy, Attach, Next};
    const char* text = entry.Action == 511 ? static_cast<const char*>(entry.TechnoID) : entry.Text;
    return api->action(&ops, entry.Action, entry.TriggerRect.X, entry.EffectLocation,
                       text, Session.Type == GAME_NORMAL) != 0;
}
}
