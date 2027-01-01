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
using Inputs=YR::ECS::EffectInputs;
constexpr uint32_t Poll=Inputs::AlwaysPoll|YR_B_WATCH_LAYER|YR_AE_MOVING|YR_AE_STILL|YR_AE_INVOKER_DIE;
constexpr uint32_t Dynamic=Poll|Inputs::Conditional|YR_AE_AMMO|YR_AE_HEALTH;
constexpr uint32_t Power=1u<<24;
static uint64_t rulesEpoch=1;
// Candidates are deduplicated by recipient, never pointers or DLL leases.
// Only committed live layers may schedule work. Counter tier transitions
// can revoke the effect again before the safe end-of-frame dispatch.
static std::map<int,uint64_t> deaths;
static constexpr bool HasDeathTail(uint32_t bytes) noexcept {
    return bytes>=sizeof(YR_AttachDeathRuleV1);
}
static_assert(!HasDeathTail(sizeof(YR_AttachTransferRuleV1)) &&
              !HasDeathTail(sizeof(YR_AttachDeathRuleV1)-1) && HasDeathTail(sizeof(YR_AttachDeathRuleV1)));
static const YR_AttachDeathRuleV1* DeathRule(const RuleData& r) noexcept {
    if (!HasDeathTail(r.struct_size)) return nullptr;
    const auto* rule=reinterpret_cast<const YR_AttachDeathRuleV1*>(&r);
    return rule->behavior>=YR_AE_DEATH_KILL && rule->behavior<=YR_AE_DEATH_SELL &&
        rule->animation_count<=2048 && (!rule->animation_count || rule->animations) ? rule : nullptr;
}
static const YR_AttachAnimationRuleV1* AnimationRule(const RuleData& r) noexcept {
    return r.struct_size>=sizeof(YR_AttachAnimationRuleV1) ?
        reinterpret_cast<const YR_AttachAnimationRuleV1*>(&r) : nullptr;
}
static const YR_AttachUnifiedRuleV1* Unified(const RuleData& r) noexcept {
    if (r.struct_size<sizeof(YR_AttachUnifiedRuleV1)) return nullptr;
    const auto* tail=reinterpret_cast<const YR_AttachUnifiedRuleV1*>(&r);
    return tail->unified==1 && tail->initial>=0 ? tail : nullptr;
}
static const Catalog* ObservationCatalog() noexcept {
    const auto* t=ObservationRulesActive() && Policy() ? Policies::Tail<YR_ObservationLayersV1>(YR_OBSERVATION_LAYERS_SERVICE) : nullptr;
    const auto* a=t ? &t->base : nullptr;
    return a && a->begin && a->reset && a->bind && a->enabled && a->rule && a->binding ? a : nullptr;
}
static const Catalog* Api() noexcept {
    auto* a=AttachRulesActive() ? Lookup<YR_AttachEffectV1>(YR_ATTACH_EFFECT_SERVICE,1) : nullptr;
    if (a && a->begin && a->reset && a->bind && a->enabled && a->rule && a->binding && a->enabled()) return a;
    const auto* k=ObservationCatalog();
    return k && k->enabled() ? k : nullptr;
}
static const RuleData* Definition(const Catalog& a,const char* id) {
    if (!id || !*id) return nullptr;
    const auto* r=a.rule(id);
    if (!r) if (const auto* k=ObservationCatalog(); k && k!=&a) r=k->rule(id);
    return r && r->struct_size>=sizeof(*r) && r->name && *r->name && std::strlen(r->name)<64 ? r : nullptr;
}
static const Binding* Bound(const Catalog& a,const char* id,unsigned kind) {
    auto* b=id ? a.binding(id,kind) : nullptr;
    if (!b && id) if (const auto* k=ObservationCatalog(); k && k!=&a) b=k->binding(id,kind);
    return b && b->struct_size>=sizeof(*b) ? b : nullptr;
}
// Mix CreateAndAttach: AffectTypes/IgnoreTypes gate every attachment
// against the recipient's type. Names are canonical registry IDs.
static bool TypeEligible(const RuleData& r,const char* target) noexcept {
    if (!target || r.struct_size<sizeof(YR_AttachTransferRuleV1)) return true;
    const auto& ext=*reinterpret_cast<const YR_AttachTransferRuleV1*>(&r);
    if ((ext.allow_count && !ext.allow) || (ext.deny_count && !ext.deny)) return false;
    for (uint32_t i=0;i<ext.deny_count;++i)
        if (!ext.deny[i] || !_stricmp(target,ext.deny[i])) return false;
    for (uint32_t i=0;i<ext.allow_count;++i)
        if (ext.allow[i] && !_stricmp(target,ext.allow[i])) return true;
    return !ext.allow_count;
}
// Mix AllowTransfer: unset inherits !selfOwned, so innate leases never move.
// AllowTransfer.Convert overrides the whole chain on a type conversion.
static bool TransferAllowed(const RuleData& r,const Instance& e) noexcept {
    int t=e.channel<Low;
    if (r.struct_size>=sizeof(YR_AttachTransferRuleV1)) {
        const auto& ext=*reinterpret_cast<const YR_AttachTransferRuleV1*>(&r);
        t=ext.transfer>=0 ? ext.transfer : (e.channel==Innate ? 0 : 1);
    }
    if (r.struct_size>=sizeof(YR_AttachConvertRuleV1)) {
        const auto& conv=*reinterpret_cast<const YR_AttachConvertRuleV1*>(&r);
        if (conv.transfer_convert>=0) t=conv.transfer_convert;
    }
    return t!=0;
}
// A conversion keeps a lease the new type explicitly re-attaches.
static bool BindingContains(const Binding* b,const char* name) noexcept {
    if (!b || !b->add.count || !b->add.items || !name) return false;
    for (uint32_t i=0;i<b->add.count;++i)
        if (b->add.items[i].name && !_stricmp(b->add.items[i].name,name)) return true;
    return false;
}
static State* Find(const TechnoClass& u) { return u.Observations ? u.Observations->ph.get() : nullptr; }
static State& Need(TechnoClass& u) {
    return ::YRpp::ExtensionSlot(Ensure(u).ph).Ensure();
}
static void Schedule(Instance& e,int delay) {
    e.start=int64_t(Frame)+(std::max)(0,delay);
    e.end=e.duration<0 ? 0 : e.start+e.duration;
    e.shots=e.hits=0;
    e.applied=0;
    e.viewIndex=0;
}
// No registry walk or event allocation. Publish the recipient after compaction
// and any synchronous successors. A preview may invalidate, never notify.
static void Project(TechnoClass&,State&,TechnoClass*);
static void PublishLayers(TechnoClass& u,State& p,TechnoClass* from=nullptr) noexcept {
    LayerOrder::Commit(u,p);
    if (!p.publishLayers) return;
    try { Project(u,p,from); } catch (...) { p.dirty=true; return; }
    if (!Battle::Enabled(YR_B_LAYER_PUBLISHED)) { p.publishLayers=false; return; }
    if (!u.TClass || !u.IsActive || u.IsInLimbo || u.Strength<=0 || u.DestructionSettled) return;
    auto event=Battle::Native(YR_B_LAYER_PUBLISHED,0,u.House,&u);
    if (!event.actor.registration) return;
    event.type_index=u.TClass->Fetch_Heap_ID();
    event.instance=YR_B_TIMING_FACTS | (u.TClass->IsVoxel ? YR_B_TIMING_VOXEL : 0);
    p.publishLayers=false;
    Battle::Reduce(event,0,0);
}
static bool Expired(const Instance& e) { return e.end && e.end<=Frame; }
#include "attach_modifiers.inc"
#include "attach_crit.inc"
static bool Insert(TechnoClass& receiver,State& p,const RuleData& r,int duration,int source,uint32_t channel,int origin,
                   const YR_AttachItemV1* item=nullptr,const Binding* behavior=nullptr,
                   int houseId=0,uint32_t sourceKind=0,bool providerList=false) {
    if (!duration) duration=r.duration;
    if (!duration || !r.limit || !RecipientAllowed(receiver,r)) return false;
    const auto* shared=Unified(r);
    if (shared) {
        if (const auto* k=ObservationCatalog(); k && k->rule(r.name)) {
            const auto* a=Policy();
            const int n=a->index(r.name);
            const auto* obs=n<0 ? nullptr : RuleAt(*a,unsigned(n));
            if (obs && obs->evasion && !obs->attempts) return false;
        }
    }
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
        if (shared && e.channel!=channel && (channel>=Low || e.channel>=Low)) continue;
        if (e.channel==Passenger || (r.cumulative && behavior && behavior->same_source && !same)) continue;
        if (!r.cumulative && e.channel!=channel && (channel==Passenger || channel>=Low)) return false;
        ++eligibleCount;
        if (!shortest || (e.end && (!shortest->end || e.end<shortest->end))) shortest=&e;
    }
    const bool full=r.limit>0 && count>=r.limit;
    bool refreshOnly=false,refreshGroup=false;
    if (auto* plans=AttachRulesActive() ? Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE) : nullptr) {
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
                (shared && e.channel!=channel && (channel>=Low || e.channel>=Low)) ||
                (r.cumulative && behavior && behavior->same_source && !sameSource(e))) continue;
            const int ticks=Lifetime(receiver,r,duration,source,houseId,false,e.armorReady);
            if (!ticks) continue;
            e.duration=ticks;
            if (const auto* art=AnimationRule(r); art && art->reset_on_reapply) e.resetAnimation=1;
            // Refreshing an active lease must not replay its activation.
            const auto applied=e.applied,view=e.viewIndex;
            Schedule(e,0);
            e.applied=applied;
            e.viewIndex=view;
            refreshed=p.publishLayers=p.dirty=true;
        }
        if (full || refreshGroup) return refreshed;
    }
    if (full && !shortest) return false;
    const bool reuse=full || refreshOnly;
    if (!reuse && (LayerOrder::Watermark()==UINT64_MAX || (shared && p.effects.size()>=1048576))) return false;
    int64_t ready=0;
    duration=Lifetime(receiver,r,duration,source,houseId,!reuse,ready);
    if (!duration) return false;
    auto& e=reuse ? *shortest : p.effects.emplace_back();
    if (!reuse) {
        e.armorReady=ready;
        if (!count && r.cumulative && r.struct_size>=sizeof(YR_AttachLifecycleRuleV1) &&
            reinterpret_cast<const YR_AttachLifecycleRuleV1&>(r).cumulative_animation_count) e.cumulativeVisual=1;
    }
    if (!reuse) strcpy_s(e.id,r.name);
    e.invoker=source;
    e.origin=origin;
    e.sourceHouseId=houseId;
    e.sourceKind=sourceKind;
    e.channel=channel;
    e.duration=duration;
    e.delay=item ? item->delay : -1;
    e.recreate=item ? item->recreate : -1;
    const auto refreshed=reuse && e.applied && (shared || !item || !item->initial);
    const auto view=e.viewIndex;
    if (reuse) if (const auto* art=AnimationRule(r); art && art->reset_on_reapply) e.resetAnimation=1;
    const int delay=item && item->initial ? item->initial : shared ? shared->initial : 0;
    Schedule(e,shared && refreshed ? 0 : delay);
    if (reuse) e.viewIndex=view;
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
    // Mix AddExpireWeaponParams. ExpireWeapon rules are collected at the
    // removal edge and fired after compaction, so nested damage never
    // reorders a lease. Rule pointers are borrowed from the catalog for
    // this rebuild only.
    struct Shot { const YR_AttachExpireWeaponRuleV1* rule; int invoker; int house; };
    std::vector<Row> rows;
    std::vector<Shot> shots;
    void Add(const Instance& item,unsigned reason) noexcept {
        if (reason!=YR_B_ACTIVATE_LAYER) {
            if (const auto* a=Api(); a && a->enabled()) {
                const auto* r=Definition(*a,item.id);
                if (r && r->struct_size>=sizeof(YR_AttachExpireWeaponRuleV1)) {
                    const auto& t=*reinterpret_cast<const YR_AttachExpireWeaponRuleV1*>(r);
                    if (t.expire_weapon && *t.expire_weapon && (t.trigger_on&(1u<<reason)))
                        try { shots.push_back({&t,item.invoker,item.sourceHouseId}); } catch (...) {}
                }
            }
        }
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
                        Insert(u,p,*r,reply.dy,layer.invoker_id,0,layer.origin_id,nullptr,nullptr,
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
// Mix DetonateAt(info.Weapon, recipient coords, info.Invoker,
// info.InvokerHouse, recipient). UseInvokerAsOwner fires with the lease
// invoker, falling back to the recorded house once the invoker is gone;
// otherwise the recipient itself is the firing owner. A stacking type
// configured with CumulativeOnlyOnce fires only when no lease survives
// this pass; the death edge skips that check like the original. Nested
// damage may destroy the recipient, so every shot revalidates the actor.
static void FireExpireShots(TechnoClass& u,State* p,Changes& changes,bool dying=false) noexcept {
    if (changes.shots.empty()) return;
    try {
        const YR::Common::Combat::Engine::Identity recipient(&u);
        std::vector<const YR_AttachExpireWeaponRuleV1*> fired;
        for (const auto& shot:changes.shots) {
            const auto& w=*shot.rule;
            if (!w.expire_weapon || !*w.expire_weapon) continue;
            const auto& base=w.base.base.base.base.base.prefix.prefix.prefix.base;
            if (base.cumulative && w.cumulative_only_once) {
                if (std::find(fired.begin(),fired.end(),&w)!=fired.end()) continue;
                if (!dying && p && base.name) {
                    const auto it=p->active.find(base.name);
                    if (it!=p->active.end() && it->second) continue;
                }
                try { fired.push_back(&w); } catch (...) { return; }
            }
            TechnoClass* firer=nullptr;
            HouseClass* owner=nullptr;
            if (w.use_invoker_as_owner) {
                firer=LayerInvoker(shot.invoker,0);
                owner=firer ? firer->House : GrantHouse(shot.house);
            } else {
                owner=u.House;
                if (u.IsActive && u.Strength>0 && !u.DestructionSettled) firer=&u;
            }
            if (!owner) continue;
            auto* gun=Battle::ReactionWeapon(w.expire_weapon);
            if (!gun || !gun->Bullet || !gun->WarheadPtr) continue;
            auto* bullet=Create_Bullet(gun->Bullet,&u,firer,gun->Attack,gun->WarheadPtr,gun->MaxSpeed,gun->IsBright);
            if (!bullet) continue;
            bullet->Set_Weapon_Type(gun);
            if (!firer) { bullet->FiringOwnerSlot=owner->Fetch_Heap_ID(); bullet->FiringOwnerID=owner->Fetch_ID(); }
            bullet->Limbo();
            bullet->Detonate(u.Get_Coord());
            bullet->Release();
            if (!recipient.Matches(&u) || !u.IsActive || u.IsInLimbo || (p && Find(u)!=p)) break;
        }
    } catch (...) {}
    changes.shots.clear();
}
static bool Erase(State& p,const char* name,uint32_t channel,Changes& changes,bool spent=false,
    const Catalog* api=nullptr,uint32_t minimum=0,uint32_t maximum=0) {
    if (!name || !*name) return false;
    // A minimum only gates cumulative definitions: the original compares
    // the configured count with the active stack before removing anything.
    if (minimum && api) {
        if (const auto* r=Definition(*api,name); r && r->cumulative) {
            uint32_t stack=0;
            for (const auto& e:p.effects)
                if (e.channel!=Passenger && (!channel || e.channel==channel) &&
                    !std::strcmp(e.id,name) && !Expired(e)) ++stack;
            if (stack<minimum) return false;
        }
    }
    uint32_t taken=0;
    bool changed=false;
    std::erase_if(p.effects,[&](Instance& e){
        if ((!spent && e.channel==Passenger) || (channel && e.channel!=channel) || _stricmp(e.id,name)) return false;
        if (maximum && taken>=maximum) return false;
        ++taken;
        changed=true;
        changes.Add(e,spent ? YR_B_DISCARD_LAYER : YR_B_REMOVE_LAYER);
        EndAttached(e);
        if (e.recreate<0) return true;
        Schedule(e,spent ? (std::max)(1,e.recreate) : e.recreate);
        return false;
    });
    p.dirty|=changed;
    p.publishLayers|=changed;
    return changed;
}
#include "attach_discard.inc"
static bool Discard(TechnoClass& u,Instance& e,const RuleData& r,uint32_t event,
                    HouseClass* damageHouse=nullptr,bool preview=true,bool zeroSpeed=false) {
    const unsigned flags=r.discard;
    const auto* extra=DiscardLifecycle(r);
    if (e.channel==Passenger || (!flags && !(extra && extra->discard_extra))) return false;
    if ((flags&event&YR_AE_ENTRY)!=0) return true;
    if ((flags&event&YR_AE_FIRE)!=0 && ++e.shots>=r.fire_count) return true;
    if ((flags&event&YR_AE_DAMAGE)!=0) {
        // The original compares the damaging house against the recipient's
        // owner. Explicit none does not count damage from any house.
        if (r.struct_size>=sizeof(YR_AttachDamageRuleV1)) {
            const auto mask=reinterpret_cast<const YR_AttachDamageRuleV1&>(r).damage_house&15u;
            if (HouseAllowed(mask,u.House,damageHouse) && ++e.hits>=r.damage_count) return true;
        } else if (++e.hits>=r.damage_count) return true;
    }
    const bool checkMotion=(flags&(YR_AE_MOVING|YR_AE_STILL)) || (extra && (extra->discard_extra&YR_AE_HARVESTING));
    const int motion=checkMotion ? ExtraMovementDiscard(u,r,zeroSpeed) : 0;
    if (motion>0) return motion==1;
    if ((flags&YR_AE_INVOKER_DIE) && e.invoker>0) {
        const auto* node=TargetTracker.Find_Index(e.invoker);
        if (!node || !node->Data || !node->Data->Is_Techno() || static_cast<TechnoClass*>(node->Data)->Strength<=0) return true;
    }
    if ((flags&YR_AE_DRAIN) && u.DrainingMe) return true;
    if ((flags&YR_AE_SELL) && ExtraSellingDiscard(u,r)) return true;
    if ((flags&YR_AE_AMMO) && (r.ammo_min<0 || u.Ammo>=r.ammo_min) && (r.ammo_max<0 || u.Ammo<=r.ammo_max)) return true;
    if ((flags&YR_AE_HEALTH) && u.TClass && u.TClass->MaxStrength>0) {
        const double hp=double(u.Strength)/u.TClass->MaxStrength;
        if ((r.health_min<0 || hp>r.health_min) && (r.health_max<0 || hp<=r.health_max)) return true;
    }
    if (extra && extra->discard_extra && ExtraDiscard(u,e,r,event,preview)) return true;
    if (motion<0 && u.Is_Foot()) {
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
    return r.powered && YR::ECS::EffectInputs::Offline(u);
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
    // Match the public reader's inactive boundary, including the short
    // interval between deployment/death and object deletion. Passengers
    // in limbo are still alive and keep the same lease.
    if (!u.IsActive || u.Strength<=0 || u.DestructionSettled || (Expired(item) && item.delay<0)) {
        out.state=YR_B_ENDED_LAYER;
        return;
    }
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
// One owning Attached per AE layer. Observation leases only hold the
// provider-specific clocks. Stable compaction means a surviving lease moves
// left at most once. The prior 1-based offset and serial make lookup O(1)
// even after a partial source removal or a transfer into an existing stack.
static void Project(TechnoClass& u,State& p,TechnoClass* from) {
    const auto* companion=ObservationCatalog();
    if (!companion || (!companion->enabled() && p.views.empty())) return;
    const auto* k=Policy();
    if (!k) return;
    auto& book=*u.Observations;
    for (auto* slot:p.views) slot->written=0;
    for (auto& e:p.effects) {
        const auto* common=companion->rule(e.id);
        if (!common || !Unified(*common) || !common->name || std::strcmp(common->name,e.id)) {
            e.viewIndex=0;
            continue;
        }
        const int id=k->index(common->name);
        const auto* r=id<0 ? nullptr : RuleAt(*k,unsigned(id));
        if (!r || std::strcmp(r->name,e.id)) { e.viewIndex=0; continue; }
        auto& slot=book.slots.try_emplace(r->name).first->second;
        if (!slot.managed) {
            if (!slot.leases.empty()) continue; // independent legacy slot
            p.views.push_back(&slot);
            slot.managed=true;
            strcpy_s(slot.state.name,r->name);
        }
        auto prior=[&](const Book::Slot& s)->const Book::Lease* {
            if (!e.viewIndex || e.viewIndex>s.leases.size()) return nullptr;
            const auto& l=s.leases[e.viewIndex-1];
            return l.layer==e.serial ? &l : nullptr;
        };
        const auto* old=prior(slot);
        const Book::Slot* donor=nullptr;
        if (!old && from && from->Observations) {
            const auto& slots=from->Observations->slots;
            const auto pos=slots.find(r->name);
            if (pos!=slots.end() && (old=prior(pos->second))) donor=&pos->second;
        }
        Book::Lease view{};
        if (old) view=*old;
        if (!old || donor) {
            view.layer=e.serial;
            view.order=++book.sequence;
            view.clockFirst=view.clockCount=0;
            if (!old) view.next=-1;
            if (donor && !slot.written) {
                slot.state.remaining=donor->state.remaining;
                slot.state.evadeAt=donor->state.evadeAt;
                slot.state.lockedUntil=donor->state.lockedUntil;
                slot.state.unlockAt=donor->state.unlockAt;
            }
        }
        view.start=e.start;
        view.expiry=e.end;
        YR_BLayerInfoV1 info{};
        Inspect(u,e,info);
        view.layers=info.state==YR_B_LIVE_LAYER;
        if (view.layers && view.next<0) {
            view.next=Frame;
            slot.state.remaining=r->attempts;
            slot.state.evadeAt=0;
            slot.refreshed=true;
        }
        if (view.layers && r->struct_size>=offsetof(Def,translucent) && r->convert_owner && u.Is_Foot() && u.House) {
            if (!book.control) {
                book.control=std::make_unique<Book::Control>();
                book.control->original=u.House->Fetch_Heap_ID();
            }
            if (!old || !old->layers) {
                auto* invoker=LayerInvoker(e.invoker,e.sourceHouseId);
                view.beneficiary=!r->to_neutral && invoker ? invoker->House->Fetch_Heap_ID() : -1;
            }
        }
        if (slot.written==slot.leases.size()) slot.leases.push_back(view);
        else slot.leases[slot.written]=view;
        e.viewIndex=++slot.written;
    }
    if (p.views.empty()) return;
    for (auto* slot:p.views) slot->leases.resize(slot->written);
    book.dirty=true;
    Refresh(u,*k);
}
static int Truncate(double value) {
    if (!std::isfinite(value)) return value<0 ? INT_MIN : INT_MAX;
    return int((std::clamp)(value,double(INT_MIN),double(INT_MAX)));
}
#include "attach_visual.inc"
#include "attach_shp.inc"
static bool VisualChanged(const TechnoClass& u,const State& p) noexcept {
    return p.hasAnimation && (p.visualTemporal!=(u.TemporalTargetingMe!=nullptr) ||
        p.visualCloak!=bool(u.Cloak==CLOAKED || u.Cloak==CLOAKING) ||
        p.visualHidden!=bool(u.IsInLimbo || u.IsInTransport || u.Layer==LAYER_UNDERGROUND) ||
        p.visualOwnerId!=(u.House ? u.House->Fetch_ID() : 0));
}
#include "attach_range.inc"
static void Rebuild(TechnoClass& u,State& p,const Catalog& api,uint32_t event=0,bool notify=false,bool preview=false,Changes* incoming=nullptr,HouseClass* damageHouse=nullptr,HouseClass* nextOwner=nullptr) {
    if (p.rebuilding) return;
    if (!nextOwner && !VisualChanged(u,p) && !p.dirty && p.inputs.rules==rulesEpoch && (!p.previewed || preview) &&
        p.due>Frame && !(p.watch&(event|Dynamic|Power))) return;
#ifdef YR_ECS_EFFECT_PROBE
    YR::ECS::EffectsProbe::Rebuilt(p.effects.size());
#endif
    if ((p.due>0 && p.due<=Frame) || (p.inputs.rules && p.inputs.rules!=rulesEpoch))
        p.publishLayers=true;
    p.dirty=true; // Retry if a definition or cache allocation throws.
    struct Rebuilding {
        State* recipient;
        explicit Rebuilding(State& p):recipient(&p) { p.rebuilding=true; }
        void Release() { if (recipient) recipient->rebuilding=false; recipient=nullptr; }
        ~Rebuilding() { Release(); }
    } scope(p);
    p.checkedRange=INT_MIN;
    const bool zeroSpeed=p.factors.speed<=0.;
    if (!preview) {
        VisualBegin(p);
        p.hasAnimation=false;
        p.visualTemporal=u.TemporalTargetingMe!=nullptr;
        p.visualCloak=u.Cloak==CLOAKED || u.Cloak==CLOAKING;
        p.visualHidden=u.IsInLimbo || u.IsInTransport || u.Layer==LAYER_UNDERGROUND;
        p.visualOwnerId=u.House ? u.House->Fetch_ID() : 0;
    }
    p.critEffects.clear();p.rangeEffects.clear();p.armorEffects.clear();
    p.defenseEffects.clear();p.vampireEffects.clear();
    Changes local;
    VisualStarts starts;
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
    const auto* plans=AttachRulesActive() ? Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE) : nullptr;
    const auto* companion=ObservationCatalog();
    // Non-stacking tints are folded into the existing active-lease pass.
    // Only stacking colors need the final per-type count before RGB packing.
    struct StackTint {const YR_AttachTintRuleV1* rule;const int* count;};
    std::vector<StackTint> stacked;
    const auto shade=[&](const YR_AttachTintRuleV1& t,int count) {
        const auto channel=[&](unsigned shift) {
            return unsigned((std::min)(255LL,static_cast<long long>((t.rgb>>shift)&255)*count));
        };
        const unsigned short color=static_cast<unsigned short>(((channel(16)>>3)<<11)|((channel(8)>>2)<<5)|(channel(0)>>3));
        auto add=[&](int index) {
            auto& dst=p.factors.shades[index];
            dst.color|=color;
            dst.delta+=int64_t(t.intensity)*count;
        };
        if (t.visible&1) add(0);
        if (t.visible&2) add(1);
        if (t.visible&4) add(2);
        if (t.visible==15) add(3);
    };
    SHPFold shpFold;
    const bool foldSHP=SHPSupported(u) && !preview;
    p.readCursor=0;
    uint32_t cursor=0;
    const auto evaluate=[&](Instance& e) {
        const auto* r=Definition(api,e.id);
        if (!r) { p.publishLayers=true; if (!preview) EndAttached(e); return true; }
        if (Expired(e)) {
            p.publishLayers=true;
            if (!preview) { changes.Add(e,YR_B_EXPIRE_LAYER); EndAttached(e); }
            if (e.delay<0) return true;
            Schedule(e,e.delay);
        }
        const bool captured=nextOwner && e.channel!=Passenger &&
            DiscardOnOwnerChange(u,nextOwner,*r,Units::restoringPassenger==&u);
        if (!captured && e.start>Frame) { if (!preview) EndAttached(e); p.due=(std::min)(p.due,e.start); return false; }
        // Reuse the committed lease walk. Lookups and previews must not
        // advance a DLL counter, trigger a removal or change a due time.
        if (captured || Discard(u,e,*r,event,damageHouse,preview,zeroSpeed) ||
            (!preview && (r->discard&YR_B_WATCH_LAYER) && LayerDiscard(u,e,event))) {
            p.publishLayers=true;
            if (!preview) { changes.Add(e,YR_B_DISCARD_LAYER); EndAttached(e); }
            if (e.recreate<0) return true;
            Schedule(e,(std::max)(1,e.recreate));
            p.due=(std::min)(p.due,e.start);
            return false;
        }
        if (e.end) p.due=(std::min)(p.due,e.end);
        p.watch|=r->discard|ExtraWatch(*r);
        if (r->powered && !(p.watch&Power)) {
            p.watch|=Power;
            const bool offline=YR::ECS::EffectInputs::Offline(u);
            p.publishLayers|=offline!=p.inputs.offline;
            p.inputs.offline=offline;
        }
        if (!preview) IndexVisual(u,p,e,*r,cursor,!(r->powered && p.inputs.offline));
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
        if (!preview && e.applied && DeathRule(*r) && u.IsActive) {
            if (u.IsInLimbo || u.IsInTransport) pending=true;
            else {
                const YR::Common::Combat::Engine::Identity id(&u);
                if (id.registration) deaths.insert_or_assign(id.id,id.registration);
            }
        }
        auto i=p.active.find(r->name);
        if (i==p.active.end()) i=p.active.try_emplace(r->name,0).first;
        auto& f=p.factors;
        if (!i->second++) {
            ++p.activeTypes;
            if (r->struct_size>=sizeof(YR_AttachTintRuleV1)) {
                const auto& t=*reinterpret_cast<const YR_AttachTintRuleV1*>(r);
                if (t.visible && t.visible<=15) {
                    if (r->cumulative && t.cumulative) stacked.push_back({&t,&i->second});
                    else shade(t,1);
                }
            }
            if (!f.frozen && companion && Unified(*r)) {
                const auto* neutral=companion->rule(r->name);
                if (neutral && Unified(*neutral)) {
                    const auto* k=Policy();
                    const int id=k->index(r->name);
                    if (id>=0) if (const auto* desc=RuleAt(*k,unsigned(id))) f.frozen=desc->freeze!=0;
                }
            }
        }
        f.speed=Scale(f.speed,r->speed);
        f.firepower=Scale(f.firepower,r->firepower);
        if (foldSHP) shpFold.Add(*r);
        const auto* m=Modifiers(*r);
        if (Restricted(*r,m)) p.armorEffects.push_back(cursor);
        else f.armor=Scale(f.armor,r->armor);
        if (m) {
            f.forceDecloak|=m->force_decloak!=0;
            if (m->range_multiplier!=1. || m->range_extra!=0.) p.rangeEffects.push_back(cursor);
        }
        if (const auto* c=CombatRule(*r)) {
            if (CritModifier(*r)) p.critEffects.push_back(cursor);
            if (c->reflect_enabled || c->revenge_weapon) p.defenseEffects.push_back(cursor);
            if (c->vampire_enabled) p.vampireEffects.push_back(cursor);
            f.unkillable|=c->unkillable!=0;
        }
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
        for (auto item:p.effects) { evaluate(item); p.readCursor=++cursor; }
    } else {
        // Only survivors advance the destination cursor. Indices in a preview
        // are instead relative to the untouched, uncompressed source vector.
        std::erase_if(p.effects,[&](Instance& item) {
            const bool remove=evaluate(item);
            ++p.readCursor;
            if (remove) return true;
            ++cursor;
            return false;
        });
        VisualBatch(u,p,api,starts);
    }
    for (const auto& tint:stacked) shade(*tint.rule,*tint.count);
    p.previewed=preview || pending;
    p.inputs.ammo=u.Ammo;
    p.inputs.strength=u.Strength;
    p.inputs.maximum=u.TClass ? u.TClass->MaxStrength : 0;
    p.inputs.rules=rulesEpoch;
    p.dirty=false;
    // No state reference may be retained across triggers or a detonation.
    scope.Release();
    if (!preview) {
        PublishSHP(u,p,shpFold);
        LayerOrder::Commit(u,p);
        changes.Publish(u,p,api);
        if (!changes.shots.empty()) {
            const YR::Common::Combat::Engine::Identity receiver(&u);
            FireExpireShots(u,&p,changes);
            if (!receiver.Matches(&u) || !u.IsActive || u.IsInLimbo || u.Strength<=0 || Find(u)!=&p) return;
        }
        PublishLayers(u,p);
        // No lease, index or group is borrowed here. A nested hit can
        // immediately rebuild the same book and retire the remaining art.
        if (!starts.Flush(u)) return;
    }
    // Raise only after compaction and publication of active names. Each
    // activation can advance a persistent trigger. Actions may destroy the
    // recipient or remove the tag, so never reuse effect references here.
    if (raised && MapEvents::Available()) {
        const YR::Common::Combat::Engine::Identity recipient(&u);
        auto* tag=u.Tag;
        if (!tag) return;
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
    if (!p || u.DestructionSettled) return neutral;
    if (p->rebuilding) return p->factors;
    const auto* api=Api();
    if (!api) return neutral;
    if (p->dirty || p->inputs.rules!=rulesEpoch || p->due<=Frame ||
        (p->watch && p->inputs.Changed(u,p->watch,(p->watch&Power)!=0))) {
        try { Rebuild(const_cast<TechnoClass&>(u),*p,*api,0,false,true); }
        catch (...) { return neutral; }
    }
    return p->factors;
}
static bool Has(const TechnoClass& u,const char* name) noexcept {
    const auto* api=Api();
    auto* p=Find(u);
    const auto* r=api && p ? Definition(*api,name) : nullptr;
    if (!r || u.DestructionSettled) return false;
    Stats(u);
    auto it=p->active.find(r->name);
    return it!=p->active.end() && it->second>0;
}
static bool Apply(TechnoClass& u,const char* name,int duration,TechnoClass* source,uint32_t channel) noexcept {
    auto* api=Api();
    const auto* r=api ? Definition(*api,name) : nullptr;
    if (!r || !u.IsActive || u.Strength<=0 || !u.TClass) return false;
    try {
        auto& p=Need(u);
        const int sourceId=source ? source->Fetch_ID() : 0;
        const int ownerId=source && source->House ? source->House->Fetch_ID() : 0;
        const YR::Common::Combat::Engine::Identity receiver(p.effects.empty() ? nullptr : &u);
        Rebuild(u,p,*api);
        // Expiry can detonate before insertion. Keep only the granting
        // identity and never reuse a removed recipient or book.
        if (!receiver.Matches(&u) || !u.IsActive || u.Strength<=0 || u.DestructionSettled || Find(u)!=&p) return false;
        bool ok=Insert(u,p,*r,duration,sourceId,channel,0,nullptr,nullptr,
            ownerId,sourceId ? YR_B_ORIGIN_TECHNO : 0);
        Rebuild(u,p,*api,0,true);
        return ok;
    } catch (...) { return false; }
}
static bool Remove(TechnoClass& u,const char* name,uint32_t channel,bool spent=false) noexcept {
    auto* api=Api();
    auto* p=Find(u);
    if (!api || !p) return false;
    try {
        Changes changes;
        bool changed=Erase(*p,name,channel,changes,spent);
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
            if (r && Insert(u,p,*r,0,u.Fetch_ID(),Low+i,0)) status=level.repeat ? 1 : 3;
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
        if (auto* r=Definition(api,e.name)) {
            if (kind==YR_B_ORIGIN_WARHEAD && u.IsIronCurtained()) {
                if (r->struct_size<sizeof(YR_AttachTintRuleV1) ||
                    !(reinterpret_cast<const YR_AttachTintRuleV1*>(r)->penetrates&(u.ForceShielded?2u:1u))) continue;
            }
            Insert(u,p,*r,e.duration,invoker,channel,origin,&e,&b,houseId,kind,true);
        }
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
                // Mix OnTypeChanged: re-validate every lease against the new
                // type. Observation thresholds re-evaluate below and stay.
                // Passenger grants survive; others need eligibility plus an
                // allowed transfer or an explicit re-attach on the new type.
                std::erase_if(live.effects,[&](Instance& e){
                    if (e.channel>=Low && e.channel<Innate) return false;
                    const auto* r=Definition(*api,e.id);
                    if (!r) return false;
                    if (!RecipientAllowed(u,*r) || !(e.channel==Passenger ||
                        TransferAllowed(*r,e) || BindingContains(b,e.id))) {
                        EndAttached(e);
                        return true;
                    }
                    return false;
                });
                live.low.clear();
                live.publishLayers=live.dirty=true;
            }
            live.seeded=kind;
            if (b) AddList(u,*api,*b,u.Fetch_ID(),kind,Innate,u.House ? u.House->Fetch_ID() : 0,YR_B_ORIGIN_TECHNO);
        }
        Changes changes;
        Health(u,live,*api,levels,changes);
        Rebuild(u,live,*api,0,notify,false,&changes);
    } catch (...) {}
}
// Only normal ticks may sleep. A transfer, pending activation, changed type,
// threshold crossing or explicit event still goes through the original path.
static bool Sleeping(const TechnoClass& u,const State& p) {
    if (VisualChanged(u,p) || p.dirty || p.previewed || p.due<=Frame || p.inputs.rules!=rulesEpoch ||
        (p.watch&Poll) || !p.seeded || p.seeded!=u.TClass->Fetch_ID()) return false;
    if ((p.watch&Inputs::Conditional) && Inputs::MayDiscard(u,p.watch)) return false;
    if (!p.low.empty() && (p.health!=u.Strength || p.maximum!=u.TClass->MaxStrength)) return false;
    return !p.inputs.Changed(u,p.watch,(p.watch&Power)!=0);
}
static void Update(TechnoClass& u,unsigned event=0,HouseClass* damageHouse=nullptr) noexcept {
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
    if (!event && SHPAnimating(u)) u.Mark(MARK_CHANGE);
    if (cache && !event && Sleeping(u,*p)) return;
    auto* api=Api();
    if (!api) return;
    try {
        if (event==YR_AE_ENTRY) {
            if (std::erase_if(p->effects,[](Instance& e){if (!(e.channel>=Low && e.channel<Innate)) return false; EndAttached(e); return true;}))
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
        Rebuild(u,*p,*api,event,!event,false,&changes,damageHouse);
    } catch (...) {}
}
// Explicit Observation.* keys participate only for opted-in IDs. Their
// regular impact comes after damage discard, just like an AE.AttachTypes
// grant, so this hit cannot consume a newly created damage counter.
static bool Grant(TechnoClass& u,const Def& obs,int source,int duration,int adjust,
                  TechnoClass* attacker=nullptr,const WarheadTypeClass* wh=nullptr,HouseClass* owner=nullptr) {
    const auto* a=Api();
    const auto* r=a ? Definition(*a,obs.name) : nullptr;
    if (!r || !Unified(*r)) return false;
    auto& p=Need(u);
    if (adjust) {
        bool changed=false;
        Changes changes;
        std::erase_if(p.effects,[&](Instance& e) {
            if (std::strcmp(e.id,r->name) || Expired(e)) return false;
            changed=true;
            if (e.end) {
                if (e.end+adjust<=Frame || int64_t(e.duration)+adjust<=0) {
                    changes.Add(e,YR_B_EXPIRE_LAYER);
                    EndAttached(e);
                    return true;
                }
                e.duration=int((std::min)(int64_t(e.duration)+adjust,int64_t(INT_MAX)));
                e.end=e.start+e.duration;
            }
            return false;
        });
        if (changed) {
            p.publishLayers=p.dirty=true;
            Rebuild(u,p,*a,0,false,false,&changes);
            return true;
        }
        if (!duration) duration=r->duration;
        if (duration>0) duration=int(std::clamp<int64_t>(int64_t(duration)+adjust,0,INT_MAX));
        if (!duration) return false;
    }
    const auto channel=source==-1 ? Innate : source ? Passenger : 0u;
    const int invoker=source>0 ? source : source==-1 ? u.Fetch_ID() : attacker ? attacker->Fetch_ID() : 0;
    if (!owner && attacker) owner=attacker->House;
    const bool ok=Insert(u,p,*r,duration,invoker,channel,wh ? wh->Fetch_ID() : invoker,nullptr,nullptr,
        owner ? owner->Fetch_ID() : 0,wh ? YR_B_ORIGIN_WARHEAD : YR_B_ORIGIN_TECHNO);
    if (ok && channel==Passenger) Rebuild(u,p,*a);
    return ok;
}
// Optional cumulative-removal tail. Entry i of the remove list reads
// element min(i, count-1) of each count array, as the original indexes
// its count lists per removal pass.
static const YR_AttachCumulativeRemoveV1* CumulativeRemove(const Binding& b) noexcept {
    if (b.struct_size<sizeof(YR_AttachCumulativeRemoveV1)) return nullptr;
    const auto* t=reinterpret_cast<const YR_AttachCumulativeRemoveV1*>(&b);
    const auto ok=[](const int32_t* p,uint32_t n) {return !n || (p && n<=4096);};
    return ok(t->remove_min,t->remove_min_count) && ok(t->remove_max,t->remove_max_count) ? t : nullptr;
}
static bool Hit(TechnoClass& u,const WarheadTypeClass* wh,TechnoClass*& source,HouseClass* owner) noexcept {
    auto* api=Api();
    if (!api || !wh || !u.IsActive || u.IsInLimbo || u.Strength<=0) return true;
    try {
        // Receipt counters and reflected damage run after an actual hull loss.
        auto* b=Bound(*api,wh->Name(),YR_AE_WARHEAD);
        if (b && wh->EffectsRequireVerses) {
            // Phobos tests the signed multiplier, not the rounded HP change.
            // A non-pierced shield supplies the effective armor. Keep the
            // independent observation binding below even for an immune target.
            const auto* type=u.Techno_Type_Class();
            int armor=type ? type->Armor : -1;
            if (type && Shield::enabled) Shield::TargetArmor(u,*wh,armor);
            if (!type || wh->Versus(ArmorType(armor))==0.) b=nullptr;
        }
        const auto* k=ObservationCatalog();
        const auto* s=k && k->enabled() ? Source(*Policy(),wh->Name(),true) : nullptr;
        if (!b && (!s || !s->attach.ids)) return true;
        // The first effect can start a chain reaction even without an
        // existing book or map tag. Guard actual bindings, not every hit.
        const YR::Common::Combat::Engine::Identity recipient(&u);
        const YR::Common::Combat::Engine::HitSource attacker(source);
        const auto valid=[&] {
            if (!recipient.Matches(&u) || !u.IsActive || u.Strength<=0 || u.DestructionSettled) return false;
            attacker.Refresh(source,u);
            return true;
        };
        if (u.IsIronCurtained()) {
            // A penetrating effect does not grant penetration to adjacent
            // effects, removals, direct damage or the legacy observer.
            if (b && b->add.count) {
                if (!owner && source) owner=source->House;
                AddList(u,*api,*b,source ? source->Fetch_ID() : 0,wh->Fetch_ID(),0,
                    owner ? owner->Fetch_ID() : 0,YR_B_ORIGIN_WARHEAD);
                if (auto* p=Find(u);p && p->dirty) Rebuild(u,*p,*api,0,true);
            }
            return valid();
        }
        bool observed=false;
        if (s && s->attach.ids) {
            const auto* policy=Policy();
            for (uint32_t i=0;i<s->attach.count;++i) {
                const auto* def=RuleAt(*policy,s->attach.ids[i]);
                if (def && k->rule(def->name)) {
                    observed|=Grant(u,*def,0,s->duration,s->adjust,source,wh,owner);
                    if (s->adjust && !valid()) return false;
                }
            }
        }
        if (!b) {
            if (auto* p=Find(u); p && p->dirty && observed) Rebuild(u,*p,*api,0,true);
            return valid();
        }
        Changes changes;
        if (auto* p=Find(u); p && b->remove.items) {
            const auto* cr=CumulativeRemove(*b);
            const auto at=[](const int32_t* v,uint32_t n,uint32_t i) {
                return v && n ? uint32_t((std::max)(0,v[(std::min)(i,n-1)])) : 0u;
            };
            for (uint32_t i=0;i<b->remove.count;++i)
                Erase(*p,b->remove.items[i].name,0,changes,false,api,
                    cr ? at(cr->remove_min,cr->remove_min_count,i) : 0,
                    cr ? at(cr->remove_max,cr->remove_max_count,i) : 0);
        }
        if (!owner && source) owner=source->House;
        AddList(u,*api,*b,source ? source->Fetch_ID() : 0,wh->Fetch_ID(),0,
            owner ? owner->Fetch_ID() : 0,YR_B_ORIGIN_WARHEAD);
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true,false,&changes);
        return valid();
    } catch (...) { return true; }
}
// Optional weapon-condition tail. The original walks the recipient's own
// lease vector per fired shot; each vector is bounded by per-effect limits,
// so this linear scan mirrors the 32-bit implementation's own per-instance
// walk. Unfiltered presence still reads the published active map. A lease's
// powered or discard state is only aggregated by the rebuild, so a filtered
// scan treats every unexpired lease as active.
static const YR_AttachWeaponFilterV1* WeaponFilter(const Binding& b) noexcept {
    if (b.struct_size<sizeof(YR_AttachWeaponFilterV1)) return nullptr;
    const auto* f=reinterpret_cast<const YR_AttachWeaponFilterV1*>(&b);
    const auto ok=[](const int32_t* p,uint32_t n) {return !n || (p && n<=2048);};
    return ok(f->required_min,f->required_min_count) && ok(f->required_max,f->required_max_count) &&
        ok(f->blocked_min,f->blocked_min_count) && ok(f->blocked_max,f->blocked_max_count) &&
        f->required_types<=b.required.count && f->blocked_types<=b.blocked.count ? f : nullptr;
}
struct WeaponEnv {
    const TechnoClass* firer;
    const TechnoClass* subject;
    const std::vector<Instance>* leases;
    int invoker{},warhead{};
    bool source=false,ignoreSame=false,sameOnly=false;
};
// The original prefers a live invoker's owner and falls back to the house
// stored at attach time. Source identity compares the firing invoker and
// the fired warhead against the lease's own origin kind.
static bool LeaseSelected(const WeaponEnv& env,const Instance& e,unsigned houses,bool check) noexcept {
    if (Expired(e)) return false;
    const bool from=env.source && e.invoker==env.invoker &&
        e.origin==env.warhead && e.sourceKind==YR_B_ORIGIN_WARHEAD;
    if (env.ignoreSame && from) return false;
    if (env.sameOnly && !from) return false;
    if (check && env.firer && env.firer->House) {
        auto* holder=e.invoker ? LayerInvoker(e.invoker,0) : nullptr;
        const auto* house=holder && holder->House ? holder->House :
            GrantHouse(e.sourceHouseId);
        if (!house) return false;
        const YRpp::HouseTargetFacts facts{env.firer->House==house,
            house->Class && house->Class->IsMultiplayPassive,env.firer->House->Is_Ally(house)};
        return YRpp::CanTargetHouse(YRpp::AffectedHouse(houses),facts);
    }
    return true;
}
// One original pass over a plain name list or a group expansion. An empty
// pass neither requires nor blocks. Cumulative counts honor the per-entry
// min/max, indexed from the pass start and reusing the last value when
// the array is shorter, exactly like the original's clamp.
static bool PassFound(const WeaponEnv& env,const YR_AttachListV1& list,uint32_t lo,uint32_t hi,
    const int32_t* mins,uint32_t minN,const int32_t* maxs,uint32_t maxN,bool all,
    unsigned houses,bool check) noexcept {
    if (lo>=hi || lo>=list.count || !list.items) return false;
    hi=(std::min)(hi,list.count);
    const auto* api=Api();
    if (!api) return false;
    for (uint32_t i=lo;i<hi;++i) {
        const auto* r=Definition(*api,list.items[i].name);
        bool matched=false;
        if (r && env.subject) {
            const bool filtered=env.ignoreSame || env.sameOnly || check;
            if (r->cumulative) {
                int n=0;
                if (!filtered) {
                    Stats(*env.subject);
                    if (auto* p=Find(*env.subject)) {
                        const auto it=p->active.find(r->name);
                        n=it==p->active.end() ? 0 : it->second;
                    }
                } else if (env.leases) {
                    for (const auto& e:*env.leases)
                        if (!std::strcmp(e.id,r->name) && LeaseSelected(env,e,houses,check)) ++n;
                }
                matched=n>0;
                if (matched && minN) matched=n>=mins[(std::min)(minN-1,i-lo)];
                if (matched && maxN) matched=n<=maxs[(std::min)(maxN-1,i-lo)];
            } else if (!filtered) {
                matched=Has(*env.subject,r->name);
            } else if (env.leases) {
                for (const auto& e:*env.leases)
                    if (!std::strcmp(e.id,r->name) && LeaseSelected(env,e,houses,check)) {matched=true;break;}
            }
        }
        if (matched) {
            if (!all) return true;
        } else if (all) return false;
    }
    return all;
}
static bool EffectsAllow(const TechnoClass* u,AbstractClass* target,const WeaponTypeClass& weapon) noexcept {
    const auto* api=Api();
    auto* b=api ? Bound(*api,weapon.Name(),YR_AE_WEAPON) : nullptr;
    if (!b) return true;
    auto* subject=b->self ? u : target && target->Is_Techno() ? static_cast<const TechnoClass*>(target) : nullptr;
    const auto* f=WeaponFilter(*b);
    if (!f) {
        if (b->required.items) for (uint32_t i=0;i<b->required.count;++i)
            if (!subject || !Has(*subject,b->required.items[i].name)) return false;
        if (subject && b->blocked.items) for (uint32_t i=0;i<b->blocked.count;++i)
            if (Has(*subject,b->blocked.items[i].name)) return false;
        return true;
    }
    // The original allows every shot when no subject remains to check.
    if (!subject) return true;
    try {
        auto* p=Find(*subject);
        if (p) Stats(*subject);
        const auto* wh=weapon.WarheadPtr;
        WeaponEnv env{u,subject,p ? &p->effects : nullptr,
            u ? u->Fetch_ID() : 0,wh ? wh->Fetch_ID() : 0,u && wh,
            f->ignore_same_source && u && wh,f->same_source_only && u && wh};
        const auto rhouses=unsigned(f->required_houses)&15u,bhouses=unsigned(f->blocked_houses)&15u;
        const auto rcheck=u && u->House && rhouses && rhouses!=15u;
        const auto bcheck=u && u->House && bhouses && bhouses!=15u;
        // Original order: disallowed plain, disallowed groups, required
        // plain, required groups. Each pass indexes its own counts.
        if (PassFound(env,b->blocked,0,f->blocked_types,f->blocked_min,f->blocked_min_count,
            f->blocked_max,f->blocked_max_count,f->blocked_any==0,bhouses,bcheck)) return false;
        if (PassFound(env,b->blocked,f->blocked_types,b->blocked.count,f->blocked_min,f->blocked_min_count,
            f->blocked_max,f->blocked_max_count,f->blocked_any==0,bhouses,bcheck)) return false;
        if (!PassFound(env,b->required,0,f->required_types,f->required_min,f->required_min_count,
            f->required_max,f->required_max_count,f->required_any==0,rhouses,rcheck)) return false;
        if (!PassFound(env,b->required,f->required_types,b->required.count,f->required_min,f->required_min_count,
            f->required_max,f->required_max_count,f->required_any==0,rhouses,rcheck)) return false;
        return true;
    } catch (...) { return true; }
}
static bool Allow(const TechnoClass& u,AbstractClass* target,const WeaponTypeClass& weapon) noexcept {
    return !(Find(u) && Stats(u).blocked) && EffectsAllow(&u,target,weapon);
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
            auto n=std::erase_if(p->effects,[&](Instance& e){
                if (e.channel!=Passenger || (e.invoker ? aboard.contains(e.invoker) : !aboard.empty())) return false;
                changes.Add(e,YR_B_REMOVE_LAYER);
                EndAttached(e);
                return true;
            });
            if (n) p->publishLayers=p->dirty=true;
        }
        for (auto [b,id,house]:providers) {
            auto& p=Need(u);
            for (uint32_t i=0;i<b->passenger.count;++i)
                if (auto* r=Definition(*api,b->passenger.items[i].name); r && u.TClass)
                    Insert(u,p,*r,-1,id,Passenger,id,nullptr,nullptr,house,YR_B_ORIGIN_TECHNO);
        }
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true,false,&changes);
    } catch (...) {}
}
// Mix HouseTypeExt AttachEffects.AttachOnOwnerChange: a techno captured by
// a new owner receives that country's grants once, sourced from itself.
// The provider publishes the binding only for an open gate.
static void OwnerChange(TechnoClass& u,HouseClass* next) noexcept {
    auto* api=Api();
    if (!api || !next || !next->Class || !u.IsActive || u.Strength<=0 || !u.House || u.House==next) return;
    try {
        if (auto* current=Find(u); current && !current->effects.empty()) {
            const YR::Common::Combat::Engine::Identity before(&u);
            Rebuild(u,*current,*api,0,true,false,nullptr,nullptr,next);
            if (!before.Matches(&u) || !u.IsActive || u.Strength<=0 || u.DestructionSettled) return;
        }
        auto* b=Bound(*api,next->Class->Name(),YR_AE_HOUSE);
        if (!b || !b->add.count) return;
        AddList(u,*api,*b,u.Fetch_ID(),u.Fetch_ID(),0,next->Fetch_ID(),YR_B_ORIGIN_TECHNO);
        if (auto* p=Find(u);p && p->dirty) Rebuild(u,*p,*api,0,true);
    } catch (...) {}
}
#include "attach_combat.inc"
}
