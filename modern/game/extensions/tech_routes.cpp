// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "tech_routes.h"
#include "ai_ini.h"
#include "builtype.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "scenario.h"
#include <algorithm>
#include <map>
#include <string>
#include <string_view>
namespace GameExtensions::TechRoutes {
namespace {
std::string Fold(std::string_view s) { return AIIni::Key(s); }
std::vector<std::string> Split(std::string_view s) {
    std::vector<std::string> r;
    if (s.empty() || s == "<NONE>") return r;
    for (;;) {
        auto p = s.find(',');
        r.push_back(Fold(s.substr(0, p)));
        if (p == s.npos) break;
        s.remove_prefix(p + 1);
    }
    return r;
}
struct Route {
    std::string name;
    bool valid = false;
    std::vector<uint32_t> buildings;
};
std::vector<Route> routes;
std::map<std::string, int> keys;
std::vector<uint32_t> selected;
bool Percent(std::string s, int& n) {
    if (!s.empty() && s.back() == '%') s = Fold(std::string_view(s).substr(0, s.size() - 1));
    int whole = 0, frac = 0, scale = 1;
    bool dot = false, digit = false;
    for (char c : s) {
        if (c == '.' && !dot) {
            dot = true;
            continue;
        }
        if (c < '0' || c > '9') return false;
        digit = true;
        if (!dot) {
            whole = whole * 10 + c - '0';
            if (whole > 100) return false;
        } else if (scale < 1000000) {
            frac = frac * 10 + c - '0';
            scale *= 10;
        } else if (c != '0')
            return false;
    }
    n = whole * 1000000 + frac * (1000000 / scale);
    return digit && n <= 100000000;
}
} // namespace
void Clear() {
    routes.clear();
    keys.clear();
    selected.clear();
}
void Configure(const AIIni::Layers& config) {
    Clear();
    // Configuration-only traversal: compile names once; hot queries are direct
    // indexed reads.
    const auto registry = config.Registry("AITECHROUTES");
    if (registry.empty()) return;
    std::map<std::string, int> buildings;
    for (int i = 0; i < BuildingTypes.Count(); ++i)
        if (BuildingTypes[i]) buildings[Fold(BuildingTypes[i]->Name())] = i;
    for (const auto& slot : registry) {
        auto name = slot.second;
        if (name.empty() || name == "<NONE>" || keys.count(name)) continue;
        Route r;
        r.name = name;
        r.valid = config.Has(name, "Buildings");
        r.buildings.assign(BuildingTypes.Count(), 0);
        // Only follow alternatives reachable from the whitelist. A listed
        // main building owns its placement forms even with CountAsMain=no.
        auto pending = Split(config.Read(name, "Buildings"));
        while (!pending.empty()) {
            auto id = std::move(pending.back());
            pending.pop_back();
            const auto it = buildings.find(id);
            if (it == buildings.end()) {
                r.valid = false;
                break;
            }
            if (r.buildings[it->second]) continue;
            r.buildings[it->second] = 1;
            const auto extra = config.Read(id, "PlaceBuilding.Extra");
            if (extra == "YES" || extra == "TRUE" || extra == "1") {
                for (const char* tag : {"PlaceBuilding.OnLand", "PlaceBuilding.OnWater"})
                    for (auto& form : Split(config.Read(id, tag)))
                        if (buildings.contains(form)) pending.push_back(std::move(form));
            }
        }
        keys[name] = int(routes.size()) + 1;
        routes.push_back(std::move(r));
    }
    selected.assign(Houses.Count(), 0);
    for (int i = 0; i < Houses.Count(); ++i) {
        auto* h = Houses[i];
        if (!h || !h->Class || h->Is_Human_Player() || !Scen) continue;
        auto country = Fold(h->Class->Name());
        auto names = Split(config.Read(country, "AI.TechRoutes")),
             chances = Split(config.Read(country, "AI.TechRouteChances"));
        if (names.empty() || names.size() != chances.size()) continue;
        std::vector<int> ends, ids;
        int total = 0;
        bool valid = true;
        for (size_t j = 0; j < names.size(); ++j) {
            int w = 0, k = Key(names[j].c_str());
            if (!k || !routes[k - 1].valid || !Percent(chances[j], w) || w > 100000000 - total) {
                valid = false;
                break;
            }
            total += w;
            ends.push_back(total);
            ids.push_back(k);
        }
        if (valid && total == 100000000) {
            int roll = Scen->RandomNumber(0, total - 1);
            selected[i] = ids[std::upper_bound(ends.begin(), ends.end(), roll) - ends.begin()];
        }
    }
}
int Key(const char* id) {
    auto it = keys.find(Fold(id ? id : ""));
    return it == keys.end() ? 0 : it->second;
}
bool ValidKey(int k) { return k > 0 && size_t(k) <= routes.size(); }
bool Matches(const HouseClass& h, int k) {
    auto i = int(h.HeapID);
    return ValidKey(k) && routes[k - 1].valid && !h.Is_Human_Player() && i >= 0 && size_t(i) < selected.size() &&
           selected[i] == uint32_t(k);
}
bool Allows(const HouseClass& h, const BuildingTypeClass& b) {
    auto i = int(h.HeapID);
    if (i < 0 || size_t(i) >= selected.size() || !selected[i]) return true;
    int k = selected[i];
    if (!ValidKey(k) || !routes[k - 1].valid || h.Is_Human_Player()) return true;
    auto j = b.Fetch_Heap_ID();
    return j >= 0 && size_t(j) < routes[k - 1].buildings.size() && routes[k - 1].buildings[j];
}
void Capture(std::vector<uint32_t>& w) {
    w.clear();
    if (routes.empty()) return;
    w.push_back(1);
    w.push_back(uint32_t(routes.size()));
    for (auto& r : routes) {
        w.push_back(uint32_t(r.name.size()));
        for (unsigned char ch : r.name)
            w.push_back(ch);
        w.push_back(r.valid);
        w.push_back(uint32_t(r.buildings.size()));
        w.insert(w.end(), r.buildings.begin(), r.buildings.end());
    }
    w.push_back(uint32_t(selected.size()));
    w.insert(w.end(), selected.begin(), selected.end());
}
namespace {
bool Decode(const std::vector<uint32_t>& w, std::vector<Route>& rs, std::vector<uint32_t>& ss) {
    if (w.empty()) return true;
    size_t p = 0;
    auto take = [&](uint32_t& n) {
        if (p == w.size()) return false;
        n = w[p++];
        return true;
    };
    uint32_t v, n;
    if (!take(v) || v != 1 || !take(n) || n > 65536) return false;
    std::map<std::string, int> seen;
    for (uint32_t i = 0; i < n; ++i) {
        Route r;
        uint32_t len, x;
        if (!take(len) || !len || len > 8192 || len > w.size() - p) return false;
        for (uint32_t j = 0; j < len; ++j) {
            if (!take(x) || !x || x > 255) return false;
            r.name += char(x);
        }
        if (Fold(r.name) != r.name || !seen.emplace(r.name, 1).second || !take(x) || x > 1) return false;
        r.valid = x;
        if (!take(len) || len != uint32_t(BuildingTypes.Count()) || len > w.size() - p) return false;
        for (uint32_t j = 0; j < len; ++j) {
            if (!take(x) || x > 1) return false;
            r.buildings.push_back(x);
        }
        rs.push_back(std::move(r));
    }
    if (!take(n) || n != uint32_t(Houses.Count()) || n > w.size() - p) return false;
    for (uint32_t i = 0; i < n; ++i) {
        if (!take(v) || v > rs.size() || (v && !rs[v - 1].valid)) return false;
        ss.push_back(v);
    }
    return p == w.size();
}
} // namespace
bool Validate(const std::vector<uint32_t>& w, int& count) {
    std::vector<Route> r;
    std::vector<uint32_t> s;
    bool ok = Decode(w, r, s);
    count = ok ? int(r.size()) : 0;
    return ok;
}
bool Restore(const std::vector<uint32_t>& w) {
    std::vector<Route> r;
    std::vector<uint32_t> s;
    if (!Decode(w, r, s)) return false;
    Clear();
    routes = std::move(r);
    selected = std::move(s);
    for (size_t i = 0; i < routes.size(); ++i)
        keys[routes[i].name] = int(i) + 1;
    return true;
}
} // namespace GameExtensions::TechRoutes
