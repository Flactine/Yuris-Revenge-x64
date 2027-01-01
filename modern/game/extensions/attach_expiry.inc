// SPDX-License-Identifier: GPL-3.0-or-later
// Included in Obs::PAE. Mix AttachEffectClass::AddExpireWeaponParams collects
// before erasure. Its weapons run only after the recipient's batch is committed.
static const YR_AttachExpireWeaponRuleV1* ExpiryRule(const RuleData& rule,unsigned reason) noexcept {
    if (rule.struct_size<sizeof(YR_AttachExpireWeaponRuleV1)) return nullptr;
    const auto* w=reinterpret_cast<const YR_AttachExpireWeaponRuleV1*>(&rule);
    return w->expire_weapon && (w->trigger_on&(1u<<reason)) ? w : nullptr;
}
// Mix IsActiveIgnorePowered tests Duration only for non-self grants with
// negative delay. The object clock has just advanced on the current row.
static bool WeaponActive(TechnoClass& u,const Instance& item,const RuleData& r) {
    return !Waiting(item) && !Expired(item) &&
        (!item.renewal || item.channel==Innate || item.delay>=0 || item.remaining) && !Offline(u,r);
}
struct ExpireShots {
    using Identity=YR::Common::Combat::Engine::Identity;
    struct Shot {
        WeaponTypeClass* weapon;
        TechnoClass* invoker;
        HouseClass* owner;
        Identity identity;
    };
    std::vector<Shot> pending;
    void Add(TechnoClass& u,const Instance& item,const YR_AttachExpireWeaponRuleV1& rule) {
        auto* weapon=Battle::ReactionWeapon(rule.expire_weapon);
        if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return;
        auto* actor=rule.use_invoker_as_owner ? LayerInvoker(item.invoker,0,true) : &u;
        pending.push_back({weapon,actor,actor ? actor->House : OriginalHouse(item),Identity(actor)});
    }
    bool Fire(TechnoClass& u,bool dying=false) noexcept {
        if (pending.empty()) return true;
        // Mix takes coordinates once per batch, even when an earlier shot
        // moves the target. No references into the layer vector survive.
        const YR::Common::Combat::Engine::EffectRecipient receiver(&u);
        const auto at=u.As_Coord();
        const YR_BPointV1 position{at.X,at.Y,at.Z};
        for (const auto& shot:pending) {
            auto* actor=shot.invoker;
            if (actor && (!shot.identity.Matches(actor) || actor->House!=shot.owner ||
                (actor!=&u && (!actor->IsActive || actor->DestructionSettled || actor->Strength<=0)))) actor=nullptr;
            Battle::ReactionBurst(u,actor,shot.owner,shot.weapon->Attack,
                                  *shot.weapon->WarheadPtr,shot.weapon,&position);
            if (dying ? !receiver.Matches(&u) : !receiver.LiveRecipient(&u)) return false;
        }
        pending.clear();
        return true;
    }
};
// One stable compaction. Only CumulativeOnlyOnce needs the pre-erase count.
// Build it lazily for the affected recipient, once for all such types. While
// AI is advancing, p.active already holds the retained prefix. The untouched
// suffix still has its old timers, so a final post-erase count would be wrong.
struct ExpirePass {
    TechnoClass& u;
    const std::vector<Instance>& rows;
    ExpireShots& shots;
    const State* folding=nullptr;
    struct Stack { int active{},original{}; const Instance* last{}; };
    using Counts=std::map<std::string_view,Stack>;
    std::unique_ptr<Counts> counts;
    size_t erased{};
    ExpirePass(TechnoClass& unit,const std::vector<Instance>& effects,ExpireShots& queue,const State* fold=nullptr)
        :u(unit),rows(effects),shots(queue),folding(fold) {}
    bool Allowed(const Instance& item,const RuleData& r,bool remove,bool explicitRemove) {
        if (!counts) {
            counts=std::make_unique<Counts>();
            const auto* api=Api();
            const auto current=size_t(&item-rows.data());
            // std::erase_if has compacted the prefix and left a moved-from
            // gap immediately before the current position.
            for (size_t i=folding ? current : 0;i<rows.size();++i) {
                if (i<current && i>=current-erased) continue;
                const auto& e=rows[i];
                const auto* type=api ? Definition(*api,e.id) : nullptr;
                if (!type || !type->cumulative || !WeaponActive(u,e,*type)) continue;
                auto& stack=(*counts)[type->name];
                ++stack.active;
                ++stack.original;
                stack.last=&e;
            }
        }
        auto& stack=(*counts)[r.name];
        const bool active=WeaponActive(u,item,r);
        const int ownActiveStack=item.channel==Passenger && active ? 1 : 0;
        if (folding) {
            const auto earlier=folding->active.find(item.id);
            return !(earlier!=folding->active.end() && earlier->second) &&
                int(active)<=ownActiveStack && !(stack.last && stack.last>&item);
        }
        // RemoveAllOfType decrements its original stack only on an actual
        // erase. A reset for recreation can still make the grant inactive.
        const bool allow=(!explicitRemove || stack.original==1) && stack.active<=ownActiveStack;
        if (active) --stack.active;
        if (remove) --stack.original;
        return allow;
    }
    void End(const Instance& item,unsigned reason,bool remove=true,bool explicitRemove=false,
             const RuleData* type=nullptr) {
        if (!type) type=Resolve(Api(),item.id).rule;
        if (type) if (const auto* w=ExpiryRule(*type,reason)) {
            if (!type->cumulative || !w->cumulative_only_once || Allowed(item,*type,remove,explicitRemove))
                shots.Add(u,item,*w);
        }
        if (remove) ++erased;
    }
};
// Mix 0x702050 visits all attached instances, even uninitialized/paused
// ones. Death deduplicates by type, not by weapon or current active count.
static void DeathWeapons(TechnoClass& victim) noexcept try {
    const auto* p=Find(victim);
    if (!p || p->effects.empty()) return;
    const auto* api=Api();
    if (!api) return;
    ExpireShots shots;
    std::set<std::string_view> cumulative;
    for (const auto& item:p->effects) {
        const auto* type=Definition(*api,item.id);
        const auto* w=type ? ExpiryRule(*type,YR_B_DEATH_LAYER) : nullptr;
        if (w && (!type->cumulative || !w->cumulative_only_once || cumulative.insert(type->name).second))
            shots.Add(victim,item,*w);
    }
    shots.Fire(victim,true);
} catch (...) {}
