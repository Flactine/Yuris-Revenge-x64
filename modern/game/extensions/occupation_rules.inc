// SPDX-License-Identifier: GPL-3.0-or-later
// Queue only cells which acquired a reservation without an object, or lost
// their last object. A single bit coalesces all changes on both decks.
static bool NeedsCheck(const CellClass& c) {
    return (!c.OccupierPtr && c.Flag.Composite) || (!c.BridgeOccupierPtr && c.BridgeFlag.Composite);
}
void WatchOccupation(const CellClass& c) {
    if (!session.cleanAir || !NeedsCheck(c) || session.initialOccupancy || !Active()) return;
    const auto cell=c.CellID;
    if (unsigned(cell.X)>=MAP_CELL_W || unsigned(cell.Y)>=MAP_CELL_W) return;
    const unsigned key=cell.Y*MAP_CELL_W+cell.X;
    const uint64_t mask=uint64_t(1)<<(key&63);
    auto& bits=session.watched[key>>6];
    if (bits&mask) return;
    session.pending.push_back(key);
    bits|=mask;
}
static unsigned Reservations(Cell cell,bool bridge,unsigned old) {
    const unsigned wanted=old&63;
    if (!wanted) return 0;
    unsigned keep=0;
    // An empty cell can be the next step of an adjacent mover. The two-cell
    // radius and separate bridge roster match the original reservation check.
    for (int y=cell.Y-2;y<=cell.Y+2;++y) for (int x=cell.X-2;x<=cell.X+2;++x) {
        if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_W) continue;
        const int key=y*MAP_CELL_W+x;
        auto* neighbor=key<Map.Array.Length() ? Map.Array[key] : nullptr;
        if (!neighbor) continue;
        for (auto* object=neighbor->Cell_Occupier(bridge);object;object=object->Next) {
            const auto kind=object->Fetch_RTTI();
            const unsigned bits=kind==RTTI_INFANTRY ? 31u : kind==RTTI_UNIT ? 32u : 0u;
            if (!(wanted&bits&~keep)) continue;
            auto* foot=static_cast<FootClass*>(object);
            if (!foot->Locomotion) continue;
            const Coord head=foot->Locomotion->Head_To_Coord();
            if (head!=COORD_NONE && head.As_Cell()==cell) keep|=wanted&bits;
            if (keep==wanted) return keep;
        }
    }
    return keep;
}
void CheckOccupation() {
    const int interval=AirBarrierDelay();
    if (interval<=0 || Frame%interval || !Map.Array.Length()) return;
    if (session.initialOccupancy) {
        // There is no saved dirty set. Only the first enabled check after
        // binding needs to discover reservations which predate the callbacks.
        session.initialOccupancy=false;
        for (int i=0;i<Map.Array.Length();++i) if (auto* c=Map.Array[i];c && NeedsCheck(*c)) WatchOccupation(*c);
    }
    size_t used=0;
    for (unsigned key:session.pending) {
        auto* c=key<unsigned(Map.Array.Length()) ? Map.Array[key] : nullptr;
        if (c) {
            if (!c->OccupierPtr && c->Flag.Composite) {
                c->Flag.Composite=static_cast<unsigned char>(Reservations(c->CellID,false,c->Flag.Composite));
                if (!(c->Flag.Composite&31)) c->InfType=HOUSE_NONE;
            }
            if (!c->BridgeOccupierPtr && c->BridgeFlag.Composite) {
                c->BridgeFlag.Composite=static_cast<unsigned char>(Reservations(c->CellID,true,c->BridgeFlag.Composite));
                if (!(c->BridgeFlag.Composite&31)) c->BridgeInfType=HOUSE_NONE;
            }
            if (NeedsCheck(*c)) { session.pending[used++]=key; continue; }
        }
        session.watched[key>>6]&=~(uint64_t(1)<<(key&63));
    }
    session.pending.resize(used);
}
void ObstacleChanged(const BuildingClass& site,Cell origin,bool removed) {
    const auto* b=BuildingPolicy(site.Class);
    if (!b || !b->obstacle || !Map.CellZones || !Map.Zones[MZONE_NORMAL]) return;
    // Re-evaluate only actual foundation cells. A rectangle would include
    // passable holes and miss irregular foundations. Batch subzones once.
    DynamicVectorClass<Cell> changed;
    for (auto* p=site.Occupy_List();p && *p!=REFRESH_EOL;++p) {
        const auto here=origin+*p;
        if (!Map.In_Radar(here)) continue;
        auto& tile=Map[here];
        const auto before=tile.Passability;
        tile.Recalc_Passability();
        if (before==tile.Passability) continue;
        if (removed) Map.Update_Cell_Zone(here);
        else Map.Update_Cell_Zone_Constructively(here);
        changed.Add(here);
    }
    if (Map.CellSubzones && changed.Count()) Map.Recalc_Cells_In_List(changed);
}
