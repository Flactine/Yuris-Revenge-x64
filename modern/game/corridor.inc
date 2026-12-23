// SPDX-License-Identifier: GPL-3.0-or-later
// Inside Find_Path_Regular after the current hierarchy has been stamped.
// Never copy a vehicle's actual move permission or blockage result.
using YR::Navigation::Corridor;
auto& corridors = YR::Navigation::corridors;
const int dx = to.X - from.X, dy = to.Y - from.Y;
const int span = Corridor::Span(dx,dy);
const auto* vehicleType = foot->RTTI == RTTI_UNIT ? static_cast<UnitClass*>(foot)->Class : nullptr;
static_assert(Corridor::Max + 2 <= AStarPathResult::MaxLength);
const int ax=abs(dx), ay=abs(dy);
const bool tryFlow=!span && (std::max)(ax,ay)>=16 && (std::max)(ax,ay)<=YR::Navigation::LocalFlow::Depth &&
    (std::min)(ax,ay)<=YR::Navigation::LocalFlow::Radius
#ifdef YR_PATH_BENCHMARK
    && !PathBench::Traffic::noFlow
#endif
    ;
const bool regular = (span || tryFlow) && this == &Search && same_grid && with_hs && max_loops == -1 &&
    unsigned(from.X) < MAP_CELL_W && unsigned(from.Y) < MAP_CELL_H &&
    unsigned(to.X) < MAP_CELL_W && unsigned(to.Y) < MAP_CELL_H &&
    unsigned(from.X) < unsigned(Stride) && unsigned(from.Y) < unsigned(Stride) &&
    unsigned(to.X) < unsigned(Stride) && unsigned(to.Y) < unsigned(Stride) &&
    from_ptr->CellID == from && to_ptr->CellID == to &&
    Avoidance == AVOIDANCE_NONE && MovementCostMultiplier == 1 && !Tubes.Count() &&
    vehicleType && !foot->IsOnBridge && !vehicleType->IsTrain && !vehicleType->Underwater &&
    (ObjectSpeed == SPEED_TRACK || ObjectSpeed == SPEED_WHEEL) && vehicleType->Locomotor == CLSID_DriveLocomotion &&
    vehicleType->MovementRestrictedTo == LAND_NONE && !vehicleType->Harvester && !vehicleType->Weeder &&
    foot->CurrentMission == MISSION_MOVE && !foot->TarCom && foot->NavCom && foot->NavCom->Fetch_RTTI() == RTTI_CELL &&
    (tryFlow || !foot->MegaMissionIsAttackMove()) && foot->House && foot->Threat_Avoidance_Value() == 0.0 &&
    !from_ptr->IsUnderBridge && !to_ptr->IsUnderBridge && CurrentCellHeight == DestCellHeight &&
    !Route.HierBannedEdges[0].Count() && !Route.HierBannedEdges[1].Count() && !Route.HierBannedEdges[2].Count()
#ifdef YR_PATH_BENCHMARK
    && !PathBench::Traffic::edges && !PathBench::baseline
#endif
    ;
#include "game/local_flow.inc"
const bool candidate=span && regular
#ifdef YR_PATH_BENCHMARK
    && !PathBench::Traffic::noCorridor
#endif
    ;
Corridor::Key key{};
Corridor::Lane lane{};
int facing = 0;
bool matched = false;
if (candidate) {
    key = {YR::Navigation::routes.generation, Frame, int(foot->House->HeapID),
        int(ObjectSpeed), int(vehicleType->MZone), dx, dy};
    facing = dx == 0 ? (dy < 0 ? FACING_N : FACING_S) :
        dy == 0 ? (dx < 0 ? FACING_W : FACING_E) :
        dx < 0 ? (dy < 0 ? FACING_NW : FACING_SW) : (dy < 0 ? FACING_NE : FACING_SE);
    matched = corridors.Lookup(key,from.X,from.Y,lane);
#ifdef YR_PATH_BENCHMARK
    ++PathBench::Traffic::candidates;
#endif
}
if (matched) {
    const auto dir = FacingType(lane.facing);
    const Cell delta = AdjacentCell[lane.facing];
    const int stride = delta.X + MAP_CELL_W*delta.Y;
    const int z = CurrentCellHeight;
    auto** prev = from_pptr;
    bool clear = !from_ptr->Ramp && from_ptr->Tube == TUBE_NONE && from_ptr->Passability == PASSABLE_LAND;
    for (int i=1; clear && i<=lane.length; ++i) {
#ifdef YR_PATH_BENCHMARK
        ++PathBench::Traffic::steps;
#endif
        auto** slot = prev + stride;
        auto* tile = *slot;
        const Cell pos(from.X + delta.X*i, from.Y + delta.Y*i);
        if (!tile || tile->CellID != pos || tile->Height != z || tile->IsUnderBridge ||
            tile->Ramp || tile->Tube != TUBE_NONE || tile->Overlay != OVERLAY_NONE ||
            tile->Passability != PASSABLE_LAND || tile->IsPredictedPath) {
            clear=false;
            break;
        }
        const unsigned index = pos.X + MapCellStride * pos.Y;
        if (index >= unsigned(grid_count)) { clear=false; break; }
        const int zone = Map.CellSubzones[index].SubzoneID[SUBZONE_FINE];
        if (unsigned(zone) >= unsigned(Route.Capacity[SUBZONE_FINE]) || fine_final_ids[zone] != Route.UniqueID) {
            clear=false;
            break;
        }
        auto* occupant = tile->Cell_Occupier();
        if (occupant && (occupant->RTTI != RTTI_UNIT || occupant->Next ||
                static_cast<UnitClass*>(occupant)->House != foot->House)) {
            clear=false;
            break;
        }
        const auto move = foot->Can_Enter_Cell(tile,dir,z,*prev,UseLocomotorEnterCheck);
        if (move != MOVE_OK && (move != MOVE_MOVING_BLOCK ||
            Get_Movement_Cost(prev,slot,false,move,foot) != 1.0)) {
            clear=false;
            break;
        }
        prev=slot;
    }
    // Without tubes every step costs >= 1 plus its direction surcharge.
    // On an axis each forward diagonal costs more than a forward axial
    // step, and an off-axis cell has a larger heuristic at equal progress.
    // Thus the straight cell opens the next one first. On a diagonal
    // every straight child strictly lowers g+h and beats its siblings.
    // Revisit this if Create_Node, movement costs or their tie order change.
    if (clear && prev == to_pptr && key.generation == YR::Navigation::routes.generation) {
        // Same direction throughout: both native smoothing passes are no-ops.
        // The direction surcharge is at most .008 * 64, truncated in Path.Cost.
        auto& path = result.Path;
        path.Start = from;
        path.Cost = lane.length;
        path.Length = lane.length+1;
        path.Command = result.Moves;
        path.Height = path.Overlap = nullptr;
        path.LastOverlap = path.LastFixup = Cell(0,0);
        std::fill_n(result.Moves,lane.length,dir);
        result.Moves[lane.length] = result.Moves[lane.length+1] = FACING_NONE;
#ifdef YR_PATH_BENCHMARK
        ++PathBench::Traffic::reused;
        PathBench::Traffic::Raw(path);
        PathBench::Route("raw",foot->Fetch_ID(),from,to,&path);
#endif
        return &path;
    }
}
