// SPDX-License-Identifier: GPL-3.0-or-later
// Inside Obs::PAE. Mix applies each multiplier in layer order, truncating
// after each step. Add up fractional cells first, then convert to leptons.
static int Range(const TechnoClass& u,const WeaponTypeClass& weapon,int base,bool discard=false) noexcept {
    auto* p=Find(u);
    if (!p || base<0 || u.DestructionSettled || (p->rebuilding && !discard)) return base;
    if (!p->rebuilding) Stats(u);
    if ((!p->rebuilding && p->dirty) || (p->rangeEffects.empty() && !p->rebuilding)) return base;
    const auto* api=Api();
    if (!api) return base;
    double extra=0.;
    int range=base;
    const auto fold=[&](const RuleData* rule) {
        const auto* m=rule ? Modifiers(*rule) : nullptr;
        if (!m || (m->range_multiplier==1. && !m->range_extra) || !std::isfinite(m->range_multiplier) ||
            !std::isfinite(m->range_extra) || !Included(weapon.Name(),m->range_allow,m->range_allow_count,
                m->range_deny,m->range_deny_count)) return;
        range=Truncate(range*(std::max)(0.,m->range_multiplier));
        extra+=m->range_extra;
    };
    // Aiming can happen many times between changes. Only indexed modifiers
    // need a per-weapon check. Rebuild never stores borrowed rule pointers.
    for (const auto i:p->rangeEffects) if (i<p->effects.size()) fold(Definition(*api,p->effects[i].id));
    if (p->rebuilding) {
        // InRange/OutOfRange (without an override) may ask while erase_if
        // is compacting. The prefix above is already indexed. Read the
        // current and unvisited original suffix once per such rebuild.
        // Never revisit moved-from rows or recurse through Stats or discard.
        for (size_t i=p->readCursor;i<p->effects.size();++i) {
            const auto& e=p->effects[i];
            if (e.start>Frame || Expired(e)) continue;
            const auto* r=Definition(*api,e.id);
            if (r && !Offline(const_cast<TechnoClass&>(u),*r)) fold(r);
        }
    }
    // Native elevation, bunker and transport bonuses still follow.
    return int(std::clamp<int64_t>(int64_t(range)+Truncate(extra*CELL_LEPTON),0,INT_MAX/2));
}
static int DiscardRange(TechnoClass& u) {
    auto* p=Find(u);
    if (!p || !u.TarCom) return -1;
    if (p->rebuilding && p->checkedRange!=INT_MIN) return p->checkedRange;
    if (p->rebuilding) p->checkedRange=-1;
    const int slot=u.What_Weapon_Should_I_Use(u.TarCom);
    const auto* data=slot>=0 ? u.Get_Class_Weapon_Data(slot) : nullptr;
    const auto* weapon=data ? data->Weapon : nullptr;
    if (!weapon) return -1;
    const int base=Battle::FireGeometry::Reach(u,*weapon,nullptr,weapon->Range);
    const int result=Range(u,*weapon,base,true);
    if (p->rebuilding) p->checkedRange=result;
    return result;
}
