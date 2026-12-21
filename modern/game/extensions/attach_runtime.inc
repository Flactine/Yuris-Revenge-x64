// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::Obs. The host owns all instance data. Phobos
// lends definitions for a synchronous call; never store provider pointers.
namespace PAE {
using Catalog=YR_AttachEffectV1;
using Binding=YR_AttachBindingV1;
using RuleData=YR_AttachRuleV1;
using State=Book::Phobos;
using Instance=Book::Attached;
constexpr uint32_t Innate=0x20000000u,Passenger=0x30000000u,Low=0x10000000u;
constexpr uint32_t Dynamic=YR_AE_MOVING|YR_AE_STILL|YR_AE_AMMO|YR_AE_HEALTH|YR_AE_DRAIN|YR_AE_SELL|YR_AE_INVOKER_DIE;
constexpr uint32_t Power=1u<<24;
static uint64_t rulesEpoch=1;
static const Catalog* Api() noexcept {
    if (!RulesActive()) return nullptr;
    auto* a=Lookup<YR_AttachEffectV1>(YR_ATTACH_EFFECT_SERVICE,1);
    return a && a->begin && a->reset && a->bind && a->enabled && a->rule && a->binding && a->enabled() ? a : nullptr;
}
static const RuleData* Definition(const Catalog& a,const char* id) {
    if (!id || !*id) return nullptr;
    const auto* r=a.rule(id);
    return r && r->struct_size>=sizeof(*r) && r->name && *r->name && std::strlen(r->name)<64 ? r : nullptr;
}
static const Binding* Bound(const Catalog& a,const char* id,unsigned kind) {
    auto* b=id ? a.binding(id,kind) : nullptr;
    return b && b->struct_size>=sizeof(*b) ? b : nullptr;
}
static State* Find(const TechnoClass& u) { return u.Observations ? u.Observations->ph.get() : nullptr; }
static State& Need(TechnoClass& u) {
    auto& ph=Ensure(u).ph;
    if (!ph) ph=std::make_unique<State>();
    return *ph;
}
static void Schedule(Instance& e,int delay) {
    e.start=int64_t(Frame)+(std::max)(0,delay);
    e.end=e.duration<0 ? 0 : e.start+e.duration;
    e.shots=e.hits=0;
    e.applied=0;
}
static bool Expired(const Instance& e) { return e.end && e.end<=Frame; }
static bool Insert(State& p,const RuleData& r,int duration,int source,uint32_t channel,int origin,
                   const YR_AttachItemV1* item=nullptr,const Binding* behavior=nullptr) {
    if (!duration) duration=r.duration;
    if (!duration || !r.limit) return false;
    Instance* shortest=nullptr;
    int count=0;
    for (auto& e:p.effects) {
        if (std::strcmp(e.id,r.name) || Expired(e)) continue;
        ++count;
        const bool same=e.invoker==source && e.origin==origin && e.channel==channel;
        if (channel==Passenger && same) return true;
        if (e.channel==Passenger || (r.cumulative && behavior && behavior->same_source && !same)) continue;
        if (!r.cumulative && e.channel!=channel && (channel==Passenger || channel>=Low)) return false;
        if (!shortest || (e.end && (!shortest->end || e.end<shortest->end))) shortest=&e;
    }
    const bool full=r.limit>0 && count>=r.limit;
    if (behavior && r.cumulative && behavior->refresh_all && (full || behavior->refresh_on_attach)) {
        for (auto& e:p.effects) {
            if (e.channel==Passenger || std::strcmp(e.id,r.name) || Expired(e) ||
                (behavior->same_source && (e.invoker!=source || e.origin!=origin))) continue;
            e.duration=duration;
            Schedule(e,0);
            p.dirty=true;
        }
        if (full) return p.dirty;
    }
    if (full && !shortest) return false;
    auto& e=full ? *shortest : p.effects.emplace_back();
    if (!full) strcpy_s(e.id,r.name);
    e.invoker=source;
    e.origin=origin;
    e.channel=channel;
    e.duration=duration;
    e.delay=item ? item->delay : -1;
    e.recreate=item ? item->recreate : -1;
    Schedule(e,item ? item->initial : 0);
    p.dirty=true;
    return true;
}
static bool Erase(State& p,const char* name,uint32_t channel) {
    if (!name || !*name) return false;
    bool changed=false;
    std::erase_if(p.effects,[&](Instance& e){
        if (e.channel==Passenger || (channel && e.channel!=channel) || _stricmp(e.id,name)) return false;
        changed=true;
        if (e.recreate<0) return true;
        Schedule(e,e.recreate);
        return false;
    });
    p.dirty|=changed;
    return changed;
}
static bool Discard(TechnoClass& u,Instance& e,const RuleData& r,uint32_t event) {
    const unsigned flags=r.discard;
    if (!flags || e.channel==Passenger) return false;
    if ((flags&event&YR_AE_ENTRY)!=0) return true;
    if ((flags&event&YR_AE_FIRE)!=0 && ++e.shots>=r.fire_count) return true;
    if ((flags&event&YR_AE_DAMAGE)!=0 && ++e.hits>=r.damage_count) return true;
    if ((flags&YR_AE_INVOKER_DIE) && e.invoker>0) {
        const auto* node=TargetTracker.Find_Index(e.invoker);
        if (!node || !node->Data || !node->Data->Is_Techno() || static_cast<TechnoClass*>(node->Data)->Strength<=0) return true;
    }
    if ((flags&YR_AE_DRAIN) && u.DrainingMe) return true;
    if ((flags&YR_AE_SELL) && u.Fetch_RTTI()==RTTI_BUILDING && u.CurrentMission==MISSION_DECONSTRUCTION) return true;
    if ((flags&YR_AE_AMMO) && (r.ammo_min<0 || u.Ammo>=r.ammo_min) && (r.ammo_max<0 || u.Ammo<=r.ammo_max)) return true;
    if ((flags&YR_AE_HEALTH) && u.TClass && u.TClass->MaxStrength>0) {
        const double hp=double(u.Strength)/u.TClass->MaxStrength;
        if ((r.health_min<0 || hp>r.health_min) && (r.health_max<0 || hp<=r.health_max)) return true;
    }
    if ((flags&(YR_AE_MOVING|YR_AE_STILL)) && u.Is_Foot()) {
        auto* foot=static_cast<FootClass*>(&u);
        bool moving=foot->Locomotion && foot->Locomotion->Is_Moving_Now();
        if (flags&(moving?YR_AE_MOVING:YR_AE_STILL)) return true;
    }
    return false;
}
static int Truncate(double value) {
    if (!std::isfinite(value)) return value<0 ? INT_MIN : INT_MAX;
    return int((std::clamp)(value,double(INT_MIN),double(INT_MAX)));
}
static void Rebuild(TechnoClass& u,State& p,const Catalog& api,uint32_t event=0,bool notify=false,bool preview=false) {
    if (!p.dirty && p.inputs.rules==rulesEpoch && (!p.previewed || preview) &&
        p.due>Frame && !(p.watch&(event|Dynamic|Power))) return;
#ifdef YR_ECS_EFFECT_PROBE
    YR::ECS::EffectsProbe::Rebuilt(p.effects.size());
#endif
    p.dirty=true; // Retry if a definition or cache allocation throws.
    p.factors={};
    p.watch=0;
    p.due=INT64_MAX;
    // One recipient's own leases only. Static, unexpired effects cost no
    // per-frame walk. Powered/discard conditions require live actor state.
    p.activeTypes=0;
    int raised=0;
    for (auto& row:p.active) row.second=0;
    bool pending=false;
    const auto evaluate=[&](Instance& e) {
        const auto* r=Definition(api,e.id);
        if (!r) return true;
        if (Expired(e)) {
            if (e.delay<0) return true;
            Schedule(e,e.delay);
        }
        if (e.start>Frame) { p.due=(std::min)(p.due,e.start); return false; }
        if (Discard(u,e,*r,event)) {
            if (e.recreate<0) return true;
            Schedule(e,(std::max)(1,e.recreate));
            p.due=(std::min)(p.due,e.start);
            return false;
        }
        if (e.end) p.due=(std::min)(p.due,e.end);
        p.watch|=r->discard;
        if (r->powered && !(p.watch&Power)) {
            p.watch|=Power;
            p.inputs.offline=YR::ECS::EffectInputs::Offline(u);
        }
        if (r->powered && p.inputs.offline) return false;
        if (!e.applied && !preview) {
            if (u.Tag && !notify) pending=true;
            else {
                if (r->apply_timer && r->rof!=1. && int(u.Arm)>0) u.Arm=Truncate(double(int(u.Arm))*r->rof);
                if (u.Tag) ++raised;
                e.applied=1;
            }
        }
        auto i=p.active.find(r->name);
        if (i==p.active.end()) i=p.active.try_emplace(r->name,0).first;
        if (!i->second++) ++p.activeTypes;
        auto& f=p.factors;
        f.speed=Scale(f.speed,r->speed);
        f.firepower=Scale(f.firepower,r->firepower);
        f.armor=Scale(f.armor,r->armor);
        f.rof=Scale(f.rof,r->rof);
        f.experience=Scale(f.experience,r->experience);
        f.blocked|=r->disable_weapons!=0;
        f.cloak|=r->cloak!=0;
        return false;
    };
    if (preview) {
        // One local copy per lease while deriving the visible factors.
        // Reading cannot expire a lease, consume a delay, alter Arm or
        // claim a 606 activation. A later update commits the real list.
        for (auto item:p.effects) evaluate(item);
    } else std::erase_if(p.effects,evaluate);
    p.previewed=preview || pending;
    p.inputs.ammo=u.Ammo;
    p.inputs.strength=u.Strength;
    p.inputs.maximum=u.TClass ? u.TClass->MaxStrength : 0;
    p.inputs.rules=rulesEpoch;
    p.dirty=false;
    // Raise only after compaction and publication of active names. Each
    // activation can advance a persistent trigger. Actions may destroy the
    // recipient or remove the tag, so never reuse effect references here.
    if (raised && MapEvents::Available()) {
        const YR::Common::Combat::Engine::Identity recipient(&u);
        auto* tag=u.Tag;
        while (u.IsActive && u.Strength>0 && u.Tag==tag) {
            tag->Spring(TEventType(MapEvents::EffectAttached),&u);
            if (!--raised) break;
            if (!recipient.Matches(&u)) break;
        }
    }
}
static const Book::Factors& Stats(const TechnoClass& u) noexcept {
    static const Book::Factors neutral;
    auto* p=Find(u);
    if (!p) return neutral;
    const auto* api=Api();
    if (!api) return neutral;
    if (p->dirty || p->inputs.rules!=rulesEpoch || p->due<=Frame) try { Rebuild(const_cast<TechnoClass&>(u),*p,*api,0,false,true); } catch (...) { return neutral; }
    return p->factors;
}
static bool Has(const TechnoClass& u,const char* name) noexcept {
    const auto* api=Api();
    auto* p=Find(u);
    const auto* r=api && p ? Definition(*api,name) : nullptr;
    if (!r) return false;
    Stats(u);
    auto it=p->active.find(r->name);
    return it!=p->active.end() && it->second>0;
}
static bool Apply(TechnoClass& u,const char* name,int duration,TechnoClass* source,uint32_t channel) noexcept {
    auto* api=Api();
    const auto* r=api ? Definition(*api,name) : nullptr;
    if (!r || !u.IsActive || u.Strength<=0) return false;
    try {
        auto& p=Need(u);
        Rebuild(u,p,*api);
        bool ok=Insert(p,*r,duration,source ? source->Fetch_ID() : 0,channel,0);
        Rebuild(u,p,*api,0,true);
        return ok;
    } catch (...) { return false; }
}
static bool Remove(TechnoClass& u,const char* name,uint32_t channel) noexcept {
    auto* api=Api();
    auto* p=Find(u);
    if (!api || !p) return false;
    try {
        bool changed=Erase(*p,name,channel);
        if (changed) Rebuild(u,*p,*api);
        return changed;
    } catch (...) { return false; }
}
static const YR_ObservationSourceV1* Levels(const TechnoClass& u) {
    auto* k=Policy();
    if (!k || !u.TClass) return nullptr;
    const auto* s=Source(*k,u.TClass->Name(),false);
    return s && s->struct_size>=sizeof(*s) && s->low && s->low_count && s->low_count<=65535 ? s : nullptr;
}
static void Health(TechnoClass& u,State& p,const Catalog& api,const YR_ObservationSourceV1* s) {
    if (!s || !u.TClass || u.TClass->MaxStrength<=0 || u.Strength<=0 || u.IsInLimbo) return;
    p.low.resize(s->low_count);
    p.health=u.Strength;
    p.maximum=u.TClass->MaxStrength;
    // Only on health changes. A missing Phobos definition never consumes a
    // one-shot level. Recovery removes the channel for this threshold alone.
    for (uint32_t i=0;i<s->low_count;++i) {
        const auto& level=s->low[i];
        auto& status=p.low[i];
        const bool below=int64_t(u.Strength)*100<int64_t(p.maximum)*level.threshold;
        if (below && !status) {
            const auto* r=Definition(api,level.effect);
            if (r && Insert(p,*r,0,u.Fetch_ID(),Low+i,0)) status=level.repeat ? 1 : 3;
        } else if (!below && (status&1) && level.remove_on_recover) {
            Erase(p,level.effect,Low+i);
            status&=2;
        }
    }
}
static void AddList(TechnoClass& u,const Catalog& api,const Binding& b,int invoker,int origin,uint32_t channel) {
    if (!b.add.items || !b.add.count) return;
    auto& p=Need(u);
    for (uint32_t i=0;i<b.add.count;++i) {
        const auto& e=b.add.items[i];
        if (auto* r=Definition(api,e.name)) Insert(p,*r,e.duration,invoker,channel,origin,&e,&b);
    }
}
static void Seed(TechnoClass& u,bool notify=true) noexcept {
    auto* api=Api();
    if (!api || !u.TClass) return;
    try {
        const auto* b=Bound(*api,u.TClass->Name(),YR_AE_UNIT);
        auto* levels=Levels(u);
        auto* p=Find(u);
        if (!levels && !(b && b->add.count) && !p) return;
        auto& live=Need(u);
        const int kind=u.TClass->Fetch_ID();
        if (live.seeded!=kind || !live.seeded) {
            if (live.seeded) {
                std::erase_if(live.effects,[](const Instance& e){return e.channel==Innate || (e.channel>=Low && e.channel<Innate);});
                live.low.clear();
                live.dirty=true;
            }
            live.seeded=kind;
            if (b) AddList(u,*api,*b,u.Fetch_ID(),kind,Innate);
        }
        Health(u,live,*api,levels);
        Rebuild(u,live,*api,0,notify);
    } catch (...) {}
}
// Only normal ticks may sleep. A transfer, pending activation, changed type,
// threshold crossing or explicit event still goes through the original path.
static bool Sleeping(const TechnoClass& u,const State& p) {
    constexpr auto poll=Dynamic & ~(YR_AE_AMMO|YR_AE_HEALTH);
    if (p.dirty || p.previewed || p.due<=Frame || p.inputs.rules!=rulesEpoch ||
        (p.watch&poll) || !p.seeded || p.seeded!=u.TClass->Fetch_ID()) return false;
    if (!p.low.empty() && (p.health!=u.Strength || p.maximum!=u.TClass->MaxStrength)) return false;
    return !p.inputs.Changed(u,p.watch,(p.watch&Power)!=0);
}
static void Update(TechnoClass& u,unsigned event=0) noexcept {
    auto* p=Find(u);
    if (!p || !u.TClass) return;
#ifdef YR_ECS_EFFECT_PROBE
    YR::ECS::EffectsProbe::Observe(u,*p,event);
    const bool cache=YR::ECS::EffectsProbe::trace.optimized;
#elif defined(YR_ECS_EFFECT_BASELINE)
    constexpr bool cache=false;
#else
    constexpr bool cache=true;
#endif
    if (cache && !event && Sleeping(u,*p)) return;
    auto* api=Api();
    if (!api) return;
    try {
        if (event==YR_AE_ENTRY) {
            std::erase_if(p->effects,[](const Instance& e){return e.channel>=Low && e.channel<Innate;});
            p->low.clear();
            p->health=-1;
            p->dirty=true;
        } else if (!p->seeded || p->seeded!=u.TClass->Fetch_ID()) {
            Seed(u,!event);
            if (!event) return;
        }
        else if (!p->low.empty() && (p->health!=u.Strength || p->maximum!=u.TClass->MaxStrength)) Health(u,*p,*api,Levels(u));
        Rebuild(u,*p,*api,event,!event);
    } catch (...) {}
}
static void Hit(TechnoClass& u,const WarheadTypeClass* wh,TechnoClass* source,int damage) noexcept {
    auto* api=Api();
    if (!api || !wh || !u.IsActive || u.IsInLimbo || u.Strength<=0) return;
    try {
        if (damage>0) Update(u,YR_AE_DAMAGE);
        auto* b=Bound(*api,wh->Name(),YR_AE_WARHEAD);
        if (!b || u.IsIronCurtained()) return;
        if (auto* p=Find(u); p && b->remove.items)
            for (uint32_t i=0;i<b->remove.count;++i) Erase(*p,b->remove.items[i].name,0);
        AddList(u,*api,*b,source ? source->Fetch_ID() : 0,wh->Fetch_ID(),0);
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true);
    } catch (...) {}
}
static bool Allow(const TechnoClass& u,AbstractClass* target,const WeaponTypeClass& weapon) noexcept {
    if (Find(u) && Stats(u).blocked) return false;
    const auto* api=Api();
    auto* b=api ? Bound(*api,weapon.Name(),YR_AE_WEAPON) : nullptr;
    if (!b) return true;
    auto* subject=b->self ? &u : target && target->Is_Techno() ? static_cast<const TechnoClass*>(target) : nullptr;
    if (b->required.items) for (uint32_t i=0;i<b->required.count;++i)
        if (!subject || !Has(*subject,b->required.items[i].name)) return false;
    if (subject && b->blocked.items) for (uint32_t i=0;i<b->blocked.count;++i)
        if (Has(*subject,b->blocked.items[i].name)) return false;
    return true;
}
static void Passengers(TechnoClass& u) noexcept {
    const auto* api=Api();
    if (!api || !u.IsActive) return;
    try {
        std::set<int> aboard;
        std::vector<std::pair<const Binding*,int>> providers;
        // Cargo callbacks cover mass transfers. Only this changed roster
        // is examined. Remove stale layers before filling capped slots.
        for (auto* p=u.Cargo.Attached_Object();p && p->Is_Foot();p=static_cast<FootClass*>(p->Next)) {
            if (!p->IsActive || !p->TClass || p->Strength<=0) continue;
            int id=p->Fetch_ID();
            if (!aboard.insert(id).second) break;
            auto* b=Bound(*api,p->TClass->Name(),YR_AE_UNIT);
            if (b && b->passenger.count && b->passenger.items) providers.emplace_back(b,id);
        }
        if (auto* p=Find(u)) {
            auto n=std::erase_if(p->effects,[&](const Instance& e){return e.channel==Passenger && !aboard.contains(e.invoker);});
            if (n) p->dirty=true;
        }
        for (auto [b,id]:providers) {
            auto& p=Need(u);
            for (uint32_t i=0;i<b->passenger.count;++i)
                if (auto* r=Definition(*api,b->passenger.items[i].name)) Insert(p,*r,-1,id,Passenger,0);
        }
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true);
    } catch (...) {}
}
}
