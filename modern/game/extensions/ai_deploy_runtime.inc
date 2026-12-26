// SPDX-License-Identifier: GPL-3.0-or-later
// Only outstanding local deployment evaluations, never the world roster.
void InvalidateDeployment(const Coord& at,const HouseClass* owner,int source) {
    if (!owner || deploymentWork.empty()) return;
    for (const auto& [id,f]:deploymentWork) {
        if (id==source || !f || !f->AIDeployment.active || !f->House) continue;
        auto& state=f->AIDeployment;const Cell center(state.x,state.y),cell=at.As_Cell();
        const int dx=std::abs(int(cell.X)-center.X),dy=std::abs(int(cell.Y)-center.Y);
        if (!f->House->Is_Ally(owner)) {
            const int width=2*state.radius+1;
            if (state.occupant && cell==center+Cell(state.cursor%width-state.radius,state.cursor/width-state.radius)) state.occupant=0;
            continue;
        }
        if ((std::max)(dx,dy)+(std::min)(dx,dy)/2<=state.radius) {
            state.cursor=state.occupant=state.enemy=0;state.started=Frame;
        }
    }
}
static void CombatDeploy(FootClass& unit) {
    auto& state=unit.AIDeployment;
    const auto cancel=[&] {deploymentWork.erase(unit.Fetch_ID());state={};unit.AIDeployNext=nullptr;};
    if (config.mode!=2 || !config.combat_deploy || unit.Fetch_RTTI()!=RTTI_INFANTRY ||
        !Active(unit.House) || !unit.TClass || !deployTypes.contains(unit.TClass->Fetch_Heap_ID()) || unit.AIJob.id ||
        unit.Team || unit.IsInLimbo || unit.IsInTransport || unit.Transporter || unit.NavCom || unit.Deactivated ||
        unit.OperatorDeactivated || unit.PowerDeactivated || unit.IsUnderEMP() || unit.MindControlledBy) {cancel();return;}
    auto& infantry=static_cast<InfantryClass&>(unit);const auto* type=infantry.Class;
    if (!type->Deployer || !type->DeployFire || infantry.IsDeployed()) {cancel();return;}
    const auto* slot=unit.Get_Class_Weapon_Data((std::max)(0,type->DeployFireWeapon));
    const auto* weapon=slot ? slot->Weapon:nullptr;
    if (!weapon || !weapon->WarheadPtr || !weapon->AreaFire || weapon->RadLevel<=0 ||
        (type->MaxAmmo>0 && unit.Ammo<=0)) {cancel();return;}
    const double spread=weapon->WarheadPtr->SpreadFactor;
    if (!std::isfinite(spread) || spread<0 || spread>32) {cancel();return;}
    const Cell center=unit.Get_Cell();const int radius=int(std::ceil(spread));const int z=unit.Get_Coord().Z;
    if (state.active && (state.x!=center.X || state.y!=center.Y || state.z!=z ||
        state.weapon!=weapon->Fetch_Heap_ID() || state.radius!=radius || unsigned(Frame)-unsigned(state.started)>600)) cancel();
    if (!state.active) {
        if ((unsigned(Frame)+unsigned(unit.Fetch_ID()))%30u) return;
        state={1,center.X,center.Y,z,weapon->Fetch_Heap_ID(),radius,0,0,0,Frame};deploymentWork[unit.Fetch_ID()]=&unit;
    }
    // Raster cursor is a native saved integer; pending occupants use tracked native links.
    // Ring metric matches AreaDamage. Thirty-two cells / sixty-four occupants
    // are processed per continuation; dense cells resume a native swizzled/detach-aware occupant link.
    const int width=2*radius+1,total=width*width;int cells=32,objects=64;
    while (state.cursor<total && cells>0 && objects>0) {
        const int x=state.cursor%width-radius,y=state.cursor/width-radius;
        if ((std::max)(std::abs(x),std::abs(y))+(std::min)(std::abs(x),std::abs(y))/2>radius) {
            ++state.cursor;state.occupant=0;continue;
        }
        const Cell at=center+Cell(x,y);--cells;
        if (!Map.Is_Valid(at) || !Map.In_Radar(at)) {++state.cursor;state.occupant=0;continue;}
        const auto& tile=Map[at];
        auto* object=state.occupant && unit.AIDeployNext ? unit.AIDeployNext:tile.Cell_Occupier(tile.IsUnderBridge);
        unit.AIDeployNext=nullptr;
        for (;object;object=object->Next) {
            if (!objects--) {state.occupant=1;unit.AIDeployNext=object;return;}
            if (object==&unit || !object->Is_Techno()) continue;
            auto* target=static_cast<TechnoClass*>(object);
            if (!Live(target) || target->In_Air() || target->TClass->ImmuneToRadiation) continue;
            if (unit.House->Is_Ally(target->House)) {cancel();return;}
            state.enemy=target->Fetch_ID();
        }
        ++state.cursor;state.occupant=0;
    }
    if (state.cursor<total) return;
    // Moving enemies cannot turn an old positive observation into an order.
    const auto* entry=state.enemy ? TargetTracker.Find_Index(state.enemy):nullptr;
    auto* enemy=entry && entry->Data && entry->Data->Is_Techno() ? static_cast<TechnoClass*>(entry->Data):nullptr;
    bool engage=Live(enemy) && !enemy->IsInLimbo && !enemy->In_Air() && !unit.House->Is_Ally(enemy->House);
    if (engage) {
        const auto at=enemy->Get_Cell();const int dx=std::abs(int(at.X)-center.X),dy=std::abs(int(at.Y)-center.Y);
        engage=(std::max)(dx,dy)+(std::min)(dx,dy)/2<=radius;
    }
    cancel();if (engage) {unit.QueueMission(MISSION_UNLOAD,false);Trace(&unit,15,0,unit.Fetch_ID());}
}
