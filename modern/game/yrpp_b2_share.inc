// SPDX-License-Identifier: GPL-3.0-or-later
// Included in techno.cpp. Only the UI wrapper may consult the local view.
namespace GameExtensions::Battle::SharedOrders {
bool Permitted(const TechnoClass& a,const HouseClass* issuer) {
    auto* own=a.House;
    if (!issuer || !own || own==issuer || !Enabled(YR_B_ECONOMY) || Session.Type==GAME_NORMAL ||
        !a.Is_Foot() || !a.TClass || !a.IsActive || a.Strength<=0 || a.IsInLimbo ||
        a.IsInTransport || a.Berzerk || a.IsALoaner || a.IsMindControlled() ||
        a.IsBeingWarpedOut() || a.IsWarpingIn() || !a.TClass->IsSelectable ||
        !own->Class || !issuer->Class || own->Class->IsMultiplayPassive || issuer->Class->IsMultiplayPassive ||
        !own->IsStarted || !issuer->IsStarted || own->IsDefeated || issuer->IsDefeated ||
        !issuer->IsHuman || !own->Is_Ally(issuer) || !issuer->Is_Ally(own)) return false;
    const auto* lobby=YR::Spawn::Current();
    if (lobby && lobby->HasRoster() && (lobby->Observer(own->HeapID) || lobby->Observer(issuer->HeapID)))
        return false;
    return Grant(own,&a,issuer->HeapID);
}
bool Local(const ObjectClass* object) {
    return object && object->Is_Techno() && !Session.MultiplayerObserver && PlayerPtr &&
        object->Owner_HouseClass()!=PlayerPtr && !Planning_Active() &&
        Permitted(*static_cast<const TechnoClass*>(object),PlayerPtr);
}
bool CanMove(const TechnoClass& a) {
    const auto* type=a.Techno_Type_Class();
    if (!type || a.IsUnderEMP() || a.BunkerLinkedItem || a.IsParalyzed() || !a.IsNotWarping() ||
        a.Deactivated || type->Spawned || TechnoFlag(type,PH_NO_MANUAL_MOVE) ||
        (a.Is_Foot() && static_cast<const FootClass&>(a).Movement_Blocked(false)) ||
        (a.SlaveOwner && (a.Fetch_RTTI()!=RTTI_INFANTRY || Counters::Gather(a,-1)<0))) return false;
    const int launching=a.SpawnManager ? a.SpawnManager->CountLaunchingSpawns() : 0;
    return !launching || launching>=type->SpawnsNumber;
}
bool Allowed(const TechnoClass& a,const HouseClass* issuer,int mission,
             const AbstractClass* target,const AbstractClass* dest) {
    if (!Permitted(a,issuer) || a.IsUnderEMP() || a.Deactivated || a.IsTethered ||
        a.IsParalyzed() || a.SlaveOwner || a.BunkerLinkedItem || a.TClass->Spawned ||
        !YR::Common::Orders::CanOrder(a) || GameExtensions::Obs::Frozen(a)) return false;
    auto cell=[](const AbstractClass* p) {
        if (!p || p->Fetch_RTTI()!=RTTI_CELL) return false;
        const Cell pos=static_cast<const CellClass*>(p)->CellID;
        return Map.Is_Valid(pos) && Map.In_Radar(pos);
    };
    switch (mission) {
        case MISSION_GUARD: return !target && !dest;
        case MISSION_MOVE: return !target && cell(dest) && CanMove(a);
        case MISSION_GUARD_AREA: return !dest && cell(target) && CanMove(a) && a.Is_Weapon_Equipped();
        case MISSION_ATTACK: {
            if (!target || dest || target==&a || !target->Is_Techno() ||
                !a.Is_Weapon_Equipped() || a.TClass->NoManualFire) return false;
            const auto& victim=*static_cast<const TechnoClass*>(target);
            return victim.House && victim.TClass && !a.House->Is_Ally(victim.House) &&
                !issuer->Is_Ally(victim.House) && victim.IsActive && !victim.IsInLimbo &&
                victim.Strength>0 && victim.TClass->IsLegalTarget && !victim.IsBeingWarpedOut();
        }
        default: return false;
    }
}
}
