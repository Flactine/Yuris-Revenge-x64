// SPDX-License-Identifier: GPL-3.0-or-later
// Included beside the battle canvas functions in tactical.cpp.
namespace GameExtensions::Battle::Marker {
bool DetailScope::Current() const noexcept
{
    return details == this && CurrentBattleCanvas();
}
static bool Allowed(const TechnoClass& unit,bool apparent=false) noexcept {
    if (battleSurface || !LogicalSurface || !TacticalMap || !unit.House ||
        !unit.IsActive || unit.IsInLimbo || !unit.IsVisible || unit.Strength<=0) return false;
    const auto* type=unit.Techno_Type_Class();
    if (!type) return false;
    const auto cell=unit.Get_Cell();
    if (!Map.Is_Valid(cell) || !Visible(!apparent && !Session.MultiplayerObserver && unit.IsDisguisedAs(PlayerPtr),
        unit.Visual_Character()==VISUAL_HIDDEN,Map[cell].Is_Shrouded(),Map[cell].Is_Fogged())) return false;
    return true;
}
static unsigned Flags(const TechnoClass& unit,bool native) noexcept {
    return (unit.IsSelected ? YR_B_MARKER_SELECTED : 0) | (unit.IsMouseHovering ? YR_B_MARKER_HOVER : 0) |
        (native ? YR_B_MARKER_NATIVE : 0) | (Session.MultiplayerObserver ? YR_B_MARKER_OBSERVER : 0) |
        (PlayerPtr && unit.House->Is_Ally(PlayerPtr) ? YR_B_MARKER_ALLY : 0) |
        (PlayerPtr==unit.House ? YR_B_MARKER_OWN : 0);
}
int Bar(const TechnoClass& u,int length,int original) noexcept {
    if (length<0 || length>0x1fffffff || !Enabled(YR_B_BAR_LOCAL) || !Allowed(u)) return original;
    return DecideBar(u,u.House,u.Strength,u.TClass->MaxStrength,Flags(u,length!=0),length,original);
}
namespace {
bool stamping{};
static_assert(sizeof(YR_BMarkerV1)<=sizeof(YR_BFlightV1));
int32_t __cdecl MarkerSprites(const YR_BMarkerRunV1* row) noexcept try {
    if (!details || !battleSurface || !row || row->struct_size<sizeof(*row) ||
        !row->count || row->count>YR_B_MARKER_GLYPHS || unsigned(row->align)>2 ||
        unsigned(row->above)>1 || row->ratio< -1 || row->ratio>10000 || (row->ratio>=0 && row->count!=1) ||
        row->step_x< -512 || row->step_x>512 || row->step_y< -512 || row->step_y>512 ||
        row->x< -4096 || row->x>TacticalRect.Width+4096 || row->y< -4096 || row->y>TacticalRect.Height+4096 ||
        !Resource(row->image,".shp") || !Resource(row->palette,".pal")) return 0;
    const auto key=CanvasProvider();
    if (!key) return 0;
    if (drawingProvider!=key) {drawingProvider=key;remainingPrimitives=128;}
    if (row->count>remainingPrimitives) return 0;
    remainingPrimitives-=row->count;
    if (!AresUI::AllowLocalArt(row->image,row->palette)) return 0;
    const auto* art=static_cast<const ShapeSet*>(AresUI::Shape(row->image));
    if (!art || art->Get_Count()<=0 || art->Get_Width()<=0 || art->Get_Height()<=0) return 0;
    // Phobos uses PALETTE.PAL when the requested custom palette cannot
    // be resolved. Keep the SHP digits (and their spacing) in that case.
    auto* palette=AresUI::Palette(row->palette,NormalDrawer);
    if (!palette) return 0;
    // Reject the whole label before drawing anything. An incomplete font
    // falls back to text once, with no half-drawn digits underneath.
    const bool gauge=row->ratio>=0;
    if (!gauge) for (unsigned i=0;i<row->count;++i)
        if (unsigned(row->frames[i])>=unsigned(art->Get_Count())) return 0;
    const int frame=gauge ? int((int64_t(row->ratio)*(art->Get_Count()-1)+5000)/10000):0;
    Point2D at(row->x,row->y-(row->above ? art->Get_Height():0));
    if (gauge) at.X-=row->align*art->Get_Width()/2;
    // Screen-space run, at most 21 characters. Resolve art once per run.
    for (unsigned i=0;i<row->count;++i) {
        Draw_Shape(*battleSurface,*palette,art,gauge ? frame:row->frames[i],at,TacticalRect,SHAPE_WIN_REL);
        at.X+=row->step_x;at.Y+=row->step_y;
    }
    return 1;
} catch (...) {return 0;}
int32_t __cdecl LocalSelectionLine(int32_t x,int32_t y,int32_t ex,int32_t ey,uint32_t rgb,int32_t dashed) noexcept {
    const auto key=CanvasProvider();
    if (!key || !stamping || (rgb&0xff000000u) || unsigned(dashed)>1 ||
        x<0 || y<0 || ex<0 || ey<0 || x>=TacticalRect.Width || ex>=TacticalRect.Width ||
        y>=TacticalRect.Height || ey>=TacticalRect.Height) return 0;
    if (drawingProvider!=key) {drawingProvider=key;remainingPrimitives=128;}
    if (!remainingPrimitives) return 0;
    --remainingPrimitives;
    const unsigned color=((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&31);
    if (dashed) {
        bool pattern[16]={true,true,true,true,false,false,false,false,true,true,true,true,false,false,false,false};
        // This overload has no clip parameter and takes absolute pixels.
        const auto origin=TacticalRect.Top_Left();
        battleSurface->Draw_Dashed_Line(origin+Point2D(x,y),origin+Point2D(ex,ey),color,pattern,0);
        return 1;
    }
    return battleSurface->Draw_Line(TacticalRect,Point2D(x,y),Point2D(ex,ey),color) ? 1 : 0;
}
int32_t __cdecl LocalStamp(const YR_BLocalShapeV1* row) noexcept try {
    const auto key=CanvasProvider();
    if (!key || !stamping || !row || row->struct_size<sizeof(*row)) return 0;
    if (drawingProvider!=key) { drawingProvider=key; remainingPrimitives=128; }
    if (!remainingPrimitives) return 0;
    --remainingPrimitives;
    if (row->frame<0 || row->x< -4096 || row->x>TacticalRect.Width+4096 ||
        row->y< -4096 || row->y>TacticalRect.Height+4096 ||
        !Resource(row->image,".shp") || !Resource(row->palette,".pal")) return 0;
    if (!AresUI::AllowLocalArt(row->image,row->palette)) return 0;
    const auto* shape=static_cast<const ShapeSet*>(AresUI::Shape(row->image));
    if (!shape || shape->Get_Count()<=0) return 0;
    auto* palette=AresUI::Palette(row->palette,nullptr);
    if (!palette) return 0;
    Draw_Shape(*battleSurface,*palette,shape,row->frame%shape->Get_Count(),Point2D(row->x,row->y),
        TacticalRect,ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL));
    return 1;
} catch (...) { return 0; }
}
ArtPass::ArtPass(const TechnoClass* t,int px,int py) noexcept : actor(t),prior(active),x(px),y(py) {
    if (!actor) return;
    if (actor->IsSelected) Draw(true);
    active=this;
}
ArtPass::~ArtPass() noexcept {
    if (!actor) return;
    active=prior;
    Draw(false);
}
void ArtPass::Draw(bool before) noexcept {
#if defined(YR_X64_DX11)
    // Draw_It and its providers have already returned. The original
    // registration may be gone even when the layer and address survived.
    if (!YR::Display::ActorCurrent(actor)) return;
#endif
    const auto& u=*actor;
    if (!Allowed(u)) return;
    const auto* t=u.TClass;
    auto e=Native(YR_B_VISIBLE_ART,0,u.House,&u);
    e.kind=Flags(u,true) | (before ? YR_B_SELECTION_BEFORE : 0);
    e.position={x,y,0};
    art.weapon_slots=(std::clamp)(t->WeaponCount,2,int(TechnoTypeClass::MAX_WEAPONS));
    if (t->IsVoxel) art.flags|=YR_B_ART_VOXEL;
    if (!before && Rule && u.CanOccupyFire() && !(u.Fetch_RTTI()==RTTI_BUILDING &&
        Garrison::Independent(static_cast<const BuildingClass&>(u)))) {
        art.flags|=YR_B_ART_OCCUPY;
        art.occupy_range=int((std::clamp<int64_t>)(int64_t(u.GetOccupyRangeBonus())+Rule->OccupyWeaponRange,0,INT_MAX/256))*256;
    }
    if (u.Fetch_RTTI()!=RTTI_BUILDING) {
        const auto& foot=static_cast<const FootClass&>(u);
        Point2D ground{};
        auto coord=u.Get_Coord();
        const int height=u.Get_Height_AGL();
        if (u.Fetch_RTTI()==RTTI_AIRCRAFT) coord.Z-=height;
        if (TacticalMap->Coord_To_Pixel(coord,ground)) {
            if (u.Fetch_RTTI()!=RTTI_AIRCRAFT && !GameExtensions::Sea::Submerged(u) && foot.Locomotion)
                ground+=foot.Locomotion->Shadow_Point();
            selection.ground_valid=1;selection.ground_x=ground.X;selection.ground_y=ground.Y;
            selection.airborne=height>0;
            selection.line=LocalSelectionLine;
        }
    }
    art.stamp=LocalStamp;
    e.data.visible_art=&art;
    drawingProvider=0;
    battleSurface=LogicalSurface;
    stamping=true;
#if defined(YR_X64_DX11)
    canvasActor=&u;
#endif
    Reduce(e);
#if defined(YR_X64_DX11)
    canvasActor=nullptr;
#endif
    stamping=false;
    battleSurface=nullptr;
}
int Paint(const TechnoClass& unit,int x,int y,bool native,int phase) noexcept {
    if (!Allowed(unit,true)) return 0;
    const auto* type=unit.Techno_Type_Class();
    auto e=Native(phase ? YR_B_MARKER : YR_B_UNDERLAY,0,unit.House,&unit);
    e.position={x,y,0};
    auto& m=e.data.marker;
    m.flags=Flags(unit,native);
    m.strength=unit.Strength;
    m.maximum=type->MaxStrength;
    m.offset=type->PixelSelectionBracketDelta;
    if (unit.Fetch_RTTI()==RTTI_BUILDING) {
        const auto dimensions=type->Pixel_Dimensions();
        m.left=x-dimensions.X/2; m.right=x+dimensions.X/2;
        m.top=y-dimensions.Y/2-dimensions.Z; m.bottom=y+dimensions.Y/2;
        m.flags|=YR_B_MARKER_BOUNDS;
    }
    const YR_BRenderV1 canvas{TacticalRect.Width,TacticalRect.Height,TacticalMap->TacPixelX,
        TacticalMap->TacPixelY,DrawBattleBatch,BattleStamps,BattleProject,BattleBlend};
    drawingProvider=rasterProvider=0;
    battleSurface=LogicalSurface;
    markerPass=true;
#if defined(YR_X64_DX11)
    canvasActor=&unit;
#endif
    DetailScope scope{unit,*LogicalSurface,TacticalRect.Width,TacticalRect.Height,TacticalRect.X,TacticalRect.Y};
    if (phase) details=&scope;
    if (phase) m.measure=ReadMetric;
    if (phase) m.portrait=Portrait;
    YR_BPointV1 brackets[6];
    if (phase==YR_B_MARKER_AFTER) {
        m.flags|=YR_B_MARKER_SPRITES;
        m.sprites=MarkerSprites;
        if (m.flags&YR_B_MARKER_BOUNDS) {
            const auto& form=*static_cast<const BuildingClass&>(unit).Class;
            const auto dim=form.Lepton_Dimensions();
            const auto fix=TacticalMap->Coord_To_Pixel_Absolute(Coord(-dim.X/2,dim.Y/2,dim.Z));
            const int w=form.Width()*15/2,h=form.Height(false)*15/2,height=form.ZHeight*12;
            const int topX=x+fix.X+3+h*4,topY=y+fix.Y+4-h*2;
            const int px[]={0,-4*h,-4*h,0,4*w,4*w};
            const int py[]={0,2*h,2*h+height,2*(w+h)+height,2*w+height,2*w};
            for (int j=0;j<6;++j) brackets[j]={topX+px[j],topY+py[j],0};
            m.brackets=brackets;
        }
    }
    const int mask=Dispatch(e,canvas,phase);
    if (phase==YR_B_MARKER_AFTER && PlayerPtr && !Session.MultiplayerObserver &&
        unsigned(Map.IsTargettingMode)<unsigned(SuperWeaponTypes.Count()) && Enabled(YR_B_RING)
#if defined(YR_X64_DX11)
        && YR::Display::ActorCurrent(&unit)
#endif
        ) {
        // Reuse this already visible actor: no per-frame object-list scan.
        const auto* sw=SuperWeaponTypes[Map.IsTargettingMode];
        const auto& cfg=sw->SW;
        const bool own=unit.House==PlayerPtr;
        const bool enemy=!PlayerPtr->Is_Ally(unit.House);
        const bool eligible=own ? cfg.AnyDesignator || cfg.Designators.ContainsType(*type) :
            enemy && (cfg.AnyInhibitor || cfg.Inhibitors.ContainsType(*type));
        if (eligible && !unit.Deactivated && !unit.IsUnderEMP() &&
            (unit.Fetch_RTTI()!=RTTI_BUILDING || static_cast<const BuildingClass&>(unit).IsPowerOnline())) {
            auto ring=Native(YR_B_RING,0,unit.House,&unit);ring.kind=4;
            if (Reduce(ring,0,1)
#if defined(YR_X64_DX11)
                && YR::Display::ActorCurrent(&unit)
#endif
                ) {
                const int configured=own ? type->DesignatorRange:type->InhibitorRange;
                const int radius=configured<0 ? type->SightRange:configured;
                if (radius>0) DrawRadialIndicator(unit.Center_Coord(),own ? RGBClass(80,220,120):RGBClass(240,80,80),
                    float(radius),false,true,false,true);
            }
        }
    }
    details=nullptr;
    markerPass=false;
#if defined(YR_X64_DX11)
    canvasActor=nullptr;
#endif
    battleSurface=nullptr;
    return mask;
}
}
