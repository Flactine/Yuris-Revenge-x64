// SPDX-License-Identifier: GPL-3.0-or-later
// Included in Obs::PAE. Optional tails are re-queried synchronously. Derived
// indices below are relative to one recipient, never to a provider's storage.
static const Book::Factors& Stats(const TechnoClass&) noexcept;
static TechnoClass* LayerInvoker(int,int,bool allowLimbo=false) noexcept;
static int Truncate(double);
static const YR_AttachCombatRuleV1* CombatRule(const RuleData& r) noexcept {
    return r.struct_size>=sizeof(YR_AttachCombatRuleV1) ?
        reinterpret_cast<const YR_AttachCombatRuleV1*>(&r) : nullptr;
}
static const YR_AttachModifiersRuleV1* Modifiers(const RuleData& r) noexcept {
    return r.struct_size>=sizeof(YR_AttachModifiersRuleV1) ?
        reinterpret_cast<const YR_AttachModifiersRuleV1*>(&r) : nullptr;
}
static bool TargetEligible(const TechnoClass& u,uint32_t mask) noexcept {
    if (mask==255) return true;
    using Kind=::YRpp::TargetTechnoKind;
    ::YRpp::TechnoTargetFacts facts{};
    switch (u.Fetch_RTTI()) {
        case RTTI_INFANTRY: facts.kind=Kind::Infantry; break;
        case RTTI_UNIT: facts.kind=Kind::Unit; break;
        case RTTI_AIRCRAFT: facts.kind=Kind::Aircraft; break;
        case RTTI_BUILDING: facts.kind=Kind::Building; facts.strangeBuilding=u.IsStrange(); break;
        default:return false;
    }
    return mask<=255 && ::YRpp::IsTechnoEligible(facts,::YRpp::AffectedTarget(mask),true);
}
static bool RecipientAllowed(const TechnoClass& u,const RuleData& r) noexcept {
    const auto* m=Modifiers(r);
    return u.TClass && (!m || TargetEligible(u,m->affects_targets)) && TypeEligible(r,u.TClass->Name());
}
static bool HouseAllowed(uint32_t mask,const HouseClass* owner,const HouseClass* target) noexcept {
    if (mask==15) return true;
    if (!owner || !target || !mask || mask>15) return false;
    return ::YRpp::CanTargetHouse(::YRpp::AffectedHouse(mask),
        {owner==target,target->Class && target->Class->IsMultiplayPassive,owner->Is_Ally(target)});
}
// Mix also evaluates a shot whose owner has disappeared. With an owner,
// use the existing SDK relation helper (neutral is additive to diplomacy).
static bool CanTargetHouse(uint32_t mask,const HouseClass* owner,const HouseClass* target) noexcept {
    if (owner || mask==15) return HouseAllowed(mask,owner,target);
    if (!target) return (mask&1)!=0;
    return ::YRpp::CanTargetHouse(::YRpp::AffectedHouse(mask),
        {false,target->Class && target->Class->IsMultiplayPassive,false});
}
// An invoker's house is a native ID, not a slot. Resolve the bounded roster
// once on first use (or after a roster change), validate hits and clear on
// session reset. A disappeared invoker must never credit some other slot.
static std::map<int,int> grantHouses;
static int grantHouseCount=-1;
static HouseClass* GrantHouse(int id) noexcept try {
    if (id<=0) return nullptr;
    auto match=[&]() -> HouseClass* {
        const auto it=grantHouses.find(id);
        if (it==grantHouses.end() || unsigned(it->second)>=unsigned(Houses.Count())) return nullptr;
        auto* h=Houses[it->second];
        return h && h->Fetch_ID()==id ? h : nullptr;
    };
    if (grantHouseCount==Houses.Count()) {
        if (auto* h=match()) return h;
        if (!grantHouses.contains(id)) return nullptr;
    }
    grantHouses.clear();
    grantHouseCount=-1;
    for (int i=0;i<Houses.Count();++i) if (auto* h=Houses[i]) grantHouses.emplace(h->Fetch_ID(),i);
    grantHouseCount=Houses.Count();
    return match();
} catch (...) { grantHouseCount=-1;return nullptr; }
static HouseClass* OriginalHouse(const Instance& item) noexcept {
    if (item.sourceSlot && item.sourceSlot<=Houses.Count()) {
        auto* house=Houses[item.sourceSlot-1];
        if (house && house->Fetch_ID()==item.sourceHouseId) return house;
    }
    return GrantHouse(item.sourceHouseId);
}
// Mix list membership is case-insensitive and a deny wins. Only a rule's
// explicit filters are read, after its event-specific index selected it.
static bool Listed(const char* name,const char*const* names,uint32_t count) noexcept {
    if (!name || !names || count>2048) return false;
    for (uint32_t i=0;i<count;++i) if (names[i] && !_stricmp(name,names[i])) return true;
    return false;
}
static bool Included(const char* name,const char*const* allow,uint32_t n,const char*const* deny,uint32_t k) noexcept {
    return n<=2048 && k<=2048 && (!n || Listed(name,allow,n)) && (!k || (deny && !Listed(name,deny,k)));
}
// YRpp-Mix 240f599f Randomizer.h. A probability of zero or one still
// consumes this draw in CalculateArmorMultipliers and ReflectDamage.
static double MixRandomDouble() noexcept {
    return Scen->RandomNumber(1,INT_MAX)/2147483648.0;
}
static bool Chance(double chance) noexcept {
    return chance>=1. || (chance>0. && Scen && MixRandomDouble()<=chance);
}
static bool Restricted(const RuleData& r,const YR_AttachModifiersRuleV1* m) noexcept {
    return m && (m->armor_hit_anim_count || (r.armor!=1. && (m->armor_allow_count || m->armor_deny_count ||
        m->armor_chance<1. || m->armor_delay>0 || m->armor_houses!=15)));
}
static int64_t ReadyAt(int delay) noexcept {
    return delay>0 ? int64_t(Frame)+delay : 0;
}
enum class ArmorQuery { Estimate, Duration, Shield, Impact };
static double Armor(TechnoClass& unit,const WarheadTypeClass* warhead,HouseClass* source,ArmorQuery mode,
                    VisualStarts* starts=nullptr,const Book::Factors* prior=nullptr) {
    double value=prior ? prior->armor : Stats(unit).armor;
    auto* p=Find(unit);
    if (!p || (!prior && p->dirty) || p->armorEffects.empty()) return value;
    const auto* api=Api();
    if (!api) return value;
    // Mix 314a8b26 Techno/Hooks.cpp:770-821,863,875. Estimates also roll,
    // before both filters. Only a real hit arms the delay and starts art.
    for (auto index:p->armorEffects) {
        if (index>=p->effects.size()) continue;
        auto& e=p->effects[index];
        if (e.armorReady>Frame) continue;
        const auto* r=Definition(*api,e.id);
        const auto* m=r ? Modifiers(*r) : nullptr;
        if (!m || !Restricted(*r,m) || m->armor_chance<MixRandomDouble()) continue;
        if (unit.House && !CanTargetHouse(m->armor_houses,source,unit.House)) continue;
        if (warhead && !Included(warhead->Name(),m->armor_allow,m->armor_allow_count,m->armor_deny,m->armor_deny_count)) continue;
        value*=r->armor;
        if (mode==ArmorQuery::Impact) {
            if (m->armor_delay>0) e.armorReady=ReadyAt(m->armor_delay);
            if (m->armor_hit_anim_count && m->armor_hit_anim_count<=2048 && m->armor_hit_anims) {
                const int selected=m->armor_hit_anim_count>1 && Scen ? Scen->RandomNumber(0,int(m->armor_hit_anim_count)-1) : 0;
                try { EvadeVisual(unit,m->armor_hit_anims[selected],false,starts); } catch (...) {}
            }
        }
    }
    return value;
}
static double Firepower(TechnoClass& u,const Book::Factors* prior=nullptr) {
    if (!u.House || !u.TClass) return 1.;
    double value=u.FirepowerBias*u.House->FirepowerBias*u.Effects.Firepower*(prior ? prior->firepower : Stats(u).firepower);
    if (Rule && u.Has_Ability(ABILITY_FIREPOWER)) value*=Rule->VeteranCombat;
    if (Rule && u.CanOccupyFire())
        value*=RuleViews::OccupyFactor(u.Techno_Type_Class(),false,Rule->OccupyDamageMultiplier);
    else if (Rule && u.BunkerLinkedItem && u.Fetch_RTTI()!=RTTI_BUILDING)
        value*=RuleViews::BunkerFactor(u.Techno_Type_Class(),u.BunkerLinkedItem->Techno_Type_Class(),false,Rule->BunkerDamageMultiplier);
    else if (Rule && u.InOpenToppedTransport && u.Transporter && Units::UsesCabinRules(u))
        value=Modules::CabinPower(u,value,Rule->OpenToppedDamageMultiplier);
    return value;
}
// Keep the configured duration as the input for each refresh. A newly
// inserted layer is absent from the existing armor fold, a refresh is not.
static int Lifetime(TechnoClass& unit,const RuleData& r,int duration,Instance& item,
                    const Book::Factors& factors,bool inserted) {
    const auto* m=Modifiers(r);
    if (!m || duration<=0) return duration;
    // Use the prior fold while this recipient's AI is updating the list.
    if (m->duration_firepower) if (auto* from=LayerInvoker(item.invoker,0)) {
        const auto* state=Find(*from);
        const Book::Factors neutral{};
        const auto* prior=from==&unit ? &factors : state ? &state->factors : &neutral;
        duration=(std::max)(Truncate(duration*Firepower(*from,prior)),0);
    }
    if (m->duration_target_armor && duration>0 && unit.House && unit.TClass) {
        auto* owner=OriginalHouse(item);
        double mult=unit.ArmorBias*unit.House->GetArmorMultiplier(unit.Techno_Type_Class())*
            unit.Effects.Armor*Armor(unit,nullptr,owner,ArmorQuery::Duration,nullptr,&factors)*
            (unit.Has_Ability(ABILITY_STRONGER) ? Rule->VeteranArmor : 1.);
        if (inserted && (!Restricted(r,m) || (m->armor_chance>=MixRandomDouble() &&
                (!owner || CanTargetHouse(m->armor_houses,unit.House,owner))))) {
            mult*=r.armor;
            if (m->armor_delay>0) item.armorReady=ReadyAt(m->armor_delay);
        }
        duration=mult>0 ? (std::max)(Truncate(duration/mult),0) : 0;
    }
    return duration;
}
