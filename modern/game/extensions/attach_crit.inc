// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside PAE before Rebuild. Rebuild publishes only active lease
// indices, in lease order; no provider definition survives this call.
static const YR_AttachCombatRuleV1* CritRule(const RuleData& r) noexcept {
    if (r.struct_size<sizeof(YR_AttachCombatRuleV1)) return nullptr;
    const auto* c=reinterpret_cast<const YR_AttachCombatRuleV1*>(&r);
    if (!std::isfinite(c->crit_multiplier) || !std::isfinite(c->crit_extra_chance) ||
        c->crit_allow_count>2048 || c->crit_deny_count>2048 ||
        (c->crit_allow_count && !c->crit_allow) || (c->crit_deny_count && !c->crit_deny)) return nullptr;
    return c;
}
static bool CritModifier(const RuleData& r) noexcept {
    const auto* c=CritRule(r);
    return c && (c->crit_multiplier!=1. || c->crit_extra_chance!=0.);
}
static bool CritWarhead(const YR_AttachCombatRuleV1& c,const char* warhead) noexcept {
    for (uint32_t i=0;i<c.crit_deny_count;++i)
        if (c.crit_deny[i] && !_stricmp(warhead,c.crit_deny[i])) return false;
    if (!c.crit_allow_count) return true;
    for (uint32_t i=0;i<c.crit_allow_count;++i)
        if (c.crit_allow[i] && !_stricmp(warhead,c.crit_allow[i])) return true;
    return false;
}
static const Book::Factors& Stats(const TechnoClass&) noexcept;
static double CritChance(const TechnoClass& u,const char* warhead,double chance) noexcept {
    auto* p=Find(u);
    if (!p || u.DestructionSettled || !warhead || !*warhead) return chance;
    const auto* api=Api();
    if (!api) return chance;
    // The shared Stats path refreshes powered/timed/discard inputs without
    // consuming a lease or RNG. Failed previews leave dirty set.
    Stats(u);
    if (p->dirty || p->critEffects.empty()) return chance;
    double result=chance,extra=0.;
    // Necessary per critical-chance query: each active modifier has a
    // different original-warhead filter, and Mix folds in lease order.
    // The event-maintained index excludes all non-Crit effects; there is no
    // scan of live technos or all definitions and no allocation here.
    for (uint32_t index:p->critEffects) {
        if (index>=p->effects.size()) return chance;
        const auto* r=Definition(*api,p->effects[index].id);
        const auto* c=r ? CritRule(*r) : nullptr;
        if (!c || !CritWarhead(*c,warhead)) continue;
        result*=(std::max)(c->crit_multiplier,0.);
        extra+=c->crit_extra_chance;
    }
    // Mix GetCritChance deliberately adds only after every multiplication.
    // Negative extras and values above 1 are not clamped.
    return result+extra;
}
