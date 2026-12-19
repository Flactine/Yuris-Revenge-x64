// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "map_rules.h"
#include "map_variables.h"
#include "team_orders.h"
#include "team_load.h"
#include "script_lists.h"
#include "team_chrono.h"
#include "team_repair.h"
#include "team_flow.h"
#include "team_combat.h"
#include "team_raid.h"
#include "ai_conditions.h"
#include "map_actions.h"
#include "map_events.h"
#include "map_strike.h"
#include "house_actions.h"
#include "mission_actions.h"
#include "drop_crate.h"
#include "banners.h"
#include "build_limits.h"
#include "techno_policy.h"
#include "service_lookup.h"
#include "persistence/policy_block.h"
#include "ccini.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "tag.h"
#include "rules.h"
#include "_rules.h"
#include <algorithm>
#include <charconv>
#include <cstring>
#include <string_view>
#include <map>
#include <string>

namespace GameExtensions::MapRules {
namespace {
using Entry = NativeSave::VariableEntry;
using List = std::vector<Entry>;
NativeSave::VariableState state;
// The native flag array stores neither sparse IDs nor long names. Preserve
// names while decoding declarations, never by scanning on a HUD refresh.
std::map<std::string,int,std::less<>> names[2];
const PhobosMapVariablesV1* service{};
uint64_t digest{};
uint32_t liveWord{}, raidFlags{};
int32_t sphere = -1, warp = -1;

// Hash each scoped key together with its value. XOR removes the old
// contribution on a write. Never rescan the table to sample a game CRC.
uint32_t Contribution(bool global,int index,int value)
{
    uint32_t h = global ? 0x934a7d21u : 0xe2d529f7u;
    h = (h ^ uint32_t(index))*0x9e3779b1u;
    h = ((h >> 16) ^ h ^ uint32_t(value))*0x85ebca6bu;
    h = (h ^ (h >> 13))*0xc2b2ae35u;
    return h ^ (h >> 16);
}

const PhobosMapVariablesV1* Api()
{
    const auto* api = Lookup<PhobosMapVariablesV1>(PH_MAP_VARIABLES_SERVICE,1);
    return api && api->semantics == 1 && api->event && api->action && api->script ? api : nullptr;
}

bool Number(std::string_view token, int& out)
{
    const size_t first = token.find_first_not_of(" \t");
    if (first == token.npos) return false;
    token = token.substr(first,token.find_last_not_of(" \t")-first+1);
    if (token.front() == '+') {
        token.remove_prefix(1);
        if (!token.empty() && token.front() == '-') return false;
    }
    if (token.empty()) return false;
    auto result = std::from_chars(token.data(),token.data()+token.size(),out);
    return result.ec == std::errc{} && result.ptr == token.data()+token.size();
}

// Get_Entry(section,n) walks from the head on every call. Follow the list
// once instead. Never turn a sparse ID into an allocation size or array index.
template<class Consume>
void Declarations(const CCINIClass& ini, Consume consume)
{
    auto* section = ini.Find_Section("VariableNames");
    if (!section) return;
    for (auto* e = section->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
        int index, value = 0;
        if (!e->Entry || !e->Value || !Number(e->Entry,index)) continue;
        std::string_view line(e->Value);
        const auto comma = line.find(',');
        auto name = line.substr(0,comma);
        if (name.empty()) continue;
        if (comma != line.npos) {
            const auto rest = line.substr(comma+1);
            if (!Number(rest.substr(0,rest.find(',')),value)) value = 0;
        }
        consume(index,name,value);
    }
}

void ReadList(List& list, const CCINIClass* ini)
{
    if (!ini) return;
    list.reserve(ini->Entry_Count("VariableNames"));
    bool ordered = true;
    auto& symbols=names[&list==&state.scope[1]];
    Declarations(*ini,[&](int index, std::string_view name, int value) {
        symbols.insert_or_assign(std::string(name),index);
        if (!list.empty() && index <= list.back().index) ordered = false;
        list.push_back({index,value});
    });
    if (ordered) return;
    // Resolve numeric aliases such as 1 and 01 in INI order (last wins).
    std::stable_sort(list.begin(),list.end(),[](Entry a,Entry b){ return a.index < b.index; });
    size_t count = 0;
    for (const Entry item : list) {
        if (count && list[count-1].index == item.index) --count;
        list[count++] = item;
    }
    list.resize(count);
}

Entry* Find(bool global, int index)
{
    auto& list = state.scope[global];
    const auto it = std::lower_bound(list.begin(),list.end(),index,[](Entry e,int key){ return e.index < key; });
    return it != list.end() && it->index == index ? &*it : nullptr;
}

void Mirror(bool global, int index, int value)
{
    if (!Scen) return;
    if (global) {
        if (unsigned(index) < SCEN_GLOBAL_COUNT) Scen->GlobalFlags[index].Value = value != 0;
    } else if (unsigned(index) < SCEN_LOCAL_COUNT) Scen->LocalFlags[index].Value = value != 0;
}

void Change(bool global, Entry& entry, int value)
{
    if (entry.value == value) return;
    liveWord ^= Contribution(global,entry.index,entry.value) ^ Contribution(global,entry.index,value);
    entry.value = value;
    Mirror(global,entry.index,value);
    Scen->IsGlobalChanged = true;
    if (global) TagClass::All_Timer_Global_Reset(entry.index);
    else TagClass::All_Timer_Local_Reset(entry.index);
}

int32_t __cdecl Read(void*,int32_t global,int32_t index,int32_t* value)
{
    if (const auto* entry = Find(global != 0,index)) {
        *value = entry->value;
        return 1;
    }
    return 0;
}
void __cdecl Write(void*,int32_t global,int32_t index,int32_t value)
{
    if (auto* entry = Find(global != 0,index)) Change(global != 0,*entry,value);
}
int32_t __cdecl Random(void*,int32_t low,int32_t high,int32_t* result)
{
    if (low > high || int64_t(high)-low >= INT32_MAX || !Scen->RandomNumber.Valid_State() ||
        Scen->RandomNumber.unknown_00) return 0;
    *result = Scen->RandomNumber(low,high);
    return 1;
}
void __cdecl Print(void*,int32_t value)
{
    if (!Rule || !ScenarioActive) return;
    wchar_t text[16];
    swprintf_s(text,L"%d",value);
    const int side = Scen->PlayerSideIndex;
    const int scheme = Session.Color_Index_To_Scheme(side == 1 ? 1 : (side == 2 ? 5 : 2));
    Session.Messages.Add_Message(nullptr,0,text,scheme,TextPrintType(0x4046),
        int(Rule->MessageDelay * TICKS_PER_MINUTE),false);
}
constexpr PH_VariableOps operations{nullptr,Read,Write,Random,Print};
constexpr PH_VariableOps query{nullptr,Read,nullptr,nullptr,nullptr};
}

void ReadFlags(ScenarioClass& scenario,const CCINIClass& ini,bool global)
{
    auto* flags = global ? scenario.GlobalFlags : scenario.LocalFlags;
    const unsigned limit = global ? SCEN_GLOBAL_COUNT : SCEN_LOCAL_COUNT;
    if (!global) for (auto& flag : scenario.LocalFlags) flag.VariableName[0] = '\0';
    Declarations(ini,[&](int index,std::string_view name,int value) {
        if (unsigned(index) >= limit) return;
        auto& flag = flags[index];
        const size_t len = (std::min)(name.size(),sizeof(flag.VariableName)-1);
        memcpy(flag.VariableName,name.data(),len);
        flag.VariableName[len] = '\0';
        if (!global) flag.Value = value != 0;
    });
}

void Clear()
{
    service = nullptr;
    sphere = warp = -1;
    BuildLimits::Clear();
    Banners::Clear();
    MissionActions::Clear();
    TeamChrono::Clear();
    TeamRaid::Clear();
    AIConditions::Clear();
    raidFlags=0;
    TeamFlow::ClearTriggers();
    ScriptLists::Clear();
    digest = 0;
    liveWord = 0;
    names[0].clear();
    names[1].clear();
    state.scope[0] = List{};
    state.scope[1] = List{};
}
void ResetCampaign() { state.scope[2] = List{}; }
void StoreGlobals()
{
    if (Active()) state.scope[2] = state.scope[1];
    else ResetCampaign();
}
void RestoreGlobals()
{
    if (!Active()) return;
    for (const auto& saved : state.scope[2])
        if (auto* dest = Find(true,saved.index)) Change(true,*dest,saved.value);
}

void Configure(CCINIClass* map)
{
    auto* snapshot = NativeSave::restoringPolicy;
    if (snapshot) ResetCampaign();
    const auto* provider = Api();
    const auto version = NativeSave::VariableVersion();
    if (!version || (snapshot && snapshot->header.mapVersion != version)) return;
    names[0].clear();
    names[1].clear();
    if (snapshot) {
        state = std::move(snapshot->variables);
        // Restore only names. Values always come from the loaded ledger.
        const auto restore=[](const CCINIClass* ini,bool global) {
            if (ini) Declarations(*ini,[&](int id,std::string_view name,int) {
                if (Find(global,id)) names[global].insert_or_assign(std::string(name),id);
            });
        };
        restore(map,false);
        restore(RuleINI,true);
    } else {
        ReadList(state.scope[0],map);
        ReadList(state.scope[1],RuleINI);
    }
    sphere = snapshot ? snapshot->header.chronoSphere : -1;
    warp = snapshot ? snapshot->header.chronoWarp : -1;
    MissionActions::Configure(version, snapshot);
    if (version >= 22) Banners::Configure(map,snapshot);
    if (version >= 24) BuildLimits::Begin(map,snapshot);
    TeamChrono::Configure(map,sphere,warp,snapshot != nullptr);
    ScriptLists::Configure(map,snapshot);
    digest = 14695981039346656037ull;
    const auto word = [](uint32_t n) {
        for (unsigned shift = 0; shift != 32; shift += 8)
            digest = (digest ^ uint8_t(n >> shift))*1099511628211ull;
    };
    word(version);
    raidFlags=TeamRaid::Configure(map,snapshot!=nullptr,snapshot ? snapshot->header.raidFlags : 0);
    word(raidFlags);
    const auto conditions=AIConditions::Configure(map,snapshot);
    word(uint32_t(conditions));
    word(uint32_t(conditions>>32));
    word(uint32_t(sphere));
    word(uint32_t(warp));
    word(uint32_t(ScriptLists::Digest()));
    word(uint32_t(ScriptLists::Digest() >> 32));
    for (unsigned group = 0; group < 2; ++group) {
        word(uint32_t(state.scope[group].size()));
        for (const auto& item : state.scope[group]) {
            word(item.index);
            word(item.value);
            liveWord ^= Contribution(group != 0,item.index,item.value);
            Mirror(group != 0,item.index,item.value);
        }
    }
    service = provider;
}

uint64_t Digest() noexcept { return digest; }
uint32_t SyncWord() noexcept
{
    // 510 changes this option at runtime, after the initial handshake.
    return Active() ? liveWord ^ (Session.Options.MCVRedeploy ? 0x813cc29du : 0u) : 0;
}
void Capture(NativeSave::PolicyBlock& dest)
{
    if (!service) return;
    dest.header.mapVersion = NativeSave::VariableVersion();
    dest.header.raidFlags = raidFlags;
    dest.header.chronoSphere = sphere;
    dest.header.chronoWarp = warp;
    MissionActions::Capture(dest);
    Banners::Capture(dest);
    BuildLimits::Capture(dest);
    ScriptLists::Capture(dest);
    AIConditions::Capture(dest);
    dest.variables = state;
    for (unsigned n = 0; n != 3; ++n)
        dest.header.variables[n] = uint32_t(dest.variables.scope[n].size());
}
bool Active() noexcept { return service && Scen && TechnoPolicy::Authorized(); }
const int32_t* TimerVariable(bool global, int index)
{
    const auto* entry = Find(global,index);
    return entry ? &entry->value : nullptr;
}
int NamedIndex(bool global,const char* key)
{
    if (!Active() || !key || !*key) return -1;
    const auto& list=names[global];
    const auto it=list.find(key);
    return it==list.end() ? -1 : it->second;
}
bool Get(bool global,int index,int& value) { return Active() && Read(nullptr,global,index,&value); }
bool Set(bool global,int index,int value)
{
    if (!Active()) return false;
    auto* entry=Find(global,index);
    if (!entry) return false;
    Change(global,*entry,value);
    return true;
}
bool SetFlag(bool global,int index,bool value,bool& previous)
{
    if (!Active()) return false;
    auto* entry = Find(global,index);
    if (!entry) return false;
    previous = entry->value != 0;
    Change(global,*entry,value ? 1 : 0);
    return true;
}
bool Event(int id,int value,const char* text)
{
    return Active() && service->event(&query,id,value,text) == 1;
}
bool Action(int id,int value,int p3,int p4,int p5,int p6)
{
    return Active() && service->action(&operations,id,value,p3,p4,p5,p6) == 1;
}
bool Script(int id,int argument)
{
    return Active() && service->script(&operations,id,argument) == 1;
}
}

uint32_t NativeSave::VariableVersion()
{
    using namespace GameExtensions;
    if (!MapRules::Api() || !TeamOrders::Available() || !TeamLoad::Available() || !MapActions::Available()) return 0;
    if (!TeamFlow::Available() || !TeamChrono::Available() || !TeamRepair::Available()) return 0;
    if (!TeamCombat::Available()) return 0;
    if (!TeamRaid::Available() || !AIConditions::Available()) return 0;
    if (!MapEvents::Available()) return TeamLoad::BoardingAvailable() ? 11u : 10u;
    if (BuildLimits::Available()) return TeamLoad::BoardingAvailable() ? 25u : 24u;
    if (Banners::Available()) return TeamLoad::BoardingAvailable() ? 23u : 22u;
    if (DropCrate::Available()) return TeamLoad::BoardingAvailable() ? 21u : 20u;
    if (MissionActions::Available()) return TeamLoad::BoardingAvailable() ? 19u : 18u;
    if (HouseActions::Available()) return TeamLoad::BoardingAvailable() ? 17u : 16u;
    if (MapStrike::Available()) return TeamLoad::BoardingAvailable() ? 15u : 14u;
    return TeamLoad::BoardingAvailable() ? 13u : 12u;
}
