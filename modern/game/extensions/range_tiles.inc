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
const DisplayLayer& Preview(HouseClass& owner,BuildingTypeClass& target,int x,int y,int w,int h,int refresh) {
    auto& layer=displayLayer;
    if (layer.type==target.HeapID && layer.owner==owner.HeapID && x==layer.x && y==layer.y &&
        w==layer.w && h==layer.h && unsigned(Frame)-unsigned(layer.updated)<unsigned(refresh)) return layer;
    layer.visible.clear();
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
    // Visit projected columns from left to right. Consecutive spans on a
    // scanline can then be combined without sorting on each paint.
    for (int col=1-h;col<w;++col) {
        const int end=(std::min)(h,w-col);
        for (int j=(std::max)(0,-col);j<end;++j) {
            const int k=j*w+j+col;
            if (tiles[k]!=Coverage::Legal && (!bounds.cells[k].allow || bounds.cells[k].deny))
                tiles[k]=Coverage::Outside;
            if (tiles[k]) layer.visible.push_back(k);
        }
    }
    return layer;
}
