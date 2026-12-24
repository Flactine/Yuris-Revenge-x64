// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "script_lists.h"
#include "persistence/policy_block.h"
#include "ccini.h"
#include "globals.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "game/common_counts.h"
#include "script.h"
#include "_rules.h"
#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace GameExtensions::ScriptLists {
namespace {
NativeSave::ScriptListState state, targets;
// Indexed per group; no pointers or type-object IDs survive a reload.
using TargetEntry = std::pair<int,int>; // packed type, local slot
std::vector<TargetEntry> byType;
uint64_t digest{};

ScriptTypeClass* Script(int id)
{
    if (id < 0 || id >= ScriptTypes.Count()) return nullptr;
    auto* type = ScriptTypes[id];
    return type && type->MissionCount > 0 && type->MissionCount <= MAX_TEAM_MISSIONS ? type : nullptr;
}

const TechnoTypeClass* Resolve(int key)
{
    if (key < 0) return nullptr;
    const int id = key / 4;
    switch (key % 4) {
    case 0: return id < InfantryTypes.Count() ? InfantryTypes[id] : nullptr;
    case 1: return id < UnitTypes.Count() ? UnitTypes[id] : nullptr;
    case 2: return id < AircraftTypes.Count() ? AircraftTypes[id] : nullptr;
    default: return id < BuildingTypes.Count() ? BuildingTypes[id] : nullptr;
    }
}

// One transient name index per declared section. From_Name scans the
// whole registry for every token and scripts also accept display names.
using Key = std::array<char,24>;
using Record = std::pair<Key,int>;
Key Canonical(std::string_view name)
{
    Key key{};
    for (size_t i = 0; i < name.size() && i < key.size(); ++i) {
        const char c = name[i];
        key[i] = c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
    }
    return key;
}

void Parse(CCINIClass* map, const char* section, NativeSave::ScriptListState& dest, bool target)
{
    auto* rules = RuleINI ? RuleINI->Find_Section(section) : nullptr;
    auto* local = map ? map->Find_Section(section) : nullptr;
    if (!rules && !local) return;

    std::vector<Record> index;
    if (target) {
        index.reserve(TechnoTypes.Count());
        for (int i=0; i<TechnoTypes.Count(); ++i) {
            if (const auto* type = TechnoTypes[i]) {
                const int key = YR::Common::TypeKey::From(*type).UnscoredIndex();
                if (Resolve(key) == type) index.emplace_back(Canonical(type->Name()),key);
            }
        }
    } else {
        index.reserve(ScriptTypes.Count());
        for (int i=0; i<ScriptTypes.Count(); ++i)
            if (const auto* type = Script(i)) index.emplace_back(Canonical(type->Name()),i);
    }
    std::sort(index.begin(),index.end());

    auto group = [&](const char* text) {
        std::string_view line = text ? text : "";
        while (!line.empty()) {
            const auto comma = line.find(',');
            auto name = line.substr(0,comma);
            const auto begin = name.find_first_not_of(" \t");
            if (begin != name.npos) {
                name = name.substr(begin,name.find_last_not_of(" \t")-begin+1);
                int id = -1;
                if (name.size() <= Key{}.size()) {
                    const Key key = Canonical(name);
                    const auto found = std::lower_bound(index.begin(),index.end(),Record{key,-1});
                    if (found != index.end() && found->first == key) id = found->second;
                }
                // Mix ignores unknown target names, but a missing script is a failed draw.
                if (!target || id >= 0) dest.slots.push_back(id);
            }
            if (comma == line.npos) break;
            line.remove_prefix(comma+1);
        }
        dest.ends.push_back(uint32_t(dest.slots.size()));
    };

    // Number groups by declaration order. Overlay matching keys in place so
    // adding a map-only group cannot renumber references from the rules.
    if (rules) {
        for (auto* e = rules->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
            auto* replacement = local ? local->Find_Entry(e->Entry) : nullptr;
            group(replacement ? replacement->Value : e->Value);
        }
    }
    if (local && local != rules) {
        for (auto* e = local->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
            if (!rules || !rules->Find_Entry(e->Entry)) group(e->Value);
        }
    }
}

uint64_t IndexAndHash()
{
    if (state.ends.empty() && targets.ends.empty()) return 0;
    uint64_t value = 14695981039346656037ull;
    const auto word = [&](uint32_t n) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            value = (value ^ uint8_t(n >> shift))*1099511628211ull;
    };
    word(uint32_t(state.ends.size()));
    for (auto end : state.ends) word(end);
    // Slots may repeat for weighting. Include each target's actions once.
    std::vector<bool> seen(state.slots.empty() ? 0 : ScriptTypes.Count());
    for (int id : state.slots) {
        word(uint32_t(id));
        const auto* type = Script(id);
        if (!type || seen[id]) continue;
        seen[id] = true;
        for (char c : Canonical(type->Name())) value = (value ^ uint8_t(c))*1099511628211ull;
        word(type->MissionCount);
        for (int i=0; i<type->MissionCount; ++i) {
            word(uint32_t(type->MissionList[i].Mission));
            word(uint32_t(type->MissionList[i].Data.Value));
        }
    }
    // The outer policy digest already binds the packed indices to type names.
    // Build the reverse index during the same walk as the ordered digest.
    word(uint32_t(targets.ends.size()));
    byType.reserve(targets.slots.size());
    uint32_t start = 0;
    for (auto end : targets.ends) {
        word(end);
        for (uint32_t i = start; i < end; ++i) {
            const int key = targets.slots[i];
            word(uint32_t(key));
            byType.emplace_back(key,int(i-start));
        }
        if (end-start > 1) std::sort(byType.begin()+start,byType.end());
        start = end;
    }
    return value;
}
}

void Clear()
{
    state = {};
    targets = {};
    byType = std::vector<TargetEntry>{};
    digest = 0;
}

void Configure(CCINIClass* map, NativeSave::PolicyBlock* snapshot)
{
    Clear();
    if (snapshot) {
        state = std::move(snapshot->scripts);
        targets = std::move(snapshot->targets);
    } else {
        Parse(map,"AIScriptsList",state,false);
        Parse(map,"AITargetTypes",targets,true);
    }
    digest = IndexAndHash();
}

void Measure(NativeSave::PolicyHeader& h)
{
    h.targetGroups = uint32_t(targets.ends.size());
    h.targetSlots = uint32_t(targets.slots.size());
    h.scriptGroups = uint32_t(state.ends.size());
    h.scriptSlots = uint32_t(state.slots.size());
}
void Capture(NativeSave::PolicyBlock& dest)
{
    dest.targets = targets;
    dest.scripts = state;
    Measure(dest.header);
}

bool Matches(const NativeSave::PolicyBlock& saved)
{
    for (int key : saved.targets.slots)
        if (!Resolve(key)) return false;
    for (int id : saved.scripts.slots)
        if (id != -1 && !Script(id)) return false;
    return true;
}

uint64_t Digest() noexcept { return digest; }

int Count(int list)
{
    if (list < 0 || size_t(list) >= state.ends.size()) return 0;
    return int(state.ends[list] - (list ? state.ends[list-1] : 0));
}

ScriptTypeClass* At(int list,int index)
{
    if (index < 0 || index >= Count(list)) return nullptr;
    return Script(state.slots[(list ? state.ends[list-1] : 0) + index]);
}

int TargetCount(int list)
{
    if (unsigned(list) >= targets.ends.size()) return 0;
    return int(targets.ends[list] - (list ? targets.ends[list-1] : 0));
}

const TechnoTypeClass* TargetAt(int list,int slot)
{
    if (slot < 0 || slot >= TargetCount(list)) return nullptr;
    return Resolve(targets.slots[(list ? targets.ends[list-1] : 0) + slot]);
}

int TargetSlot(int list,const TechnoTypeClass* type)
{
    if (!type || unsigned(list) >= targets.ends.size()) return -1;
    const auto first = list ? targets.ends[list-1] : 0;
    const auto last = targets.ends[list];
    if (first == last) return -1;
    if (last-first == 1) return Resolve(targets.slots[first]) == type ? 0 : -1;
    const int key = YR::Common::TypeKey::From(*type).UnscoredIndex();
    if (key < 0) return -1;
    const auto end = byType.begin()+last;
    const auto it = std::lower_bound(byType.begin()+first,end,TargetEntry{key,0});
    return it != end && it->first == key && Resolve(key) == type ? it->second : -1;
}
}
