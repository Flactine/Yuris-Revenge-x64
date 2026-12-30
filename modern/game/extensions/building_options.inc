// SPDX-License-Identifier: GPL-3.0-or-later
// Type resolution, membership masks and render resources are native.
static void BuildingDefaults(const YR_BindSourceV1& src) {
    session.buildingDefaults=session.defaults.building;
    session.directRally=session.defaults.directRally!=0;
    session.cleanAir=session.defaults.cleanAir;
    if (session.cleanAir>0) {
        session.watched.assign((MAP_CELL_TOTAL+63)/64,0);
        session.initialOccupancy=true;
    }
    // Resolve each configured gate just once, outside wall adjacency updates.
    if (Rule) {
        for (int i=0;i<Rule->EWGates.Count();++i) if (auto* gate=Rule->EWGates[i]) session.gates[gate]|=1;
        for (int i=0;i<Rule->NSGates.Count();++i) if (auto* gate=Rule->NSGates[i]) session.gates[gate]|=2;
    }
    // Resolve the native country mask
    // once, then touch only opted-in slots when binding an actual academy.
    for (int id=0;id<HouseTypes.Count() && id<YR::ECS::Country::Slots;++id) {
        const auto* type=HouseTypes[id];
        if (type && session.policy->country(&src,type->Name()))
            session.academyCountries|=1u<<id;
    }
}
static bool ReadBuilding(const YR_SidebarConfigV2& cfg,const BuildingTypeClass& t,const Layers& local,PH_FactoryRulesV1& base) {
    PH_BuildingOptionsV1 x{};
    session.buildingOptions.erase(&t);
    session.training.erase(&t);
    session.previews.erase(&t);
    if (session.policy && t.FactoryRules.IsAcademy()) for (unsigned mask=session.academyCountries;mask;mask&=mask-1) {
        struct Query { const BuildingTypeClass& type; const CCINIClass* map; int id; };
        Query q{t,local.map,std::countr_zero(mask)};
        const auto read=[](void* context,const char* key,int32_t ignore) {
            const auto& q=*static_cast<Query*>(context);
            const auto* name=q.type.Name();
            const auto* ini=q.map && q.map->Is_Present(name,key) ? q.map : RuleINI;
            if (!ini || !ini->Is_Present(name,key)) return;
            auto& rule=session.training[&q.type][q.id];
            (ignore ? rule.ignore : rule.allow).Read(*ini,name,key,true);
        };
        if (q.id < 16) {
            session.policy->training(q.id,&q,read);
        } else {
            // The original provider only accepts IDs 0..15. Resolve its documented
            // key format in the host for bank two, keeping opt-in and evaluation
            // with the provider and the V1 callback range unchanged.
            char key[48];
            sprintf_s(key,"Academy.Country.Types.%d",q.id);
            read(&q,key,0);
            sprintf_s(key,"Academy.Country.Ignore.%d",q.id);
            read(&q,key,1);
        }
    }
    const int result=session.factory_rules(&cfg,t.Name(),&x.base,sizeof(x));
    if (result<0) return false;
    base=x.base;
    if (session.policy) {
        const auto src=Source(local.map);
        BuildingOptions b{};
        PlacementArt art{};
        const int fields=session.policy->building(&src,t.Name(),t.Graphic_Name(),&x,&b,&art);
        if (fields&1) session.buildingOptions.emplace(&t,b);
        if (fields&2) session.previews.emplace(&t,art);
    }
    return base.present!=0;
}
const BuildingOptions* BuildingPolicy(const BuildingTypeClass* t) {
    if (!BuildingService() || !t) return nullptr;
    const auto it=session.buildingOptions.find(t);
    return it==session.buildingOptions.end() ? &session.buildingDefaults : &it->second;
}
int AcademyFilter(const BuildingTypeClass* t,int country,const TechnoTypeClass& product) {
    if (unsigned(country)>=YR::ECS::Country::Slots || !(session.academyCountries&(1u<<country)) || !Active()) return -1;
    const auto* byCountry=Find(session.training,t);
    if (!byCountry) return 1;
    const auto* rule=Find(*byCountry,country);
    return !rule || session.policy->academy(rule->allow.Any(),rule->allow.ContainsType(product),rule->ignore.ContainsType(product));
}
unsigned GateAxes(const BuildingTypeClass* t) {
    if (session.gates.empty()) return 0;
    const auto* axes=Find(session.gates,t);
    return axes ? *axes : 0;
}
bool DirectRally() { return session.directRally && Active(); }
int AirBarrierDelay() { return session.cleanAir && Active() ? session.cleanAir : 0; }
bool CanDeployFire(const BuildingTypeClass* t) {
    const auto* p=BuildingService();
    return p && t && p->deploy(t->DeployFire,t->ToBuild!=RTTI_NONE,t->GapGenerator,t->IsWeaponsFactory,t->Max_Passengers());
}
int TurretStage(const BuildingOptions& b,int facing,bool low,int frame,uint64_t& state,int count) {
    const auto* p=BuildingService();
    if (!p) return facing;
    const auto index=p->animation(&b,facing,low,frame,&state,count);
    return unsigned(index)<unsigned(count) ? index : facing;
}
int StartFacing(const BuildingOptions& b,int previous) {
    const auto* p=BuildingService();
    if (!p) return previous;
    const int result=p->face(&b,previous,[]()->int32_t {return Random_Pick(0,255);});
    return unsigned(result)<=255 ? result : previous;
}
bool ValidPresentation(uint64_t state) {
    if (!state) return true;
    const auto* p=PublishedBuildingPolicy();
    return !p || p->validate(state);
}
