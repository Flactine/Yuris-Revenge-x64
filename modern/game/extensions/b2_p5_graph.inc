// SPDX-License-Identifier: GPL-3.0-or-later
// Edges use already declared children. Never bind a partial graph into a
// live trigger. Temporary trigger IDs are resolved only once at commit time.
struct GraphDraft {
    Compiler resolver;
    std::vector<Node> nodes;
    std::vector<uint32_t> edges,depths;
    std::map<std::string,Binding> gates;
    std::vector<Binding> bindings;
    unsigned first{},depth{};
    explicit GraphDraft(const AIIni::Layers& config):resolver(config,false){}
    bool Add(const YR_PlanItemV1& v) {
        if (v.kind==YR_PLAN_EDGE) {
            if (v.a<=0 || size_t(v.a)>nodes.size()) return false;
            depth=(std::max)(depth,depths[v.a-1]);
            edges.push_back(uint32_t(v.a-1));
            return true;
        }
        if (v.kind==YR_PLAN_GATE) {
            Binding gate{v.a,v.b,v.c};
            if (first!=edges.size() || !v.name || (v.a!=-2 && (v.a<=0 || size_t(v.a)>nodes.size())) ||
                !Valid(gate)) return false;
            return gates.emplace(Key(v.name),gate).second;
        }
        if (v.kind!=YR_PLAN_NODE || v.a<PH_AI_ALL || v.a>PH_AI_CAPTURE_RAIDS ||
            unsigned(v.b)>PH_AI_NEUTRAL || unsigned(v.c)>PH_AI_NOT_EQUAL ||
            v.d<0 || size_t(v.d)!=edges.size()-first || depth>=128) return false;
        Node n{};
        n.kind=v.a; n.subject=v.b; n.compare=v.c; n.value=v.value;
        if (v.a<=PH_AI_NOT) {
            if (!v.d || (v.a==PH_AI_NOT && v.d!=1)) return false;
            n.first=first; n.count=v.d;
        } else if (v.d) return false;
        else if (v.a==PH_AI_COUNT || v.a==PH_AI_PREREQUISITE ||
                 v.a==PH_AI_SUPER_WEAPON || v.a==PH_AI_TECH_ROUTE) {
            if (!v.name) return false;
            n.object=v.a==PH_AI_TECH_ROUTE ? TechRoutes::Key(v.name) :
                resolver.Object(Key(v.name),v.a==PH_AI_SUPER_WEAPON);
            if (n.object<=0) return false;
            if (v.a==PH_AI_COUNT && (v.value<0 || v.value>INT_MAX || std::floor(v.value)!=v.value)) return false;
            if (v.a==PH_AI_SUPER_WEAPON && (v.value<0 || v.value>100)) return false;
        }
        if ((v.a==PH_AI_PREREQUISITE || v.a==PH_AI_LOW_POWER || v.a==PH_AI_CAPTURE_RAIDS) &&
            v.value!=0 && v.value!=1) return false;
        nodes.push_back(n);
        depths.push_back(depth+1);
        depth=0;
        first=uint32_t(edges.size());
        return true;
    }
    bool Finish() {
        if (first!=edges.size() || !Validate(nodes,edges)) return false;
        bindings.resize(AITriggerTypes.Count());
        for (int i=0;i<AITriggerTypes.Count();++i) if (auto* t=AITriggerTypes[i]) {
            auto it=gates.find(Key(t->Name()));
            if (it==gates.end()) continue;
            bindings[i]=it->second;
            gates.erase(it);
        }
        return gates.empty();
    }
    void Commit() {
        live.nodes=std::move(nodes);
        live.edges=std::move(edges);
    }
};
