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
constexpr uint32_t Dynamic=YR_B_WATCH_LAYER|YR_AE_MOVING|YR_AE_STILL|YR_AE_AMMO|YR_AE_HEALTH|YR_AE_DRAIN|YR_AE_SELL|YR_AE_INVOKER_DIE;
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
    return YRpp::ExtensionSlot(Ensure(u).ph).Ensure();
}
static void Schedule(Instance& e,int delay) {
    e.start=int64_t(Frame)+(std::max)(0,delay);
    e.end=e.duration<0 ? 0 : e.start+e.duration;
    e.shots=e.hits=0;
    e.applied=0;
}
// No registry walk or event allocation. Publish the recipient after compaction
// and any synchronous successors. A preview may invalidate, never notify.
static void PublishLayers(TechnoClass& u,State& p) noexcept {
    LayerOrder::Commit(u,p);
    if (!p.publishLayers || !Battle::Enabled(YR_B_LAYER_PUBLISHED) ||
        !u.TClass || !u.IsActive || u.IsInLimbo || u.Strength<=0 || u.DestructionSettled) return;
    auto event=Battle::Native(YR_B_LAYER_PUBLISHED,0,u.House,&u);
    if (!event.actor.registration) return;
    event.type_index=u.TClass->Fetch_Heap_ID();
    event.instance=YR_B_TIMING_FACTS | (u.TClass->IsVoxel ? YR_B_TIMING_VOXEL : 0);
    p.publishLayers=false;
    Battle::Reduce(event,0,0);
}
static bool Expired(const Instance& e) { return e.end && e.end<=Frame; }
static bool Insert(State& p,const RuleData& r,int duration,int source,uint32_t channel,int origin,
                   const YR_AttachItemV1* item=nullptr,const Binding* behavior=nullptr,
                   int houseId=0,uint32_t sourceKind=0,bool providerList=false) {
    if (!duration) duration=r.duration;
    if (!duration || !r.limit) return false;
    Instance* shortest=nullptr;
    int count=0,sourceCount=0,eligibleCount=0;
    const auto sameSource=[&](const Instance& e) {
        return e.invoker==source && e.origin==origin && e.channel==channel &&
            e.sourceHouseId==houseId && e.sourceKind==sourceKind;
    };
    // Count in the existing shortest-lease pass, never during per-frame queries.
    for (auto& e:p.effects) {
        if (std::strcmp(e.id,r.name) || Expired(e)) continue;
        ++count;
        const bool same=sameSource(e);
        sourceCount+=same;
        // Boarding leases follow passenger identity even after ownership
        // changes. The acquisition house is historical, never a second grant.
        if (channel==Passenger && e.channel==Passenger && e.invoker==source) return true;
        if (e.channel==Passenger || (r.cumulative && behavior && behavior->same_source && !same)) continue;
        if (!r.cumulative && e.channel!=channel && (channel==Passenger || channel>=Low)) return false;
        ++eligibleCount;
        if (!shortest || (e.end && (!shortest->end || e.end<shortest->end))) shortest=&e;
    }
    const bool full=r.limit>0 && count>=r.limit;
    bool refreshOnly=false,refreshGroup=false;
    if (auto* plans=Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE)) {
        const bool match=shortest && sameSource(*shortest);
        int choice=-1;
        if (plans->base.struct_size>=sizeof(YR_AttachDecisionsV1)) {
            auto* decisions=Policies::Tail<YR_AttachDecisionsV1>(YR_ATTACH_EFFECT_SERVICE);
            if (decisions && &decisions->base==plans && decisions->decide) {
                // Command-generated rows are host temporaries, not provider descriptors.
                const bool candidate=shortest && channel!=Passenger;
                const YR_AttachTimingV1 facts{{sizeof(facts),r.name,providerList ? behavior : nullptr,
                    providerList ? item : nullptr,count,r.limit,duration,sourceCount,
                    candidate ? eligibleCount : 0,candidate && match,
                    !candidate ? 0 : shortest->end ? shortest->end-Frame : -1},
                    candidate && shortest->start>Frame ? shortest->start-Frame : 0};
                try { choice=decisions->decide(&facts.base); } catch (...) { choice=-1; }
                if (Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE)!=plans) return false;
                refreshGroup=choice==3;
            }
        }
        if (unsigned(choice)>3 && plans->insert)
            choice=plans->insert(r.name,count,r.limit,duration,shortest!=nullptr,match);
        refreshOnly=choice==2;
        if (!choice || ((refreshOnly || refreshGroup) && (!shortest || channel==Passenger))) return false;
    }
    if (refreshGroup || (!refreshOnly && behavior && r.cumulative && behavior->refresh_all &&
        (full || behavior->refresh_on_attach))) {
        bool refreshed=false;
        for (auto& e:p.effects) {
            if (e.channel==Passenger || std::strcmp(e.id,r.name) || Expired(e) ||
                (r.cumulative && behavior && behavior->same_source && !sameSource(e))) continue;
            e.duration=duration;
            // Refreshing an active lease must not replay its activation.
            const auto applied=e.applied;
            Schedule(e,0);
            e.applied=applied;
            refreshed=p.publishLayers=p.dirty=true;
        }
        if (full || refreshGroup) return refreshed;
    }
    if (full && !shortest) return false;
    const bool reuse=full || refreshOnly;
    if (!reuse && LayerOrder::Watermark()==UINT64_MAX) return false;
    auto& e=reuse ? *shortest : p.effects.emplace_back();
    if (!reuse) strcpy_s(e.id,r.name);
    e.invoker=source;
    e.origin=origin;
    e.sourceHouseId=houseId;
    e.sourceKind=sourceKind;
    e.channel=channel;
    e.duration=duration;
    e.delay=item ? item->delay : -1;
    e.recreate=item ? item->recreate : -1;
    const auto refreshed=reuse && e.applied && (!item || !item->initial);
    Schedule(e,item ? item->initial : 0);
    if (refreshed) e.applied=1;
    p.publishLayers=p.dirty=true;
    return true;
}
static YR_BLayerV1 Snapshot(const Instance& item,unsigned count) noexcept {
    YR_BLayerV1 layer{sizeof(layer),count,item.sourceKind,item.channel,item.invoker,
        item.sourceHouseId,item.origin,item.delay,item.recreate,int(item.applied),item.start,item.end};
    std::memcpy(layer.name,item.id,sizeof(layer.name));
    return layer;
}
// Instance IDs are native tracker keys, not SDK handles. Re-resolve on
// each requested edge and never export an ID as a persistent reference.
static TechnoClass* LayerInvoker(int id,int house) noexcept {
    if (id<=0) return nullptr;
    const auto* node=TargetTracker.Find_Index(id);
    auto* obj=node ? node->Data : nullptr;
    if (!obj || !obj->Is_Techno() || obj->Fetch_ID()!=id) return nullptr;
    auto* from=static_cast<TechnoClass*>(obj);
    return from->House && (!house || house==from->House->Fetch_ID()) && from->IsActive &&
        !from->IsInLimbo && from->Strength>0 && !from->DestructionSettled ? from : nullptr;
}
// Observe committed edges, never the projection used by Stats(). Copy just
// changed leases: erase_if can relocate the original rows before dispatch.
struct Changes {
    struct Row { YR_BLayerV1 layer; unsigned reason; };
    std::vector<Row> rows;
    void Add(const Instance& item,unsigned reason) noexcept {
        if (!Battle::Enabled(YR_B_LAYER_CHANGE)) return;
        try { rows.push_back({Snapshot(item,0),reason}); } catch (...) {}
    }
    void Publish(TechnoClass& u,State& p,const Catalog& api) noexcept {
        if (rows.empty()) return;
        try {
            // No listener runs during compaction. Index just the pending
            // transitions to distinguish first pickup and last expiry.
            struct Edges { int started=0; Row* first=nullptr; Row* last=nullptr; };
            std::map<std::string_view,Edges> types;
            Edges single;
            for (auto& row:rows) {
                auto& t=rows.size()==1 ? single : types[row.layer.name];
                if (row.reason==YR_B_ACTIVATE_LAYER) {
                    ++t.started;
                    if (!t.first) t.first=&row;
                } else t.last=&row;
            }
            for (auto& row:rows) {
                auto& layer=row.layer;
                const auto& t=rows.size()==1 ? single : types.find(layer.name)->second;
                const auto it=p.active.find(layer.name);
                const bool death=row.reason==YR_B_DEATH_LAYER;
                layer.count=death || it==p.active.end() ? 0 : it->second;
                auto e=Battle::Native(YR_B_LAYER_CHANGE,0,u.House,&u,LayerInvoker(layer.invoker_id,layer.house_id));
                e.kind=row.reason;
                e.instance=u.Fetch_ID();
                e.type_index=u.TClass ? u.TClass->Fetch_Heap_ID() : -1;
                const Coord at=u.Get_Coord();
                e.position={at.X,at.Y,at.Z};
                auto& c=e.data.change;
                c.layer=&layer;
                c.first=t.first==&row && layer.count==unsigned(t.started);
                c.last=t.last==&row && !layer.count;
                c.cloaked=u.Cloak==CLOAKING || u.Cloak==CLOAKED;
                auto reply=Battle::Decide(e);
                if (!reply.value) continue;
                // Consume borrowed IDs before the next callback. Defer the
                // successor's own activation to the next committed rebuild.
                if (reply.next_layer) {
                    c.successor=YR_SIM_REJECTED;
                    char name[64];
                    strcpy_s(name,reply.next_layer);
                    const auto* r=Definition(api,name);
                    if (!death && u.IsActive && u.Strength>0 && r && p.effects.size()<1048576 &&
                        Insert(p,*r,reply.dy,layer.invoker_id,0,layer.origin_id,nullptr,nullptr,
                            layer.house_id,layer.source_kind)) c.successor=1;
                }
                if (reply.dx) {
                    c.animation=YR_SIM_REJECTED;
                    const auto n=unsigned(reply.dx-1);
                    auto* type=n<unsigned(AnimTypes.Count()) ? AnimTypes[n] : nullptr;
                    if (type && (type->End>=0 || type->Get_Image_Data()) && Map.In_Radar(at.As_Cell())) {
                        if (auto* a=new AnimClass(type,at)) {
                            if (a->IsInLimbo) a->Release();
                            else {
                                a->Owner=u.House;
                                Battle::BindInvoker(*a,death ? nullptr : &u,u.House);
                                c.animation=a->Fetch_ID();
                            }
                        }
                    }
                }
                if (Battle::Enabled(YR_B_LAYER_RESULT)) {
                    e.stage=YR_B_LAYER_RESULT;
                    Battle::Reduce(e,0,0);
                }
            }
        } catch (...) {}
    }
};
static bool Erase(State& p,const char* name,uint32_t channel,Changes& changes) {
    if (!name || !*name) return false;
    bool changed=false;
    std::erase_if(p.effects,[&](Instance& e){
        if (e.channel==Passenger || (channel && e.channel!=channel) || _stricmp(e.id,name)) return false;
        changed=true;
        changes.Add(e,YR_B_REMOVE_LAYER);
        if (e.recreate<0) return true;
        Schedule(e,e.recreate);
        return false;
    });
    p.dirty|=changed;
    p.publishLayers|=changed;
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
static_assert(sizeof(YR_BLayerPolicyV1)<=sizeof(YR_BFlightV1));
static bool LayerDiscard(TechnoClass& u,const Instance& item,unsigned event) {
    if (item.channel==Passenger || !u.TClass || !u.House || !u.IsActive || u.IsInLimbo || u.Strength<=0 ||
        !Battle::Enabled(YR_B_LAYER_POLICY) || Battle::InCallback()) return false;
    const auto layer=Snapshot(item,1);
    auto e=Battle::Native(YR_B_LAYER_POLICY,0,u.House,&u,LayerInvoker(item.invoker,item.sourceHouseId));
    e.kind=event;
    e.type_index=u.TClass->Fetch_Heap_ID();
    const Coord at=u.As_Coord();
    e.position={at.X,at.Y,at.Z};
    auto* foot=u.Is_Foot() ? static_cast<FootClass*>(&u) : nullptr;
    const auto rtti=u.Fetch_RTTI();
    e.data.layer_policy={&layer,u.Strength,u.TClass->MaxStrength,u.Ammo,int(u.CurrentMission),int(u.MissionQueue),
        Map.Is_Valid(at.As_Cell()) ? int(Map[at].Land) : -1,
        rtti==RTTI_INFANTRY ? int(static_cast<InfantryClass&>(u).Doing) : -1,
        foot && foot->NavCom!=nullptr,foot && foot->Locomotion && foot->Locomotion->Is_Moving_Now(),
        rtti==RTTI_UNIT && static_cast<UnitClass&>(u).IsHarvesting,u.House->Is_Human_Player(),item.shots,item.hits};
    return Battle::Reduce(e,0,1)==1;
}
static bool Offline(TechnoClass& u,const RuleData& r) {
    return r.powered && (u.Deactivated || u.IsUnderEMP() || (u.House && u.House->Power<u.House->Drain) ||
                        (u.Fetch_RTTI()==RTTI_BUILDING && !u.IsPowerOnline()));
}
// Share the same timer, discard and power ordering as Rebuild. Only the
// requested lease is copied. Neither active counters nor saved slots change.
static void Inspect(TechnoClass& u,Instance item,YR_BLayerInfoV1& out) {
    out.duration=item.duration;
    out.shots=item.shots;
    out.hits=item.hits;
    const auto* api=Api();
    const auto* r=api ? Definition(*api,item.id) : nullptr;
    if (!r) return;
    out.firepower=r->firepower;
    out.armor=r->armor;
    out.speed=r->speed;
    out.rof=r->rof;
    out.experience=r->experience;
    out.cloak=r->cloak;
    out.disable_weapons=r->disable_weapons;
    if (Expired(item) && item.delay<0) { out.state=YR_B_ENDED_LAYER; return; }
    if (Expired(item)) Schedule(item,item.delay);
    if (item.start>Frame) out.state=YR_B_WAIT_LAYER;
    else if (Discard(u,item,*r,0)) {
        if (item.recreate<0) { out.state=YR_B_ENDED_LAYER; return; }
        Schedule(item,(std::max)(1,item.recreate));
        out.state=YR_B_RESTART_LAYER;
    } else out.state=Offline(u,*r) ? YR_B_OFFLINE_LAYER : YR_B_LIVE_LAYER;
    out.projected_start=item.start;
    out.projected_end=item.end;
}
static int Truncate(double value) {
    if (!std::isfinite(value)) return value<0 ? INT_MIN : INT_MAX;
    return int((std::clamp)(value,double(INT_MIN),double(INT_MAX)));
}
static void Rebuild(TechnoClass& u,State& p,const Catalog& api,uint32_t event=0,bool notify=false,bool preview=false,Changes* incoming=nullptr) {
    if (!p.dirty && p.inputs.rules==rulesEpoch && (!p.previewed || preview) &&
        p.due>Frame && !(p.watch&(event|Dynamic|Power))) return;
#ifdef YR_ECS_EFFECT_PROBE
    YR::ECS::EffectsProbe::Rebuilt(p.effects.size());
#endif
    if ((p.due>0 && p.due<=Frame) || (p.inputs.rules && p.inputs.rules!=rulesEpoch))
        p.publishLayers=true;
    p.dirty=true; // Retry if a definition or cache allocation throws.
    Changes local;
    auto& changes=incoming ? *incoming : local;
    p.factors={};
    p.watch=0;
    p.due=INT64_MAX;
    // One recipient's own leases only. Static, unexpired effects cost no
    // per-frame walk. Powered/discard conditions require live actor state.
    p.activeTypes=0;
    int raised=0;
    for (auto& row:p.active) row.second=0;
    bool pending=false;
    const auto* plans=Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE);
    const auto evaluate=[&](Instance& e) {
        const auto* r=Definition(api,e.id);
        if (!r) { p.publishLayers=true; return true; }
        if (Expired(e)) {
            p.publishLayers=true;
            if (!preview) changes.Add(e,YR_B_EXPIRE_LAYER);
            if (e.delay<0) return true;
            Schedule(e,e.delay);
        }
        if (e.start>Frame) { p.due=(std::min)(p.due,e.start); return false; }
        // Reuse the committed lease walk. Lookups and previews must not
        // advance a DLL counter, trigger a removal or change a due time.
        if (Discard(u,e,*r,event) ||
            (!preview && (r->discard&YR_B_WATCH_LAYER) && LayerDiscard(u,e,event))) {
            p.publishLayers=true;
            if (!preview) changes.Add(e,YR_B_DISCARD_LAYER);
            if (e.recreate<0) return true;
            Schedule(e,(std::max)(1,e.recreate));
            p.due=(std::min)(p.due,e.start);
            return false;
        }
        if (e.end) p.due=(std::min)(p.due,e.end);
        p.watch|=r->discard;
        if (r->powered && !(p.watch&Power)) {
            p.watch|=Power;
            const bool offline=YR::ECS::EffectInputs::Offline(u);
            p.publishLayers|=offline!=p.inputs.offline;
            p.inputs.offline=offline;
        }
        if (r->powered && p.inputs.offline) return false;
        if (!e.applied && !preview) {
            if (u.Tag && !notify) pending=true;
            else {
                if (r->apply_timer && r->rof!=1. && int(u.Arm)>0) u.Arm=Truncate(double(int(u.Arm))*r->rof);
                if (u.Tag) ++raised;
                e.applied=1;
                changes.Add(e,YR_B_ACTIVATE_LAYER);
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
        const double gain=plans && plans->experience ? plans->experience(r->name,f.experience,r->experience) : -1.;
        f.experience=gain>=0 && std::isfinite(gain) ? gain : Scale(f.experience,r->experience);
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
    if (!preview) {
        LayerOrder::Commit(u,p);
        changes.Publish(u,p,api);
        PublishLayers(u,p);
    }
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
        Changes changes;
        bool changed=Erase(*p,name,channel,changes);
        if (changed) Rebuild(u,*p,*api,0,false,false,&changes);
        return changed;
    } catch (...) { return false; }
}
static const YR_ObservationSourceV1* Levels(const TechnoClass& u) {
    auto* k=Policy();
    if (!k || !u.TClass) return nullptr;
    const auto* s=Source(*k,u.TClass->Name(),false);
    return s && s->struct_size>=sizeof(*s) && s->low && s->low_count && s->low_count<=65535 ? s : nullptr;
}
static void Health(TechnoClass& u,State& p,const Catalog& api,const YR_ObservationSourceV1* s,Changes& changes) {
    if (!s || !u.TClass || u.TClass->MaxStrength<=0 || u.Strength<=0 || u.IsInLimbo) return;
    const auto* decisions=Decisions();
    p.low.resize(s->low_count);
    p.health=u.Strength;
    p.maximum=u.TClass->MaxStrength;
    // Only on health changes. A missing Phobos definition never consumes a
    // one-shot level. Recovery removes the channel for this threshold alone.
    for (uint32_t i=0;i<s->low_count;++i) {
        const auto& level=s->low[i];
        auto& status=p.low[i];
        const int choice=decisions && decisions->below ? decisions->below(&level,u.Strength,p.maximum,status) : -1;
        const bool below=unsigned(choice)<=1 ? choice!=0 : int64_t(u.Strength)*100<int64_t(p.maximum)*level.threshold;
        if (below && !status) {
            const auto* r=Definition(api,level.effect);
            if (r && Insert(p,*r,0,u.Fetch_ID(),Low+i,0)) status=level.repeat ? 1 : 3;
        } else if (!below && (status&1) && level.remove_on_recover) {
            Erase(p,level.effect,Low+i,changes);
            status&=2;
        }
    }
}
static void AddList(TechnoClass& u,const Catalog& api,const Binding& b,int invoker,int origin,uint32_t channel,int houseId=0,uint32_t kind=0) {
    if (!b.add.items || !b.add.count) return;
    auto& p=Need(u);
    for (uint32_t i=0;i<b.add.count;++i) {
        const auto& e=b.add.items[i];
        if (auto* r=Definition(api,e.name)) Insert(p,*r,e.duration,invoker,channel,origin,&e,&b,houseId,kind,true);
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
                live.publishLayers=live.dirty=true;
            }
            live.seeded=kind;
            if (b) AddList(u,*api,*b,u.Fetch_ID(),kind,Innate);
        }
        Changes changes;
        Health(u,live,*api,levels,changes);
        Rebuild(u,live,*api,0,notify,false,&changes);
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
            if (std::erase_if(p->effects,[](const Instance& e){return e.channel>=Low && e.channel<Innate;}))
                p->publishLayers=true;
            p->low.clear();
            p->health=-1;
            p->dirty=true;
        } else if (!p->seeded || p->seeded!=u.TClass->Fetch_ID()) {
            Seed(u,!event);
            if (!event) return;
        }
        Changes changes;
        if (event!=YR_AE_ENTRY && !p->low.empty() && (p->health!=u.Strength || p->maximum!=u.TClass->MaxStrength))
            Health(u,*p,*api,Levels(u),changes);
        Rebuild(u,*p,*api,event,!event,false,&changes);
    } catch (...) {}
}
static void Hit(TechnoClass& u,const WarheadTypeClass* wh,TechnoClass* source,int damage,HouseClass* owner=nullptr) noexcept {
    auto* api=Api();
    if (!api || !wh || !u.IsActive || u.IsInLimbo || u.Strength<=0) return;
    try {
        if (damage>0) Update(u,YR_AE_DAMAGE);
        auto* b=Bound(*api,wh->Name(),YR_AE_WARHEAD);
        if (!b || u.IsIronCurtained()) return;
        Changes changes;
        if (auto* p=Find(u); p && b->remove.items)
            for (uint32_t i=0;i<b->remove.count;++i) Erase(*p,b->remove.items[i].name,0,changes);
        if (!owner && source) owner=source->House;
        AddList(u,*api,*b,source ? source->Fetch_ID() : 0,wh->Fetch_ID(),0,
            owner ? owner->Fetch_ID() : 0,YR_B_ORIGIN_WARHEAD);
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true,false,&changes);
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
        struct Provider { const Binding* binding; int id,house; };
        std::vector<Provider> providers;
        // Cargo callbacks cover mass transfers. Only this changed roster
        // is examined. Remove stale layers before filling capped slots.
        for (auto* p=u.Cargo.Attached_Object();p && p->Is_Foot();p=static_cast<FootClass*>(p->Next)) {
            if (!p->IsActive || !p->TClass || p->Strength<=0) continue;
            int id=p->Fetch_ID();
            if (!aboard.insert(id).second) break;
            auto* b=Bound(*api,p->TClass->Name(),YR_AE_UNIT);
            if (b && b->passenger.count && b->passenger.items) providers.push_back({b,id,p->House ? p->House->Fetch_ID() : 0});
        }
        Changes changes;
        if (auto* p=Find(u)) {
            auto n=std::erase_if(p->effects,[&](const Instance& e){
                if (e.channel!=Passenger || aboard.contains(e.invoker)) return false;
                changes.Add(e,YR_B_REMOVE_LAYER);
                return true;
            });
            if (n) p->publishLayers=p->dirty=true;
        }
        for (auto [b,id,house]:providers) {
            auto& p=Need(u);
            for (uint32_t i=0;i<b->passenger.count;++i)
                if (auto* r=Definition(*api,b->passenger.items[i].name)) Insert(p,*r,-1,id,Passenger,id,nullptr,nullptr,house,YR_B_ORIGIN_TECHNO);
        }
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true,false,&changes);
    } catch (...) {}
}
}
