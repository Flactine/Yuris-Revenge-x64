// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Recya 314a8b2, WarheadTypeExt::DetonateOnOneUnit. Host checks
// registration after nested commands before touching either actor again.
bool TargetEffects::Apply(BlastDraws& draws,TechnoClass& victim,TechnoClass*& source,
    HouseClass* house,const WarheadTypeClass& wh,int amount,int distance,
    const Directional::Shot* projectile,bool& changed) const {
    const YR::Common::Combat::Engine::Identity recipient(&victim),attacker(source);
    const auto live=[&] {
        if (source && !attacker.Matches(source)) source=nullptr;
        return recipient.Matches(&victim) && victim.IsActive && !victim.IsInLimbo &&
            victim.Strength>0 && !victim.DestructionSettled;
    };
    // CanTargetHouse / CanAffectTarget precede ownership and armor changes.
    const bool transfer=release && (receipt || !OnReceipt(wh));
    const bool qualify=shield || attach || draws.hitOrders || transfer || ammo;
    if (qualify && HitPolicy(YR_B_POLICY_EFFECTS,victim,source,house,wh,amount,distance).deny) return true;
    if (transfer && ReleaseHit(victim,source,house,wh,amount)) {
        changed=true;
        if (!live()) return false;
    }
    // ApplyAmmoModifier sees the resulting type and the original eligibility.
    if (ammo && ImpactAmmo(ammo,victim,source,house,wh,amount,distance,
        receipt ? YR_BPointV1{victim.Position.X,victim.Position.Y,victim.Position.Z} : draws.center,
        bullet,receipt || wh.SpreadFactor<=0 ? YR_B_IMPACT_AMMO : YR_B_FIELD_AMMO,qualify)) {
        changed=true;
        if (!live()) return false;
    }
    if (trigger && draws.hitOrders &&
        TriggerHit(draws,victim,source,house,wh,amount,distance,projectile,qualify,true,receipt)) {
        changed=true;
        if (!live()) return false;
    }
    if (shield && Shield::DetonationBreak(victim,source,wh,amount,distance,house,receipt)) {
        changed=true;
        if (!live()) return false;
    }
    if (attach && (!Obs::PAE::Hit(victim,&wh,source,house,true) || !live())) return false;
    if (trigger && TriggerHit(draws,victim,source,house,wh,amount,distance,projectile,qualify,false,receipt)) {
        changed=true;
        if (!live()) return false;
    }
    return true;
}
bool ReceiveEffects(TechnoClass& victim,TechnoClass*& source,HouseClass* house,
    const WarheadTypeClass& wh,int amount,int distance,const Directional::Shot* projectile) {
    const bool receive=OnReceipt(wh);
    const TargetEffects effects{receive && (Enabled(YR_B_HIT_RELEASE) || Enabled(YR_B_HIT_CHANGE)),
        Shield::ProbesBreak(wh,true),receive && AttachmentDue(wh,false),
        MayReceiveCritical(wh) || (receive && Enabled(YR_B_TRIGGER_PLAN)),true,
        receive && Enabled(YR_B_IMPACT_AMMO) ? YR_B_CONTACT : 0};
    if (!effects.Any()) return true;
    BlastDraws draws;
    draws.hitOrders=effects.trigger;
    bool changed=false;
    return effects.Apply(draws,victim,source,source ? source->House : house,wh,amount,distance,projectile,changed);
}
