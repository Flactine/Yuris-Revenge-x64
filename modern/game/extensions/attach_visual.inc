// SPDX-License-Identifier: GPL-3.0-or-later
// Included in PAE, replacing the old single-lease Visual implementation.
// Only IDs/indices are retained. Provider definitions and AnimClass pointers
// are borrowed synchronously and resolved again after callback-capable work.
static const YR_AttachLifecycleRuleV1* VisualRule(const RuleData& r) noexcept {
    if (r.struct_size<sizeof(YR_AttachLifecycleRuleV1)) return nullptr;
    const auto* v=reinterpret_cast<const YR_AttachLifecycleRuleV1*>(&r);
    return v->cumulative_animation_count<=2048 && v->animation_hide_count<=2048 && v->draw_offset_count<=2048 &&
        (!v->cumulative_animation_count || v->cumulative_animations) &&
        (!v->animation_hide_count || v->animation_hide) && (!v->draw_offset_count || v->draw_offsets) ? v : nullptr;
}
static bool VisualName(const char* name) noexcept {
    return name && *name && strnlen(name,128)<128 && _stricmp(name,"none") && _stricmp(name,"<none>");
}
static bool VisualHasAnim(const RuleData& r) noexcept {
    const auto* art=AnimationRule(r);
    const auto* v=VisualRule(r);
    return (art && VisualName(art->animation)) || (v && v->cumulative_animation_count);
}
static bool VisualConfigured(const RuleData& r) noexcept {
    const auto* art=AnimationRule(r);
    const auto* v=VisualRule(r);
    return (art && VisualName(art->animation)) || (r.cumulative && v && v->cumulative_animation_count);
}
static bool VisualCumulative(const RuleData& r,const YR_AttachLifecycleRuleV1* v) noexcept {
    return r.cumulative && v && v->cumulative_animation_count;
}
static int VisualAction(int action) noexcept { return unsigned(action)<=4 ? action : 1; }
static bool VisualCanShow(const TechnoClass& u,const RuleData& r,bool online) noexcept {
    const auto* art=AnimationRule(r);
    const auto* v=VisualRule(r);
    if (!u.IsActive || u.IsInLimbo || u.IsInTransport || u.Strength<=0 || u.DestructionSettled ||
        u.Layer==LAYER_UNDERGROUND) return false;
    const int offline=v ? VisualAction(v->animation_offline_action) : 1;
    return (online || offline!=1) && (!u.TemporalTargetingMe || !art || VisualAction(art->temporal_action)!=1);
}
static int VisualActiveCount(const State& p,const char* name) noexcept {
    if (!name || !*name) return 0;
    const auto it=p.active.find(name);
    return it==p.active.end() ? 0 : it->second;
}
// Derived animation-type policies, never serialized and never borrowed from
// a provider. Epoch invalidation bounds the cache across rule/scenario reloads.
static std::map<const AnimTypeClass*,bool,std::less<const AnimTypeClass*>> visualCloakPolicies;
static uint64_t visualCloakEpoch{};
static void VisualBegin(State& p) {
    if (visualCloakEpoch!=rulesEpoch) {visualCloakPolicies.clear();visualCloakEpoch=rulesEpoch;}
    p.visualEffects.clear();
    // Rule names are bounded by the current catalogs. Clear their derived
    // groups on a rules reload, not on every dynamic/temporal update.
    if (p.inputs.rules!=rulesEpoch || ++p.visualEpoch==0) {
        p.visualGroups.clear();p.visualEpoch=1;
    }
}
// Called in the existing lease evaluation, after timer/discard gates and
// before the offline return. index denotes the FINAL compacted position.
static void IndexVisual(const TechnoClass& u,State& p,Instance& e,const RuleData& r,uint32_t index,bool online) {
    if (!VisualConfigured(r)) { if (e.animation) EndAttached(e); e.cumulativeVisual=0; return; }
    p.hasAnimation=true;
    p.visualEffects.push_back(index);
    auto& group=p.visualGroups.try_emplace(r.name).first->second;
    if (group.stamp!=p.visualEpoch) {
        group.stamp=p.visualEpoch;
        group.holder=group.candidate=UINT32_MAX;
        group.remaining=0;group.present=false;
    }
    const auto* v=VisualRule(r);
    if (!VisualCumulative(r,v)) { e.cumulativeVisual=0; return; }
    // Keep the old cumulative owner even while its OfflineAction hides it.
    // Removal/recreation may choose a new owner without moving a naked anim.
    if (e.cumulativeVisual) group.holder=index;
    else if (VisualCanShow(u,r,online)) {
        const int64_t remaining=e.end ? e.end-Frame : -1;
        // Exact Mix UpdateCumulativeAttachEffects selection, including its
        // negative-duration test and stable lease iteration order.
        if (remaining<0 || remaining>group.remaining) {
            group.candidate=index;group.remaining=remaining;
        }
    }
}
static bool VisualHidden(const State& p,const YR_AttachLifecycleRuleV1* v) noexcept {
    if (v) for (uint32_t i=0;i<v->animation_hide_count;++i)
        if (VisualActiveCount(p,v->animation_hide[i])>0) return true;
    return false;
}
static uint32_t CumulativeVisualIndex(const YR_AttachLifecycleRuleV1& v,int count) noexcept {
    const int step=(std::max)(1,v.cumulative_increment);
    // CountIncrement > 1 deliberately uses count / increment in Mix.
    // Count 0 with step 1 selects the final item through the unsigned clamp.
    const int index=step>1 ? count/step : count-1;
    const uint32_t slot=uint32_t(index)>=v.cumulative_animation_count ? v.cumulative_animation_count-1 : uint32_t(index);
    return slot;
}
static const char* CumulativeVisualName(const YR_AttachLifecycleRuleV1& v,int count) noexcept {
    return v.cumulative_animation_count ? v.cumulative_animations[CumulativeVisualIndex(v,count)] : nullptr;
}
static bool VisualDetachOnCloak(const RuleData& r,const YR_AttachLifecycleRuleV1* v,bool cumulative,int count) noexcept {
    if (r.struct_size<sizeof(YR_AttachAnimationVisibilityRuleV1)) return true;
    const auto& policy=*reinterpret_cast<const YR_AttachAnimationVisibilityRuleV1*>(&r);
    if (!cumulative) return policy.animation_detach_on_cloak!=0;
    if (!v || !v->cumulative_animation_count || policy.cumulative_detach_count!=v->cumulative_animation_count ||
        !policy.cumulative_detach_on_cloak) return true;
    return policy.cumulative_detach_on_cloak[CumulativeVisualIndex(*v,count)]!=0;
}
static const AnimTypeClass* VisualType(const char* name) {
    if (!VisualName(name)) return nullptr;
    auto found=animationIDs.find(name);
    if (found==animationIDs.end()) found=animationIDs.emplace(name,int(AnimTypeClass::From_Name(name))).first;
    return unsigned(found->second)<unsigned(AnimTypes.Count()) ? AnimTypes[found->second] : nullptr;
}
static void VisualOwner(TechnoClass& u,const Instance& e,AnimClass& anim,const YR_AttachLifecycleRuleV1* v,bool created) {
    auto* source=&u;
    auto* owner=u.House;
    if (v && v->animation_use_invoker) {
        source=LayerInvoker(e.invoker,0);
        // The acquisition house is retained after the invoker disappears or
        // changes owner, just like AttachEffectClass::InvokerHouse.
        owner=GrantHouse(e.sourceHouseId);
    }
    const bool changed=created || anim.AnimationInvoker!=source || anim.Owner!=owner;
    anim.Owner=owner;
    if (changed) Battle::BindInvoker(anim,source,owner);
}
static void VisualLease(TechnoClass& u,State& p,Instance& e,const RuleData& r,uint32_t index,VisualStarts& starts) {
    const auto* v=VisualRule(r);
    const auto* art=AnimationRule(r);
    const bool cumulative=VisualCumulative(r,v);
    const bool online=!(r.powered && p.inputs.offline);
    const auto group=p.visualGroups.find(r.name);
    if (group==p.visualGroups.end() || group->second.stamp!=p.visualEpoch) return;
    const uint32_t selected=group->second.holder!=UINT32_MAX ? group->second.holder : group->second.candidate;
    if (cumulative) e.cumulativeVisual=selected==index;
    if ((cumulative && !e.cumulativeVisual) || !VisualCanShow(u,r,online) || VisualHidden(p,v)) {
        EndAttached(e);return;
    }
    if (e.resetAnimation) EndAttached(e);
    auto* anim=AttachedAnimation(e.animation);
    if (anim && (anim->OwnerObject!=&u || anim->TimeToDie)) {
        attachedVisuals.erase(e.animation);e.animation=0;anim=nullptr;
    }
    const char* name=cumulative ? CumulativeVisualName(*v,VisualActiveCount(p,r.name)) : art ? art->animation : nullptr;
    if (!VisualName(name)) { EndAttached(e);return; }
    const auto* desiredType=VisualType(name);
    if (!desiredType) { EndAttached(e);return; }
    const bool detach=VisualDetachOnCloak(r,v,cumulative,VisualActiveCount(p,r.name));
    auto policy=visualCloakPolicies.try_emplace(desiredType,detach).first;
    // A complete provider policy outranks an older package's safe default.
    if (r.struct_size>=sizeof(YR_AttachAnimationVisibilityRuleV1)) policy->second=detach;
    const bool cloaked=u.Cloak==CLOAKED || u.Cloak==CLOAKING;
    if (cloaked && anim) {
        const auto old=visualCloakPolicies.find(anim->Type);
        if (old==visualCloakPolicies.end() || old->second) {EndAttached(e);anim=nullptr;}
    }
    // Creation and cumulative type changes honor the new type's own flag.
    // Existing offline variants use their cached type policy, not a new count.
    if (cloaked && detach && (!anim || (cumulative && online && anim->Type!=desiredType))) {
        EndAttached(e);return;
    }
    if (anim && cumulative && online) {
        // Offline pauses/temporalizes the existing stage and type. A new
        // online count chooses the current cumulative variant after power.
        if (anim->Type!=desiredType) {
            const bool restart=v->cumulative_restart!=0;
            const bool changed=YR::Visuals::PrepareAttachedType(e.animation,desiredType,restart);
            anim=AttachedAnimation(e.animation);
            if (changed && restart && anim) starts.Queue(*anim);
        }
    }
    bool created=false;
    if (!anim) {
        attachedVisuals.erase(e.animation);
        e.animation=EvadeVisual(u,name,true,&starts);
        anim=AttachedAnimation(e.animation);created=anim!=nullptr;
    }
    if (!anim) return;
    attachedVisuals.insert(e.animation);
    VisualOwner(u,e,*anim,v,created);
    anim=AttachedAnimation(e.animation);
    if (!anim || anim->OwnerObject!=&u || anim->TimeToDie) return;
    const int offline=!online ? (v ? VisualAction(v->animation_offline_action) : 1) : 0;
    const int temporal=u.TemporalTargetingMe && art ? VisualAction(art->temporal_action) : 0;
    const bool paused=offline==3 || offline==4 || temporal==3 || temporal==4;
    if (paused && !anim->Paused) anim->PausedAnimFrame=anim->Animation.Fetch_Stage();
    if (!paused && anim->Paused) anim->Unpaused=true;
    anim->Paused=paused;
    anim->UnderTemporal=offline==2 || offline==4 || temporal==2 || temporal==4;
    anim->Invisible=false;
    // requireAnims tests actual existence, even for paused/temporal art.
    if (VisualActiveCount(p,r.name)>0) group->second.present=true;
}
static bool VisualRequired(const State& p,const Catalog& api,const YR_AttachDrawOffsetV1& offset) {
    if (!offset.required_count) return true;
    if (offset.required_count>2048 || !offset.required) return false;
    // Official RequiredTypes is ANY, with requireAnims=true. Effects whose
    // type has no animation satisfy it by active count alone.
    for (uint32_t i=0;i<offset.required_count;++i) {
        const char* name=offset.required[i];
        if (VisualActiveCount(p,name)<=0) continue;
        const auto* r=Definition(api,name);
        if (!r) continue;
        if (!VisualHasAnim(*r)) return true;
        const auto group=p.visualGroups.find(name);
        if (group!=p.visualGroups.end() && group->second.stamp==p.visualEpoch && group->second.present) return true;
    }
    return false;
}
static void VisualBatch(TechnoClass& u,State& p,const Catalog& api,VisualStarts& starts) {
    // These are only the animated leases indexed by the existing rebuild.
    // Counts/indices are final before the first pass. A second indexed pass
    // is necessary because RequiredTypes tests animations created by other
    // layers, including layers appearing later in lease order.
    for (uint32_t index:p.visualEffects) if (index<p.effects.size()) {
        auto& e=p.effects[index];
        if (const auto* r=Definition(api,e.id)) VisualLease(u,p,e,*r,index,starts);
        else EndAttached(e);
    }
    for (uint32_t index:p.visualEffects) if (index<p.effects.size()) {
        const auto& e=p.effects[index];
        if (!e.animation) continue;
        const auto* r=Definition(api,e.id);
        const auto* v=r ? VisualRule(*r) : nullptr;
        int64_t x=0,y=0;
        if (v) for (uint32_t i=0;i<v->draw_offset_count;++i) {
            const auto& offset=v->draw_offsets[i];
            if (VisualRequired(p,api,offset)) { x+=offset.dx;y+=offset.dy; }
        }
        YR::Visuals::SetAttachedOffset(e.animation,int((std::clamp)(x,int64_t(INT_MIN),int64_t(INT_MAX))),
            int((std::clamp)(y,int64_t(INT_MIN),int64_t(INT_MAX))));
    }
}
