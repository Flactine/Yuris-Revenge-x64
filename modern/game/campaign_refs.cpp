// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/campaign_refs.h"
#include "game/campaign_stock.h"
#include "game/debug_log.h"
#include "geometry.h"
#include "globals.h"
#include "_weapon.h"
#include "ccfile.h"
#include "ccini.h"
#include "house.h"
#include "houstype.h"
#include "trigtype.h"
#include "tevent.h"
#include "animtype.h"
#include "airctype.h"
#include "builtype.h"
#include "infatype.h"
#include "unittype.h"
#include "suprtype.h"
#include "vanimtype.h"
#include "weapon.h"
#include "tmission.h"
#include "tmission.hh"
#include <charconv>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace CampaignRefs {
using Text = std::string;
using Index = std::unordered_map<Text, int>;
static thread_local Table *active;

static const char *SkipSpace(const char *s)
{
    if (s) while (*s == ' ' || *s == '\t') ++s;
    return s;
}

static Text Key(Text s)
{
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}

static Text Read(CCINIClass& ini, const char *section, const char *key)
{
    // INIClass::Find_Entry caches by section pointer identity. Generated
    // profile names can reuse the same stack address between lookups.
    auto *block = ini.Find_Section(section);
    auto *entry = block ? block->Find_Entry(key) : nullptr;
    if (!entry || !entry->Value) return {};
    Text value = entry->Value;
    const auto begin = value.find_first_not_of(" \t");
    return begin == Text::npos ? Text{} : value.substr(begin, value.find_last_not_of(" \t") - begin + 1);
}

static int Reject(const char *kind, const char *token)
{
    YR::DebugLog::Write("campaign: missing, ambiguous or invalid %s '%s'", kind, token);
    return Invalid;
}

static void Add(Index& index, const Text& name, int slot)
{
    if (name.empty()) return;
    auto pair = index.emplace(Key(name), slot);
    if (!pair.second && pair.first->second != slot) pair.first->second = Invalid;
}

struct Table {
    CCINIClass& map;
    CCINIClass local;
    CCINIClass& config;
    Text profile;
    const Stock::Registry *stock = nullptr;
    std::vector<Text> countries;
    std::unordered_map<Text, Text> origins;
    Index names, original, mapped;
    std::unordered_map<Text, Index> assets;
    std::unordered_map<Text, std::vector<Text>> extensions;

    Text Option(const char *group, const Text& name)
    {
        if (profile.empty()) return {};
        return Read(config, (profile + "." + group).c_str(), name.c_str());
    }

    Table(CCINIClass& ini, CCINIClass *overrides) :
        map(ini), config(overrides ? *overrides : local)
    {
        profile = Read(ini, "Basic", "ReferenceProfile");
        if (profile.empty()) profile = Stock::Detect(unsigned(ini.Get_Unique_ID()));
        if (profile.empty() || Key(profile) == "native") {
            profile.clear();
            return;
        }
        if (!overrides) {
            CCFileClass file("CampaignCompatibility.ini");
            if (file.Is_Available()) local.Load(file, false);
        }
        YR::DebugLog::Write("campaign: reference profile %s", profile.c_str());
        if (Key(profile) == "yr") stock = &Stock::YR;
        if (Key(profile) == "ra2") stock = &Stock::RA2;
        if (stock) countries.assign(stock->countries.begin(), stock->countries.end());
        // A map's countries append to its ORIGINAL registry. Local keys
        // frequently restart at zero. Registering an existing ID adds no slot.
        Index known;
        for (const auto& name : countries) known.emplace(Key(name), 0);
        if (auto *section = ini.Find_Section("Countries")) {
            for (auto *e = section->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
                if (!e->Value || !*e->Value) continue;
                if (known.emplace(Key(e->Value), 0).second) countries.emplace_back(e->Value);
                Rename(e->Value, "ParentCountry");
            }
        }
        if (auto *section = ini.Find_Section("Houses")) {
            for (auto *e = section->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
                if (!e->Value || !*e->Value) continue;
                origins.emplace(Key(e->Value), Read(ini, e->Value, "Country"));
                Rename(e->Value, "Country");
            }
        }
    }

    void Rename(const char *section, const char *key)
    {
        const auto name = Read(map, section, key);
        if (name.empty()) return;
        const auto dest = Option("Countries", name);
        if (!dest.empty()) map.Put_String(section, key, dest.c_str());
    }

    void Bind()
    {
        for (int i = 0; i < Houses.Count(); ++i) {
            auto *h = Houses[i];
            if (!h || !h->Class) continue;
            const char *name = h->IniName;
            Add(names, name, i);
            Add(mapped, h->Class->Name(), i);
            const auto it = origins.find(Key(name));
            Add(original, it == origins.end() ? Text(h->Class->Name()) : it->second, i);
        }
    }

    int Lookup(const Text& name, bool house)
    {
        const auto key = Key(name);
        auto& index = house ? names : original;
        const auto it = index.find(key);
        if (it != index.end()) return it->second;
        if (!house) {
            const auto dest = Option("Countries", name);
            const auto match = mapped.find(dest.empty() ? key : Key(dest));
            if (match != mapped.end()) return match->second;
        }
        return Invalid;
    }

    int Named(const Text& name, bool legacy)
    {
        const auto key = Key(name);
        int slot = Invalid;
        if (key.starts_with("@house:")) slot = Lookup(name.substr(7), true);
        else if (key.starts_with("@country:")) slot = Lookup(name.substr(9), false);
        else if (legacy && !name.empty() && name[0] != '@') {
            const auto overrideName = Option("Houses", name);
            slot = overrideName.empty() ? Lookup(name, false) : Lookup(overrideName, true);
            // ALL04 uses Arabs as a house name but its country is YuriCountry2.
            // Never turn an ambiguous country or a broken override into a name hit.
            if (slot == Invalid && overrideName.empty() && !original.contains(key) &&
                !mapped.contains(key) && Option("Countries", name).empty())
                slot = Lookup(name, true);
        }
        if (slot < 0 || slot >= 65536) return Reject("house", name.c_str());
        return SlotBase - slot;
    }

    int HouseOperand(const char *text, int native)
    {
        if (*text == '@') return Named(text, false);
        if (IsSlot(native)) return Reject("reserved house index", text);
        if (profile.empty() || native < 0 || (native >= 4475 && native <= 4482) || native == 8997) return native;
        const auto name = Option("CountrySlots", std::to_string(native));
        if (!name.empty()) return Named(name, true);
        if (unsigned(native) < countries.size()) return Named(countries[native], true);
        return Reject("country slot", text);
    }

    // Source slots beyond the stock list are local declarations, in map
    // order. The destination registry may have a different prefix length.
    Text MapSlot(const char *section, Stock::IDs base, size_t offset)
    {
        auto [it, first] = extensions.try_emplace(section);
        auto& names = it->second;
        if (first) {
            if (auto *block = map.Find_Section(section)) {
                std::unordered_set<Text> known;
                known.reserve(base.size());
                for (const auto *id : base) known.emplace(Key(id));
                for (auto *e = block->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
                    if (e->Value && *e->Value && known.emplace(Key(e->Value)).second)
                        names.emplace_back(e->Value);
                }
            }
        }
        return offset < names.size() ? names[offset] : Text{};
    }

    template<class List>
    int Asset(const char *kind, const char *group, const char *text, int native, List& list, Stock::IDs Stock::Registry::*category,
        const char *section = nullptr)
    {
        Text name;
        if (*text == '@') {
            const Text prefix = Text("@") + kind + ":";
            if (_strnicmp(text, prefix.c_str(), prefix.size())) return Reject(kind, text);
            name = text + prefix.size();
        } else {
            if (native < 0 || profile.empty()) return native;
            name = Option(group, std::to_string(native));
            if (name.empty() && stock) {
                const auto ids = stock->*category;
                if (unsigned(native) < ids.size()) name = ids[native];
                else if (section) {
                    name = MapSlot(section, ids, size_t(native) - ids.size());
                    if (name.empty()) return Reject(kind, text);
                }
            }
            if (name.empty()) return native;
        }
        if (name.empty()) return Reject(kind, text);
        auto alias = Option(group, name);
        if (!alias.empty()) name = alias;
        // Lazy, once per asset category. No registry traversal when triggers fire.
        auto entry = assets.try_emplace(group);
        auto& ids = entry.first->second;
        if (entry.second) {
            ids.reserve(list.Count());
            for (int i=0; i<list.Count(); ++i) if (list[i]) Add(ids, list[i]->Name(), i);
        }
        const auto it = ids.find(Key(name));
        if (it == ids.end() || it->second < 0) return Reject(kind, name.c_str());
        return it->second;
    }
};

Scope::Scope(CCINIClass& ini, bool campaign, CCINIClass *overrides) :
    data(campaign ? new Table(ini, overrides) : nullptr), previous(active)
{
    active = data;
}

Scope::~Scope()
{
    active = previous;
    delete data;
}

void Scope::Bind() { if (data) data->Bind(); }

HouseClass *Slot(int id)
{
    if (!IsSlot(id)) return nullptr;
    const int i = SlotBase - id;
    return i < Houses.Count() ? Houses[i] : nullptr;
}

HouseClass *Owner(const TriggerTypeClass& type)
{
    if (type.CampaignOwner != -1) return Slot(type.CampaignOwner);
    return type.House ? HouseClass::FindByCountryIndex(type.House->HeapID) : nullptr;
}

bool Trigger(CCINIClass& ini, TriggerTypeClass& type, const char *token)
{
    type.CampaignOwner = -1;
    token = SkipSpace(token);
    if (!active || &ini != &active->map || !token || !_stricmp(token, "<none>")) return false;
    if (active->profile.empty() && *token != '@') return false;
    type.CampaignOwner = active->Named(token, true);
    const auto *h = Slot(type.CampaignOwner);
    type.House = h ? h->Class : nullptr;
    // Some original triggers use a registered country with no live house
    // solely as a label for unowned actions. Preserve that legacy case.
    if (!h && *token != '@' && !active->original.contains(Key(token)) &&
        active->Option("Houses", token).empty()) {
        const int country = HouseTypeClass::From_Name(token);
        if (unsigned(country) < unsigned(HouseTypes.Count())) {
            type.House = HouseTypes[country];
            type.CampaignOwner = -1;
        }
    }
    return true;
}

bool Team(CCINIClass& ini, const char *section, HouseClass *&owner)
{
    if (!active || &ini != &active->map) return false;
    const auto token = Read(ini, section, "House");
    if (token.empty() || token.front() == '<' || (active->profile.empty() && token.front() != '@')) return false;
    owner = Slot(active->Named(token, true));
    return true;
}

static bool HouseAction(int id)
{
    switch (id) {
    case 1: case 2: case 3: case 6: case 9: case 13: case 14: case 36:
    case 37: case 38: case 74: case 75: case 113: case 119: case 120:
    case 121: case 122: case 123: case 124: case 126: case 130: return true;
    default: return false;
    }
}

int Action(int action, const char *token, int native)
{
    token = SkipSpace(token);
    if (!active) return token && *token == '@' ? Invalid : native;
    if (!token) return Invalid;
    if (HouseAction(action)) return active->HouseOperand(token, native);
    switch (action) {
    case 41: return active->Asset("Anim", "Animations", token, native, AnimTypes, &Stock::Registry::animations);
    case 42: return active->Asset("Weapon", "Weapons", token, native, Weapons, &Stock::Registry::weapons);
    case 43: return active->Asset("VoxelAnim", "VoxelAnims", token, native, VoxelAnimTypes, &Stock::Registry::voxelAnims);
    case 33: case 34: case 129: case 132: case 133: case 134:
        return active->Asset("SuperWeapon", "SuperWeapons", token, native, SuperWeaponTypes, &Stock::Registry::superWeapons);
    default: return *token == '@' ? Reject("action operand", token) : native;
    }
}

// atoi and the legacy script reader both turn a mistyped ID into slot zero.
static bool ValidIndexToken(const char *token)
{
    if (*token == '@' || active->profile.empty()) return true;
    const auto *end = token + strlen(token);
    if (*token == '+') ++token;
    int value;
    const auto result = std::from_chars(token, end, value);
    return result.ec == std::errc{} && !*SkipSpace(result.ptr);
}

static int TypeIndex(const char *kind, const char *group, const char *section, const char *token, int native,
    auto& types, Stock::IDs Stock::Registry::*category)
{
    if (!ValidIndexToken(token)) return Reject(kind, token);
    const int id = active->Asset(kind, group, token, native, types, category, section);
    if (id == Invalid) return Invalid;
    return unsigned(id) < unsigned(types.Count()) && types[id] ? id : Reject(kind, token);
}

static int BuildingIndex(const char *token, int native)
{
    return TypeIndex("Building", "Buildings", "BuildingTypes", token, native, BuildingTypes, &Stock::Registry::buildings);
}

int Event(int event, const char *token, int native)
{
    token = SkipSpace(token);
    if (!active || !token) return token && *token == '@' ? Invalid : native;
    switch (event) {
    case TEVENT_BUILD: case TEVENT_BUILDING_EXISTS: case 57:
        return BuildingIndex(token, native);
    case TEVENT_BUILD_UNIT:
        return TypeIndex("Unit", "Units", "VehicleTypes", token, native, UnitTypes, &Stock::Registry::units);
    case TEVENT_BUILD_INFANTRY: case 54:
        return TypeIndex("Infantry", "Infantry", "InfantryTypes", token, native, InfantryTypes, &Stock::Registry::infantry);
    case TEVENT_BUILD_AIRCRAFT:
        return TypeIndex("Aircraft", "Aircraft", "AircraftTypes", token, native, AircraftTypes, &Stock::Registry::aircraft);
    }
    // Attacked By compares the live house index, unlike country-based events.
    if (event == TEVENT_ATTACKED_BY && *token != '@') return IsSlot(native) ? Invalid : native;
    return active->HouseOperand(token, native);
}

const char *Building(const char *token)
{
    token = SkipSpace(token);
    if (!token || *token != '@') return token;
    if (!active || _strnicmp(token, "@Building:", 10) || !token[10] || strlen(token+10) >= 24) {
        Reject("building", token);
        return nullptr;
    }
    return token + 10;
}

int Script(CCINIClass& ini, int mission, const char *token, int native)
{
    if (!active || &active->map != &ini || !token) return native;
    token = SkipSpace(token);
    if (mission == TMISSION_CHANGE_HOUSE) return active->HouseOperand(token, native);
    const bool animation = mission == TMISSION_PLAY_ANIM;
    if (!animation && mission != TMISSION_ATTACK_BUILDING_WITH_PROPERTY &&
        mission != TMISSION_MOVETO_BUILDING_WITH_PROPERTY && mission != 56 && mission != 58)
        return native;

    // Only the low word is a registry slot. Keep the original high word
    // (animation repeat count or building target property) intact.
    unsigned high = unsigned(native) >> 16;
    Text name;
    if (*token == '@') {
        if (const char *sep = strchr(token, '|')) {
            const auto *end = token + strlen(token);
            const auto result = std::from_chars(sep + 1, end, high);
            if (result.ec != std::errc{} || result.ptr != end || high > 65535) {
                Reject(animation ? "animation loop count" : "building target property", token);
                return 0xffff;
            }
            name.assign(token, sep);
            token = name.c_str();
        }
    }
    if (!animation && high >= TPROPERTY_COUNT) {
        Reject("building target property", token);
        return 0xffff;
    }
    const int id = animation ? active->Asset("Anim", "Animations", token, native & 0xffff,
        AnimTypes, &Stock::Registry::animations) : BuildingIndex(token, native & 0xffff);
    return int((high << 16) | (unsigned(id) < 65535 ? unsigned(id) : 0xffffu));
}
}
