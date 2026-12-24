// SPDX-License-Identifier: GPL-3.0-or-later
// Compile into private storage before consuming the first synchronized draw.
// One temporary name index per referenced registry avoids scanning per member.
struct RouteDraft {
    std::vector<Route> definitions;
    std::map<std::string,int> ids,types;
    struct Pool { Choices choices{1}; std::set<int> seen; bool bound{}; };
    std::map<std::string,Pool> pools;
    bool Add(const YR_PlanItemV1& v) {
        if (!v.name) return false;
        const auto name=Fold(v.name);
        if (name.empty()) return false;
        if (v.kind==YR_PLAN_ROUTE) {
            if ((definitions.size()+1)*size_t(BuildingTypes.Count())>1048576 ||
                !ids.emplace(name,int(definitions.size())+1).second) return false;
            definitions.push_back({name,true,std::vector<uint32_t>(BuildingTypes.Count())});
            return true;
        }
        if (v.a<=0 || size_t(v.a)>definitions.size()) return false;
        if (v.kind==YR_PLAN_MEMBER) {
            if (types.empty())
                for (int i=0;i<BuildingTypes.Count();++i)
                    if (BuildingTypes[i]) types.emplace(Fold(BuildingTypes[i]->Name()),i);
            const auto it=types.find(name);
            if (it==types.end()) return false;
            auto& bit=definitions[v.a-1].buildings[it->second];
            if (bit) return false;
            bit=1;
            return true;
        }
        if (v.kind!=YR_PLAN_WEIGHT) return false;
        auto& pool=pools[name];
        return pool.seen.insert(v.a).second && pool.choices.Add(v.a,v.b);
    }
    bool Finish() {
        if (pools.empty()) return true;
        // Countries without a house in this match are still legal. Resolve
        // once against definitions, not by searching the world for each name.
        for (int i=0;i<HouseTypes.Count();++i) if (HouseTypes[i]) {
            auto found=pools.find(Fold(HouseTypes[i]->Name()));
            if (found==pools.end()) continue;
            if (found->second.bound) return false;
            found->second.bound=true;
        }
        for (const auto& pair:pools)
            if (!pair.second.bound || !pair.second.choices.Complete()) return false;
        return true;
    }
    void Commit() {
        routes=std::move(definitions);
        keys=std::move(ids);
        selected.assign(Houses.Count(),0);
        if (!Scen || pools.empty()) return;
        const auto* policy=B2::AI(true);
        for (int i=0;i<Houses.Count();++i) {
            const auto* h=Houses[i];
            if (!h || !h->Class || h->Is_Human_Player()) continue;
            const auto it=pools.find(Fold(h->Class->Name()));
            if (it==pools.end()) continue;
            selected[i]=it->second.choices.Pick([](int lo,int hi){return Scen->RandomNumber(lo,hi);},
                [&](const int* ends,uint32_t n,int roll){
                    return PickSlot(policy,it->first.c_str(),ends,n,roll);
                });
        }
    }
};
