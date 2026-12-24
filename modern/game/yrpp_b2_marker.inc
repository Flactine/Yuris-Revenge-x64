// SPDX-License-Identifier: GPL-3.0-or-later
// Included beside the battle canvas functions in tactical.cpp.
namespace GameExtensions::Battle::Marker {
static bool Allowed(const TechnoClass& unit) noexcept {
    if (battleSurface || !LogicalSurface || !TacticalMap || !unit.House ||
        !unit.IsActive || unit.IsInLimbo || !unit.IsVisible || unit.Strength<=0) return false;
    const auto* type=unit.Techno_Type_Class();
    if (!type) return false;
    const auto cell=unit.Get_Cell();
    if (!Map.Is_Valid(cell) || !Visible(!Session.MultiplayerObserver && unit.IsDisguisedAs(PlayerPtr),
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
int32_t __cdecl LocalStamp(const YR_BLocalShapeV1* row) noexcept try {
    const auto key=LocalProvider();
    if (!key || !stamping || !battleSurface || !row || row->struct_size<sizeof(*row)) return 0;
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
ArtPass::~ArtPass() noexcept {
    if (!actor) return;
    active=prior;
    const auto& u=*actor;
    if (!Allowed(u)) return;
    const auto* t=u.TClass;
    auto e=Native(YR_B_VISIBLE_ART,0,u.House,&u);
    e.kind=Flags(u,true);
    e.position={x,y,0};
    art.weapon_slots=(std::clamp)(t->WeaponCount,2,int(TechnoTypeClass::MAX_WEAPONS));
    if (t->IsVoxel) art.flags|=YR_B_ART_VOXEL;
    if (Rule && u.CanOccupyFire() && !(u.Fetch_RTTI()==RTTI_BUILDING &&
        Garrison::Independent(static_cast<const BuildingClass&>(u)))) {
        art.flags|=YR_B_ART_OCCUPY;
        art.occupy_range=int((std::clamp<int64_t>)(int64_t(u.GetOccupyRangeBonus())+Rule->OccupyWeaponRange,0,INT_MAX/256))*256;
    }
    art.stamp=LocalStamp;
    e.data.visible_art=&art;
    drawingProvider=0;
    battleSurface=LogicalSurface;
    stamping=true;
    Reduce(e);
    stamping=false;
    battleSurface=nullptr;
}
int Paint(const TechnoClass& unit,int x,int y,bool native,int phase) noexcept {
    if (!Allowed(unit)) return 0;
    const auto* type=unit.Techno_Type_Class();
    auto e=Native(phase ? YR_B_MARKER : YR_B_UNDERLAY,0,unit.House,&unit);
    e.position={x,y,0};
    auto& m=e.data.marker;
    m.flags=Flags(unit,native);
    m.strength=unit.Strength;
    m.maximum=type->MaxStrength;
    m.offset=type->PixelSelectionBracketDelta;
    const YR_BRenderV1 canvas{TacticalRect.Width,TacticalRect.Height,TacticalMap->TacPixelX,
        TacticalMap->TacPixelY,DrawBattleBatch,BattleStamps,BattleProject,BattleBlend};
    drawingProvider=rasterProvider=0;
    battleSurface=LogicalSurface;
    markerPass=true;
    DetailScope scope{unit,*LogicalSurface,TacticalRect.Width,TacticalRect.Height,TacticalRect.X,TacticalRect.Y};
    if (phase) details=&scope;
    if (phase) m.measure=ReadMetric;
    if (phase) m.portrait=Portrait;
    const int mask=Dispatch(e,canvas,phase);
    details=nullptr;
    markerPass=false;
    battleSurface=nullptr;
    return mask;
}
}
