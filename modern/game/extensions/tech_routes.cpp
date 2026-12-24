// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "tech_routes.h"
#include "yrpp_b2_routes.h"
#include "yrpp_b2_access.h"
#include "b2_p5_access.h"
#include <set>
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
#include "b2_p5_routes.inc"
} // namespace
void Clear() {
    routes.clear();
    keys.clear();
    selected.clear();
}
void Configure(const AIIni::Layers& config) {
    Clear();
    if (const auto* api=Pipeline::Get(true); api && api->compile) {
        RouteDraft draft;
        Pipeline::Transaction<AIIni::Layers,RouteDraft> transaction{config,draft};
        if (transaction.Run(api,YR_PLAN_ROUTES)) {
            draft.Commit();
            return;
        }
    }
    // Configuration-only traversal: compile names once; hot queries are direct
    // indexed reads.
    const auto registry = config.Registry("AITECHROUTES");
    if (registry.empty()) return;
    const auto* policy=B2::AI(true);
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
        // Only an explicit policy can add unlisted types. Consult each
        // indexed name once per valid route here, never during Can_Build.
        if (r.valid && policy && policy->allow) {
            for (const auto& [id,index]:buildings) {
                int32_t value=-1;
                if (policy->allow(name.c_str(),id.c_str(),int(r.buildings[index]),&value)==1 && unsigned(value)<=1)
                    r.buildings[index]=uint32_t(value);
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
        auto compile = [&](bool replace) {
            Choices choices(names.size());
            for (size_t j = 0; j < names.size(); ++j) {
                const auto it=keys.find(names[j]);
                if (it==keys.end() || !routes[it->second-1].valid) return 0;
                int32_t w=-1;
                if (replace) {
                    if (policy->weight(country.c_str(),names[j].c_str(),chances[j].c_str(),&w)!=1) return 0;
                } else if (!Percent(chances[j],w)) return 0;
                if (!choices.Add(it->second,w)) return 0;
            }
            return choices.Pick([](int lo,int hi) { return Scen->RandomNumber(lo,hi); },
                [&](const int* ends,uint32_t count,int roll) {
                    return PickSlot(policy,country.c_str(),ends,count,roll);
                });
        };
        // Reject partial weights as one unit before drawing. Reparse only on
        // failure, avoiding a second permanent distribution per country.
        if (policy && policy->weight) selected[i]=compile(true);
        if (!selected[i]) selected[i]=compile(false);
    }
}
int Key(const char* id) {
    auto it = keys.find(Fold(id ? id : ""));
    return it == keys.end() ? 0 : it->second;
}
bool ValidKey(int k) { return k > 0 && size_t(k) <= routes.size(); }
bool Matches(const HouseClass& h, int k) {
    return ValidKey(k) && routes[k - 1].valid && Selected(selected,int(h.HeapID),h.Is_Human_Player()) == k;
}
bool Allows(const HouseClass& h, const BuildingTypeClass& b) {
    if (selected.empty()) return true;
    const int k = Selected(selected,int(h.HeapID),h.Is_Human_Player());
    return !ValidKey(k) || !routes[k - 1].valid || Listed(routes[k - 1].buildings,b.Fetch_Heap_ID());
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
