// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "ai_conditions.h"
#include "team_decisions_runtime.h"
#include "ai_conditions_api.h"
#include "yrpp_b2_access.h"
#include "b2_p5_access.h"
#include "ai_ini.h"
#include "condition_values.h"
#include "team_raid.h"
#include "tech_routes.h"
#include "map_rules.h"
#include "service_lookup.h"
#include "persistence/policy_block.h"
#include "aitrig.h"
#include "crc.h"
#include "globals.h"
#include "suprtype.h"
#include "game/common_counts.h"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <string>
#include <unordered_set>
#include <vector>

namespace GameExtensions::AIConditions {
namespace {
using Node = PH_AIConditionNodeV1;
using AIIni::Key;
struct Program {
    std::vector<Node> nodes;
    std::vector<uint32_t> edges;
    std::vector<PH_AIConditionCacheV1> cache;
    uint64_t serial{};
    int neutral = -1;
};
Program live;
uint32_t routeWords{};

const PhobosAIConditionsV1* Service() {
    const auto* api = Lookup<PhobosAIConditionsV1>(PH_AI_CONDITIONS_SERVICE, 1);
    return api && api->semantics == 1 && api->validate && api->evaluate ? api : nullptr;
}

template <class T> bool Number(std::string_view text, T& value) {
    if (text.empty()) return false;
    const auto* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}
bool Boolean(const std::string& value, bool& result) {
    if (value == "YES" || value == "TRUE" || value == "1")
        result = true;
    else if (value == "NO" || value == "FALSE" || value == "0")
        result = false;
    else
        return false;
    return true;
}

struct Reference {
    int key{};
    unsigned depth{};
};
struct Compiler {
    const AIIni::Layers& config;
    const YR_TeamPlansV1* policy=B2::Team(true);
    std::unordered_set<std::string> roots, children;
    std::unordered_map<std::string, Reference> compiled;
    std::unordered_map<std::string, int> types, supers;
    bool respectAll{}, indexedTypes{}, indexedSupers{};

    explicit Compiler(const AIIni::Layers& source,bool legacy=true) : config(source) {
        if (!legacy) return;
        auto ids = [&](const char* registry, auto& names) {
            for (const auto& entry : config.Registry(registry))
                if (!entry.second.empty() && entry.second != "<NONE>") names.insert(entry.second);
        };
        ids("CONDITIONS", roots);
        ids("SUBTYPE", children);
        Boolean(config.Read("AI", "AITrigger.RespectTechLevel"), respectAll);
    }

    int Object(const std::string& name, bool weapon) {
        // Lookup tables are temporary and only built for referenced categories.
        if (weapon && !indexedSupers) {
            indexedSupers = true;
            for (int i = 0; i < SuperWeaponTypes.Count(); ++i)
                if (auto* type = SuperWeaponTypes[i]) supers.emplace(Key(type->Name()), i + 1);
        } else if (!weapon && !indexedTypes) {
            indexedTypes = true;
            types.reserve(TechnoTypes.Count());
            for (int i = 0; i < TechnoTypes.Count(); ++i) {
                const auto* type = TechnoTypes[i];
                if (!type) continue;
                const int k = YR::Common::TypeKey::From(*type).UnscoredIndex() + 1;
                if (k > 0 && ConditionValues::Resolve(k) == type) types.emplace(Key(type->Name()), k);
            }
        }
        const auto& table = weapon ? supers : types;
        const auto it = table.find(name);
        return it == table.end() ? 0 : it->second;
    }

    bool LegacyTokens(const std::string& id, const std::string& kind, Node& n) {
        const auto subject = config.Read(id, "House");
        if (subject == "ENEMY")
            n.subject = PH_AI_ENEMY;
        else if (subject == "NEUTRAL")
            n.subject = PH_AI_NEUTRAL;
        else if (!subject.empty() && subject != "SELF")
            return false;
        auto op = config.Read(id, "Operator");
        if (op.empty() || op == ">=")
            n.compare = PH_AI_GREATER_EQUAL;
        else if (op == "<")
            n.compare = PH_AI_LESS;
        else if (op == "<=")
            n.compare = PH_AI_LESS_EQUAL;
        else if (op == "==")
            n.compare = PH_AI_EQUAL;
        else if (op == ">")
            n.compare = PH_AI_GREATER;
        else if (op == "!=")
            n.compare = PH_AI_NOT_EQUAL;
        else
            return false;
        if (kind == "COUNT")
            n.kind = PH_AI_COUNT;
        else if (kind == "PREREQUISITE")
            n.kind = PH_AI_PREREQUISITE;
        else if (kind == "MONEY")
            n.kind = PH_AI_MONEY;
        else if (kind == "POWERSURPLUS")
            n.kind = PH_AI_POWER_SURPLUS;
        else if (kind == "LOWPOWER")
            n.kind = PH_AI_LOW_POWER;
        else if (kind == "SUPERWEAPON")
            n.kind = PH_AI_SUPER_WEAPON;
        else if (kind == "CAPTURERAIDS")
            n.kind = PH_AI_CAPTURE_RAIDS;
        else if (kind == "TECHROUTE")
            n.kind = PH_AI_TECH_ROUTE;
        else return false;
        return true;
    }
    bool Leaf(const std::string& id, Node& n) {
        if (n.kind==PH_AI_TECH_ROUTE) {
            n.object = TechRoutes::Key(config.Read(id, "Route").c_str());
            return n.object > 0;
        }
        if (n.kind == PH_AI_COUNT || n.kind == PH_AI_PREREQUISITE || n.kind == PH_AI_SUPER_WEAPON) {
            n.object = Object(config.Read(id, "Object"), n.kind == PH_AI_SUPER_WEAPON);
            if (!n.object) return false;
        }
        const auto text = config.Read(id, "Value");
        if (n.kind == PH_AI_PREREQUISITE || n.kind == PH_AI_LOW_POWER || n.kind == PH_AI_CAPTURE_RAIDS) {
            bool expected = true;
            if (!text.empty() && !Boolean(text, expected)) return false;
            n.value = expected ? 1 : 0;
            return true;
        }
        std::string_view numeric = text;
        if (numeric.starts_with('+')) {
            numeric.remove_prefix(1);
            if (numeric.starts_with('-')) return false;
        }
        if (!Number(numeric, n.value) || !std::isfinite(n.value)) return false;
        if (n.kind == PH_AI_COUNT) return n.value >= 0 && n.value <= INT_MAX && std::floor(n.value) == n.value;
        return n.kind != PH_AI_SUPER_WEAPON || (n.value >= 0 && n.value <= 100);
    }

    Reference Compile(const std::string& id, unsigned level) {
        if (level > 128) return {-1, 0};
        // A zero key marks the active DFS path or an invalid definition.
        // References survive a rehash, iterators do not.
        auto [it, fresh] = compiled.try_emplace(id);
        auto& ref = it->second;
        if (!fresh) return ref;
        Node n{};
        const auto kind = config.Read(id, "Type");
        unsigned depth = 1;
        bool supplied=false;
        if (policy && policy->condition) {
            supplied=policy->condition(kind.c_str(),config.Read(id,"House").c_str(),config.Read(id,"Operator").c_str(),
                &n.kind,&n.subject,&n.compare)==1 && n.kind>=PH_AI_ALL && n.kind<=PH_AI_CAPTURE_RAIDS &&
                n.subject<=PH_AI_NEUTRAL && n.compare<=PH_AI_NOT_EQUAL;
        }
        if (!supplied) {
            n={};
            if (kind=="ALL" || kind=="ANY" || kind=="NOT")
                n.kind=kind=="ALL" ? PH_AI_ALL : kind=="ANY" ? PH_AI_ANY : PH_AI_NOT;
            else if (!LegacyTokens(id,kind,n)) return {};
        }
        if (n.kind<=PH_AI_NOT) {
            n.subject=n.compare=0;
            const auto names = config.Read(id, "Subtype");
            std::string_view rest = names;
            std::vector<uint32_t> edges;
            for (;;) {
                const auto comma = rest.find(',');
                const auto name = Key(rest.substr(0, comma));
                if (!children.contains(name)) return {};
                const auto child = Compile(name, level + 1);
                // Only this path exceeded the limit. Do not poison a shared
                // subtree that is valid when reached from a shallower root.
                if (child.key < 0) {
                    compiled.erase(id);
                    return {-1, 0};
                }
                if (!child.key || child.depth >= 128) return {};
                depth = std::max(depth, child.depth + 1);
                edges.push_back(uint32_t(child.key - 1));
                if (comma == rest.npos) break;
                rest.remove_prefix(comma + 1);
            }
            if (n.kind == PH_AI_NOT && edges.size() != 1) return {};
            n.first = uint32_t(live.edges.size());
            n.count = uint32_t(edges.size());
            live.edges.insert(live.edges.end(), edges.begin(), edges.end());
        } else if (!Leaf(id, n))
            return {};
        live.nodes.push_back(n);
        ref = {int(live.nodes.size()), depth};
        return ref;
    }

    Binding Bind(const std::string& id, int raw) {
        constexpr Binding bad{-1, 0, 0};
        Binding gate{-2, 0, -1};
        const bool respect = config.Has(id, "RespectTechLevel");
        const bool low = config.Has(id, "TechLevel.Min"), high = config.Has(id, "TechLevel.Max");
        if (config.Has(id, "Conditions")) {
            const auto name = config.Read(id, "Conditions");
            if (name != "<NONE>") {
                if (!roots.contains(name)) return bad;
                gate.root = Compile(name, 1).key;
                if (gate.root <= 0) return bad;
            }
        }
        if (gate.root < 0 && !low && !high && !respect && !respectAll) return {};
        if (policy && policy->levels) {
            int32_t minimum=-1,maximum=-2;
            if (policy->levels(raw,respectAll,respect ? config.Read(id,"RespectTechLevel").c_str() : nullptr,
                low ? config.Read(id,"TechLevel.Min").c_str() : nullptr,
                high ? config.Read(id,"TechLevel.Max").c_str() : nullptr,&minimum,&maximum)==1 &&
                minimum>=0 && (maximum==-1 || maximum>=minimum)) return {gate.root,minimum,maximum};
        }
        bool local = false;
        if (respect && !Boolean(config.Read(id, "RespectTechLevel"), local)) return bad;
        if (low && (!Number(config.Read(id, "TechLevel.Min"), gate.minimum) || gate.minimum < 0)) return bad;
        if (high && (!Number(config.Read(id, "TechLevel.Max"), gate.maximum) || gate.maximum < -1)) return bad;
        if (local || respectAll) {
            if (raw == INT_MIN) return bad;
            gate.minimum = std::max(raw, gate.minimum);
        }
        if (gate.maximum >= 0 && gate.maximum < gate.minimum) return bad;
        return gate;
    }
};

PH_AIConditionGraphV1 Graph(const std::vector<Node>& nodes, const std::vector<uint32_t>& edges) {
    return {nodes.data(), edges.data(), uint32_t(nodes.size()), uint32_t(edges.size())};
}
bool Validate(const std::vector<Node>& nodes, const std::vector<uint32_t>& edges) {
    if (nodes.empty()) return edges.empty();
    auto* api = Service();
    const auto graph = Graph(nodes, edges);
    std::vector<uint32_t> depths(nodes.size());
    return api && api->validate(&graph, depths.data(), graph.node_count) == 1;
}
#include "b2_p5_graph.inc"
bool ConfigureGraph(const AIIni::Layers& config,std::vector<Binding>& bindings) {
    const auto* api=Pipeline::Get(true);
    if (!api || !api->compile) return false;
    GraphDraft draft(config);
    Pipeline::Transaction<AIIni::Layers,GraphDraft> transaction{config,draft};
    if (!transaction.Run(api,YR_PLAN_GRAPH)) return false;
    draft.Commit();
    bindings=std::move(draft.bindings);
    return true;
}
struct Context {
    const HouseClass* self;
    const HouseClass* enemy;
};
int32_t __cdecl Read(void* data, uint32_t kind, uint32_t subject, int32_t object, double* value) {
    const auto& ctx = *static_cast<Context*>(data);
    const auto* h = subject == PH_AI_SELF                               ? ctx.self
                    : subject == PH_AI_ENEMY                            ? ctx.enemy
                    : unsigned(live.neutral) < unsigned(Houses.Count()) ? Houses[live.neutral]
                                                                        : nullptr;
    if (!h) return 0;
    switch (kind) {
    case PH_AI_COUNT:
        return ConditionValues::Count(*h, object, *value);
    case PH_AI_SUPER_WEAPON:
        return ConditionValues::SuperWeapon(*h, object, *value);
    case PH_AI_PREREQUISITE:
        *value = ConditionValues::Prerequisite(*h, object);
        break;
    case PH_AI_MONEY:
        *value = ConditionValues::Money(*h);
        break;
    case PH_AI_POWER_SURPLUS:
        *value = ConditionValues::Surplus(*h);
        break;
    case PH_AI_LOW_POWER:
        *value = ConditionValues::LowPower(*h);
        break;
    case PH_AI_TECH_ROUTE:
        *value = TechRoutes::Matches(*h, object);
        break;
    case PH_AI_CAPTURE_RAIDS:
        *value = TeamRaid::Enabled(*h);
        break;
    default:
        return 0;
    }
    return 1;
}
} // namespace

int RawLevel(const char* token) {
    int n;
    return token && Number(Key(token), n) ? n : INT_MIN;
}
bool Available() { return Service() != nullptr; }
bool Valid(const Binding& g) {
    if (!g.root || g.root == -1) return !g.minimum && !g.maximum;
    return (g.root == -2 || g.root > 0) && g.minimum >= 0 && (g.maximum == -1 || g.maximum >= g.minimum);
}

int Evaluate(const Binding& g, const HouseClass& owner, const HouseClass* enemy) {
    if (!g.root) return -1;
    if (!MapRules::Active() || g.root == -1 || owner.Control.TechLevel < g.minimum ||
        (g.maximum >= 0 && owner.Control.TechLevel > g.maximum))
        return 0;
    if (g.root == -2) return -1;
    const auto* api = Service();
    if (!api || g.root <= 0 || size_t(g.root) > live.nodes.size()) return 0;
    if (!++live.serial) {
        std::fill(live.cache.begin(), live.cache.end(), PH_AIConditionCacheV1{});
        ++live.serial;
    }
    Context ctx{&owner, enemy};
    const auto graph = Graph(live.nodes, live.edges);
    return api->evaluate(&graph, uint32_t(g.root - 1), live.cache.data(), graph.node_count, live.serial, &ctx,
                         Read) == 1;
}

void Checksum(const Binding& g, CRCEngine& crc) {
    crc(g.root);
    crc(g.minimum);
    crc(g.maximum);
}
void Clear() {
    live = {};
    routeWords=0;
    TechRoutes::Clear();
}
void Measure(NativeSave::PolicyHeader& h) {
    h.conditionNodes=uint32_t(live.nodes.size());
    h.conditionEdges=uint32_t(live.edges.size());
    h.routeWords=routeWords;
}
void Capture(NativeSave::PolicyBlock& dest) {
    dest.nodes = live.nodes;
    dest.edges = live.edges;
    TechRoutes::Capture(dest.routes);
    dest.header.conditionNodes = uint32_t(dest.nodes.size());
    dest.header.conditionEdges = uint32_t(dest.edges.size());
    dest.header.routeWords = uint32_t(dest.routes.size());
}
bool Matches(const NativeSave::PolicyBlock& block) {
    int routes = 0;
    if (!TechRoutes::Validate(block.routes, routes) || !Validate(block.nodes, block.edges)) return false;
    // All registries are now swizzled. No changes to the active scenario here.
    for (const auto& n : block.nodes) {
        if ((n.kind == PH_AI_COUNT || n.kind == PH_AI_PREREQUISITE) && !ConditionValues::Resolve(n.object))
            return false;
        if (n.kind == PH_AI_SUPER_WEAPON &&
            (n.object > SuperWeaponTypes.Count() || !SuperWeaponTypes[n.object - 1]))
            return false;
        if (n.kind == PH_AI_TECH_ROUTE && n.object > routes) return false;
    }
    for (int i = 0; i < AITriggerTypes.Count(); ++i)
        if (auto* t = AITriggerTypes[i]) {
            const auto& g = t->Condition_Binding();
            if (!Valid(g) || (g.root > 0 && size_t(g.root) > block.nodes.size())) return false;
        }
    return true;
}

uint64_t Configure(CCINIClass* map, NativeSave::PolicyBlock* snapshot) {
    Clear();
    TeamDecisions::Configure(map,snapshot!=nullptr);
    std::vector<uint32_t> routes;
    if (snapshot) {
        // Matches verified the loaded indices before committing this scenario.
        if (!TechRoutes::Restore(snapshot->routes)) return 0;
        live.nodes = std::move(snapshot->nodes);
        live.edges = std::move(snapshot->edges);
        routes = std::move(snapshot->routes);
    } else {
        AIIni::Layers config(map);
        TechRoutes::Configure(config);
        TechRoutes::Capture(routes);
        std::vector<Binding> bindings;
        if (ConfigureGraph(config,bindings)) {
            for (int i=0;i<AITriggerTypes.Count();++i)
                if (auto* t=AITriggerTypes[i]) t->ConditionGate=bindings[i];
        } else {
            Compiler compiler(config);
            for (int i = 0; i < AITriggerTypes.Count(); ++i)
                if (auto* t = AITriggerTypes[i]) t->ConditionGate = compiler.Bind(Key(t->Name()), t->RawTriggerLevel);
            if (!Validate(live.nodes, live.edges)) {
                live.nodes.clear();
                live.edges.clear();
            }
        }
    }
    live.cache.resize(live.nodes.size());
    uint64_t hash = 0;
    const auto word = [&](uint32_t v) { hash = (hash ^ v) * 1099511628211ull; };
    routeWords=uint32_t(routes.size());
    word(routeWords);
    for (auto v : routes)
        word(v);
    word(uint32_t(live.nodes.size()));
    bool neutral = false;
    for (const auto& n : live.nodes) {
        neutral |= n.subject == PH_AI_NEUTRAL;
        const auto bits = std::bit_cast<uint64_t>(n.value);
        word(uint32_t(bits));
        word(uint32_t(bits >> 32));
        word(n.object);
        word(n.first);
        word(n.count);
        word(n.kind);
        word(n.subject);
        word(n.compare);
    }
    if (neutral)
        if (auto* h = ConditionValues::Neutral()) live.neutral = h->HeapID;
    word(uint32_t(live.edges.size()));
    for (auto v : live.edges)
        word(v);
    for (int i = 0; i < AITriggerTypes.Count(); ++i) {
        const auto* t = AITriggerTypes[i];
        if (!t || !t->ConditionGate.root) continue;
        const auto& g = t->ConditionGate;
        word(i);
        for (const char* c = t->Name(); *c; ++c)
            word(static_cast<unsigned char>(*c));
        word(0);
        word(g.root);
        word(g.minimum);
        word(g.maximum);
    }
    const auto teams=TeamDecisions::Digest();word(uint32_t(teams));word(uint32_t(teams>>32));
    return hash;
}
} // namespace GameExtensions::AIConditions
