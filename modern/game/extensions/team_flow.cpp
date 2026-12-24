// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_flow.h"
#include "yrpp_b2_followup_access.h"
#include "team_flow_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_team.h"
#include "service_lookup.h"
#include "script_lists.h"
#include "map_rules.h"
#include "globals.h"
#include "team.h"
#include "teamtype.h"
#include "script.h"
#include "foot.h"
#include "aitrig.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "crc.h"
#include "persiststream.h"
#include <memory>
#include <unordered_map>

namespace GameExtensions::TeamFlow {
struct Call {
    int type, line;
    uint32_t hash;
};
struct Stack { std::vector<Call> entries; };

namespace {
static_assert(sizeof(PhobosTeamFlowV1)==16 && sizeof(PH_FlowInputV1)==48 && sizeof(PH_FlowActionV1)==16);

const PhobosTeamFlowV1* Service()
{
    const auto* api = Lookup<PhobosTeamFlowV1>(PH_TEAM_FLOW_SERVICE,1);
    return api && api->semantics == 1 && api->decide ? api : nullptr;
}

void Push(Stack& stack, int type, int line)
{
    auto& v = stack.entries;
    const uint32_t previous = v.empty() ? 2166136261u : v.back().hash;
    v.push_back({type,line,((previous ^ uint32_t(type))*16777619u ^ uint32_t(line))*16777619u});
}

int32_t __cdecl Draw(void*, int32_t low, int32_t high)
{
    return Scen->RandomNumber(low,high);
}

void CallScript(TeamClass& team, ScriptTypeClass* target)
{
    auto* script = team.Script;
    if (!target || !script->Current_Type() || !script->Has_Missions_Remaining()) return;
    const int type = script->Current_Type()->Fetch_Heap_ID();
    if (unsigned(type) >= unsigned(ScriptTypes.Count()) || ScriptTypes[type] != script->Current_Type()) return;
    auto& stack = team.Flow.calls;
    if (!stack) stack = new Stack;
    // Match the native object stream's limit on counted records.
    if (stack->entries.size() >= 1048576) return;
    Push(*stack,type,script->Current_Line());
    script->Switch_Type(target,-1);
}

void Return(TeamClass& team)
{
    auto* stack = team.Flow.calls;
    if (!stack || stack->entries.empty()) return;
    const auto previous = stack->entries.back();
    stack->entries.pop_back();
    if (unsigned(previous.type) >= unsigned(ScriptTypes.Count())) return;
    auto* type = ScriptTypes[previous.type];
    if (type && unsigned(previous.line) < unsigned(type->MissionCount))
        team.Script->Switch_Type(type,previous.line);
}

// Build the reverse lookup lazily in trigger order. Never iterate the hash
// table to pick a trigger. A later matching entry cannot replace the first.
std::unordered_map<TeamTypeClass*,AITriggerTypeClass*> triggers;
int nextTrigger = 0;
void Adjust(TeamClass& team,double delta)
{
    if (!team.Class) return;
    const int count=AITriggerTypes.Count();
    const int id=B2::Choose(YR_B2_WEIGHT_TRIGGER,team.Fetch_ID(),team.Class->Fetch_Heap_ID(),count,
        (delta>0)-(delta<0),-1,0,count-1);
    if (id>=0) {
        auto* chosen=AITriggerTypes[id];
        if (chosen && (chosen->Get_First_TeamType()==team.Class || chosen->Get_Second_TeamType()==team.Class)) {
            chosen->Adjust_Script_Weight(delta);
            return;
        }
    }
    if (nextTrigger < 0) {
        triggers.clear();
        nextTrigger = 0;
    }
    if (auto found = triggers.find(team.Class); found != triggers.end()) {
        found->second->Adjust_Script_Weight(delta);
        return;
    }
    while (nextTrigger < AITriggerTypes.Count()) {
        auto* trigger = AITriggerTypes[nextTrigger++];
        if (!trigger) continue;
        auto* first = trigger->Get_First_TeamType();
        auto* second = trigger->Get_Second_TeamType();
        if (first) triggers.try_emplace(first,trigger);
        if (second) triggers.try_emplace(second,trigger);
        if (first == team.Class || second == team.Class) {
            trigger->Adjust_Script_Weight(delta);
            return;
        }
    }
}
}

void Reward(TeamClass& team,int amount) { if (amount > 0) Adjust(team,amount); }
void InvalidateTriggers() { nextTrigger = -1; }
void ClearTriggers()
{
    decltype(triggers){}.swap(triggers);
    nextTrigger = 0;
}
bool Available() { return Service() != nullptr; }

bool Step(TeamClass& team,int id,int argument)
{
    auto* api = Service();
    if (!api || !team.Script || !Scen || !Rule) return false;
    const PH_FlowInputV1 in{id,argument,id == 16004 ? ScriptLists::Count(argument) : 0,
        Rule->AITriggerSuccessWeightDelta,Rule->AITriggerFailureWeightDelta,nullptr,Draw};
    PH_FlowActionV1 out{};
    switch (api->decide(&in,&out)) {
    case PH_FLOW_TIMER:
        if (out.parameter==INT_MIN) return true;
        team.Flow.period = out.parameter;
        team.Flow.started = out.parameter ? unsigned(Frame) : 0;
        break;
    case PH_FLOW_SKIP:
        if (team.Script->Current_Type() && team.Script->Current_Line()+1 < team.Script->Current_Type()->MissionCount)
            team.Script->Next_Mission();
        break;
    case PH_FLOW_CALL:
        CallScript(team,ScriptLists::At(argument,out.parameter));
        break;
    case PH_FLOW_RETURN:
        Return(team);
        break;
    case PH_FLOW_WEIGHT:
        Adjust(team,out.delta);
        break;
    case PH_FLOW_CLEAR_SUCCESS:
        team.Succeeded = false;
        break;
    }
    return true;
}

bool Timeout(TeamClass& team)
{
    auto& state = team.Flow;
    const unsigned length = state.period > 0 ? unsigned(state.period) : 0u - unsigned(state.period);
    if (!length || unsigned(Frame)-state.started < length || !MapRules::Active() || !team.Script) return false;
    bool repeat=state.period>0, guard=true;
    B2::Timeout(B2::Team(),state.period,repeat,guard);
    if (repeat) {
        if (team.Script->Has_Missions_Remaining()) team.Script->Set_Line(team.Script->Current_Line()-1);
        state.started = unsigned(Frame);
    } else {
        state.period = 0;
        state.started = 0;
    }
    if (team.Raid.phase) TeamRaid::Cancel(team);
    team.MissionTarget = nullptr;
    team.Target = nullptr;
    team.IsNextMission = true;
    if (!guard) return true;
    for (auto* member = team.Get_Member(); member;) {
        auto* unit = member;
        member = unit->Member;
        if (!unit->IsActive || unit->Strength <= 0 || !unit->IsDown || unit->IsInLimbo ||
            unit->IsSinking || unit->DestructionSettled || unit->Transporter || unit->Absorbed || unit->IsInTransport) continue;
        if (unit->TarCom) unit->Assign_Target(nullptr);
        if (unit->NavCom) unit->Assign_Destination(nullptr,false);
        unit->QueueMission(MISSION_GUARD,true);
    }
    return true;
}

void Clear(State& state)
{
    delete state.calls;
    state = {};
}

void Checksum(const TeamClass& team, CRCEngine& crc)
{
    const auto& state = team.Flow;
    if (state.period) {
        crc(state.period);
        crc(int(state.started));
    }
    if (state.calls && !state.calls->entries.empty()) {
        crc(int(state.calls->entries.size()));
        crc(int(state.calls->entries.back().hash));
    }
    if (team.Script && MapRules::Active() && team.Script->Current_Type()) {
        crc(team.Script->Current_Type()->Fetch_Heap_ID());
        crc(team.Script->Current_Line());
    }
}

HRESULT Save(const State& state,IStream* stream)
{
    const int count = state.calls ? int(state.calls->entries.size()) : 0;
    auto result = Write_Exact(stream,&count,sizeof(count));
    if (FAILED(result) || !count) return result;
    // Hash is derived, never read from the save. No ScriptClass pointers.
    for (const auto& call : state.calls->entries) {
        const int pair[]{call.type,call.line};
        if (FAILED(result = Write_Exact(stream,pair,sizeof(pair)))) return result;
    }
    return S_OK;
}

HRESULT Load(State& state,IStream* stream)
{
    int count;
    auto result = Read_Object_Count(stream,count);
    if (FAILED(result)) return result;
    if (state.period == INT_MIN || (!state.period && state.started)) return STG_E_INVALIDHEADER;
    if (!count) return S_OK;
    try {
        auto stack = std::make_unique<Stack>();
        stack->entries.reserve(count);
        for (int i=0; i<count; ++i) {
            int pair[2];
            if (FAILED(result = Read_Exact(stream,pair,sizeof(pair)))) return result;
            if (pair[0] < 0 || unsigned(pair[1]) >= MAX_TEAM_MISSIONS) return STG_E_INVALIDHEADER;
            Push(*stack,pair[0],pair[1]);
        }
        state.calls = stack.release();
    } catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
    return S_OK;
}
}
