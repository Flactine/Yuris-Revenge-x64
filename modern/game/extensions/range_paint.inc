// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled only for the native tactical view. Projection is screen-local.
static void Draw_Placement_Range(Tactical& view,BuildingTypeClass& form,const GameExtensions::RuleViews::PlacementGrid& grid)
{
    namespace range=GameExtensions::BuildRange;
    if (!grid.fill || range::Unlimited(PlayerPtr,&form) || !TacticalRect.Is_Valid() ||
        form.ToTile || *form.PowersUpBuilding || GameExtensions::RuleViews::ExtendedUpgrade(form.Name())) return;
    // Project the four viewport corners, including the terrain elevation margin
    // and a full footprint on either side. Scrolling changes the cache key.
    int l=MAP_CELL_W,t=MAP_CELL_H,r=-1,b=-1;
    for (int x:{0,TacticalRect.Width}) for (int y:{0,TacticalRect.Height+16*ISO_TILE_PIXEL_H/2}) {
        const auto xy=view.Pixel_To_Lepton(Point2D(view.TacPixelX+x,view.TacPixelY+y));
        const int cx=xy.X/CELL_LEPTON,cy=xy.Y/CELL_LEPTON;
        l=(std::min)(l,cx); r=(std::max)(r,cx);
        t=(std::min)(t,cy); b=(std::max)(b,cy);
    }
    l=(std::max)(0,l-1-form.Width()); r=(std::min)(MAP_CELL_W-1,r+1+form.Width());
    t=(std::max)(0,t-1-form.Height()); b=(std::min)(MAP_CELL_H-1,b+1+form.Height());
    if (r<l || b<t) return;
    const auto& layer=range::Preview(*PlayerPtr,form,l,t,r-l+1,b-t+1,grid.refresh);
    if (layer.visible.empty()) return;

    struct Span { int a{},end{},color=-1; };
    struct Edge { Point2D start,end; };
    // Only screen-sized numeric scratch survives a draw. No game/DLL pointers.
    static std::vector<Span> rows;
    static std::vector<Edge> edges;
    rows.assign(TacticalRect.Height,Span{});
    edges.clear();
    const auto rgb=[&](int i) {
        auto* c=grid.colors[i];
        return RGBClass(c[0],c[1],c[2]);
    };
    const RGBClass colors[]{rgb(0),rgb(1),rgb(2)};
    const auto flush=[&](int y,const Span& s) {
        if (s.color>=0 && s.end>s.a)
            LogicalSurface->Fill_Rect_Trans(Rect(TacticalRect.X+s.a,TacticalRect.Y+y,s.end-s.a,1),colors[s.color],grid.opacity);
    };
    const auto green=[&](int i,int j) {
        return unsigned(i)<unsigned(layer.w) && unsigned(j)<unsigned(layer.h) &&
            layer.tiles[j*layer.w+i]==range::Coverage::Legal;
    };
    constexpr int half=ISO_TILE_PIXEL_H/2;
    for (int k:layer.visible) {
        const int i=k%layer.w,j=k/layer.w;
        const Cell at(l+i,t+j);
        const auto& cell=Map[at];
        Point2D c;
        if (cell.Is_Shrouded() || Map.Is_Fogged(cell.Center_Coord()) ||
            !view.Coord_To_Pixel(cell.Center_Coord(),c) || c.X<-2*half || c.X>TacticalRect.Width+2*half ||
            c.Y<-half || c.Y>TacticalRect.Height+half) continue;
        const auto state=layer.tiles[k];
        const int color=grid.Color(state);
        // Adjacent diamonds share the same half-open edge. Coalesce like
        // runs before submitting alpha fills to the native primitive batch.
        const int top=(std::max)(0,c.Y-half),bottom=(std::min)(TacticalRect.Height,c.Y+half);
        for (int y=top;y<bottom;++y) {
            const int dx=2*half-std::abs(2*(y-c.Y)+1);
            const int a=(std::max)(0,c.X-dx),end=(std::min)(TacticalRect.Width,c.X+dx);
            if (end<=a) continue;
            auto& row=rows[y];
            if (row.color==color && a<=row.end) row.end=(std::max)(row.end,end);
            else { flush(y,row); row={a,end,color}; }
        }
        if (state!=range::Coverage::Legal) continue;
        const Point2D n(c.X,c.Y-half),e(c.X+2*half,c.Y),s(c.X,c.Y+half),w(c.X-2*half,c.Y);
        if (!green(i-1,j)) edges.push_back({w,n});
        if (!green(i,j-1)) edges.push_back({n,e});
        if (!green(i+1,j)) edges.push_back({e,s});
        if (!green(i,j+1)) edges.push_back({s,w});
    }
    for (int y=0;y<TacticalRect.Height;++y) flush(y,rows[y]);
    const int white=DSurface::Build_Hicolor_Pixel(255,255,255);
    for (const auto& edge:edges) {
        const Point2D d=edge.end-edge.start;
        for (int i=0;i<6;i+=2) {
            const auto p=[&](int f) { return edge.start+Point2D(d.X*f/6,d.Y*f/6); };
            LogicalSurface->Draw_Line(TacticalRect,p(i),p(i+1),white);
        }
    }
}
