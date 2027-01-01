// SPDX-License-Identifier: GPL-3.0-or-later
// Layer storage order is row-major. A footprint origin is valid only when
// every occupied offset fits, none has a veto and at least one has range.
// A green tile can extend outside the range of its own anchor.
void Coverage::classify(const Cell* footprint,std::vector<unsigned char>& tiles) const {
    if (!footprint || *footprint==REFRESH_EOL || w<=0 || h<=0) return;
    const auto index=[&](int i,int j) { return j*w+i; };
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
        bool ok=true,nearby=false;
        for (auto* offset=footprint;*offset!=REFRESH_EOL;++offset) {
            const int u=i+offset->X,v=j+offset->Y;
            if (unsigned(u)>=unsigned(w) || unsigned(v)>=unsigned(h)) { ok=false; break; }
            const int pos=index(u,v);
            if (tiles[pos]==Occupied || cells[pos].deny) { ok=false; break; }
            nearby|=cells[pos].allow!=0;
        }
        if (!ok || !nearby) continue;
        for (auto* offset=footprint;*offset!=REFRESH_EOL;++offset)
            tiles[index(i+offset->X,j+offset->Y)]=Legal;
    }
}
const DisplayLayer& Preview(HouseClass& owner, BuildingTypeClass& target, int x, int y, int w, int h,
    int refresh, YR::ECS::RangeAudience audience)
{
    auto& layer=displayLayer;
    if (layer.audience==audience && layer.type==target.HeapID && layer.owner==owner.HeapID && x==layer.x && y==layer.y &&
        w==layer.w && h==layer.h && unsigned(Frame)-unsigned(layer.updated)<unsigned(refresh)) return layer;
    layer.visible.clear();
    layer.boundaries=0;
    layer.audience=audience;
    layer.type=target.HeapID; layer.owner=owner.HeapID; layer.updated=Frame;
    layer.x=x; layer.y=y; layer.w=w; layer.h=h;
    auto& bounds=rangeWork;
    Project(bounds,owner,target,x,y,w,h);
    if (!bounds.w) { layer.w=layer.h=0; return layer; }
    auto& tiles=layer.tiles;
    tiles.resize(w*h);
    // One read-only terrain/occupant test per viewport tile and refresh, shared
    // by all possible origins. No order, mutation or evacuation is attempted.
    for (int j=0,k=0;j<h;++j) for (int i=0;i<w;++i,++k) {
        const Cell id(x+i,y+j);
        const int slot=id.Y*MAP_CELL_W+id.X;
        auto* cell=unsigned(slot)<unsigned(Map.Array.Length()) && Map.In_Radar(id) ? Map.Array[slot] : nullptr;
        if (!cell || cell->Is_Shrouded() || Map.Is_Fogged(cell->Center_Coord())) {
            bounds.cells[k]={};
            tiles[k]=Coverage::Occupied;
        } else if (!cell->Is_Clear_To_Build(target.Speed,&target,&owner) || (target.ToTile && cell->Land==LAND_ROAD))
            tiles[k]=Coverage::Occupied;
        else tiles[k]=Coverage::Blocked;
    }
    bounds.classify(target.Occupy_List(true),tiles);
    layer.Outline(bounds);
    return layer;
}

void DisplayLayer::Outline(const Coverage& bounds)
{
    static_assert(MAP_CELL_W <= YR::ECS::RangeTile::Axis && MAP_CELL_H <= YR::ECS::RangeTile::Axis);
    // The classification is complete. The only remaining mutation is a
    // non-legal tile becoming Outside, so edge tests are order independent.
    visible.clear();
    boundaries = 0;
    if (w <= 0 || h <= 0 || w > MAP_CELL_W || h > MAP_CELL_H ||
        w != bounds.w || h != bounds.h || tiles.size() < unsigned(w*h) ||
        bounds.cells.size() < unsigned(w*h)) return;
    const auto legal = [&](int i, int j) {
        return unsigned(i) < unsigned(w) && unsigned(j) < unsigned(h) && tiles[j*w+i] == Coverage::Legal;
    };
    // Keep the original column order, without a second pass or a sort.
    for (int col=1-h; col<w; ++col) {
        const int end = (std::min)(h,w-col);
        for (int j=(std::max)(0,-col); j<end; ++j) {
            const int i=j+col, k=j*w+i;
            unsigned sides = 0;
            if (tiles[k] == Coverage::Legal) {
                sides = unsigned(!legal(i-1,j)) | (unsigned(!legal(i,j-1)) << 1) |
                    (unsigned(!legal(i+1,j)) << 2) | (unsigned(!legal(i,j+1)) << 3);
                boundaries += sides != 0;
            } else if (!bounds.cells[k].allow || bounds.cells[k].deny) {
                tiles[k] = Coverage::Outside;
            }
            if (tiles[k]) visible.emplace_back(i, j, tiles[k], sides);
        }
    }
}
