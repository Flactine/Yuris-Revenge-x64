// SPDX-License-Identifier: GPL-3.0-or-later
// Included by bullet.cpp after bullet_flow.inc. Use the same live-round
// index as marginal disperse, not a second list of all moving objects.
BulletClass* BulletClass::Interception_Target(TechnoClass& source)
{
    const auto* rule=GameExtensions::RuleViews::Interceptor(source.TClass);
    if (!rule || (uint32_t(Frame)+uint32_t(source.Fetch_ID()))%unsigned(rule->delay) ||
        !source.House || source.Strength<=0 || source.IsInLimbo || !source.IsActive ||
        source.IsInTransport || source.IsSinking || source.DestructionSettled ||
        source.DriverKilled || source.Is_Immobilized() || source.Deactivated ||
        (source.TClass->IsSubterranean && source.Get_Height()<0) ||
        !GameExtensions::Battle::Enabled(YR_B_INTERCEPT) ||
        !source.Is_Valid_Weapon_Index(rule->weapon) || !ReadyMarginalRounds()) return nullptr;
    const auto* slot=source.Get_Class_Weapon_Data(rule->weapon);
    if (!slot || !slot->Weapon || !slot->Weapon->Bullet || !slot->Weapon->WarheadPtr) return nullptr;
    const int rank=source.Veterancy.Is_Elite() ? 2 : source.Veterancy.Is_Veteran() ? 1 : 0;
    const double nearRange=rule->minimum[rank],farRange=rule->range[rank];
    if (nearRange>farRange) return nullptr;
    const Coord origin=source.Get_Coord();
    BulletClass* reserved=nullptr;
    // Stable scenario IDs preserve launch order even after restoration.
    // Once a free target is found no later round can improve the choice.
    for (const auto& [id,entry]:marginalRounds) {
        auto* shot=static_cast<BulletClass*>(entry.live());
        if (!shot || !shot->IsActive || shot->IsInLimbo || shot->SpawnNextAnim ||
            !shot->Flow.interceptArmor || shot->Flow.intercepted) continue;
        const auto delta=shot->Get_Coord()-origin;
        const double dx=delta.X,dy=delta.Y,dz=rule->cylindrical ? 0. : delta.Z;
        const double distance=dx*dx+dy*dy+dz*dz;
        if (distance<nearRange*nearRange || distance>farRange*farRange) continue;
        auto* other=shot->Firing_Owner();
        const int house=other==source.House ? 1 : other && source.House->Is_Ally(other) ? 2 : 4;
        if (!(rule->houses&house)) continue;
        if (shot->Flow.interceptArmor>0 &&
            slot->Weapon->WarheadPtr->Versus(ArmorType(shot->Flow.interceptArmor-1))==0.) continue;
        if (!ObjectLinks::HasIncomingShot(*shot)) return shot;
        if (!reserved) reserved=shot;
    }
    return reserved;
}
