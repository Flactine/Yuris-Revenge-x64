// SPDX-License-Identifier: GPL-3.0-or-later
// A spawner's control weapon is not its damage payload. Query only its own
// extant bays on an aggressive building acquisition, not the world's aircraft.
// Mixed spawn types, per-plane promotion and replacement can change the actual
// warhead; a template-only cache would be stale and maintaining a per-target
// index would cost more than this bounded local qualification. No allocation.
WarheadTypeClass const* SpawnManagerClass::Ground_Acquisition_Warhead(TechnoClass const* target) const {
    if (!Owner || !Owner->TClass || (target && (target->Fetch_RTTI()!=RTTI_BUILDING || target->In_Air()))) return nullptr;
    const auto acceptable=[&](WarheadTypeClass const* wh) {
        return wh && (!target || wh->Can_Passive_Acquire(target->TClass->Armor));
    };
    for (int i=0;i<SpawnedNodes.Count();++i) {
        const auto* node=SpawnedNodes[i];
        auto* plane=node ? node->Unit : nullptr;
        if (!node || node->Status==SPAWN_DEAD || !plane || !plane->Class ||
            plane->SpawnOwner!=Owner || plane->Strength<=0 || plane->DestructionSettled) continue;
        const auto* type=plane->Class;const bool elite=plane->Veterancy.Is_Elite();
        if (node->IsSpawnMissile || type->MissileSpawn) {
            if (const auto* weapon=type->Missile_Weapon(elite)) {
                if (weapon->Bullet && (weapon->Allowed_Threats()&THREAT_BUILDINGS) && acceptable(weapon->WarheadPtr)) return weapon->WarheadPtr;
                continue;
            }
            const auto* wh=type->CustomMissile ? (elite ? type->MissileEliteWarhead : type->MissileWarhead) :
                type==Rule->V3Rocket.Type ? (elite ? Rule->V3EliteWarhead : Rule->V3Warhead) :
                type==Rule->CMisl.Type ? (elite ? Rule->CMislEliteWarhead : Rule->CMislWarhead) :
                (elite ? Rule->DMislEliteWarhead : Rule->DMislWarhead);
            if (acceptable(wh)) return wh;
            continue;
        }
        const int selected=target ? plane->What_Weapon_Should_I_Use(const_cast<TechnoClass*>(target)) : 0;
        const int count=target ? 1:2;
        for (int j=0;j<count;++j) {
            const int slot=target ? selected:j;
            if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !plane->Is_Valid_Weapon_Index(slot)) continue;
            const auto* data=plane->Get_Class_Weapon_Data(slot);const auto* weapon=data ? data->Weapon : nullptr;
            if (!weapon || weapon->Spawner || !weapon->Bullet || !(weapon->Allowed_Threats()&THREAT_BUILDINGS)) continue;
            if (acceptable(weapon->WarheadPtr)) return weapon->WarheadPtr;
        }
    }
    return nullptr;
}
