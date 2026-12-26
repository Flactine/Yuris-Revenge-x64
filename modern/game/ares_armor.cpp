// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_armor.h"
#include "game/debug_log.h"
#include "_rules.h"
#include "ccini.h"
#include "globals.h"
#include "rules.h"
#include "warhead.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <string_view>
#include <unordered_set>

namespace AresArmor {
namespace {
// TypeList persists count + plain entries. Reserve once instead of growing by
// ten entries per read, and reject a mismatched warhead count before allocation.
template<class T>
HRESULT ReadEntries(IStream *stream, TypeList<T> &entries, int expected = -1)
{
    entries.Clear();
    int count;
    HRESULT result = Read_Object_Count(stream, count);
    if (FAILED(result)) return result;
    if (expected >= 0 && count != expected) return STG_E_INVALIDHEADER;
    if (!count) return S_OK;
    try {
        if (!entries.Resize(count)) return E_OUTOFMEMORY;
    } catch (std::bad_alloc const &) { return E_OUTOFMEMORY; }
    result = Read_Exact(stream, &entries[0], static_cast<ULONG>(count * sizeof(T)));
    if (FAILED(result)) { entries.Clear(); return result; }
    entries.Set_Active(count);
    return S_OK;
}

int Builtin(char const *name)
{
    constexpr int ids[] = {ARMOR_CONCRETE, ARMOR_FLAK, ARMOR_HEAVY, ARMOR_LIGHT, ARMOR_MEDIUM,
        ARMOR_NONE, ARMOR_PLATE, ARMOR_SPECIAL_1, ARMOR_SPECIAL_2, ARMOR_STEEL, ARMOR_WOOD};
    int begin = 0, end = ARMOR_COUNT;
    while (begin < end) {
        const int mid = (begin + end) / 2;
        const int cmp = _stricmp(name, ArmorName[ids[mid]]);
        if (!cmp) return ids[mid];
        if (cmp < 0) end = mid;
        else begin = mid + 1;
    }
    return -1;
}

bool Number(char const *text, double &value)
{
    char *end = nullptr;
    double n = std::strtod(text, &end);
    if (end == text || !std::isfinite(n)) return false;
    end += std::strspn(end, " \t");
    if (*end == '%') {
        n /= 100;
        ++end;
        end += std::strspn(end, " \t");
    }
    if (*end) return false;
    value = n;
    return true;
}

// Both literals round up to binary64. Game startup sets _RC_CHOP, so
// strtod("0.01") and 1 / 100.0 can instead yield the adjacent lower value.
// Match only the two encodings of each sentinel, leaving damage untouched.
const double OnePercentChopped = std::nextafter(0.01, 0.0);
const double TwoPercentChopped = std::nextafter(0.02, 0.0);

unsigned char Defaults(double value)
{
    if (value == 0) return 0;
    if (value == 0.01 || value == OnePercentChopped) return Force;
    if (value == 0.02 || value == TwoPercentChopped) return Force | Retaliate;
    return All;
}

void Overrides(WarheadTypeClass &wh, INIClass::INISection const &section)
{
    // One pass over this INI section handles mixed-case names without generating
    // four string keys and probing the INI for every possible armor.
    for (auto *p = section.EntryList.First(); p && p->Is_Valid(); p = p->Next()) {
        if (!p->Value || _strnicmp(p->Entry, "Versus.", 7)) continue;
        const char *name = p->Entry + 7;
        const char *suffix = std::strrchr(name, '.');
        unsigned char bit = 0;
        if (suffix) {
            if (!_stricmp(suffix, ".ForceFire")) bit = Force;
            else if (!_stricmp(suffix, ".Retaliate")) bit = Retaliate;
            else if (!_stricmp(suffix, ".PassiveAcquire")) bit = Passive;
        }
        char key[sizeof(Definition::Name)];
        const size_t length = bit ? size_t(suffix - name) : std::strlen(name);
        if (!length || length >= sizeof(key)) continue;
        std::memcpy(key, name, length);
        key[length] = 0;
        const int id = Lookup(key);
        if (id < 0) {
            if (YR::DebugLog::enabled)
                YR::DebugLog::Write("armor: [%s] unknown %s", section.Section, p->Entry);
            continue;
        }
        Entry *custom = id < ARMOR_COUNT ? nullptr : &wh.CustomVerses[id - ARMOR_COUNT];
        if (!bit) {
            if (custom && Number(p->Value, custom->DeclaredValue)) custom->Overrides |= Damage;
            else if (custom && YR::DebugLog::enabled)
                YR::DebugLog::Write("armor: [%s] invalid %s=%s", section.Section, p->Entry, p->Value);
            continue;
        }
        auto &flags = custom ? custom->DeclaredFlags : wh.ArmorFlags[id];
        auto &mask = custom ? custom->Overrides : wh.ArmorOverrides[id];
        switch (*p->Value) {
        case 'Y': case 'y': case 'T': case 't': case '1': flags |= bit; break;
        case 'N': case 'n': case 'F': case 'f': case '0': flags &= ~bit; break;
        default: continue;
        }
        mask |= bit;
    }
}

void ReadOverrides(WarheadTypeClass &wh, CCINIClass const &ini, INIClass::INISection const &section)
{
    // Ordinary [child]:[parent] is already flattened by INIClass. $Inherits
    // is lazy: the physical entries alone do not contain the parent's Versus.*.
    if (!section.Find_Entry("$Inherits")) {
        Overrides(wh, section);
        return;
    }
    using Section = INIClass::INISection;
    std::vector<Section const *> ordered;
    std::vector<Section const *> stack{&section};
    std::unordered_set<Section const *> seen;
    while (!stack.empty()) {
        auto *current = stack.back();
        stack.pop_back();
        if (!seen.insert(current).second) continue;
        ordered.push_back(current);
        auto *parents = current->Find_Entry("$Inherits");
        if (!parents || !parents->Value) continue;
        // Match Find_Entry's first-parent depth-first precedence, including
        // shared ancestors and cycles. Push siblings from right to left.
        std::string_view names(parents->Value);
        while (!names.empty()) {
            const auto comma = names.rfind(',');
            auto name = names.substr(comma == names.npos ? 0 : comma + 1);
            names = comma == names.npos ? std::string_view{} : names.substr(0, comma);
            const auto first = name.find_first_not_of(" \t");
            if (first == name.npos) continue;
            name = name.substr(first, name.find_last_not_of(" \t") - first + 1);
            if (auto *parent = ini.Find_Section(std::string(name).c_str())) stack.push_back(parent);
        }
    }
    for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) Overrides(wh, **it);
}

// Dependency order determines when a result is available. Registration ID
// determines which explicit declaration wins, separately for each property.
// Only the path to this armor contributes, never a sibling's overrides.
void Resolve(WarheadTypeClass &wh, Registry const &registry)
{
    struct Sources {
        int damage = -1;
        int flags[3] = {-1, -1, -1};
    };
    auto &values = wh.CustomVerses;
    std::vector<Sources> sources(values.Count());
    for (int i = 0; i < values.Count(); ++i) {
        const int id = registry.Order[i];
        const auto &def = registry.Types[id];
        auto &slot = values[id];
        auto &origin = sources[id];
        unsigned char flags = 0;
        if (def.Parent >= ARMOR_COUNT) {
            const int parent = def.Parent - ARMOR_COUNT;
            origin = sources[parent];
            slot.Value = values[parent].Value;
            flags = values[parent].Flags;
        } else if (def.Parent >= 0) {
            slot.Value = wh.Modifier[def.Parent];
            flags = wh.ArmorFlags[def.Parent];
            for (int j = 0; j < 3; ++j)
                if (wh.ArmorOverrides[def.Parent] & (1 << j)) origin.flags[j] = def.Parent;
        } else {
            slot.Value = def.Value;
        }

        const int rank = ARMOR_COUNT + id;
        if ((slot.Overrides & Damage) && rank > origin.damage) {
            slot.Value = slot.DeclaredValue;
            origin.damage = rank;
        }
        // 0/1/2% supply defaults only. Inherited explicit targeting choices
        // survive changing the damage percentage, independently of each other.
        const auto defaults = Defaults(slot.Value);
        for (int j = 0; j < 3; ++j) {
            const auto bit = 1 << j;
            if ((slot.Overrides & bit) && rank > origin.flags[j]) {
                origin.flags[j] = rank;
                flags = (flags & ~bit) | (slot.DeclaredFlags & bit);
            } else if (origin.flags[j] < 0) {
                flags = (flags & ~bit) | (defaults & bit);
            }
        }
        slot.Flags = flags;
        // A legal Ares immunity can still allow automatic targeting. Report
        // the winning source at ingestion, never on each hit or target scan.
        if (YR::DebugLog::enabled && slot.Value == 0 && (flags & Passive)) {
            const char *source = origin.damage >= ARMOR_COUNT
                ? registry.Types[origin.damage - ARMOR_COUNT].Name : "base";
            YR::DebugLog::Write("armor: [%s] %s damage=0 source=%s PassiveAcquire=yes",
                wh.Name(), def.Name, source);
        }
    }
}
}

int Lookup(char const *name)
{
    if (!name || !*name) return -1;
    return Rule ? Rule->ArmorTypes.Find(name) : Builtin(name);
}

void Registry::Clear()
{
    Types.Clear();
    Names.Clear();
    Order.Clear();
}

int Registry::Position(char const *name) const
{
    int begin = 0, end = Names.Count();
    while (begin < end) {
        const int mid = (begin + end) / 2;
        if (_stricmp(Types[Names[mid]].Name, name) < 0) begin = mid + 1;
        else end = mid;
    }
    return begin;
}

int Registry::Find(char const *name) const
{
    const int id = Builtin(name);
    if (id >= 0) return id;
    const int pos = Position(name);
    return pos < Names.Count() && !_stricmp(Types[Names[pos]].Name, name) ? ARMOR_COUNT + Names[pos] : -1;
}

void Registry::Read(CCINIClass const &ini)
{
    auto *section = ini.Find_Section("ArmorTypes");
    if (!section) return;
    const int limit = Types.Count() + section->EntryIndex.Count();
    if (Types.Length() < limit) Types.Resize(limit);
    if (Names.Length() < limit) Names.Resize(limit);
    // Register names first so forward references and map overrides retain stable IDs.
    for (auto *p = section->EntryList.First(); p && p->Is_Valid(); p = p->Next()) {
        const auto length = std::strlen(p->Entry);
        if (!length || length >= sizeof(Definition::Name) || Find(p->Entry) >= 0) continue;
        Definition def{};
        // The saved field must stay zero-padded. Debug strcpy_s fills the
        // remainder with 0xFE, which fails the loader's final-byte check.
        std::memcpy(def.Name, p->Entry, length);
        def.Parent = -1;
        def.Value = 1;
        Types.Add(def);
        Names.Insert(Position(def.Name), Types.Count() - 1);
    }
    for (auto *p = section->EntryList.First(); p && p->Is_Valid(); p = p->Next()) {
        const int id = Find(p->Entry);
        if (id < ARMOR_COUNT || !p->Value) continue;
        auto &def = Types[id - ARMOR_COUNT];
        if (Number(p->Value, def.Value)) def.Parent = -1;
        else if (const int parent = Find(p->Value); parent >= 0) def.Parent = parent;
        else if (YR::DebugLog::enabled)
            YR::DebugLog::Write("armor: %s unknown parent or ratio '%s'", def.Name, p->Value);
    }
    Sort(false);
}

bool Registry::Sort(bool loading)
{
    // Iterative parent-first ordering once per definition layer or load. Avoid
    // recursion on deep chains and repeated parent walks on every warhead.
    Order.Reset_Active();
    if (Order.Length() < Types.Count()) Order.Resize(Types.Count());
    std::vector<unsigned char> state(Types.Count());
    std::vector<int> path;
    for (int i = 0; i < Types.Count(); ++i) {
        if (state[i]) continue;
        int j = i;
        while (j >= 0 && !state[j]) {
            state[j] = 1;
            path.push_back(j);
            j = Types[j].Parent - ARMOR_COUNT;
        }
        if (j >= 0 && state[j] == 1) {
            if (loading) return false;
            // A malformed cycle has no base. Break the closing edge at 100%.
            auto &last = Types[path.back()];
            if (YR::DebugLog::enabled)
                YR::DebugLog::Write("armor: cycle at %s -> %s, using 100%%",
                    last.Name, Types[j].Name);
            last.Parent = -1;
            last.Value = 1;
        }
        while (!path.empty()) {
            const int id = path.back();
            path.pop_back();
            state[id] = 2;
            Order.Add(id);
        }
    }
    return true;
}

HRESULT Registry::Save(IStream *stream) const
{
    return Types.Save(stream);
}

HRESULT Registry::Load(IStream *stream)
{
    Clear();
    HRESULT result = ReadEntries(stream, Types);
    if (FAILED(result) || !Types.Count()) return result;
    try {
        Names.Resize(Types.Count());
        for (int i = 0; i < Types.Count(); ++i) {
            auto const &def = Types[i];
            if (!def.Name[0] || def.Name[sizeof(def.Name) - 1] || Builtin(def.Name) >= 0 ||
                !std::isfinite(def.Value) || def.Parent < -1 || def.Parent >= ARMOR_COUNT + Types.Count()) {
                Clear();
                return STG_E_INVALIDHEADER;
            }
            Names.Add(i);
        }
        auto *first = &Names[0];
        std::sort(first, first + Names.Count(), [this](int a, int b) {
            return _stricmp(Types[a].Name, Types[b].Name) < 0;
        });
        for (int i = 1; i < Names.Count(); ++i) {
            if (!_stricmp(Types[Names[i - 1]].Name, Types[Names[i]].Name)) {
                Clear();
                return STG_E_INVALIDHEADER;
            }
        }
        if (Sort(true)) return S_OK;
        Clear();
        return STG_E_INVALIDHEADER;
    } catch (std::bad_alloc const &) { Clear(); return E_OUTOFMEMORY; }
}

void Read(WarheadTypeClass &wh, CCINIClass const *ini)
{
    auto &values = wh.CustomVerses;
    const int count = Rule ? Rule->ArmorTypes.Types.Count() : 0;
    if (values.Length() < count) values.Resize(count);
    if (values.Count() < count) {
        std::memset(&values[values.Count()], 0, (count - values.Count()) * sizeof(Entry));
    }
    values.Set_Active(count);
    if (ini) {
        char line[INIClass::MAX_LINE_LENGTH];
        if (ini->Get_String(wh.Name(), "Verses", nullptr, line, sizeof(line))) {
            char *next = line;
            for (int i = 0; i < ARMOR_COUNT && next; ++i) {
                char *token = next;
                next = std::strchr(token, ',');
                if (next) *next++ = 0;
                Number(token, wh.Modifier[i]);
            }
        }
        if (auto *section = ini->Find_Section(wh.Name())) ReadOverrides(wh, *ini, *section);
        for (int i = 0; i < ARMOR_COUNT; ++i) {
            const auto mask = wh.ArmorOverrides[i];
            wh.ArmorFlags[i] = (wh.ArmorFlags[i] & mask) | (Defaults(wh.Modifier[i]) & ~mask);
        }
    }
    if (count) Resolve(wh, Rule->ArmorTypes);
}

HRESULT Load(WarheadTypeClass &wh, IStream *stream)
{
    for (int i = 0; i < ARMOR_COUNT; ++i) {
        if (!std::isfinite(wh.Modifier[i]) || wh.ArmorFlags[i] > All || wh.ArmorOverrides[i] > All)
            return STG_E_INVALIDHEADER;
    }
    auto &values = wh.CustomVerses;
    HRESULT result = ReadEntries(stream, values, Rule ? Rule->ArmorTypes.Types.Count() : 0);
    if (FAILED(result)) return result;
    for (int i = 0; i < values.Count(); ++i) {
        auto const &slot = values[i];
        if (!std::isfinite(slot.Value) || !std::isfinite(slot.DeclaredValue) ||
            slot.Flags > All || (slot.DeclaredFlags & ~(slot.Overrides & All)) || slot.Overrides > (All | Damage)) {
            values.Clear();
            return STG_E_INVALIDHEADER;
        }
    }
    // Rebuild using the same sources as a fresh game, never trust a stale
    // inherited value from the stream. No pointers survive a rules reload.
    try {
        if (values.Count()) Resolve(wh, Rule->ArmorTypes);
    } catch (std::bad_alloc const &) { values.Clear(); return E_OUTOFMEMORY; }
    return S_OK;
}
}
