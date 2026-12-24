// SPDX-License-Identifier: GPL-3.0-or-later
// The DLL resolves all type-specific rules in the existing binding pass.
static bool ReadSite(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type,const Layers& local,PH_FacilityRulesV1& base) {
    PH_FacilityOptionsV1 x{};
    session.facilities.erase(&type);
    const auto result=session.facility_rules(&cfg,type.Name(),&x.base,sizeof(x));
    if (result!=1 && result!=0) return false;
    base=x.base;
    if (session.policy) {
        const auto src=Source(local.map);
        SiteRules plan{};
        if (session.policy->facility(&src,type.Name(),RuleTypeKey(type),type.Fetch_RTTI()==RTTI_BUILDINGTYPE,&x,&plan)) {
            session.facilities.emplace(&type,plan);
            session.hasHealingKind|=plan.gain>=0;
        }
    }
    return base.present!=0;
}
const SiteRules* SiteFor(const TechnoTypeClass* t) { return Find(session.facilities,t); }
GuardDelay Retry(const TechnoTypeClass* t) {
    if (auto* s=SiteFor(t);s && s->guard.low>=0) return s->guard;
    return BuildingService() ? session.defaults.guard : GuardDelay{-1,-1};
}
int BunkerDelay(const TechnoTypeClass* t,int native) {
    const auto* s=SiteFor(t);
    int d=s ? s->bunkerDelay : session.defaults.bunkerDelay;
    return BuildingService() && d>=0 ? d : native;
}
int SiteSound(const TechnoTypeClass* t,int native,int action) {
    const auto* api=BuildingService();
    return api ? api->sound(SiteFor(t),native,action) : native;
}
const char* SoldVoice(const TechnoTypeClass* t,const char* fallback) {
    const auto* a=Phase3Rules::Audio(t);
    return a && (a->present&YR_AUDIO_SOLD) && *a->sold ? a->sold : fallback;
}
const char* CaptureVoice(bool owner) {
    const auto* api=BuildingService();
    return api ? api->voice(owner) : "EVA_BuildingCaptured";
}
bool DamageSound(const TechnoTypeClass* t) {
    const auto* a=Phase3Rules::Audio(t);
    return !a || !(a->present&YR_AUDIO_DISABLE_DAMAGE) || !a->disable_damage;
}
double OccupyFactor(const TechnoTypeClass* t,bool rof,double fallback) {
    auto* p=BuildingService();
    return p ? p->factor(SiteFor(t),nullptr,0,rof,fallback) : fallback;
}
double BunkerFactor(const TechnoTypeClass* unit,const TechnoTypeClass* site,bool rof,double fallback) {
    auto* p=BuildingService();
    return p ? p->factor(SiteFor(site),SiteFor(unit),1,rof,fallback) : fallback;
}
bool SatelliteEnabled(const TechnoTypeClass* t,bool grid) {
    const auto* s=SiteFor(t);
    return !s || s->satellite!=1 || grid;
}
bool HasSatellite(const BuildingClass& site) {
    if (!BuildingService()) return site.Class->SpySat;
    const auto enabled=[&](const BuildingTypeClass* t) {
        if (!t || !t->SpySat) return false;
        const auto* s=SiteFor(t);
        if (!s || s->satellite!=1) return true;
        if (!site.House || !site.IsPowerOnline()) return false;
        const bool grid=site.House->Power_Fraction()>=1. && !int(site.House->PowerBlackoutTimer);
        return B2::Choose(YR_B2_SATELLITE,site.Fetch_ID(),t->HeapID,site.BatteryOnline,grid,
            site.BatteryOnline || grid)!=0;
    };
    if (enabled(site.Class)) return true;
    // No separate house walk. Each installed upgrade gates its own signal
    // against the host while the native radar pass is visiting this site.
    if (site.UpgradeLevel) for (auto* u:site.Upgrades) if (enabled(u)) return true;
    return false;
}
bool HoverDrowns(const TechnoTypeClass* t) {
    if (!BuildingService()) return true;
    const auto* s=SiteFor(t);
    return s ? s->drown!=0 : session.defaults.hover!=0;
}
int ServiceDelay(const TechnoTypeClass* type,int native) {
    const auto* v=Type(type);
    const auto* p=BuildingService();
    return p && v ? p->service(&v->facility_rules,native) : native;
}
void RepairTerms(const TechnoTypeClass* site,const TechnoTypeClass& t,int& step,int& cost) {
    const auto* v=Type(site);
    const auto* p=BuildingService();
    if (p && v && Rule && (v->facility_rules.present&0x70u))
        p->repair(&v->facility_rules,t.Raw_Cost(),t.MaxStrength,t.Fetch_RTTI()==RTTI_INFANTRYTYPE,Rule->RepairPercent,&step,&cost);
}
int HealingKind(const TechnoTypeClass* t) {
    if (!t) return 0;
    if (session.hasHealingKind) if (const auto* s=SiteFor(t);s && s->gain>=0) return s->gain;
    const auto kind=t->Fetch_RTTI();
    return kind==RTTI_INFANTRYTYPE ? 1 : kind==RTTI_UNITTYPE ? (t->Organic ? 1 : 2) : 0;
}
void HealingPip(const TechnoTypeClass* t,int kind,int& frame,int& x,int& y) {
    const auto* api=BuildingService();
    if (api && t) api->pip(t->Fetch_RTTI()==RTTI_INFANTRYTYPE ? 0 : t->Fetch_RTTI()==RTTI_BUILDINGTYPE ? 2 : 1,kind,&frame,&x,&y);
}
int HealingLimit(const HouseClass& h,bool infantry,int sources) {
    const auto* api=BuildingService();
    if (!api) return sources;
    const bool campaign=::Session.Type==GAME_NORMAL;
    YR_HealPlanV1 plan{};
    api->healing(infantry,h.Class && h.Class->IsMultiplayPassive,campaign && (h.IsHuman || h.IsPlayerControl),sources,&plan);
    const int cap=plan.limit;
    if (sources>=cap) return cap;
    if ((!plan.allies && !plan.controlled) || unsigned(h.HeapID)>=session.shared.size()) return sources;
    auto& cached=session.shared[h.HeapID][infantry];
    // Sharing is directional. The receiving house's alliance mask cannot tell us
    // which providers allied it. Sample only on demand, once per side/kind/frame.
    if (cached.owner!=&h || cached.frame!=Frame || cached.houses!=Houses.Count()) {
        cached={&h,Frame,Houses.Count(),0};
        for (int id=0;id<cached.houses;++id) {
            const auto* other=Houses[id];
            if (!other || other==&h) continue;
            const bool controlled=campaign && (other->IsHuman || other->IsPlayerControl);
            const bool ally=other->Is_Ally(&h);
            const bool useAlly=controlled && ally && B2::Choose(YR_B2_HEAL_SHARE,h.HeapID,id,infantry,0,0);
            if (!(controlled && !useAlly ? plan.controlled!=0 : plan.allies && ally)) continue;
            const int n=Counters::LocalHealingSources(*other,infantry,infantry ? other->InfantrySelfHeal : other->UnitsSelfHeal);
            cached.extra=int((std::min)(INT_MAX*1LL,1LL*cached.extra+(std::max)(0,n)));
            if (cap>0 && cached.extra>=cap) break;
        }
    }
    return int((std::min)(1LL*(cap>0 ? cap : INT_MAX),1LL*sources+cached.extra));
}
int Surplus(int native,int base,int drain) {
    const auto* api=BuildingService();
    return api ? api->surplus(native,base,drain) : native;
}
bool UnitGrid() { return session.mobile && Active(); }
