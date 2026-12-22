// SPDX-License-Identifier: GPL-3.0-or-later
// Included only by the x64 game A*. No mutations, no object pointers
// retained between queries. Reject an unsuitable candidate as a whole.
#include "game/bank_index.h"
#include "ground.hh"
#include "ilocos.h"

namespace YR::BankPath {
static bool Crossing(FootClass& unit, Cell from, Cell to, bool checkLocomotor, AStarPathResult& result)
{
    const auto& type=*unit.TClass;
    const bool hover=type.Speed==SPEED_HOVER && type.Locomotor==CLSID_HoverLocomotion;
    if (!hover && !(type.Speed==SPEED_AMPHIBIOUS && type.Locomotor==CLSID_DriveLocomotion)) return false;
    const int dx=to.X-from.X, dy=to.Y-from.Y;
    const int span=(std::max)(abs(dx),abs(dy));
    if (span<2 || Distance(dx,dy)>Span*256 || unit.IsOnBridge || unit.Threat_Avoidance_Value()!=0 ||
        !Map.In_Local_Radar(from) || !Map.In_Local_Radar(to)) return false;
    const auto& src=Map[from];
    const int height=src.Height;
    const auto flat=[&](const CellClass& c) {
        return !c.IsUnderBridge && !c.Ramp && c.Height==height && c.Tube==TUBE_NONE &&
            c.Overlay==OVERLAY_NONE && (c.Passability==PASSABLE_LAND ||
            c.Passability==PASSABLE_WATER || c.Passability==PASSABLE_BEACH);
    };
    if (!flat(src) || !flat(Map[to]) || src.Land_Type()==LAND_WATER || Map[to].Land_Type()==LAND_WATER)
        return false;

    // Only open a local search for a water-intersecting chord. Flat
    // land, long orders and special links keep their native route.
    if (banks.AllDry(from.X,from.Y,dx,dy,span)) return false;
    bool water=false;
    for (int i=1;i<span;++i) {
        const Cell c(from.X+DryIndex::Offset(dx,i,span),from.Y+DryIndex::Offset(dy,i,span));
        if (!Map.In_Local_Radar(c)) return false;
        if (Map[c].Land_Type()==LAND_WATER) { water=true; break; }
    }
    if (!water) return false;

    const auto* table=hover ? rates<LAND_COUNT>.hover : rates<LAND_COUNT>.amphibious;
    const auto step=[&](int x,int y) {
        const Cell c(from.X+x,from.Y+y);
        const auto& tile=Map[c];
        if (!flat(tile) || tile.IsPredictedPath || !Map.In_Local_Radar(&tile)) return 0;
        const auto land=tile.Land_Type();
        if (land<0 || land>=LAND_COUNT) return 0;
        const float speed=Ground[land].Cost[type.Speed];
        // Hover locomotion uses the speed table for legality only.
        return table[land].Read(speed,hover);
    };
    // Simulation owner only. The callback above never enters locomotion
    // or extensions. Copy the route out before any reentrant validation.
    static Work work;
#ifdef YR_PATH_BENCHMARK
    if (PathBench::batch) PathBench::batch->Consume(unit.Fetch_ID());
#endif
    const auto route=work.Find(dx,dy,step);
#ifdef YR_PATH_BENCHMARK
    if (PathBench::batch) PathBench::batch->Check(unit.Fetch_ID(),route);
#endif
    FrameCost::Add(FrameCost::PathNodes,route.expanded);
    if (!route.length) return false;
    Cell pos=from;
    for (int i=0;i<route.length;++i) {
        const int dir=route.moves[i];
        const Cell next(pos.X+DX[dir],pos.Y+DY[dir]);
        if (unit.Can_Enter_Cell(&Map[next],FacingType(dir),height,&Map[pos],checkLocomotor)!=MOVE_OK)
            return false;
        pos=next;
    }
    auto& path=result.Path;
    path.Start=from;
    path.Cost=route.cost/256;
    path.Length=route.length+1;
    path.Command=result.Moves;
    path.Height=path.Overlap=nullptr;
    path.LastOverlap=path.LastFixup=Cell(0,0);
    for (int i=0;i<route.length;++i) result.Moves[i]=FacingType(route.moves[i]);
    result.Moves[route.length]=FACING_NONE;
    result.Moves[route.length+1]=FACING_NONE;
    return true;
}
}
