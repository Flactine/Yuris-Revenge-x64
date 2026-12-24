// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ccini.h"
#include "_rules.h"
#include <map>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

namespace GameExtensions::AIIni {
inline std::string Key(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == text.npos) return {};
    std::string key(text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1));
    for (char& ch : key)
        if (ch >= 'a' && ch <= 'z') ch -= 32;
    return key;
}

// The native section hash is case sensitive. Index borrowed sections once
// per scenario for both condition and route definitions, never their contents.
class Layers {
    using Section = INIClass::INISection;
    struct Pair {
        Section* base{};
        Section* local{};
    };
    std::unordered_map<std::string, Pair> sections;
    Pair Find(const std::string& section) const {
        const auto it = sections.find(section);
        return it == sections.end() ? Pair{} : it->second;
    }
    const INIClass::INIEntry* Entry(const std::string& section, const char* name) const {
        const auto [base, local] = Find(section);
        if (local)
            if (auto* e = local->Find_Entry(name)) return e;
        return base ? base->Find_Entry(name) : nullptr;
    }

  public:
    explicit Layers(CCINIClass* map) {
        auto index = [&](CCINIClass* ini, bool overlay) {
            if (!ini) return;
            for (auto* s = ini->SectionList.First(); s && s->Is_Valid(); s = s->Next()) {
                if (!s->Section) continue;
                auto& item = sections[Key(s->Section)];
                (overlay ? item.local : item.base) = s;
            }
        };
        index(RuleINI, false);
        if (map != RuleINI) index(map, true);
    }
    bool Has(const std::string& section, const char* name) const { return Entry(section, name) != nullptr; }
    // Configuration only. Walk only requested sections. Charge both layers
    // before folding duplicate keys so overrides cannot bypass the budget.
    template<class Sink>
    bool Visit(const std::string& section, unsigned& remaining, Sink sink) const {
        const auto pair=Find(Key(section));
        std::map<std::string,const char*> merged;
        for (auto* s : {pair.base, pair.local}) if (s) {
            for (auto* e=s->EntryList.First(); e && e->Is_Valid(); e=e->Next()) {
                if (!remaining) return false;
                --remaining;
                if (!e->Entry) continue;
                const char* value=e->Value ? e->Value : "";
                if (strnlen(e->Entry,257)>256 || strnlen(value,8193)>8192) return false;
                merged[Key(e->Entry)]=value;
            }
        }
        for (const auto& [key,value]:merged)
            if (!sink(key.c_str(),value)) return false;
        return true;
    }
    std::string Read(const std::string& section, const char* name) const {
        auto* e = Entry(section, name);
        return e && e->Value ? Key(e->Value) : std::string{};
    }
    std::map<std::string, std::string> Registry(const std::string& section) const {
        std::map<std::string, std::string> values;
        const auto pair = Find(section);
        for (auto* s : {pair.base, pair.local})
            if (s) {
                for (auto* e = s->EntryList.First(); e && e->Is_Valid(); e = e->Next())
                    if (e->Entry) values[Key(e->Entry)] = e->Value ? Key(e->Value) : std::string{};
            }
        return values;
    }
};
} // namespace GameExtensions::AIIni
