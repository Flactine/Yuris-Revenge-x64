// Read only the static part of the map in the reverse pass. A finite
// distance does not grant permission to enter a cell.
if (tryFlow && regular) {
    using YR::Navigation::LocalFlow;
    auto& field=YR::Navigation::flow;
    const bool horizontal=ax>ay;
    const int length=horizontal ? ax : ay;
    const int axis=horizontal ? (dx>0 ? FACING_E : FACING_W) : (dy>0 ? FACING_S : FACING_N);
    const Cell forward=AdjacentCell[axis];
    const Cell right(-forward.Y,forward.X);
    int offset=-dx*right.X-dy*right.Y;
    const int z=CurrentCellHeight;
    const LocalFlow::Key target{YR::Navigation::routes.generation,Frame,int(foot->House->HeapID),
        int(ObjectSpeed),int(vehicleType->MZone),z,to.X,to.Y,axis};
#ifdef YR_PATH_BENCHMARK
    ++PathBench::Traffic::flowRequests;
    const bool wasReady=field.ready && field.active==target;
#endif
    // The formation's route often stays in a neighbouring subzone
    // until the last few cells. Reject an incompatible merge point
    // before counting demand, then check the entire route on use.
    const auto onRoute=[&](Cell c) {
        const int zone=Map.CellSubzones[c.X+MapCellStride*c.Y].SubzoneID[SUBZONE_FINE];
        return unsigned(zone)<unsigned(Route.Capacity[SUBZONE_FINE]) && fine_final_ids[zone]==Route.UniqueID;
    };
    const auto axial=[&](int n) {
        return Cell(to.X-forward.X*n,to.Y-forward.Y*n);
    };
    if (!onRoute(axial(length-abs(offset))) || !onRoute(axial(length/2))) {
#ifdef YR_PATH_BENCHMARK
        ++PathBench::Traffic::flowZone;
#endif
    } else if (field.Request(target,length,offset)) {
        const auto price=[&](int dir) { return 1000u+unsigned(_facing_costs[dir&7]*1000+0.5f); };
        const unsigned edge[]={price(axis+7),price(axis),price(axis+1)};
        const int samples=field.Extend(length,edge,[&](int n,int t) {
            const int x=to.X-n*forward.X+t*right.X, y=to.Y-n*forward.Y+t*right.Y;
            if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return false;
            const auto* tile=Map.Array[x+y*MAP_CELL_W];
            return tile && tile->Height==z && !tile->Ramp && !tile->IsUnderBridge &&
                tile->Tube==TUBE_NONE && tile->Passability==PASSABLE_LAND &&
                tile->Overlay==OVERLAY_NONE && Ground[tile->Land_Type()].Cost[ObjectSpeed]>0;
        });
#ifdef YR_PATH_BENCHMARK
        PathBench::Traffic::flowBuilt+=!wasReady;
        PathBench::Traffic::flowSamples+=samples;
        ++PathBench::Traffic::flowLookups;
#else
        (void)samples;
#endif
        // On uniform edges the lowest g+h advances diagonally until
        // aligned, then axially. With <=64 steps a one-cell deviation
        // raises h by more than the largest possible .007 saving. Leave
        // detours and every non-unit dynamic edge to the native queue.
        const auto& start=field.At(length,offset);
        bool clear=start.direct && int(start.cost/1000)==length;
#ifdef YR_PATH_BENCHMARK
        if (!clear) ++PathBench::Traffic::flowTerrain;
#endif
        FacingType moves[LocalFlow::Depth];
        auto** prev=from_pptr;
        Cell pos=from;
        for (int n=length; clear && n>0; --n) {
            const int turn=field.At(n,offset).step;
            const auto dir=FacingType((axis+turn+8)&7);
            offset+=turn;
            pos=pos+AdjacentCell[dir];
            auto** slot=&Map.Array[pos.X+pos.Y*MAP_CELL_W];
            auto* tile=*slot;
            if (!tile || tile->CellID!=pos || tile->Height!=z || tile->Ramp || tile->IsUnderBridge ||
                tile->Tube!=TUBE_NONE || tile->Passability!=PASSABLE_LAND ||
                tile->Overlay!=OVERLAY_NONE || tile->IsPredictedPath) {
#ifdef YR_PATH_BENCHMARK
                ++PathBench::Traffic::flowTerrain;
#endif
                clear=false;
                break;
            }
            if (!onRoute(pos)) {
#ifdef YR_PATH_BENCHMARK
                ++PathBench::Traffic::flowZone;
#endif
                clear=false;
                break;
            }
            const auto move=foot->Can_Enter_Cell(tile,dir,z,*prev,UseLocomotorEnterCheck);
            if (move!=MOVE_OK && (move!=MOVE_MOVING_BLOCK ||
                Get_Movement_Cost(prev,slot,false,move,foot)!=1.0)) {
#ifdef YR_PATH_BENCHMARK
                ++PathBench::Traffic::flowBlocked;
#endif
                clear=false;
                break;
            }
            moves[length-n]=dir;
            prev=slot;
        }
        if (clear && prev==to_pptr && target.generation==YR::Navigation::routes.generation) {
            auto& path=result.Path;
            std::copy_n(moves,length,result.Moves);
            unsigned int heights[LocalFlow::Depth+1];
            std::fill_n(heights,length,unsigned(z));
            heights[length]=0;
            path.Start=from;
            path.Cost=length;
            path.Length=length+1;
            path.Command=result.Moves;
            path.Height=heights;
            path.Overlap=nullptr;
            path.LastOverlap=path.LastFixup=Cell(0,0);
            result.Moves[length]=FACING_NONE;
#ifdef YR_PATH_BENCHMARK
            ++PathBench::Traffic::flowHits;
            PathBench::Traffic::Raw(path);
            PathBench::Route("raw",foot->Fetch_ID(),from,to,&path);
#endif
            Cut_Corners(&path,foot);
            Optimize_Moves(&path,foot);
            path.Height=nullptr;
            return &path;
        }
    }
}
