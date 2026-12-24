// SPDX-License-Identifier: GPL-3.0-or-later
// Keys for mobile recipients stay disjoint from legacy building IDs.
// Native active counters remain authoritative, even during transport.
static int MobileKey(const TechnoTypeClass& t) {
    const int id=RuleTypeKey(t);
    return id>=0 && id<(3<<28) ? id+(1<<28) : -1;
}
int32_t __cdecl GridType(const char* name) {
    const int b=BuildingTypeClass::From_Name(name);
    if (b>=0) return b;
    const int id=RuleTypeKey(name);
    if (id<0 || id>=(3<<28)) return -1;
    const int key=id+(1<<28);
    session.grid[key].enhanced=true;
    return key;
}
static void BindGrid(const TechnoTypeClass& t,const Layers&) {
    if (!session.policy) return;
    const auto* s=SiteFor(&t);
    if (t.Fetch_RTTI()==RTTI_BUILDINGTYPE) {
        if (s && s->range>=0) session.ranges[&t]=s->range;
        else session.ranges.erase(&t);
        return;
    }
    if (!session.mobile || !s || (!s->power && !s->customAI && !(s->fields&(1u<<18)))) return;
    const int id=MobileKey(t);
    if (id>=0) session.grid[id].type=&t;
}
int RadialRange(const TechnoTypeClass* type) {
    const auto* r=Find(session.ranges,type);
    return r && BuildingIndex::IsEnhancer(type->Fetch_Heap_ID()) ? *r : -1;
}
static const YR_PowerEnhancerV1* Enhancer() {
    auto* e=Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);
    return e && e->configure && e->adjust && e->source && e->reset ? e : nullptr;
}
void PrepareGrid() {
    auto* e=Enhancer();
    if (!UnitGrid() || !e) return;
    // Once per rules load, ask only referenced mobile recipients whether
    // a source has a radius. Unrestricted types need no instance index.
    for (auto& [key,entry]:session.grid) if (entry.enhanced) {
        double factor=1.;
        int64_t bonus=0;
        e->adjust(key,&entry,[](void* c,int32_t,int32_t radius)->int32_t {
            if (radius>0) static_cast<GridEntry*>(c)->spatial=true;
            return 0;
        },&factor,&bonus);
        session.spatial|=entry.spatial;
    }
}
bool SpatialGrid() { return session.spatial && Active(); }
struct MobileSupply { long long real,ai; };
static MobileSupply ReadSupply(HouseClass& h,TechnoClass* unit,int key,const GridEntry& entry) {
    struct Context { HouseClass* owner; TechnoClass* recipient; } context{&h,unit};
    double scale=1.;
    int64_t extra=0;
    if (entry.enhanced) if (auto* e=Enhancer()) {
        if (!e->adjust(key,&context,[](void* ctx,int32_t source,int32_t radius)->int32_t {
            const auto& c=*static_cast<Context*>(ctx);
            return BuildingIndex::CountGrid(c.owner,c.recipient,source,radius);
        },&scale,&extra) || !std::isfinite(scale)) {scale=1.;extra=0;}
    }
    YR_PowerPartV1 v{};
    session.policy->mobile(SiteFor(entry.type),scale,extra,&v);
    return {v.supply,v.budget};
}
void GridRemove(TechnoClass& actor) {
    if (session.grid.empty()) return;
    auto link=session.links.find(&actor);
    if (link!=session.links.end()) {
        auto& ref=link->second;
        auto owner=session.members.find(ref.owner);
        if (owner!=session.members.end()) {
            auto group=owner->second.find(ref.type);
            if (group!=owner->second.end()) {
                group->second.erase(actor.Fetch_ID());
                if (group->second.empty()) owner->second.erase(group);
            }
            if (owner->second.empty()) session.members.erase(owner);
        }
        ref.owner->RecalcPower=true;
        session.links.erase(link);
    } else if (actor.House && actor.Is_Foot() && actor.Techno_Type_Class() &&
               session.grid.contains(MobileKey(*actor.Techno_Type_Class()))) actor.House->RecalcPower=true;
}
void GridRegister(TechnoClass& actor) {
    if (session.grid.empty() || !actor.Is_Foot() || !UnitGrid()) return;
    if (session.links.contains(&actor)) GridRemove(actor);
    const auto* t=actor.Techno_Type_Class();
    if (!actor.House || !t || t->DontScore ||
        (actor.Fetch_RTTI()==RTTI_INFANTRY && static_cast<InfantryClass&>(actor).IsTechnician)) return;
    const int key=MobileKey(*t);
    auto entry=session.grid.find(key);
    if (entry==session.grid.end()) return;
    actor.House->RecalcPower=true;
    if (!entry->second.spatial || actor.IsInLimbo) return;
    session.members[actor.House][key][actor.Fetch_ID()]=&actor;
    session.links[&actor]={actor.House,key};
}
void GridMoved(TechnoClass& actor) {
    if (!BuildingService() || !actor.House || actor.House->RecalcPower || actor.IsInLimbo) return;
    const auto it=session.links.find(&actor);
    if (it==session.links.end() || it->second.owner!=actor.House) return;
    const auto& ref=it->second;
    const auto now=ReadSupply(*actor.House,&actor,ref.type,session.grid.at(ref.type));
    if (now.real!=ref.supply || now.ai!=ref.budget) actor.House->RecalcPower=true;
}
void GridSupply(HouseClass& h,long long& output,long long& drain,GridDelta& delta) {
    if (!UnitGrid() || session.grid.empty()) return;
    const auto owner=session.members.find(&h);
    // One pass over configured types on power dirtiness, plus only the
    // current owner's indexed recipients with differing range tests.
    for (const auto& [key,e]:session.grid) {
        const int id=key&0x0fffffff;
        int n=(key>>28)==1 ? h.AUQuantity.Peek(id) :
              (key>>28)==2 ? h.AIQuantity.Peek(id) : h.AAQuantity.Peek(id);
        if (n<=0) continue;
        YR_PowerPartV1 totals{};
        session.policy->mobile(SiteFor(e.type),1.,0,&totals);
        drain+=n*totals.extra;
        delta.load+=n*totals.loadDelta;
        if (e.spatial && owner!=session.members.end()) {
            auto group=owner->second.find(key);
            if (group!=owner->second.end()) for (auto [id,unit]:group->second) {
                if (!n) break;
                if (!unit->IsActive || unit->IsInLimbo || unit->Strength<=0 || unit->House!=&h) continue;
                auto v=ReadSupply(h,unit,key,e);
                auto& ref=session.links.at(unit);
                ref.supply=v.real;
                ref.budget=v.ai;
                output+=v.real;
                delta.supply+=v.ai-v.real;
                --n;
            }
        }
        if (n) {
            const auto v=ReadSupply(h,nullptr,key,e);
            output+=n*v.real;
            delta.supply+=n*(v.ai-v.real);
        }
    }
}
void GridBudget(HouseClass& h,const GridDelta& delta) {
    if (!Active()) return;
    const long long diff=(h.IsBeingDrained || int(h.PowerBlackoutTimer) ? 0 : delta.supply)-delta.load;
    if (diff) session.budget[&h]=diff;
    else session.budget.erase(&h);
    if (Rule) h.PowerSurplus=Surplus(h.PowerSurplus,Rule->PowerSurplus,
        int((std::clamp)(h.Drain+delta.load,0LL,2147483647LL)));
}
long long AIMargin(const HouseClass& h) {
    const auto* extra=Find(session.budget,&h);
    return static_cast<long long>(h.Power)-h.Drain-h.PowerSurplus+(extra?*extra:0);
}
