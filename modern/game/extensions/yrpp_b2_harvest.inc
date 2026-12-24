// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside GameExtensions::Battle alongside ApplyPayload.
int32_t __cdecl HarvestCell(uint64_t token,YR_BHarvestV1* io) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!io || io->struct_size<sizeof(*io) || unsigned(io->x)>=MAP_CELL_W ||
        unsigned(io->y)>=MAP_CELL_H || unsigned(io->ore)>=unsigned(Tiberiums.Count()) ||
        io->levels<0 || !std::isfinite(io->multiplier)) return YR_SIM_BAD_ARGUMENT;
    auto* unit=Live(&io->actor);
    auto* owner=House(io->owner);
    if (!unit || !owner || unit->House!=owner || !unit->IsActive || unit->IsInLimbo ||
        unit->Strength<=0 || !unit->Is_Foot() || !unit->TClass || owner->IsDefeated ||
        !owner->Class) return YR_SIM_EXPIRED;
    const Cell pos(io->x,io->y);
    if (!Rule || !TacticalMap || !Map.In_Radar(pos) || !Map.Is_Valid(pos) || !Tiberiums[io->ore]) return YR_SIM_REJECTED;
    auto& tile=Map[pos];
    if (int(tile.Tiberium_Type_Here())!=io->ore) return YR_SIM_EXPIRED;
    int levels=Gather::Amount(tile.OverlayData,io->levels);
    int n=TechnoPolicy::OrePurifierCount(*owner,owner->NumOrePurifiers);
    n=Counters::VirtualPurifierCount(*owner,n);
    const int effective=n;
    if (!owner->IsHuman && Session.Type!=GAME_NORMAL)
        n=int((std::min)(int64_t(INT_MAX),int64_t(n)+owner->AI_Rule_Value(Rule->AIVirtualPurifiers)));
    const float stock=owner->StorageSupply ? owner->Tiberium.Get_Total_Value()*float(owner->Class->IncomeMult) : 0.f;
    int cash=0;
    const int price=Tiberiums[io->ore]->CreditValue;
    bool quoted=false;
    if (Enabled(YR_B_HARVEST_QUOTE)) {
        auto e=Native(YR_B_HARVEST_QUOTE,levels,owner,unit,nullptr);
        e.kind=YR_B_HARVEST_REAL;
        e.instance=effective;
        e.type_index=io->ore;
        e.position={io->x,io->y,0};
        e.data.harvest={io->levels,int(tile.OverlayData)+1,price,n,owner->Credits,
                        io->multiplier,Rule->PurifierBonus,stock};
        const auto r=Decide(e);
        if (r.value==2) return YR_SIM_REJECTED;
        if (r.value==1) {
            if (!Gather::Fits(r.dy,owner->Credits,stock)) return YR_SIM_REJECTED;
            levels=r.dx;
            cash=r.dy;
            quoted=true;
        }
    }
    if (!quoted && !Gather::Price(levels,price,io->multiplier,n,Rule->PurifierBonus,
                       owner->Credits,stock,cash)) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    // Reduce_Tiberium returns the old zero-based overlay on exhaustion,
    // so it cannot be used as a count. The validated level count is exact.
    tile.Reduce_Tiberium(levels);
    const int posted=YR::Common::Economy::Engine::SettleCredits(*owner,cash).actual;
    io->taken=levels;
    io->credits=posted;
    return YR_SIM_SAMPLED;
}
