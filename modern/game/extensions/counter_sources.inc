// SPDX-License-Identifier: GPL-3.0-or-later
// Read through the same native indexes and manager objects used by gameplay.
// None of the returned values borrow an object or a rule string.
switch (field) {
case YR_CT_READ_HOUSE_STOLENCREDITS: return read(h.StolenBuildingsCredits);
case YR_CT_READ_HOUSE_POWERPERCENT: return read(h.Power_Fraction(),1);
case YR_CT_READ_HOUSE_STORAGE: return read(h.Tiberium.Get_Total_Amount(),h.Capacity);
case YR_CT_READ_HOUSE_STORAGEPERCENT: return read(h.Tiberium_Fraction(),1);
case YR_CT_READ_HOUSE_UNITS: return read(h.CurUnits);
case YR_CT_READ_HOUSE_NAVY: return read(h.OwnedNavy);
case YR_CT_READ_HOUSE_INFANTRY: return read(h.CurInfantry);
case YR_CT_READ_HOUSE_AIRCRAFT: return read(h.CurAircraft);
case YR_CT_READ_HOUSE_BUILDINGS: return read(h.CurBuildings);
case YR_CT_READ_HOUSE_KILLEDUNITS: return read(h.UnitsLost);
case YR_CT_READ_HOUSE_KILLEDBUILDINGS: return read(h.BuildingsLost);
case YR_CT_READ_HOUSE_AIRPADS: return read(h.AircraftFactories);
case YR_CT_READ_HOUSE_BARRACKS: return read(h.InfantryFactories);
case YR_CT_READ_HOUSE_WARFACTORIES: return read(h.UnitFactories);
case YR_CT_READ_HOUSE_CONYARDS: return read(h.BuildingFactories);
case YR_CT_READ_HOUSE_SHIPYARDS: return read(h.NumShipyards);
case YR_CT_READ_HOUSE_OREPURIFIERS: return read(h.NumOrePurifiers);
case YR_CT_READ_TYPE_BUILDLIMIT: return read(type->BuildLimit);
case YR_CT_READ_HOUSE_OWNED:
case YR_CT_READ_HOUSE_PRESENT:
case YR_CT_READ_HOUSE_PRODUCED: {
    const auto* product=named();
    if (!product) return 0;
    const auto key=YR::Common::TypeKey::From(*product);
    return read(field==YR_CT_READ_HOUSE_OWNED ? YR::Common::Owned(h,key) :
        field==YR_CT_READ_HOUSE_PRESENT ? YR::Common::Active(h,key) : YR::Common::Produced(h,key));
}
case YR_CT_READ_PROTOCOL_POINTS:
case YR_CT_READ_PROTOCOL_EXPERIENCE: {
    if (!h.CounterData) return 0;
    const auto& rows=h.CounterData->entries;
    auto it=rows.find("$Points");
    return it==rows.end() ? 0 : read(field==YR_CT_READ_PROTOCOL_POINTS ? it->second.value : it->second.extra);
}
case YR_CT_READ_ROF: {
    if (!Scen || unsigned(index)>=TechnoTypeClass::MAX_WEAPONS) return 0;
    const auto* slot=u->Get_Class_Weapon_Data(index);
    if (!slot || !slot->Weapon) return 0;
    // A counter replaces full rearm, never the gap inside a burst.
    // Affordability and current readiness must not change this reading.
    if (!(u->BurstIndex>0 && u->BurstIndex<slot->Weapon->Burst)) {
        const auto* binding=Policies::Tail<YR_CounterRearmV1>(YR_COUNTER_SERVICE);
        if (binding && binding->replaces_rof &&
            binding->replaces_rof(slot->Weapon->Name(),type->Name(),type->MaxStrength)==1) return read(0.);
    }
    // Rearm_Delay uses synchronized jitter. A bar, quote or threshold may
    // preview the next roll but must never consume a simulation draw.
    struct Preview {
        decltype(Scen->RandomNumber) state=Scen->RandomNumber;
        ~Preview() { Scen->RandomNumber=state; }
    } preview;
    return read(u->Rearm_Delay(index));
}
case YR_CT_READ_BUILDING_POWEROUTPUT: return building ? read(building->Power_Output()) : 0;
case YR_CT_READ_BUILDING_POWERDRAIN: return building ? read(building->Power_Drain()) : 0;
case YR_CT_READ_BUILDING_UPGRADELEVEL: return building ? read(building->UpgradeLevel) : 0;
case YR_CT_READ_BUILDING_REPAIRPROGRESS: return building ? read(building->BuildingStage.Fetch_Stage()) : 0;
case YR_CT_READ_CONSTRUCTION_PROGRESS: {
    if (building) if (auto* order=Site::Order(*building)) return read(order->Completion(),54);
    return Core::Carrier(*u) ? read(0,54) : 0;
}
case YR_CT_READ_FACTORY_BALANCE:
case YR_CT_READ_FACTORY_BUILDFRAMES:
case YR_CT_READ_FACTORY_DONE:
case YR_CT_READ_FACTORY_ONHOLD:
case YR_CT_READ_FACTORY_PROGRESS:
case YR_CT_READ_FACTORY_QUEUED: {
    auto* f=building ? building->Factory : nullptr;
    if (!f) {
        FactoryClass* const slots[]={h.BuildingFactory,h.Primary_ForDefenses,h.InfantryFactory,
            h.UnitFactory,h.Primary_ForShips,h.AircraftFactory};
        if (unsigned(index)>=std::size(slots) || !(f=slots[index])) return 0;
    }
    if (field==YR_CT_READ_FACTORY_BALANCE) return read(f->Outstanding());
    if (field==YR_CT_READ_FACTORY_BUILDFRAMES) return read(f->Build_Rate());
    if (field==YR_CT_READ_FACTORY_DONE) return read(f->Has_Completed());
    if (field==YR_CT_READ_FACTORY_ONHOLD) return read(f->Is_On_Hold(),1);
    if (field==YR_CT_READ_FACTORY_PROGRESS) return read(f->Completion(),54);
    auto* product=named();
    return product ? read(f->Total(product)) : 0;
}
case YR_CT_READ_SUPER_ONHOLD:
case YR_CT_READ_SUPER_READY:
case YR_CT_READ_SUPER_RECHARGEFRAMES:
case YR_CT_READ_SUPER_REMAINING:
case YR_CT_READ_SUPER_STATE: {
    if (id && *id) {
        if (!valid(id)) return 0;
        auto it=powers.find(id);
        if (it==powers.end()) return 0;
        index=it->second;
    }
    auto* sw=unsigned(index)<unsigned(h.SuperWeapon.Count()) ? h.SuperWeapon[index] : nullptr;
    if (!sw || !sw->Class) return 0;
    if (field==YR_CT_READ_SUPER_ONHOLD) return read(sw->IsSuspended,1);
    if (field==YR_CT_READ_SUPER_READY) return read(sw->IsReady,1);
    if (field==YR_CT_READ_SUPER_RECHARGEFRAMES) return read(sw->GetRechargeTime());
    if (field==YR_CT_READ_SUPER_REMAINING) return read(sw->Control.Value(),sw->GetRechargeTime());
    return read(int(sw->ChargeDrainState));
}
case YR_CT_READ_SPEED:
case YR_CT_READ_SPEED_MULTIPLIER:
case YR_CT_READ_SPEED_PERCENTAGE: {
    if (!u->Is_Foot()) return 0;
    auto* foot=static_cast<FootClass*>(u);
    return read(field==YR_CT_READ_SPEED ? foot->Current_Speed() :
        field==YR_CT_READ_SPEED_MULTIPLIER ? foot->SpeedBias : foot->Speed);
}
case YR_CT_READ_SPAWN_ALIVE:
case YR_CT_READ_SPAWN_CAPACITY:
case YR_CT_READ_SPAWN_DOCKED:
case YR_CT_READ_SPAWN_LAUNCHING:
case YR_CT_READ_SPAWN_REGENFRAMES:
case YR_CT_READ_SPAWN_RELOADFRAMES: {
    auto* s=u->SpawnManager;
    if (!s) return 0;
    if (field==YR_CT_READ_SPAWN_CAPACITY) return read(s->SpawnCount);
    if (field==YR_CT_READ_SPAWN_REGENFRAMES) return read(s->RegenRate);
    if (field==YR_CT_READ_SPAWN_RELOADFRAMES) return read(s->ReloadRate);
    return read(field==YR_CT_READ_SPAWN_ALIVE ? s->CountAliveSpawns() :
        field==YR_CT_READ_SPAWN_DOCKED ? s->CountDockedSpawns() : s->CountLaunchingSpawns(),s->SpawnCount);
}
case YR_CT_READ_SLAVE_CAPACITY:
case YR_CT_READ_SLAVE_REGENFRAMES:
case YR_CT_READ_SLAVE_RELOADFRAMES: {
    const auto* s=u->SlaveManager;
    return !s ? 0 : read(field==YR_CT_READ_SLAVE_CAPACITY ? s->SlaveCount :
        field==YR_CT_READ_SLAVE_REGENFRAMES ? s->RegenRate : s->ReloadRate);
}
case YR_CT_READ_TEMPORAL_REMAINING:
case YR_CT_READ_TEMPORAL_PERSTEP: {
    const auto* t=u->TemporalTargetingMe;
    return t ? read(field==YR_CT_READ_TEMPORAL_REMAINING ? t->WarpRemaining : t->WarpPerStep) : 0;
}
case YR_CT_READ_CELL_LEVEL:
case YR_CT_READ_CELL_OREVALUE:
case YR_CT_READ_CELL_RADIATION: {
    const auto* cell=YR::Common::Space::Lookup(Map,u->Get_Coord());
    return !cell ? 0 : read(field==YR_CT_READ_CELL_LEVEL ? cell->GetLevel() :
        field==YR_CT_READ_CELL_OREVALUE ? cell->Tiberium_Value() : cell->GetRadLevel());
}
case YR_CT_READ_SCENARIO_GLOBAL:
    return Scen && unsigned(index)<SCEN_GLOBAL_COUNT ? read(Scen->GlobalFlags[index].Value) : 0;
case YR_CT_READ_SCENARIO_LOCAL:
    return Scen && unsigned(index)<SCEN_LOCAL_COUNT ? read(Scen->LocalFlags[index].Value) : 0;
case YR_CT_READ_SCENARIO_REMAINING:
    return Scen ? read(Scen->MissionTimer.Value(),Scen->MissionTimer.Duration()) : 0;
}
