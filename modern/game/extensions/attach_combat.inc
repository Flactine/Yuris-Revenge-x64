// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Obs::PAE. Rules and lease indices are borrowed
// only during collection. Damage can destroy either endpoint, compact the book,
// grant a new layer, or generate a nested blast before a second layer fires.
namespace Responses {
using Identity=YR::Common::Combat::Engine::Identity;
using Suppression=YR_AttachResponseBindingV1;
enum class Kind { Reflect, Drain, Revenge };
struct Emission {
    Kind kind{};
    TechnoClass* firer{};
    Identity identity{};
    HouseClass* owner{};
    const WarheadTypeClass* wh{};
    WeaponTypeClass* weapon{};
    uint64_t serial{};
    uint32_t slot{};
    int damage{},delay{};
    bool detonate{};
    int64_t* Clock(TechnoClass& holder) const noexcept {
        auto* p=Find(holder);
        if (!p) return nullptr;
        auto index=slot;
        if (index>=p->effects.size() || p->effects[index].serial!=serial)
            index=LayerOrder::CurrentSlot(holder,serial);
        if (index>=p->effects.size() || p->effects[index].serial!=serial) return nullptr;
        auto& row=p->effects[index];
        return kind==Kind::Drain ? &row.vampireReady : &row.reflectReady;
    }
};
// Mix marks the reflecting warhead. Keep that marker scoped to this call
// chain (including area recipients), without mutating a shared type. Bound
// pathological chains of different retaliations even when each one changes WH.
struct Scope {
    inline static thread_local const Scope* top{};
    const Scope* previous=top;
    const WarheadTypeClass* reflected{};
    unsigned depth=previous ? previous->depth+1 : 1;
    explicit Scope(const Emission& shot) : reflected(shot.kind==Kind::Reflect ? shot.wh : nullptr) { top=this; }
    ~Scope() { top=previous; }
    static bool Reflected(const WarheadTypeClass* wh) noexcept {
        for (auto* node=top;node;node=node->previous) if (wh && node->reflected==wh) return true;
        return false;
    }
};
static bool Live(const TechnoClass* unit) noexcept {
    return unit && unit->IsActive && !unit->IsInLimbo && unit->Strength>0 &&
        !unit->DestructionSettled && unit->House;
}
static const Suppression* PolicyFor(const Catalog& api,const WarheadTypeClass* wh) {
    const auto* b=wh ? Bound(api,wh->Name(),YR_AE_WARHEAD) : nullptr;
    return b && b->struct_size>=sizeof(Suppression) ? reinterpret_cast<const Suppression*>(b) : nullptr;
}
static bool Suppress(const Suppression* policy,const RuleData& rule) noexcept {
    if (!policy || !policy->suppress_reflect) return false;
    if (!policy->reflect_type_count && !policy->reflect_group_count) return true;
    if (Listed(rule.name,policy->reflect_types,policy->reflect_type_count)) return true;
    if (!policy->reflect_group_count || rule.struct_size<sizeof(YR_AttachGroupedRuleV1)) return false;
    const auto& groups=*reinterpret_cast<const YR_AttachGroupedRuleV1*>(&rule);
    if (!groups.groups || groups.group_count>2048) return false;
    for (uint32_t i=0;i<groups.group_count;++i)
        if (Listed(groups.groups[i],policy->reflect_groups,policy->reflect_group_count)) return true;
    return false;
}
static bool Ownership(Emission& shot,TechnoClass& u,const Instance& item,bool invoker,
                      uint32_t houses,const HouseClass* attacker) {
    auto* actor=invoker ? LayerInvoker(item.invoker,0) : &u;
    if (actor && actor->House && HouseAllowed(houses,actor->House,attacker)) {
        shot.owner=actor->House;
        if (Live(actor)) shot.firer=actor;
    } else if (invoker) {
        // A dead or captured invoker may still have a valid original house.
        auto* grant=GrantHouse(item.sourceHouseId);
        if (!grant || !HouseAllowed(houses,grant,attacker)) return false;
        shot.owner=grant;
    }
    return shot.owner!=nullptr;
}
struct Queue {
    Emission first[4]{};
    std::vector<Emission> overflow;
    unsigned count{};
    void Add(Emission& op) {
        if (op.firer) op.identity=Identity(op.firer);
        if (count<4) first[count]=op;
        else overflow.push_back(op);
        ++count;
    }
    // No allocator work in the usual one-to-four-layer case. No iterators
    // into the effect book or provider storage survive any of the calls.
    void Run(TechnoClass& source,TechnoClass& holder) const {
        if (!count) return;
        const Identity actor(&source),recipient(&holder);
        for (unsigned n=0;n<count;++n) {
            if (!actor.Matches(&source) || !Live(&source) || !recipient.Matches(&holder)) return;
            const auto& op=n<4 ? first[n] : overflow[n-4];
            auto* firer=op.firer;
            if (firer && (!op.identity.Matches(firer) || !Live(firer) || firer->House!=op.owner)) firer=nullptr;
            auto* target=op.kind==Kind::Drain ? firer : &source;
            if (!target) continue;
            // Arm only the layer about to fire. An earlier reflection can
            // kill the attacker. Queued but skipped layers stay ready. Set
            // the deadline before reentry, never retain a pointer over it.
            int64_t prior=0;
            if (op.kind!=Kind::Revenge) {
                auto* clock=op.Clock(holder);
                if (!clock || *clock>Frame) continue;
                prior=*clock;
                if (op.delay>0) *clock=ReadyAt(op.delay);
            }
            const Scope mark(op);
            if (op.detonate) {
                if (!Battle::ReactionBurst(*target,firer,*op.owner,op.damage,*op.wh,op.weapon) &&
                    op.delay>0 && recipient.Matches(&holder)) {
                    if (auto* clock=op.Clock(holder)) *clock=prior;
                }
            } else {
                int damage=op.damage;
                target->Take_Damage(damage,0,op.wh,op.kind==Kind::Drain ? &source : firer,false,false,op.owner);
            }
        }
    }
};
static void Defend(TechnoClass& u,TechnoClass& source,const WarheadTypeClass* wh,
                   HouseClass* damageHouse,int loss,bool killed) {
    auto* p=Find(u);
    if (!p || p->effects.empty() || p->rebuilding || (!killed && Scope::Reflected(wh))) return;
    // Keep the pre-hit activity set until after the response. Rebuilding on
    // new HP first could discard the very layer that should reflect this hit.
    if (!u.DestructionSettled && (p->dirty || p->due<=Frame || p->inputs.rules!=rulesEpoch ||
        ((p->watch&Power) && p->inputs.offline!=YR::ECS::EffectInputs::Offline(u)))) Stats(u);
    if (p->dirty || p->defenseEffects.empty()) return;
    auto* api=Api();
    if (!api) return;
    const auto* block=PolicyFor(*api,wh);
    Queue actions;
    for (const auto key:p->defenseEffects) {
        if (key>=p->effects.size()) continue;
        auto& item=p->effects[key];
        const auto* r=Definition(*api,item.id);
        const auto* rule=r ? CombatRule(*r) : nullptr;
        if (!rule || Expired(item) || item.start>Frame) continue;
        Emission op{};
        if (killed) {
            const char* name=rule->revenge_weapon;
            if (!name || !*name || (block && block->suppress_revenge && (!block->revenge_type_count ||
                Listed(name,block->revenge_types,block->revenge_type_count)))) continue;
            if (!Ownership(op,u,item,rule->revenge_use_invoker!=0,rule->revenge_houses,source.House)) continue;
            op.weapon=Battle::ReactionWeapon(name);
            if (!op.weapon || !op.weapon->Bullet || !op.weapon->WarheadPtr || op.weapon->Attack==INT_MIN) continue;
            op.kind=Kind::Revenge;
            op.wh=op.weapon->WarheadPtr;
            op.damage=op.weapon->Attack;
            op.detonate=true;
            actions.Add(op);
            continue;
        }
        if (!rule->reflect_enabled || item.reflectReady>Frame || !std::isfinite(rule->reflect_multiplier) ||
            !Chance(rule->reflect_chance) || Suppress(block,*r) ||
            !Ownership(op,u,item,rule->reflect_use_invoker!=0,rule->reflect_houses,damageHouse)) continue;
        op.wh=Battle::ReactionWarhead(rule->reflect_warhead);
        if (!op.wh) continue;
        op.kind=Kind::Reflect;
        op.damage=rule->reflect_has_override ? rule->reflect_override : Truncate(loss*rule->reflect_multiplier);
        if (op.damage==INT_MIN) op.damage=-INT_MAX;
        op.detonate=rule->reflect_detonate!=0;
        op.serial=item.serial;op.slot=key;op.delay=rule->reflect_delay;
        actions.Add(op);
    }
    actions.Run(source,u);
}
static void Drain(TechnoClass& u,TechnoClass& source,int loss) {
    auto* p=Find(source);
    if (!p || p->effects.empty() || p->rebuilding || !source.House || !u.House) return;
    Stats(source);
    if (p->dirty || p->vampireEffects.empty()) return;
    auto* api=Api();
    if (!api) return;
    Queue actions;
    for (const auto key:p->vampireEffects) {
        if (key>=p->effects.size()) continue;
        auto& item=p->effects[key];
        const auto* r=Definition(*api,item.id);
        const auto* c=r ? CombatRule(*r) : nullptr;
        if (!c || !c->vampire_enabled || item.vampireReady>Frame || !std::isfinite(c->vampire_multiplier) ||
            !Chance(c->vampire_chance) || !TargetEligible(u,c->vampire_targets) ||
            !HouseAllowed(c->vampire_houses,source.House,u.House)) continue;
        const int gain=c->vampire_has_override ? c->vampire_override : Truncate(loss*c->vampire_multiplier);
        if (gain<=0) continue;
        auto* healer=c->vampire_use_invoker ? LayerInvoker(item.invoker,0) : &source;
        if (!Live(healer) || !HouseAllowed(c->vampire_houses,healer->House,u.House)) continue;
        Emission op{};
        op.wh=Battle::ReactionWarhead(c->vampire_warhead);
        if (!op.wh) continue;
        op.kind=Kind::Drain;
        op.damage=-gain;
        op.detonate=c->vampire_detonate!=0;
        op.firer=healer;
        op.owner=healer->House;
        op.serial=item.serial;op.slot=key;op.delay=c->vampire_delay;
        actions.Add(op);
    }
    actions.Run(source,source);
}
static bool Revenge(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass* wh) noexcept {
    if (!source || &u==source || !Find(u) || Find(u)->defenseEffects.empty() ||
        !Live(source) || (Scope::top && Scope::top->depth>=16)) return true;
    const Identity victim(&u),attacker(source);
    try { Defend(u,*source,wh,source->House,0,true); } catch (...) {}
    if (!attacker.Matches(source) || !Live(source)) source=nullptr;
    return victim.Matches(&u) && u.IsActive;
}
static bool Received(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass* wh,
                     HouseClass* house,int loss) noexcept {
    if (loss<=0 || (!Find(u) && !(source && Find(*source)))) return true;
    const Identity victim(&u),attacker(source);
    const bool lethal=u.Strength<=0;
    auto valid=[&] {
        if (!victim.Matches(&u) || !u.IsActive || (!lethal && (u.Strength<=0 || u.DestructionSettled))) return false;
        if (source && (!attacker.Matches(source) || !source->IsActive || source->Strength<=0)) source=nullptr;
        return true;
    };
    const auto* firingHouse=source ? source->House : nullptr;
    if (!house && source) house=source->House;
    if (Live(source) && (!Scope::top || Scope::top->depth<16)) {
        try { Defend(u,*source,wh,house,loss,false); } catch (...) {}
        if (!valid()) return false;
        // A capture during reflection cannot heal the newly hostile unit.
        // The caller retains the original house for kill accounting.
        if (source && source!=&u && source->House==firingHouse && Live(source)) {
            try { Drain(u,*source,loss); } catch (...) {}
            if (!valid()) return false;
        }
    }
    if (!lethal && Find(u)) {
        // ReceivedDamage is counted last, after reflection and life steal.
        Update(u,YR_AE_DAMAGE,house);
        if (!valid()) return false;
    }
    return true;
}
} // namespace Responses
