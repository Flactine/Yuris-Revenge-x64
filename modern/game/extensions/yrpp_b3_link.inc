// SPDX-License-Identifier: GPL-3.0-or-later
// Included beside Projectile. No raw target or provider reference escapes.
int32_t __cdecl ProjectileLink(const YR_ObjectRefV1* key,YR_ObjectRefV1* target,int32_t* multiplier) noexcept {
    if (!key || key->kind!=YR_REF_BULLET || !target || !multiplier || !InSimulationCallback()) return 0;
    const auto* p=static_cast<const BulletClass*>(References::Resolve(*key));
    if (!p || !p->Class || p->IsInLimbo) return 0;
    YR_ObjectRefV1 link{};
    if (p->TarCom && p->TarCom->Fetch_RTTI()==RTTI_BULLET) {
        const auto* t=static_cast<const BulletClass*>(p->TarCom);
        if (!References::Find(YR_REF_BULLET,t->Fetch_ID(),&link) ||
            References::Resolve(link)!=t || t->IsInLimbo || !t->Class) link={};
    }
    *target=link;
    *multiplier=p->DamageMultiplier;
    return 1;
}
