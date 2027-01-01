// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::Obs. The host owns all instance data. Phobos
// lends definitions for a synchronous call; never store provider pointers.
namespace PAE {
using Catalog=YR_AttachEffectV1;
using Binding=YR_AttachBindingV1;
using RuleData=YR_AttachRuleV1;
using State=Book::Phobos;
using PassengerCheck=State::PassengerCheck;
using Instance=Book::Attached;
constexpr uint32_t Innate=0x20000000u,Passenger=0x30000000u,Low=0x10000000u;
using Inputs=YR::ECS::EffectInputs;
constexpr uint32_t Poll=Inputs::AlwaysPoll|YR_B_WATCH_LAYER|YR_AE_MOVING|YR_AE_STILL|YR_AE_INVOKER_DIE;
constexpr uint32_t Dynamic=Poll|Inputs::Conditional|YR_AE_AMMO|YR_AE_HEALTH;
constexpr uint32_t Power=1u<<24, ObjectClock=1u<<27, Initialize=1u<<28;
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
// The rule and the binding may have different providers. Borrow their
// identities only on this stack, never in an instance or in a save.
struct ResolvedRule {
    const RuleData* rule;
    const Catalog* owner;
};
static ResolvedRule Resolve(const Catalog* a,const char* id) {
    if (!a || !id || !*id) return {};
    const auto valid=[](const RuleData* r) {
        return r && r->struct_size>=sizeof(*r) && r->name && *r->name && strnlen(r->name,64)<64;
    };
    if (const auto* r=a->rule(id); valid(r)) return {r,a};
    if (const auto* k=ObservationCatalog(); k && k!=a && k->enabled())
        if (const auto* r=k->rule(id); valid(r) && Unified(*r)) return {r,k};
    return {};
}
// The same two opt-ins govern both the visible stats and the committed
// observation leases. A name match alone must not upgrade a legacy rule.
static const RuleData* SharedRule(const Catalog* companion,ResolvedRule selected) {
    if (!companion || !selected.rule || !Unified(*selected.rule)) return nullptr;
    if (selected.owner==companion) return selected.rule;
    const auto* other=companion->rule(selected.rule->name);
    return other && Unified(*other) && other->name && !std::strcmp(other->name,selected.rule->name)
        ? other : nullptr;
}
static const RuleData* Definition(const Catalog& a,const char* id) {
    return Resolve(&a,id).rule;
}
static const Binding* Bound(const Catalog& a,const char* id,unsigned kind,const Catalog** owner=nullptr) {
    if (!id) return nullptr;
    const auto* provider=&a;
    auto* b=a.binding(id,kind);
    if (!b || b->struct_size<sizeof(*b)) {
        provider=ObservationCatalog();
        if (!provider || provider==&a || !provider->enabled()) return nullptr;
        b=provider->binding(id,kind);
        if (!b || b->struct_size<sizeof(*b)) return nullptr;
    }
    if (owner) *owner=provider;
    return b;
}
static const YR_AttachPlansV1* Plans(const Catalog* owner) {
    if (owner->struct_size<sizeof(YR_AttachPlansV1)) return nullptr;
    const auto* plans=Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE);
    return plans && &plans->base==owner ? plans : nullptr;
}
static const YR_AttachEditsV1* Sources(const Catalog* provider) {
    if (!provider || provider->struct_size<sizeof(YR_AttachEditsV1)) return nullptr;
    const auto* tail=Policies::Tail<YR_AttachEditsV1>(YR_ATTACH_EFFECT_SERVICE);
    return tail && &tail->base.base.base.base==provider ? tail : nullptr;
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
static State* Find(const TechnoClass& u) { return u.Observations ? u.Observations->ph.get() : nullptr; }
static State& Need(TechnoClass& u) {
    return YRpp::ExtensionSlot(Ensure(u).ph).Ensure();
}
static bool Offline(TechnoClass&,const RuleData&);
#include "attach_modifiers.inc"
#include "attach_crit.inc"
// Protection is an admission check. A change of type only rechecks the recipient.
static bool Eligible(const TechnoClass& u,const RuleData& rule,bool entering) {
    if (entering && u.IsIronCurtained()) {
        if (rule.struct_size<sizeof(YR_AttachTintRuleV1)) return false;
        const auto penetration=reinterpret_cast<const YR_AttachTintRuleV1&>(rule).penetrates;
        if (!(penetration&(u.ForceShielded ? 2u : 1u))) return false;
    }
    return RecipientAllowed(u,rule);
}
static bool TransferAllowed(ResolvedRule selected,bool self,bool converting) {
    int allow=-1;
    if (converting) {
        if (selected.rule->struct_size>=sizeof(YR_AttachConvertRuleV1))
            allow=reinterpret_cast<const YR_AttachConvertRuleV1*>(selected.rule)->transfer_convert;
    }
    if (allow<0 && selected.rule->struct_size>=sizeof(YR_AttachTransferRuleV1))
        allow=reinterpret_cast<const YR_AttachTransferRuleV1*>(selected.rule)->transfer;
    return allow<0 ? !self : allow!=0;
}
// Techno/Body.Update.cpp 1327-1365. Filter existing layers before applying
// the new type. Only non-transferable grants need to look up a new binding.
static bool Retain(const TechnoClass& u,const Catalog& api,const Binding* b,const Instance& e) {
    const auto rule=Resolve(&api,e.id);
    if (!rule.rule || !Eligible(u,*rule.rule,false)) return false;
    if (e.channel==Passenger || TransferAllowed(rule,e.channel==Innate,true)) return true;
    if (b && b->add.items) for (uint32_t i=0;i<b->add.count;++i)
        if (b->add.items[i].name && !_stricmp(e.id,b->add.items[i].name)) return true;
    return false;
}
static void Extend(Instance& e,int duration) {
    e.duration=duration;
    if (e.renewal) e.remaining=duration;
    e.start=(std::max)(e.start,int64_t(Frame));
    e.end=duration<0 ? 0 : e.start+duration;
}
static void Schedule(Instance& e,int delay) {
    if (e.renewal) {
        e.remaining=e.duration;
        e.initialDelay=(std::max)(0,delay);
        e.initialized=!e.initialDelay;
    }
    e.start=int64_t(Frame)+(std::max)(0,delay);
    e.end=e.duration<0 ? 0 : e.start+e.duration;
    e.shots=e.hits=0;
    e.applied=0;
    e.viewIndex=0;
}
static bool Expired(const Instance& e) { return !e.renewal && e.end && e.end<=Frame; }
// Shared layers retain acquisition order, not source order. At a changed
// publication or deadline derive the winning IDs before folding stats,
// including newly eligible riders and grants restored without a roster.
struct PassengerSelection {
    struct Budget : PassengerBudget { int cap{},cutoff=INT_MAX; };
    std::optional<std::map<std::string_view,Budget>> budgets;
    bool ready=false;
    void Collect(const TechnoClass& u,const State& p,const Catalog& api) {
        ready=true;
        if (p.effects.size()<2) return;
        budgets.emplace();
        for (const auto& e:p.effects) {
            if (e.start>Frame || Expired(e) || e.renewal) continue;
            const auto* r=Definition(api,e.id);
            if (!r || r->limit<1 || r->limit==INT_MAX || !Unified(*r)) continue;
            if (r->cumulative && e.channel==Innate) continue;
            auto& budget=(*budgets)[r->name];
            budget.cap=r->limit;
            budget.Add(e.boarding ? (e.invoker ? e.invoker : u.Fetch_ID()) : 0,1,r->limit);
        }
        for (auto& [name,budget]:*budgets) budget.cutoff=budget.Cutoff(budget.cap);
    }
    void Apply(const TechnoClass& u,Instance& e) const {
        bool masked=false;
        if (budgets) {
            const auto it=budgets->find(e.id);
            masked=it!=budgets->end() && (e.invoker ? e.invoker : u.Fetch_ID())>it->second.cutoff;
        }
        if (masked && !e.masked) {
            e.masked=e.applied ? 2 : 1;
            e.applied=0;
        } else if (!masked && e.masked) {
            e.applied=e.masked==2;
            e.masked=0;
        }
    }
};
// No registry walk or event allocation. Publish the recipient after compaction
// and any synchronous successors. A preview may invalidate, never notify.
static void Project(TechnoClass&,State&,TechnoClass*,GiftTransfer*);
static void PublishLayers(TechnoClass& u,State& p,TechnoClass* from=nullptr,GiftTransfer* gift=nullptr) noexcept {
    LayerOrder::Commit(u,p);
    if (!p.publishLayers) return;
    try {
        // Command edits and transfers can directly publish a dirty list.
        // The normal rebuild already selected the riders while folding it.
        if (p.dirty && p.boarding) if (const auto* api=Api()) {
            PassengerSelection selection;
            selection.Collect(u,p,*api);
            for (auto& e:p.effects) if (e.boarding) selection.Apply(u,e);
        }
        Project(u,p,from,gift);
    } catch (...) { p.dirty=true; return; }
    if (!Battle::Enabled(YR_B_LAYER_PUBLISHED)) { p.publishLayers=false; return; }
    if (!u.TClass || !u.IsActive || u.IsInLimbo || u.Strength<=0 || u.DestructionSettled) return;
    auto event=Battle::Native(YR_B_LAYER_PUBLISHED,0,u.House,&u);
    if (!event.actor.registration) return;
    event.type_index=u.TClass->Fetch_Heap_ID();
    event.instance=YR_B_TIMING_FACTS | (u.TClass->IsVoxel ? YR_B_TIMING_VOXEL : 0);
    p.publishLayers=false;
    Battle::Reduce(event,0,0);
}
// Entity.h 107,115-123 and Entity.cpp 1269. A grant scaled down to zero
// loses eligibility immediately but retains its slot and source until AI.
static bool Inactive(const Instance& e) {
    return e.renewal && !e.duration && e.delay<0 && e.channel!=Innate;
}
static bool Waiting(const Instance& e) {
    return e.renewal ? !e.initialized || e.currentDelay || e.refresh : e.masked || e.start>Frame;
}
static bool Occupies(const Instance& e) { return e.delay>=0 || !Expired(e); }
struct Changes;
// A read projects the boundary on a copy. A write records the expiry
// before starting the next cycle of the very same layer.
static bool Advance(Instance&,Changes*);
static void ResetForRecreation(Instance&);
static void FoldCombat(Book::Factors& f,const RuleData& r) {
    f.firepower=Scale(f.firepower,r.firepower);
    if (!Restricted(r,Modifiers(r))) f.armor=Scale(f.armor,r.armor);
}
static void QueueClaim(State& p,Instance& e,uint32_t& index,int source,int house,int aboard=-1) {
    if (!index) {
        // A cabin grant has already validated the roster. Its source may
        // legitimately be in limbo. Other grants still require a live actor.
        auto* actor=aboard<0 ? LayerInvoker(source,house) : nullptr;
        p.claims.push_back(aboard>=0 ? aboard : OwnerIndex(actor ? actor->House : nullptr));
        index=uint32_t(p.claims.size());
    }
    e.claim=index;
}
static bool Insert(TechnoClass& u,State& p,ResolvedRule selected,int duration,int source,uint32_t channel,int origin,
                   const YR_AttachItemV1* item=nullptr,const Binding* behavior=nullptr,
                   int houseId=0,uint32_t sourceKind=0,bool providerList=false,Changes* changes=nullptr,
                   int boardingHouse=-1,const HouseClass* grantHouse=nullptr,bool boarding=false) {
    const auto& r=*selected.rule;
    const auto* policy=Sources(selected.owner);
    if (!Eligible(u,r,true)) return false;
    const int overrideDuration=duration;
    if (!duration) duration=r.duration;
    if (!duration || !r.limit) return false;
    const auto* shared=Unified(r);
    bool conversion=false;
    if (shared) {
        if (const auto* k=ObservationCatalog(); k && k->enabled() && SharedRule(k,selected)) {
            const auto* a=Policy();
            const int n=a->index(r.name);
            const auto* obs=n<0 ? nullptr : RuleAt(*a,unsigned(n));
            if (obs && obs->evasion && !obs->attempts) return false;
            conversion=obs && Converts(*obs);
        }
    }
    Instance* shortest=nullptr;
    Instance* existing=nullptr;
    int64_t remaining=0,pending=0;
    int count=0,sourceCount=0,eligibleCount=0;
    const auto sameSource=[&](const Instance& e) {
        // Origin kind disambiguates native ID spaces. Ownership is historical.
        return e.invoker==source && e.origin==origin && e.sourceKind==sourceKind &&
            (policy || (e.channel==channel && e.sourceHouseId==houseId));
    };
    // Count in the existing shortest-lease pass, never during per-frame queries.
    for (auto& e:p.effects) {
        if (std::strcmp(e.id,r.name) || !Occupies(e)) continue;
        // SharedDamage::AEAttach records a grant per passenger even at cap.
        // Never replace a dynamic layer or let a rider block its insertion.
        if (channel==Passenger && e.channel==Passenger &&
            (e.invoker==source || (!shared && !r.cumulative))) return true;
        if (boarding || (e.boarding && channel!=Passenger)) continue;
        ++count;
        if (!existing) existing=&e;
        const bool same=sameSource(e);
        sourceCount+=same;
        if (shared && e.channel!=channel && (channel>=Low || e.channel>=Low)) continue;
        if (e.channel==Passenger || (r.cumulative && behavior && behavior->same_source && !same)) continue;
        if (!r.cumulative && channel==Passenger) return false;
        ++eligibleCount;
        // Phobos compares signed duration, excluding the wait. The ABI
        // still reports remaining time including the wait to decide().
        const auto consider=[&](const Instance& current) {
            const int64_t wait=current.renewal ? current.initialDelay+int64_t(current.currentDelay) :
                (std::max)(int64_t(0),current.start-Frame);
            const int64_t left=current.renewal ? (current.remaining<0 ? -1 : wait+current.remaining)
                : current.end ? current.end-Frame : -1;
            if (!shortest || (left<0 ? -1 : left-wait)<(remaining<0 ? -1 : remaining-pending)) {
                shortest=&e;
                remaining=left;
                pending=wait;
            }
        };
        if (Expired(e)) {
            auto next=e;
            Advance(next,nullptr);
            consider(next);
        } else consider(e);
    }
    const bool full=r.limit>0 && count>=r.limit;
    bool refreshOnly=false,refreshGroup=false;
    // Mix CreateAndAttach raises 606 on reapplication even when the
    // duration is not replaced. Never replay the original grant or XP.
    auto reapply=[&] {
        if (u.Tag && existing && channel!=Passenger) {
            ++existing->reapply;
            p.dirty=true;
        }
    };
    if (auto* plans=Plans(selected.owner)) {
        const bool match=shortest && sameSource(*shortest);
        int choice=-1;
        if (plans->base.struct_size>=sizeof(YR_AttachDecisionsV1)) {
            auto* decisions=Policies::Tail<YR_AttachDecisionsV1>(YR_ATTACH_EFFECT_SERVICE);
            if (decisions && &decisions->base==plans && decisions->decide) {
                // Command-generated rows are host temporaries, not provider descriptors.
                const bool candidate=shortest && channel!=Passenger;
                // ABI 1 reserves zero for no candidate. A zero-duration slot
                // still occupies the stack until its next AI (even with initial
                // delay), or the refresh tick after a recreation wait. Report
                // that tick only here, after the signed shortest comparison.
                // Nonzero integer grants compare identically against 0 and 1.
                if (candidate && shortest->renewal && !shortest->remaining) {
                    if (shortest->delay<0) pending=0;
                    remaining=pending+1;
                }
                const YR_AttachTimingV1 facts{{sizeof(facts),r.name,providerList ? behavior : nullptr,
                    providerList ? item : nullptr,count,r.limit,duration,sourceCount,
                    candidate ? eligibleCount : 0,candidate && match,
                    candidate ? remaining : 0},candidate ? pending : 0};
                try { choice=decisions->decide(&facts.base); } catch (...) { choice=-1; }
                if (Policies::Tail<YR_AttachPlansV1>(YR_ATTACH_EFFECT_SERVICE)!=plans) return false;
                refreshGroup=choice==3;
            }
        }
        if (unsigned(choice)>3 && plans->insert)
            choice=plans->insert(r.name,count,r.limit,duration,shortest!=nullptr,match);
        refreshOnly=choice==2;
        if (!choice && providerList && existing && channel!=Passenger && u.Tag &&
            (shortest || (full && r.cumulative))) {
            reapply();
            return true;
        }
        if (!choice || ((refreshOnly || refreshGroup) && (!shortest || channel==Passenger))) return false;
    }
    if (full || refreshOnly || refreshGroup) reapply();
    uint32_t claim=0;
    const auto refresh=[&](Instance& e) {
        if (conversion) QueueClaim(p,e,claim,channel==Innate ? 0 : source,houseId,boardingHouse);
        Advance(e,changes);
        // RefreshDuration does not replay an activation, restart an initial
        // wait, reset hit/shot counts or replace a legacy grant's source.
        const int base=e.renewal && !overrideDuration ? e.renewal : duration;
        Extend(e,Lifetime(u,r,base,e,p.factors,false));
        if (const auto* art=AnimationRule(r); art && art->reset_on_reapply) e.resetAnimation=1;
        p.publishLayers=p.dirty=true;
    };
    if (refreshGroup || (!refreshOnly && behavior && r.cumulative && behavior->refresh_all &&
        (full || behavior->refresh_on_attach))) {
        bool refreshed=false;
        for (auto& e:p.effects) {
            if (e.channel==Passenger || std::strcmp(e.id,r.name) || !Occupies(e) ||
                (shared && e.channel!=channel && (channel>=Low || e.channel>=Low)) ||
                (r.cumulative && behavior && behavior->same_source && !sameSource(e))) continue;
            refresh(e);
            refreshed=true;
        }
        if (full || refreshGroup) return refreshed;
    }
    if (full && !shortest) return false;
    const bool reuse=full || refreshOnly;
    if (!reuse && (LayerOrder::Watermark()==UINT64_MAX || (shared && p.effects.size()>=1048576))) return false;
    auto& e=reuse ? *shortest : p.effects.emplace_back();
    if (reuse) {
        refresh(e);
        if (!shared) return true;
    }
    e.invoker=source;
    e.origin=origin;
    e.sourceHouseId=houseId;
    // Houses use their heap slot, not the techno TargetTracker. A captured
    // invoker still takes precedence until it is actually gone.
    int slot=boardingHouse;
    if (houseId && slot<0) {
        if (!grantHouse) {
            const auto* actor=LayerInvoker(source,houseId);
            if (actor) grantHouse=actor->House;
        }
        if (grantHouse && grantHouse->Fetch_ID()==houseId) slot=grantHouse->Fetch_Heap_ID();
    }
    e.sourceSlot=houseId && unsigned(slot)<UINT8_MAX ? uint8_t(slot+1) : 0;
    if (!reuse) {
        strcpy_s(e.id,r.name);
        e.duration=Lifetime(u,r,duration,e,p.factors,true);
        // Only a provider supplying a native Phobos policy opts into its
        // object clock. Older ABI prefixes and shared IDs project by frame.
        e.renewal=policy && !shared ? duration : 0;
        e.delay=item ? item->delay : -1;
        e.recreate=item ? item->recreate : -1;
        const int delay=item && item->initial ? item->initial : shared ? shared->initial : 0;
        Schedule(e,delay);
    }
    e.sourceKind=sourceKind;
    e.channel=channel;
    e.boarding=boarding;
    p.boarding|=boarding;
    // Entity::Attach 1176-1186. A later item on this same list already
    // reads the immediate grant's factors. Publication refolds from neutral.
    if (providerList && !reuse && !Waiting(e) && !Inactive(e) && !Offline(u,r)) {
        if (Restricted(r,Modifiers(r))) p.armorEffects.push_back(uint32_t(p.effects.size()-1));
        FoldCombat(p.factors,r);
    }
    if (conversion && !reuse) QueueClaim(p,e,claim,channel==Innate ? 0 : source,houseId,boardingHouse);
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
static TechnoClass* LayerInvoker(int id,int house,bool allowLimbo) noexcept {
    if (id<=0) return nullptr;
    const auto* node=TargetTracker.Find_Index(id);
    auto* obj=node ? node->Data : nullptr;
    if (!obj || !obj->Is_Techno() || obj->Fetch_ID()!=id) return nullptr;
    auto* from=static_cast<TechnoClass*>(obj);
    return from->House && (!house || house==from->House->Fetch_ID()) && from->IsActive &&
        (allowLimbo || !from->IsInLimbo) && from->Strength>0 && !from->DestructionSettled ? from : nullptr;
}
#include "attach_expiry.inc"
// Observe committed edges, never the projection used by Stats(). Copy just
// changed leases: erase_if can relocate the original rows before dispatch.
struct Changes {
    ExpireShots shots;
    struct Row { YR_BLayerV1 layer; unsigned reason; uint8_t sourceSlot; };
    std::vector<Row> rows;
    void Add(const Instance& item,unsigned reason) noexcept {
        if (!Battle::Enabled(YR_B_LAYER_CHANGE)) return;
        try { rows.push_back({Snapshot(item,0),reason,item.sourceSlot}); } catch (...) {}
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
                    const auto selected=Resolve(&api,name);
                    if (!death && u.IsActive && u.Strength>0 && selected.rule && p.effects.size()<1048576 &&
                        Insert(u,p,selected,reply.dy,layer.invoker_id,0,layer.origin_id,nullptr,nullptr,
                            layer.house_id,layer.source_kind,false,nullptr,int(row.sourceSlot)-1)) c.successor=1;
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
static bool Advance(Instance& e,Changes* changes) {
    if (!Expired(e)) return true;
    if (changes) changes->Add(e,YR_B_EXPIRE_LAYER);
    if (e.delay<0) return false;
    Schedule(e,e.delay);
    return true;
}
static bool Retire(Instance& e,Changes& changes,bool spent=false) {
    changes.Add(e,spent ? YR_B_DISCARD_LAYER : YR_B_REMOVE_LAYER);
    if (e.recreate<0) return true;
    if (e.renewal) ResetForRecreation(e);
    else Schedule(e,spent ? (std::max)(1,e.recreate) : e.recreate);
    return false;
}
static bool Erase(TechnoClass& u,State& p,const char* name,uint32_t channel,Changes& changes,bool spent=false) {
    if (!name || !*name) return false;
    bool changed=false;
    ExpirePass expiry(u,p.effects,changes.shots);
    if (std::erase_if(p.effects,[&](Instance& e){
        if ((!spent && e.channel==Passenger) || (channel && e.channel!=channel) || _stricmp(e.id,name) || !Occupies(e)) return false;
        changed=true;
        expiry.End(e,spent ? YR_B_DISCARD_LAYER : YR_B_REMOVE_LAYER,e.recreate<0,!spent);
        EndAttached(e);
        return Retire(e,changes,spent);
    })) p.LayerRemoved();
    p.dirty|=changed;
    p.publishLayers|=changed;
    return changed;
}
#include "attach_discard.inc"
static bool DamageCounts(TechnoClass& u,const RuleData& r,HouseClass* damageHouse) {
    if (r.struct_size<sizeof(YR_AttachDamageRuleV1)) return true;
    const auto mask=reinterpret_cast<const YR_AttachDamageRuleV1&>(r).damage_house&15u;
    return HouseAllowed(mask,u.House,damageHouse);
}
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
        if (DamageCounts(u,r,damageHouse) && ++e.hits>=r.damage_count) return true;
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
static void ResetForRecreation(Instance& e) {
    e.remaining=0;
    e.currentDelay=e.recreate;
    e.refresh=1;
    e.start=int64_t(Frame)+e.currentDelay;
    e.end=e.renewal<0 ? 0 : e.start+e.renewal;
    e.duration=e.renewal;
    e.applied=0;
}
static void LegacyAI(TechnoClass& u,Instance& e,ResolvedRule selected,Changes& changes,const Book::Factors& prior) {
    const auto& r=*selected.rule;
    const auto refresh=[&] {
        e.start=Frame;
        Extend(e,Lifetime(u,r,e.renewal,e,prior,false));
    };
    if (e.initialDelay>0) {
        --e.initialDelay;
        return;
    }
    // Initial activation is published at the start of Rebuild, before AI.
    if (e.currentDelay>0) {
        if (!e.discard && !Discard(u,e,r,0)) {
            if (!--e.currentDelay) e.refresh=1;
        }
        return;
    }
    if (e.refresh) {
        if (!e.discard && !Discard(u,e,r,0)) {
            refresh();
            e.refresh=0;
        }
        return;
    }
    if (e.remaining>0) --e.remaining;
    if (e.remaining || e.delay<0) return;
    e.currentDelay=e.delay;
    if (e.delay || e.discard || Discard(u,e,r,0)) {
        if (!e.delay) e.refresh=1;
        changes.Add(e,YR_B_EXPIRE_LAYER);
        e.start=int64_t(Frame)+e.delay;
        e.end=e.renewal<0 ? 0 : e.start+e.renewal;
        e.duration=e.renewal;
        e.applied=0;
    } else {
        // Continuous renewal preserves hits, shots and the original grant.
        refresh();
    }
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
static void Inspect(TechnoClass& u,Instance item,YR_BLayerInfoV1& out,const RuleData* r=nullptr) {
    if (!r) r=Resolve(Api(),item.id).rule;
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
    const bool present=u.IsActive && u.Strength>0 && !u.DestructionSettled && Advance(item,nullptr);
    if (!present || Inactive(item)) out.state=YR_B_ENDED_LAYER;
    else if (Waiting(item)) out.state=YR_B_WAIT_LAYER;
    else if (Discard(u,item,*r,0)) {
        if (item.recreate<0) out.state=YR_B_ENDED_LAYER;
        else {
            if (item.renewal) ResetForRecreation(item);
            else Schedule(item,(std::max)(1,item.recreate));
            out.state=YR_B_RESTART_LAYER;
        }
    } else out.state=Offline(u,*r) ? YR_B_OFFLINE_LAYER : YR_B_LIVE_LAYER;
    out.duration=item.duration;
    out.shots=item.shots;
    out.hits=item.hits;
    if (out.state==YR_B_ENDED_LAYER) return;
    out.projected_start=item.start;
    out.projected_end=item.end;
}
static void Rebuild(TechnoClass&,State&,const Catalog&,uint32_t,bool,bool,Changes*,bool,HouseClass*,double*,bool=false);
// A minimum refers to active stacks before any removal. Once admitted,
// remove in insertion order up to the cap, including waiting leases.
struct Removals {
    struct Limit { const RuleData* rule; unsigned minimum,maximum,total=0,used=0,step=0; bool group=false; };
    std::map<std::string_view,Limit> limits;
    const YR_BLayerDropV1* groups=nullptr;
    unsigned next=0,last=0;
    bool countFirst=false,hasGroups=false,groupWeapon=false;
    bool Ordered() const { return last || (hasGroups && (next || groupWeapon) && limits.size()>1); }
    bool Add(const RuleData& r,unsigned minimum,unsigned maximum,bool group=false) {
        countFirst|=minimum!=0 || (group && maximum!=0);
        auto [it,fresh]=limits.try_emplace(r.name,Limit{&r,r.cumulative ? minimum : 0,maximum});
        if (!fresh) return false;
        if (group) {
            hasGroups=it->second.group=true;
            groupWeapon|=ExpiryRule(r,YR_B_REMOVE_LAYER)!=nullptr;
        } else {
            it->second.step=last=next;
            if (ExpiryRule(r,YR_B_REMOVE_LAYER)) ++next;
        }
        return true;
    }
    int Remove(TechnoClass& u,State& p,Changes& changes,unsigned step,bool ordered) {
        auto* position=groups;
        unsigned groupStep=next;
        if (countFirst || (ordered && hasGroups && step==next)) for (const auto& e:p.effects) {
            auto it=limits.find(e.id);
            if (it==limits.end() || !Occupies(e)) continue;
            auto& limit=it->second;
            if (limit.group) {
                if (ordered && step!=next) continue;
                // Absent group members consume no position. Each matching
                // type gets a single cap, including repeated layers.
                limit.minimum=limit.rule->cumulative ? position->minimum : 0;
                limit.maximum=position->maximum;
                ++position;
                limit.group=false;
                if (ordered) {
                    limit.step=last=groupStep;
                    if (ExpiryRule(*limit.rule,YR_B_REMOVE_LAYER)) ++groupStep;
                }
            }
            if (limit.step!=step || limit.total>=limit.minimum) continue;
            YR_BLayerInfoV1 info{};
            Inspect(u,e,info,it->second.rule);
            if (info.state==YR_B_LIVE_LAYER) ++it->second.total;
        }
        int removed=0;
        ExpirePass expiry(u,p.effects,changes.shots);
        if (std::erase_if(p.effects,[&](Instance& e) {
            if (e.channel==Passenger || !Occupies(e)) return false;
            const auto it=limits.find(e.id);
            if (it==limits.end()) return false;
            auto& rule=it->second;
            if (ordered && (rule.group || rule.step!=step)) return false;
            if (rule.total<rule.minimum || (rule.maximum && rule.used>=rule.maximum)) return false;
            ++rule.used;
            ++removed;
            expiry.End(e,YR_B_REMOVE_LAYER,e.recreate<0,true,rule.rule);
            if (Find(u)==&p) EndAttached(e);
            else e.animation=e.resetAnimation=0;
            return Retire(e,changes);
        })) p.LayerRemoved();
        if (removed) p.publishLayers=p.dirty=true;
        return removed;
    }
    int Apply(TechnoClass& u,State& p,Changes& changes) {
        if (limits.empty()) return 0;
        // Mix DetachTypes -> RemoveAllOfType. Combine adjacent types up
        // to a weapon boundary. Only a synchronous shot can change which
        // later types are present, their minimum, or the group roster.
        if (!Ordered()) return Remove(u,p,changes,0,false);
        if (hasGroups) last=next;
        const auto* api=Api();
        const YR::Common::Combat::Engine::EffectRecipient target(&u);
        int removed=0;
        for (unsigned step=0;step<=last;++step) {
            removed+=Remove(u,p,changes,step,true);
            if (step==last || changes.shots.pending.empty()) continue;
            Rebuild(u,p,*api,0,true,false,&changes,false,nullptr,nullptr);
            if (!target.LiveRecipient(&u) || Find(u)!=&p || Api()!=api) return -1;
            changes.rows.clear();
        }
        return removed;
    }
};
static Book::Lease* Linked(Book::Slot& slot,const Instance& e) {
    if (!e.viewIndex || e.viewIndex>slot.leases.size()) return nullptr;
    auto& view=slot.leases[e.viewIndex-1];
    return view.layer==e.serial ? &view : nullptr;
}
// One owning Attached per AE layer. Observation leases only hold the
// provider-specific clocks. Stable compaction means a surviving lease moves
// left at most once. The prior 1-based offset and serial make lookup O(1)
// even after a partial source removal or a transfer into an existing stack.
static void Project(TechnoClass& u,State& p,TechnoClass* from,GiftTransfer* gift) {
    const auto* companion=ObservationCatalog();
    if (!companion) return;
    const auto* api=companion->enabled() ? Api() : nullptr;
    if (!api && p.views.empty()) return;
    const auto* k=Policy();
    if (!k) return;
    auto& book=*u.Observations;
    const auto previous=book.sequence;
    book.sequence+=p.claims.size();
    for (auto* slot:p.views) slot->written=0;
    for (auto& e:p.effects) {
        const auto claim=e.claim;
        e.claim=0;
        // An older primary may own a legacy rule with this same name.
        // Project only what UnifiedEffect and the stat fold recognize.
        const auto selected=Resolve(api,e.id);
        const auto* common=SharedRule(companion,selected);
        if (!common || std::strcmp(common->name,e.id)) {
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
        const auto* old=Linked(slot,e);
        const Book::Slot* donor=nullptr;
        if (!old && from && from->Observations) {
            auto& slots=from->Observations->slots;
            const auto pos=slots.find(r->name);
            if (pos!=slots.end() && (old=Linked(pos->second,e))) donor=&pos->second;
        }
        Book::Lease view{};
        if (old) view=*old;
        if (!old || donor) {
            view.layer=e.serial;
            view.insertion=view.order=++book.sequence;
            if (!old) view.weaponLease=LayerOrder::NextWeaponLease();
            view.clockFirst=view.clockCount=0;
            if (!old) view.next=-1;
            if (donor && !slot.written) {
                // Gift evasion is per unit. Keep an existing recipient's
                // clock, and never replay a transferred activation or XP.
                slot.state.remaining=gift ? r->attempts : donor->state.remaining;
                slot.state.evadeAt=gift ? 0 : donor->state.evadeAt;
                slot.state.lockedUntil=donor->state.lockedUntil;
                slot.state.unlockAt=donor->state.unlockAt;
            }
        }
        view.start=e.start;
        view.expiry=e.end;
        YR_BLayerInfoV1 info{};
        Inspect(u,e,info,selected.rule);
        view.layers=info.state==YR_B_LIVE_LAYER;
        if (view.layers && view.next<0) {
            view.next=Frame;
            slot.state.remaining=r->attempts;
            slot.state.evadeAt=0;
            slot.refreshed=true;
        }
        // Snapshot on application, even when delayed or offline. A later
        // power change must not look up a dead or recaptured attacker.
        if (Converts(*r)) {
            if (claim && claim<=p.claims.size())
                ClaimOwner(u,*r,view,p.claims[claim-1],previous+claim);
            else if (donor) {
                ClaimOwner(u,*r,view,view.beneficiary,view.order);
                if (gift) gift->Inherit(*from,book,view,old->ownerOrder);
            }
            else if (!old) {
                auto* actor=e.channel==Innate ? nullptr : LayerInvoker(e.invoker,e.sourceHouseId);
                ClaimOwner(u,*r,view,OwnerIndex(actor ? actor->House : nullptr),view.order);
            }
        }
        if (slot.written==slot.leases.size()) slot.leases.push_back(view);
        else slot.leases[slot.written]=view;
        e.viewIndex=++slot.written;
    }
    p.claims.clear();
    if (p.views.empty()) return;
    for (auto* slot:p.views) slot->leases.resize(slot->written);
    book.dirty=true;
    Refresh(u,*k);
}
static int Truncate(double value) {
    if (!std::isfinite(value)) return value<0 ? INT_MIN : INT_MAX;
    return int((std::clamp)(value,double(INT_MIN),double(INT_MAX)));
}
// Cargo order is the Mix passenger tie-break. Visit only this recipient on
// roster/type changes or when a non-cumulative P slot actually opens in AI.
static bool PassengerBindings(TechnoClass& u,const Catalog* api,auto&& member,auto&& grant) {
    bool occupied=false;
    auto* rider=u.Cargo.Attached_Object();
    for (int left=u.Cargo.How_Many();left>0 && rider && rider->Is_Foot();
         --left,rider=static_cast<FootClass*>(rider->Next)) {
        if (!rider->IsActive || !rider->TClass || rider->Strength<=0 || rider->DestructionSettled) continue;
        const int id=rider->Fetch_ID();
        if (id<=0) continue;
        occupied=true;
        const auto* type=rider->TClass->Name();
        member(id,type);
        const auto* b=api ? Bound(*api,type,YR_AE_UNIT) : nullptr;
        if (!b || !b->passenger.items) continue;
        for (uint32_t i=0;i<b->passenger.count;++i) {
            const auto selected=Resolve(api,b->passenger.items[i].name);
            if (selected.rule) grant(selected,id,rider->House);
        }
    }
    return occupied;
}
static void AddPassengerGrant(TechnoClass& u,ResolvedRule selected,int id,HouseClass* house) {
    auto& p=Need(u);
    if (Insert(u,p,selected,-1,id,Passenger,id,nullptr,nullptr,
        house ? house->Fetch_ID() : 0,YR_B_ORIGIN_TECHNO,false,nullptr,OwnerIndex(house))) return;
    if (selected.rule->cumulative || Unified(*selected.rule)) return;
    // Only a blocked P grant needs another attempt. Membership and type
    // changes already reconcile the roster, independently of this hint.
    p.passenger=!u.IsIronCurtained() ? PassengerCheck::Occupied :
        u.ForceShielded ? PassengerCheck::Force : PassengerCheck::Iron;
}
// Mix Entity::Attach accumulates list factors before touching the integer timer.
static void ApplyRearm(TechnoClass& u,double factor) {
    if (factor==1.) return;
    // Mix Hooks.Firing: a completed burst owns the full rearm. The host
    // keeps ChargeTurret.Delays independently in the weapon timeline.
    if (u.ChargeTurretDelay>0 && u.BurstIndex==0 &&
        (!u.TClass->IsChargeTurret || Battle::ChargeFrame(u,-1)<0))
        u.ChargeTurretDelay=Truncate(double(u.ChargeTurretDelay)*factor);
    if (int(u.Arm)>0) u.Arm=Truncate(double(int(u.Arm))*factor);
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
static void Rebuild(TechnoClass& u,State& p,const Catalog& api,uint32_t event=0,bool notify=false,bool preview=false,Changes* incoming=nullptr,bool tick=false,HouseClass* damageHouse=nullptr,double* listRof=nullptr,bool initializing) {
    if (p.rebuilding) return;
    // Mix AI initializes before consuming the first duration tick. A one-tick
    // effect can therefore be queried by 606 even though it expires this AI.
    // Split the publication only at an initial-delay boundary. The active
    // state must be committed before Spring can convert or delete the actor.
    if (tick && (p.dirty || (p.watch&Initialize))) {
        bool initialize=false;
        for (auto& e:p.effects) {
            if (e.renewal && !e.initialized && !e.initialDelay) {
                e.initialized=1;
                initialize=true;
            }
        }
        if (initialize) {
            const YR::Common::Combat::Engine::EffectRecipient actor(&u);
            const auto* type=u.TClass;
            const auto* owner=u.House;
            p.dirty=true;
            Rebuild(u,p,api,0,notify,false,nullptr,false,nullptr,nullptr,true);
            if (!actor.LiveRecipient(&u) || Find(u)!=&p || u.TClass!=type ||
                u.House!=owner || p.converted || Api()!=&api) return;
        }
    }
    if (!VisualChanged(u,p) && !p.dirty && p.inputs.rules==rulesEpoch && (!p.previewed || preview) &&
        p.due>Frame && !(p.watch&(event|Dynamic|Power|(tick ? ObjectClock : 0u)))) return;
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
    const auto prior=p.factors;
    const auto armed=p.watch & event;
    p.factors={};
    p.watch=0;
    p.due=INT64_MAX;
    // One recipient's own leases only. Static, unexpired effects cost no
    // per-frame walk. Powered/discard conditions require live actor state.
    p.activeTypes=0;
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
    double rearm=1.;
    uint64_t raised=0;
    for (auto& row:p.active) row.second=0;
    bool pending=false;
    const auto* plans=Plans(&api);
    const auto* companion=ObservationCatalog();
    if (companion && !companion->enabled()) companion=nullptr;
    PassengerSelection selection;
    if (p.boarding && p.publishLayers) selection.Collect(u,p,api);
    bool hasBoarding=false;
    ExpirePass expiry(u,p.effects,changes.shots,&p);
    const auto evaluate=[&](Instance& e) {
        const auto selected=Resolve(&api,e.id);
        const auto* r=selected.rule;
        if (!r) { p.publishLayers=true; if (!preview) EndAttached(e); return true; }
        if (!preview && e.reapply) {
            if (notify || !u.Tag) {
                if (u.Tag) raised+=e.reapply;
                e.reapply=0;
            } else pending=true;
        }
        const bool renewing=e.renewal && e.refresh;
        if (e.renewal) {
            // Body.Update arms each hook only for active grants. Once armed
            // the hook visits all matching instances, including pending ones.
            const unsigned flags=r->discard & armed;
            if ((flags&YR_AE_FIRE) && ++e.shots>=r->fire_count) e.discard=1;
            if (flags&YR_AE_DAMAGE) {
                if (DamageCounts(u,*r,damageHouse) && ++e.hits>=r->damage_count) e.discard=1;
            }
            if ((event&r->discard&YR_AE_ENTRY) && e.channel!=Passenger) {
                p.publishLayers=true;
                // Mix Limbo resets recreatable entries without firing.
                if (e.recreate<0) expiry.End(e,YR_B_DISCARD_LAYER,true,false,r);
                EndAttached(e);
                if (Retire(e,changes,true)) return true;
                e.discard=0;
                p.watch|=ObjectClock;
                return false;
            }
            if (tick) {
                LegacyAI(u,e,selected,changes,prior);
                if (e.delay<0 && !e.remaining) {
                    expiry.End(e,YR_B_EXPIRE_LAYER,true,false,r);
                    EndAttached(e);
                    changes.Add(e,YR_B_EXPIRE_LAYER);
                    p.publishLayers=true;
                    return true;
                }
            }
            if (!e.initialized && !e.initialDelay) p.watch|=Initialize;
            if (e.remaining>=0 || Waiting(e) || e.discard) p.watch|=ObjectClock;
            if (Waiting(e) || Inactive(e)) { if (!preview) EndAttached(e); return false; }
        } else {
            if (Expired(e)) {
                p.publishLayers=true;
                if (!preview && e.delay<0) expiry.End(e,YR_B_EXPIRE_LAYER,true,false,r);
                if (!preview) EndAttached(e);
                if (!Advance(e,preview ? nullptr : &changes)) return true;
            }
            hasBoarding|=e.boarding!=0;
            if (e.start>Frame) { if (!preview) EndAttached(e); p.due=(std::min)(p.due,e.start); return false; }
            if (e.end) p.due=(std::min)(p.due,e.end);
            if (e.boarding) {
                if (selection.ready) selection.Apply(u,e);
                if (e.masked) { if (!preview) EndAttached(e); return false; }
            }
        }
        // On the old P path an impact only records a pending discard.
        // Keep its armor through this impact and the rest of the frame.
        const bool check=!e.renewal || tick || preview;
        if ((check && (((tick || !e.renewal) && e.discard) || Discard(u,e,*r,e.renewal ? 0u : event,damageHouse,preview,zeroSpeed))) ||
            (!preview && (r->discard&YR_B_WATCH_LAYER) && LayerDiscard(u,e,event))) {
            p.publishLayers=true;
            if (preview) p.watch|=r->discard|ExtraWatch(*r);
            if (!preview) {
                if (!(event&YR_AE_ENTRY) || e.recreate<0) expiry.End(e,YR_B_DISCARD_LAYER,e.recreate<0,false,r);
                EndAttached(e);
                changes.Add(e,YR_B_DISCARD_LAYER);
                e.discard=0;
            }
            if (e.recreate<0) return true;
            if (e.renewal) {
                ResetForRecreation(e);
                p.watch|=ObjectClock;
            } else {
                Schedule(e,(std::max)(1,e.recreate));
                p.due=(std::min)(p.due,e.start);
            }
            return false;
        }
        if (r->powered && !(p.watch&Power)) {
            p.watch|=Power;
            const bool offline=YR::ECS::EffectInputs::Offline(u);
            p.publishLayers|=offline!=p.inputs.offline;
            p.inputs.offline=offline;
        }
        if (!preview) IndexVisual(u,p,e,*r,cursor,!(r->powered && p.inputs.offline));
        if (r->powered && p.inputs.offline) return false;
        p.watch|=r->discard|ExtraWatch(*r);
        if (!e.applied && !preview) {
            if (u.Tag && !notify) pending=true;
            else {
                if (!renewing && r->apply_timer && r->rof>0. && r->rof!=1.) {
                    // AttachEffectClass::AI applies a delayed activation independently.
                    if (tick || initializing) ApplyRearm(u,r->rof);
                    else rearm*=r->rof;
                }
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
            if (!f.frozen && SharedRule(companion,selected)) {
                const auto* k=Policy();
                const int id=k->index(r->name);
                if (id>=0) if (const auto* desc=RuleAt(*k,unsigned(id))) f.frozen=desc->freeze!=0;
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
        const double gain=plans && selected.owner==&api && plans->experience ? plans->experience(r->name,f.experience,r->experience) : -1.;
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
        // Store the post-compaction position, not a pointer to a vector element.
        if (std::erase_if(p.effects,[&](Instance& e) {
            const bool remove=evaluate(e);
            ++p.readCursor;
            if (remove) return true;
            ++cursor;
            return false;
        })) p.LayerRemoved();
        if (tick && p.passenger==PassengerCheck::Vacant) {
            // Body.Update 1287-1301 attaches after AI and before successors.
            // Fold just the appended grants. Their first AI is next update.
            p.passenger=PassengerCheck::None;
            const auto priorCount=p.effects.size();
            if (u.Cargo.How_Many() && u.Fetch_RTTI()!=RTTI_BUILDING) {
                std::set<std::string_view> attempted;
                PassengerBindings(u,&api,[](int,const char*){},[&](ResolvedRule selected,int id,HouseClass* house) {
                    const auto& r=*selected.rule;
                    if (!r.cumulative && !Unified(r) && attempted.insert(r.name).second)
                        AddPassengerGrant(u,selected,id,house);
                });
            }
            tick=false;
            for (auto i=priorCount;i<p.effects.size();++i,++cursor,++p.readCursor) evaluate(p.effects[i]);
        }
        VisualBatch(u,p,api,starts);
        p.boarding=hasBoarding;
        if (listRof) *listRof*=rearm;
        else ApplyRearm(u,rearm);
    }
    for (const auto& tint:stacked) shade(*tint.rule,*tint.count);
    p.previewed=preview || pending;
    p.inputs.conditions=Inputs::Conditions(u,p.watch);
    p.inputs.ammo=u.Ammo;
    p.inputs.strength=u.Strength;
    p.inputs.maximum=u.TClass ? u.TClass->MaxStrength : 0;
    p.inputs.rules=rulesEpoch;
    p.dirty=false;
    scope.Release();
    if (!preview) {
        PublishSHP(u,p,shpFold);
        LayerOrder::Commit(u,p);
        changes.Publish(u,p,api);
        PublishLayers(u,p);
        if (!starts.Flush(u)) return;
    }
    // Raise only after compaction and publication of active names. Each
    // activation can advance a persistent trigger. Actions may destroy the
    // recipient or remove the tag, so never reuse effect references here.
    if (raised && MapEvents::Available()) {
        const YR::Common::Combat::Engine::EffectRecipient recipient(&u);
        auto* tag=u.Tag;
        if (!tag || !u.IsActive || u.Strength<=0 || u.DestructionSettled) return;
        do {
            tag->Spring(TEventType(MapEvents::EffectAttached),&u);
        } while (--raised && recipient.LiveRecipient(&u) && u.Tag==tag);
        if (!changes.shots.pending.empty() && !recipient.LiveRecipient(&u)) return;
    }
    if (!preview) changes.shots.Fire(u);
}
static bool Preview(const TechnoClass& u,State& p,const Catalog& api) noexcept {
    if (p.rebuilding) return true;
    // Only invoker liveness depends on another actor per layer.
    if (p.dirty || p.inputs.rules!=rulesEpoch || p.due<=Frame || (p.watch&YR_AE_INVOKER_DIE) ||
        (p.watch && p.inputs.Changed(u,p.watch,(p.watch&Power)!=0))) {
        try { Rebuild(const_cast<TechnoClass&>(u),p,api,0,false,true); }
        catch (...) { return false; }
    }
    return true;
}
static const Book::Factors& Stats(const TechnoClass& u) noexcept {
    static const Book::Factors neutral;
    auto* p=Find(u);
    const auto* api=p && !u.DestructionSettled ? Api() : nullptr;
    return api && Preview(u,*p,*api) ? p->factors : neutral;
}
static bool Has(const TechnoClass& u,const char* name) noexcept {
    const auto* api=Api();
    auto* p=Find(u);
    const auto* r=api && p ? Definition(*api,name) : nullptr;
    if (!r || u.DestructionSettled || !Preview(u,*p,*api)) return false;
    auto it=p->active.find(r->name);
    return it!=p->active.end() && it->second>0;
}
static bool Apply(TechnoClass& u,const char* name,int duration,TechnoClass* source,uint32_t channel) noexcept {
    auto* api=Api();
    const auto selected=Resolve(api,name);
    const auto* r=selected.rule;
    if (!r || !u.IsActive || u.Strength<=0) return false;
    try {
        auto& p=Need(u);
        const YR::Common::Combat::Engine::EffectRecipient recipient(&u),actor(source);
        Rebuild(u,p,*api);
        if (!recipient.LiveRecipient(&u) || Find(u)!=&p || Api()!=api || !actor.Matches(source)) return false;
        // The original invoker house also belongs to a successor, even if
        // this layer has no response of its own.
        bool ok=Insert(u,p,selected,duration,source ? source->Fetch_ID() : 0,channel,0,nullptr,nullptr,
            source && source->House ? source->House->Fetch_ID() : 0,
            source ? YR_B_ORIGIN_TECHNO : 0,false,nullptr,-1,source ? source->House : nullptr);
        Rebuild(u,p,*api,0,true);
        return ok;
    } catch (...) { return false; }
}
static bool Remove(TechnoClass& u,const char* name,uint32_t channel,bool spent=false,bool missingOK=false) noexcept {
    auto* api=Api();
    if (!api || !name || !*name) return false;
    auto* p=Find(u);
    if (!p) return missingOK;
    try {
        Changes changes;
        bool changed=Erase(u,*p,name,channel,changes,spent);
        if (changed) Rebuild(u,*p,*api,0,false,false,&changes);
        return changed || missingOK;
    } catch (...) { return false; }
}
static const YR_ObservationLevelsV1* LevelRanges(const YR_ObservationSourceV1* s) {
    if (!s || s->struct_size<sizeof(YR_ObservationLevelsV1)) return nullptr;
    auto* ranges=reinterpret_cast<const YR_ObservationLevelsV1*>(s);
    return ranges->ends && ranges->level_count && ranges->level_count<=65535 ? ranges : nullptr;
}
static uint32_t LevelCount(const YR_ObservationSourceV1* s) {
    if (auto* ranges=LevelRanges(s)) return ranges->level_count;
    return s ? s->low_count : 0;
}
static const YR_ObservationSourceV1* Levels(const TechnoClass& u) {
    auto* k=Policy();
    if (!k || !u.TClass) return nullptr;
    const auto* s=Source(*k,u.TClass->Name(),false);
    return s && s->struct_size>=sizeof(*s) && (!s->low_count || s->low) && s->low_count<=65535 && LevelCount(s) ? s : nullptr;
}
static void Health(TechnoClass& u,State& p,const Catalog& api,const YR_ObservationSourceV1* s,Changes& changes) {
    if (!u.TClass || u.TClass->MaxStrength<=0 || u.Strength<=0 || u.IsInLimbo) return;
    p.health=u.Strength;
    p.maximum=u.TClass->MaxStrength;
    if (!s) return;
    const auto* decisions=Decisions();
    const auto* ranges=LevelRanges(s);
    p.low.resize(LevelCount(s));
    // Only on health changes. A missing Phobos definition never consumes a
    // one-shot level. Recovery removes the channel for this threshold alone.
    for (uint32_t i=0,first=0,last=0;i<p.low.size();++i,first=last) {
        last=ranges ? ranges->ends[i] : i+1;
        if (last<first || last>s->low_count) return;
        if (first==last) continue;
        const auto& level=s->low[first];
        auto& status=p.low[i];
        const int choice=decisions && decisions->below ? decisions->below(&level,u.Strength,p.maximum,status) : -1;
        const bool below=unsigned(choice)<=1 ? choice!=0 : int64_t(u.Strength)*100<int64_t(p.maximum)*level.threshold;
        if (below && !status) {
            bool attached=false;
            for (uint32_t j=first;j<last;++j) {
                const auto selected=Resolve(&api,s->low[j].effect);
                if (selected.rule && Insert(u,p,selected,0,u.Fetch_ID(),Low+i,0)) attached=true;
            }
            if (attached) status=level.repeat ? 1 : 3;
        } else if (!below && (status&1) && level.remove_on_recover) {
            for (uint32_t j=first;j<last;++j) Erase(u,p,s->low[j].effect,Low+i,changes);
            status&=2;
        }
    }
}
static int AddList(TechnoClass& u,const Catalog& api,const Binding& b,const Catalog* binder,Changes& changes,
                   int invoker,int origin,uint32_t channel,const HouseClass* owner,uint32_t kind,
                   bool notify=true,TechnoClass* sender=nullptr,bool beforeRemoval=false) {
    if (!b.add.items || !b.add.count) return 0;
    auto& p=Need(u);
    int applied=0;
    double listRof=1.;
    const auto publish=[&]() {
        using YR::Common::Combat::Engine::EffectRecipient;
        const EffectRecipient target(&u),actor(sender);
        const auto* type=u.TClass;
        const auto* from=sender ? sender->TClass : nullptr;
        Rebuild(u,p,api,0,true,false,&changes,false,nullptr,&listRof);
        if (!target.LiveRecipient(&u) || Find(u)!=&p || u.TClass!=type || p.converted || Api()!=&api ||
            (sender && (!actor.LiveRecipient(sender) || sender->TClass!=from))) return false;
        changes.rows.clear();
        return true;
    };
    for (uint32_t i=0;i<b.add.count;++i) {
        const auto& e=b.add.items[i];
        const auto selected=Resolve(&api,e.name);
        if (!selected.rule || !Insert(u,p,selected,e.duration,invoker,channel,origin,&e,&b,
            owner ? owner->Fetch_ID() : 0,kind,selected.owner==binder,&changes,-1,owner)) continue;
        ++applied;
        // CreateAndAttach raises 606 before the next entry, including on refresh.
        if (notify && u.Tag && !publish()) return -1;
    }
    // Mix Attach completes the list's rearm before Detach, even when the
    // same weapon, infiltration or warhead immediately removes a grant.
    if (beforeRemoval && applied && p.dirty && !publish()) return -1;
    ApplyRearm(u,listRof);
    return applied;
}
static void Seed(TechnoClass& u,bool notify=true,bool tick=false) noexcept {
    auto* api=Api();
    if (!api || !u.TClass) return;
    try {
        const Catalog* binder=nullptr;
        const auto* b=Bound(*api,u.TClass->Name(),YR_AE_UNIT,&binder);
        auto* levels=Levels(u);
        auto* p=Find(u);
        if (!levels && !(b && b->add.count) && !p) return;
        auto& live=Need(u);
        Changes changes;
        ExpireShots converted;
        const int kind=u.TClass->Fetch_ID();
        if (live.converted || live.seeded!=kind || !live.seeded) {
            if (live.converted || live.seeded) {
                live.converted=false;
                // LowHP returns without resizing the lock arrays for unconfigured types.
                const bool resize=levels && live.low.size()!=LevelCount(levels);
                ExpirePass expiry(u,live.effects,converted);
                if (std::erase_if(live.effects,[&](Instance& e){
                    if (!(resize && e.channel>=Low && e.channel<Innate) && Retain(u,*api,b,e)) return false;
                    expiry.End(e,YR_B_EXPIRE_LAYER);
                    EndAttached(e);
                    changes.Add(e,YR_B_EXPIRE_LAYER);
                    return true;
                })) live.LayerRemoved();
                if (resize) live.low.clear();
                live.publishLayers=live.dirty=true;
            }
            live.seeded=kind;
            if (b && AddList(u,*api,*b,binder,changes,u.Fetch_ID(),u.Fetch_ID(),Innate,u.House,YR_B_ORIGIN_TECHNO,notify)<0) return;
        }
        Health(u,live,*api,levels,changes);
        // Mix UpdateAttachedEffectsOnTypeChange fires after the entire new
        // native list, including every synchronously dispatched 606.
        const YR::Common::Combat::Engine::EffectRecipient receiver(converted.pending.empty() ? nullptr : &u);
        Rebuild(u,live,*api,0,notify,false,&changes,tick);
        if (!converted.pending.empty() && receiver.LiveRecipient(&u)) converted.Fire(u);
    } catch (...) {}
}
// Only normal ticks may sleep. A transfer, pending activation, changed type,
// threshold crossing or explicit event still goes through the original path.
static bool Sleeping(const TechnoClass& u,const State& p) {
    if (VisualChanged(u,p) || p.dirty || p.converted || p.previewed || p.due<=Frame || p.inputs.rules!=rulesEpoch ||
        (p.watch&(Poll|ObjectClock|Initialize)) || !p.seeded || p.seeded!=u.TClass->Fetch_ID()) return false;
    if ((p.watch&Inputs::Conditional) && Inputs::MayDiscard(u,p.watch)) return false;
    if (!p.low.empty() && (p.health!=u.Strength || p.maximum!=u.TClass->MaxStrength)) return false;
    return !p.inputs.Changed(u,p.watch,(p.watch&Power)!=0);
}
static void Update(TechnoClass& u,unsigned event=0,bool ai=true,HouseClass* damageHouse=nullptr) noexcept {
    const bool tick=ai && !event;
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
    if (!event && (u.IsImmobilized || u.IsInLimbo)) return;
    if (tick && p->passenger!=PassengerCheck::None) {
        // Protection can end naturally or be replaced before its deadline.
        // Only a deferred grant checks this boundary. Never rescan a stable
        // roster or attach during a removal callback or a read-only preview.
        if ((p->passenger==PassengerCheck::Iron || p->passenger==PassengerCheck::Force) &&
            (!u.IsIronCurtained() || bool(u.ForceShielded)!=(p->passenger==PassengerCheck::Force)))
            p->passenger=PassengerCheck::Vacant;
        if (p->passenger==PassengerCheck::Vacant) p->dirty=true;
    }
    if (!event && cache && Sleeping(u,*p)) return;
    auto* api=Api();
    if (!api) return;
    try {
        if (event==YR_AE_ENTRY) {
            if (std::erase_if(p->effects,[](Instance& e) {
                if (e.channel<Low || e.channel>=Innate) return false;
                EndAttached(e);
                return true;
            })) {
                p->LayerRemoved();
                p->publishLayers=true;
            }
            p->low.clear();
            p->health=-1;
            p->dirty=true;
        } else if (p->converted || !p->seeded || p->seeded!=u.TClass->Fetch_ID()) {
            const YR::Common::Combat::Engine::EffectRecipient receiver(event ? &u : nullptr);
            Seed(u,!event,tick);
            if (!event || !receiver.LiveRecipient(&u) || Find(u)!=p || Api()!=api) return;
        }
        Changes changes;
        // Active flags are derived and absent after load or a staged edit.
        // Project them before consuming a hook that depends on an armed gate.
        if ((event&(YR_AE_FIRE|YR_AE_DAMAGE)) && p->dirty && !Preview(u,*p,*api)) return;
        if (event!=YR_AE_ENTRY && !p->low.empty() && (p->health!=u.Strength || p->maximum!=u.TClass->MaxStrength))
            Health(u,*p,*api,Levels(u),changes);
        Rebuild(u,*p,*api,event,!event,false,&changes,tick,damageHouse);
    } catch (...) {}
}
// Explicit Observation.* keys participate only for opted-in IDs. Their
// regular impact comes after damage discard, just like an AE.AttachTypes
// grant, so this hit cannot consume a newly created damage counter.
static bool Grant(TechnoClass& u,const Def& obs,int source,int duration,int adjust,
                  TechnoClass* attacker=nullptr,const WarheadTypeClass* wh=nullptr,HouseClass* owner=nullptr,
                  bool publishPassenger=true) {
    const auto* a=Api();
    const auto selected=Resolve(a,obs.name);
    const auto* r=selected.rule;
    if (!r || !Unified(*r)) return false;
    auto& p=Need(u);
    if (adjust) {
        bool changed=false;
        Changes changes;
        ExpirePass expiry(u,p.effects,changes.shots);
        uint32_t claim=0;
        std::erase_if(p.effects,[&](Instance& e) {
            if (std::strcmp(e.id,r->name) || !Occupies(e)) return false;
            Advance(e,&changes);
            changed=true;
            if (e.end) {
                if (e.end+adjust<=Frame || int64_t(e.duration)+adjust<=0) {
                    expiry.End(e,YR_B_EXPIRE_LAYER,true,false,r);
                    EndAttached(e);
                    changes.Add(e,YR_B_EXPIRE_LAYER);
                    return true;
                }
                e.duration=int((std::min)(int64_t(e.duration)+adjust,int64_t(INT_MAX)));
                e.end=e.start+e.duration;
            }
            // Duration adjustment changes the winning house, not the
            // ownership of the original layer or any of its clocks.
            if (wh && Converts(obs)) QueueClaim(p,e,claim,attacker ? attacker->Fetch_ID() : 0,0);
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
    if (channel==Passenger) {
        // Only legacy Passenger(s).GrantKEffects reaches Grant. Its
        // membership survives expiry, evasion exhaustion and capped grants.
        // Passenger.AE.AttachTypes still goes straight through Insert.
        auto& slot=u.Observations->slots.try_emplace(r->name).first->second;
        if (!*slot.state.name) strcpy_s(slot.state.name,r->name);
        if (!slot.boarding) slot.boarding=std::make_unique<std::vector<int32_t>>();
        auto& ids=*slot.boarding;
        const auto it=std::lower_bound(ids.begin(),ids.end(),source);
        if (it!=ids.end() && *it==source) return false;
        ids.insert(it,source);
    }
    const int invoker=source>0 ? source : source==-1 ? u.Fetch_ID() : attacker ? attacker->Fetch_ID() : 0;
    if (!owner && attacker) owner=attacker->House;
    const bool ok=Insert(u,p,selected,duration,invoker,channel,wh ? wh->Fetch_ID() : invoker,nullptr,nullptr,
        owner ? owner->Fetch_ID() : 0,wh ? YR_B_ORIGIN_WARHEAD : YR_B_ORIGIN_TECHNO,false,nullptr,
        channel==Passenger ? OwnerIndex(owner) : -1,owner,channel==Passenger);
    if (ok && channel==Passenger && publishPassenger) Rebuild(u,p,*a);
    return ok;
}
static const YR_AttachCumulativeRemoveV1* CumulativeRemove(const Binding& b) noexcept {
    if (b.struct_size<sizeof(YR_AttachCumulativeRemoveV1)) return nullptr;
    const auto* t=reinterpret_cast<const YR_AttachCumulativeRemoveV1*>(&b);
    const auto ok=[](const int32_t* p,uint32_t n) {return !n || (p && n<=4096);};
    return ok(t->remove_min,t->remove_min_count) && ok(t->remove_max,t->remove_max_count) ? t : nullptr;
}
static bool Hit(TechnoClass& u,const WarheadTypeClass* wh,TechnoClass*& source,HouseClass* owner) noexcept {
    if (echo) return true;
    auto* api=Api();
    if (!api || !wh || !u.IsActive || u.IsInLimbo || u.Strength<=0) return true;
    try {
        // Receipt counters and reflected damage run after an actual hull loss.
        const Catalog* binder=nullptr;
        auto* b=Bound(*api,wh->Name(),YR_AE_WARHEAD,&binder);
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
        if (!owner && source) owner=source->House;
        Changes changes;
        const auto attach=[&]() {
            return AddList(u,*api,*b,binder,changes,source ? source->Fetch_ID() : 0,
                wh->Fetch_ID(),0,owner,YR_B_ORIGIN_WARHEAD,true,source,b->remove.count!=0)>=0;
        };
        if (u.IsIronCurtained()) {
            // A penetrating effect does not grant penetration to adjacent
            // effects, removals, direct damage or the legacy observer.
            if (b && b->add.count) {
                if (!attach()) return valid();
                if (auto* p=Find(u);p && p->dirty) Rebuild(u,*p,*api,0,true,false,&changes);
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
        // Mix WarheadType::ApplyAttachEffect combines additions before ordered removals.
        if (!attach()) return valid();
        if (auto* p=Find(u); p && b->remove.items && b->remove.count) {
            const auto* cr=CumulativeRemove(*b);
            const auto* tail=cr && b->struct_size>=sizeof(YR_AttachRemovalOrderV1)
                ? reinterpret_cast<const YR_AttachRemovalOrderV1*>(b) : nullptr;
            const auto named=tail && tail->named_count<=b->remove.count ? tail->named_count : b->remove.count;
            const auto at=[](const int32_t* v,uint32_t n,uint32_t i) {
                return v && n ? uint32_t((std::max)(0,v[(std::min)(i,n-1)])) : 0u;
            };
            Removals drops;
            std::vector<YR_BLayerDropV1> groups;
            for (uint32_t i=0;i<b->remove.count;++i) {
                const auto* r=Definition(*api,b->remove.items[i].name);
                const auto low=cr ? at(cr->remove_min,cr->remove_min_count,i) : 0u;
                const auto high=cr ? at(cr->remove_max,cr->remove_max_count,i) : 0u;
                if (i>=named) groups.push_back({b->remove.items[i].name,low,high});
                if (r) drops.Add(*r,low,high,i>=named);
            }
            drops.groups=groups.data();
            if (drops.Apply(u,*p,changes)<0) return valid();
        }
        if (auto* p=Find(u)) Rebuild(u,*p,*api,0,true,false,&changes);
        return valid();
    } catch (...) { return true; }
}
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
    if (Waiting(e) || Inactive(e) || Expired(e)) return false;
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
// Skip omitted lists at the caller. For a specified group with no members,
// HasAttachedEffects returns requireAll. Cumulative counts honor the per-entry
// min/max, indexed from the pass start and reusing the last value when
// the array is shorter, exactly like the original's clamp.
static bool PassFound(const WeaponEnv& env,const YR_AttachListV1& list,uint32_t lo,uint32_t hi,
    const int32_t* mins,uint32_t minN,const int32_t* maxs,uint32_t maxN,bool all,
    unsigned houses,bool check) noexcept {
    if (lo>=hi) return all;
    if (lo>=list.count || !list.items) return false;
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
        const auto* groups=b->struct_size>=sizeof(YR_AttachWeaponGroupsV1)
            ? reinterpret_cast<const YR_AttachWeaponGroupsV1*>(b) : nullptr;
        const bool blockedGroups=b->blocked.count>f->blocked_types || (groups && groups->blocked_groups);
        const bool requiredGroups=b->required.count>f->required_types || (groups && groups->required_groups);
        // Original order: disallowed plain, disallowed groups, required
        // plain, required groups. Each pass indexes its own counts.
        if (f->blocked_types && PassFound(env,b->blocked,0,f->blocked_types,f->blocked_min,f->blocked_min_count,
            f->blocked_max,f->blocked_max_count,f->blocked_any==0,bhouses,bcheck)) return false;
        if (blockedGroups && PassFound(env,b->blocked,f->blocked_types,b->blocked.count,f->blocked_min,f->blocked_min_count,
            f->blocked_max,f->blocked_max_count,f->blocked_any==0,bhouses,bcheck)) return false;
        if (f->required_types && !PassFound(env,b->required,0,f->required_types,f->required_min,f->required_min_count,
            f->required_max,f->required_max_count,f->required_any==0,rhouses,rcheck)) return false;
        if (requiredGroups && !PassFound(env,b->required,f->required_types,b->required.count,f->required_min,f->required_min_count,
            f->required_max,f->required_max_count,f->required_any==0,rhouses,rcheck)) return false;
        return true;
    } catch (...) { return true; }
}
static bool Allow(const TechnoClass& u,AbstractClass* target,const WeaponTypeClass& weapon) noexcept {
    return !(Find(u) && Stats(u).blocked) && EffectsAllow(&u,target,weapon);
}
static void Passengers(TechnoClass& u,bool notify) noexcept {
    const auto* api=Api();
    const auto* policy=Policy();
    const bool legacy=policy && policy->has_passengers && policy->has_passengers();
    if ((!api && !legacy) || !u.IsActive || !u.TClass) return;
    try {
        // Mix Body.Update keeps cargo order. SharedDamage orders the *new*
        // grants by (source ID, rule index). Both paths share one manifest
        // walk, including team transfers and a deferred in-place conversion.
        using Key=std::pair<std::string_view,int>;
        struct GrantSource {
            ResolvedRule selected;
            int id;
            HouseClass* house;
            bool retained=false;
        };
        std::vector<GrantSource> providers;
        std::map<Key,size_t> configured;
        std::map<std::string_view,size_t> first;
        std::set<std::pair<int,uint32_t>> pending;
        const auto collect=[&](int id,const YR_ObservationListV1& list) {
            if (list.ids) for (uint32_t i=0;i<list.count;++i) pending.emplace(id,list.ids[i]);
        };
        const int carrier=u.Fetch_ID();
        const bool occupied=PassengerBindings(u,api,[&](int id,const char* type) {
            if (legacy) if (const auto* s=Source(*policy,type,false)) collect(id,s->passenger);
        },[&](ResolvedRule selected,int id,HouseClass* house) {
            const auto* r=selected.rule;
            if (!configured.try_emplace(Key{r->name,id},providers.size()).second) return;
            if (!r->cumulative) first.try_emplace(r->name,providers.size());
            providers.push_back({selected,id,house});
        });
        if (occupied && legacy) if (const auto* s=Source(*policy,u.TClass->Name(),false)) collect(carrier,s->cabin);

        // Short and long passenger keys take precedence when the old K list
        // names the same shared grant. Legacy K-only IDs remain independent.
        const auto desired=[&](std::string_view name,int source) {
            if (!legacy || pending.empty()) return false;
            const int index=policy->index(name.data());
            return index>=0 && pending.contains({PassengerID(source,u),uint32_t(index)});
        };
        if (auto* book=u.Observations; book && legacy) {
            for (auto& [name,slot]:book->slots) {
                if (slot.boarding) {
                    std::erase_if(*slot.boarding,[&](int id) {
                        // Switching spelling is not a new grant, even after
                        // the last timed layer expired or was spent.
                        if (const auto it=configured.find({name,id});it!=configured.end()) {
                            providers[it->second].retained=true;
                            return false;
                        }
                        return !desired(name,id);
                    });
                    if (slot.boarding->empty()) slot.boarding.reset();
                } else if (!slot.managed && std::erase_if(slot.leases,[&](const auto& l) {
                    if (l.source!=-2 && l.source<=0) return false;
                    const int index=policy->index(name.c_str());
                    return index<0 || !pending.erase({PassengerID(l.source,u),uint32_t(index)});
                })) book->dirty=true;
            }
        }
        Changes changes;
        if (auto* p=Find(u); p && api) {
            p->passenger=PassengerCheck::None;
            ExpirePass expiry(u,p->effects,changes.shots);
            const bool removed=std::erase_if(p->effects,[&](Instance& e) {
                if (e.channel!=Passenger) return false;
                const int source=e.invoker ? e.invoker : -2;
                if (const auto it=configured.find({e.id,source});it!=configured.end()) {
                    providers[it->second].retained=true;
                    if (const auto one=first.find(e.id);one!=first.end()) providers[one->second].retained=true;
                    return false;
                }
                if (desired(e.id,source) && UnifiedEffect(e.id)) return false;
                // Entity::SetPassengerInvoker. A non-cumulative P lease
                // survives on the first remaining grant in cargo order.
                if (const auto it=first.find(e.id);!e.boarding && it!=first.end()) {
                    auto& next=providers[it->second];
                    next.retained=true;
                    e.invoker=e.origin=next.id;
                    e.sourceHouseId=next.house ? next.house->Fetch_ID() : 0;
                    const auto slot=OwnerIndex(next.house);
                    e.sourceSlot=unsigned(slot)<UINT8_MAX ? uint8_t(slot+1) : 0;
                    p->dirty=p->publishLayers=true;
                    return false;
                }
                expiry.End(e,YR_B_REMOVE_LAYER);
                EndAttached(e);
                changes.Add(e,YR_B_REMOVE_LAYER);
                return true;
            });
            if (removed) { p->LayerRemoved(); p->dirty=p->publishLayers=true; }
        }
        for (const auto& g:providers) {
            if (g.retained) continue;
            const auto* rule=g.selected.rule;
            if (!rule->cumulative && providers[first.at(rule->name)].id!=g.id) continue;
            AddPassengerGrant(u,g.selected,g.id,g.house);
        }
        for (const auto& [id,index]:pending) if (const auto* rule=RuleAt(*policy,index)) {
            const int source=id==carrier ? -2 : id;
            if (configured.contains({rule->name,source}) && UnifiedEffect(rule->name)) continue;
            Attach(u,*rule,source,0,0,u.House,false);
        }
        // A single publication after removals and grants prevents a masked
        // source from transiently firing clocks while the list is changing.
        const YR::Common::Combat::Engine::Identity recipient(u.Tag || !changes.shots.pending.empty() ? &u : nullptr);
        if (api) if (auto* p=Find(u)) Rebuild(u,*p,*api,0,notify,false,&changes);
        if (legacy && recipient.Matches(&u) && u.Observations) Refresh(u,*policy);
    } catch (...) { Clear(u); }
}
// The provider publishes the binding only for an open gate.
static void OwnerChange(TechnoClass& u,HouseClass* next) noexcept {
    auto* api=Api();
    if (!api || !next || !next->Class || !u.IsActive || u.Strength<=0 || !u.House || u.House==next) return;
    try {
        Changes changes;
        if (auto* current=Find(u); current && !current->effects.empty()) {
            const YR::Common::Combat::Engine::EffectRecipient before(&u);
            const bool exiting=Units::restoringPassenger==&u;
            ExpirePass expiry(u,current->effects,changes.shots);
            if (std::erase_if(current->effects,[&](Instance& e) {
                if (e.channel==Passenger) return false;
                const auto* r=Definition(*api,e.id);
                if (!r) return false;
                const auto* spec=DiscardLifecycle(*r);
                if (!spec || !(spec->discard_extra&YR_AE_OWNER_CHANGE)) return false;
                if ((spec->owner_ignore_revert && exiting) || (u.Transporter && !exiting)) {
                    if (e.renewal) e.discard=0;
                    return false;
                }
                if (!DiscardOnOwnerChange(u,next,*r,exiting)) return false;
                if (e.renewal) { e.discard=1; current->watch|=ObjectClock; return false; }
                current->dirty=current->publishLayers=true;
                expiry.End(e,YR_B_DISCARD_LAYER,e.recreate<0,false,r);
                EndAttached(e);
                return Retire(e,changes,true);
            })) current->LayerRemoved();
            if (current->dirty) Rebuild(u,*current,*api,0,true,false,&changes);
            if (!before.LiveRecipient(&u) || Find(u)!=current || Api()!=api) return;
            changes.rows.clear();
        }
        const Catalog* binder=nullptr;
        auto* b=Bound(*api,next->Class->Name(),YR_AE_HOUSE,&binder);
        if (!b || !b->add.count) return;
        if (AddList(u,*api,*b,binder,changes,u.Fetch_ID(),u.Fetch_ID(),0,next,YR_B_ORIGIN_TECHNO)<0) return;
        if (auto* p=Find(u);p && p->dirty) Rebuild(u,*p,*api,0,true,false,&changes);
    } catch (...) {}
}
#include "attach_combat.inc"
}
