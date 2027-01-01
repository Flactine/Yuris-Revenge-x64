// SPDX-License-Identifier: GPL-3.0-or-later
// Included from control_session.cpp. Input drafts never enter saved state.
#include "heading.h"
#include "heading_guide.h"
#include "game/extension_raster.h"
#include "game/common_space.h"
#include "yrpp_b_api.h"
#include "game/frame_trace.h"
#include "gesture_pixels.h"
#include "yrpp_b3_policy.inc"
#include "formation_tint.h"
#include "formation_pose.h"
#include "observation_runtime.h"
#include "spawnmgr.h"
#include "weapon.h"
#include "bullettype.h"
#include "unit.h"
#include "unittype.h"
#include "infantry.h"
#include "infatype.h"
#include "lightcon.h"
#include "bsurface.h"
#include "stbuffer.h"
#include "_voxel.h"
#include "voxel.h"
#include "ramp.hh"
#include "voxlib.h"
#include "motlib.h"
#include "voxdrsys.h"
#include "_convert.h"
#include "draw.h"
#include "shapeset.h"
#include "filesystem.h"
#include "super_action.h"
#include "directional.h"
#include "airport_exit.h"
#include "cell.h"
#include "aircraft.h"
#include "suprtype.h"
#include "super.h"
#include "event.h"
#include "queue.h"
#include "target.h"
#include "index.h"
#include "flight_path.h"
#include <unordered_map>
#include <charconv>
#include <cstring>
#include "_tactica.h"
#include "_surface.h"
#include "_rect.h"
#include "tactical.h"
#include "dsurface.h"
#include "game/battlefield_camera.h"
#include <cmath>

namespace GameExtensions::Heading {
namespace {
std::unordered_map<int,int> spacing;
std::unordered_map<int,YR_AirRouteV1> routes;
struct GuideOptions { double scale; YR_GuideStyleV1 style; };
std::unordered_map<int,GuideOptions> dragging;
std::unordered_map<int,const ShapeSet*> arrows;
struct Draft {
    int house{-1},slot{-1};
    Cell first{0,0};
    bool drag{};
    int x{},y{};
    DWORD started{};
} draft;
GuideArt::Canvas canvas;
struct Launch {
    HouseClass* owner{};
    Cell first{0,0}, second{0,0};
    int gap{};
    bool spy{};
    const YR_AirRouteV1* options{};
};
const Launch* active{};
const YR_DirectionalV1* Api()
{
    auto* p=Lookup<YR_DirectionalV1>(YR_DIRECTIONAL_SERVICE,1);
    return p && p->spacing && p->route ? p : nullptr;
}
}
namespace {
// Only active-drag sprites are cached; borrowed identities are never dereferenced.
// A paint visits only the cached covered pixels of this slot.
struct Ghost {
    struct Dot { short x,y; uint16_t color; };
    std::vector<Dot> dots;
    GhostPose::CacheKey key{};
    bool ready{};
    Rect bounds{0,0,0,0};
    bool Fail() { ready=false; dots.clear(); bounds=RECT_NONE; return false; }
    bool Build(FootClass& u,const Cell& at,int facing) {
        auto* art=u.TClass;
        if (!art) return Fail();
        const auto& cell=Map[at];
        const bool vehicle=u.Fetch_RTTI()==RTTI_UNIT;
        const VoxelDataStruct* alternate=nullptr;
        bool flatDisguise=false;
        if (vehicle) {
            const auto& unit=static_cast<const UnitClass&>(u);
            auto* base=unit.Class;
            if (!base) return Fail();
            if (base->Harvester && unit.IsDumping && base->UnloadingClass) base=base->UnloadingClass;
            auto* disguise=unit.IsClearlyVisibleTo(PlayerPtr) ? nullptr : unit.GetDisguise(true);
            if (disguise) {
                if (disguise->Fetch_RTTI()!=RTTI_UNITTYPE) return Fail();
                art=static_cast<const UnitTypeClass*>(disguise);
                flatDisguise=disguise!=base && !art->IsVoxel && static_cast<const UnitTypeClass*>(art)->Facings<8;
            } else {
                auto* water=base->WaterImage ? base->Water_Art(cell.Land_Type(),cell.IsUnderBridge) : nullptr;
                alternate=GhostPose::UseChargeArt(unit.Observations!=nullptr,base==unit.Class,water!=nullptr)
                    ? GameExtensions::ChargeModel(u) : nullptr;
                if (GhostPose::UseUnloadArt(alternate!=nullptr,unit.Deployed,base->UnloadingClass!=nullptr)) base=base->UnloadingClass;
                art=water ? water : base;
                if (GhostPose::UseNoSpawnArt(alternate!=nullptr,art==unit.Class,base->NoSpawnAlt,unit.SpawnManager!=nullptr) &&
                    base->SpawnAltVoxel.VoxLib && base->SpawnAltVoxel.MotLib &&
                    // Query only this eligible carrier's nodes once per slot paint;
                    // no maintained dock count exists in the public manager API.
                    !unit.SpawnManager->CountDockedSpawns()) alternate=&base->SpawnAltVoxel;
            }
        }
        const int slope=vehicle && !u.In_Air() && !cell.IsUnderBridge && unsigned(cell.Ramp)<RAMP_COUNT ? int(cell.Ramp) : 0;
        const int house=u.House ? int(u.House->HeapID) : -1;
        const int elevation=vehicle ? u.BarrelPitch.Current().As_Int() : 0;
        const int mode=vehicle && u.Has_Turret_Weapons() && !static_cast<UnitClass&>(u).Class->IsGattling ? u.FUN_0070DCF0() : -1;
        auto* palette=u.GetRemapColour();
        const auto& body=alternate ? *alternate : art->Voxel;
        const void* identity=art->IsVoxel ? static_cast<const void*>(body.VoxLib) : art->Get_Image_Data();
        const auto* weapon=vehicle ? u.Get_Class_Weapon_Data() : nullptr;
        const bool invisible=weapon && weapon->Weapon && weapon->Weapon->Bullet && weapon->Weapon->Bullet->IsInvisible;
        const bool charged=vehicle && u.Has_Turret_Weapons() && !static_cast<UnitClass&>(u).Class->IsGattling;
        const auto* draw=vehicle ? static_cast<const UnitTypeClass*>(art) : nullptr;
        const bool articulated=vehicle && (draw->IsTurretEquipped || (u.Has_Turret_Weapons() && u.FUN_0070DCE0()));
        const bool mapped=!charged || unsigned(mode)<unsigned(draw->ChargerCount);
        const auto* top=vehicle && mapped ? (charged ? &draw->ChargerTurrets[mode] : &draw->AuxVoxel) : nullptr;
        const auto* tube=vehicle && mapped ? (charged ? &draw->ChargerBarrels[mode] : &draw->AuxVoxel2) : nullptr;
        const auto model=[](const VoxelDataStruct* part) {
            return part ? GhostPose::ModelIdentity{part->VoxLib,part->MotLib} : GhostPose::ModelIdentity{};
        };
        const GhostPose::CacheKey next{u.Fetch_ID(),art->Fetch_ID(),facing,slope,house,elevation,mode,
            weapon ? weapon->FireFLH.X : 0,weapon ? weapon->FireFLH.Z : 0,art,identity,palette,
            palette ? palette->Get_Translate_Table() : nullptr,model(&body),model(top),
            model(vehicle && !art->IsVoxel ? &art->AuxVoxel2 : tube),model(vehicle ? &art->AuxVoxel2 : nullptr),
            invisible,flatDisguise,u.Fetch_RTTI()==RTTI_INFANTRY && cell.Land_Type()==LAND_WATER && !cell.IsUnderBridge,
            articulated};
        if (ready && key==next) return !dots.empty();
        ready=false;
        dots.clear();
        key=next;
        if (!palette || !palette->Get_Translate_Table()) return false;
        const auto* mixed=vehicle && !flatDisguise && !art->IsVoxel && art->IsTurretEquipped && art->AuxVoxel2.VoxLib &&
            art->AuxVoxel2.MotLib ? &art->AuxVoxel2 : nullptr;
        std::vector<uint32_t> layers;
        if (art->IsVoxel || mixed) layers.resize(256*256);
        Rect captured=RECT_NONE;
        bool complete=true;
        auto rot=Get_Slope_Matrix(slope);
        rot.Rotate_Z(DirType(facing).As_Radian32());
        const auto capture=[&](const VoxelDataStruct& part,const Matrix3D& transform) {
                auto* model=part.VoxLib;
                auto* motion=part.MotLib;
                if (!model) return true;
                if (!motion || !model->Get_Layer_Count() || model->Get_Layer_Count()>64 ||
                    motion->Get_Frame_Count()<=0 || motion->Get_Layer_Count()<int(model->Get_Layer_Count())) return false;
                const auto view=Get_Isometric_View_Matrix()*transform;
                VoxelDrawSystem::Precalculate_Light(model,0,0,view,VoxelCameraMatrix,VoxelLightSource,3.0f);
                VoxelDrawSystem::Reset();
                // Rebuild only this model's bounded layers at pose zero. Never
                // invoke live Draw_It or touch type caches, recoil or locomotion.
                for (unsigned i=0;i<model->Get_Layer_Count();++i) {
                    const auto& layer=motion->Get_Layer_Matrix(i,0);
                    if (VoxelDrawSystem::Skip_Hidden_HVA(layer)) continue;
                    VoxelDrawSystem::Prep_For_Object(model,i,0,VoxelCameraMatrix*(view*layer));
                }
                if (VoxelDrawSystem::HiddenHVALayers==model->Get_Layer_Count()) return true;
                const auto result=VoxelDrawSystem::Render();
                auto* surface=VoxelDrawSystem::Get_Surface();
                const auto r=result.Bounds;
                if (!surface || surface->Bytes_Per_Pixel()!=1 || r.X<0 || r.Y<0 || r.Width<=0 || r.Height<=0 ||
                    r.Width>surface->Get_Width()-r.X || r.Height>surface->Get_Height()-r.Y ||
                    result.Point.X < -128 || result.Point.Y < -128 ||
                    r.Width>128-result.Point.X || r.Height>128-result.Point.Y) return false;
                const auto* src=static_cast<const unsigned char*>(surface->Lock(Point2D(r.X,r.Y)));
                if (!src) return false;
                captured=Union(captured,Rect(result.Point.X,result.Point.Y,r.Width,r.Height));
                // Capture the bounded part only when its slot cache changes.
                for (int y=0;y<r.Height;++y,src+=surface->Stride())
                    for (int x=0;x<r.Width;++x)
                        if (src[x]) layers[(y+result.Point.Y+128)*256+x+result.Point.X+128]=
                            GhostPose::CoveredPixel(uint16_t(palette->Convert_Pixel(src[x])));
                surface->Unlock();
                return true;
            };
        if (art->IsVoxel) {
            GhostPose::MaterialScope material(VoxelDrawSystem::EnableLighting,VoxelDrawSystem::EnableZBuffer,VoxelNormalTranslateTable);
            if (!body.VoxLib || !capture(body,rot)) return false;
            if (vehicle) {
                auto& unit=static_cast<UnitClass&>(u);
                const auto& draw=*static_cast<const UnitTypeClass*>(art);
                const bool charged=u.Has_Turret_Weapons() && !unit.Class->IsGattling;
                const bool mapped=!charged || unsigned(mode)<unsigned(draw.ChargerCount);
                if (mapped) {
                    auto mount=rot;
                    mount.Translate_X(draw.TurretOffset*PIXELS_PER_LEPTON);
                    auto barrel=mount;
                    const auto origin=barrel.Get_Translation();
                    barrel.Translate(-origin);
                    barrel.Rotate_Y(-u.BarrelPitch.Current().As_Radian32());
                    barrel.Translate(origin);
                    if (articulated) {
                        const auto& top=charged ? draw.ChargerTurrets[mode] : draw.AuxVoxel;
                        const auto& tube=charged ? draw.ChargerBarrels[mode] : draw.AuxVoxel2;
                        const bool ahead=GhostPose::BarrelAhead(DirType(facing).As_Dir4());
                        if ((!ahead && !capture(tube,barrel)) || !capture(top,mount) ||
                            (ahead && !capture(tube,barrel))) return false;
                    } else if (draw.AuxVoxel2.VoxLib) {
                        auto fixed=rot;
                        fixed.Rotate_Y(-(u.BarrelPitch.Current().As_Radian32()-fixed.Get_Y_Rotation()));
                        if (const auto* weapon=u.Get_Class_Weapon_Data(0))
                            fixed.Translate(weapon->FireFLH.X*PIXELS_PER_LEPTON,0,weapon->FireFLH.Z*PIXELS_PER_LEPTON);
                        if (!capture(draw.AuxVoxel2,fixed)) return false;
                    }
                }
            }
        } else {
            const auto* shp=static_cast<const ShapeSet*>(art->Get_Image_Data());
            if (!shp || shp->Get_Count()<=0 || shp->Get_Width()<1 || shp->Get_Height()<1 ||
                shp->Get_Width()>256 || shp->Get_Height()>256) return false;
            const int w=shp->Get_Width(),h=shp->Get_Height();
            int frame=0;
            if (flatDisguise) frame=0;
            else if (u.Fetch_RTTI()==RTTI_INFANTRY) {
                const auto* type=static_cast<const InfantryTypeClass*>(art);
                if (!type->DoControls) return false;
                const auto& seq=type->DoControls[key.swimming ? 0x10 : DO_STAND_READY];
                frame=GhostPose::Frame(seq.Frame,(std::max)(seq.Jump,0),InfantryClass::HumanShape[DirType(facing).As_Dir32()]);
            } else if (vehicle) {
                const auto& type=*static_cast<const UnitTypeClass*>(art);
                const int direction=YR::VehicleShape::BodyFacing(DirType(facing).As_Int(),type.Facings);
                frame=GhostPose::StandingFrame(direction,type.StartStandFrame,type.StandingFrames,type.StartWalkFrame,type.WalkFrames);
            }
            if (unsigned(frame)>=unsigned(shp->Get_Count())) return false;
            std::vector<uint16_t> pixels(size_t(w)*h,0);
            std::vector<uint16_t> coverage(size_t(w)*h,0xffff);
            BSurface canvas(w,h,2,pixels.data());
            BSurface mask(w,h,2,coverage.data());
            const auto draw=[&](int number) {
                Draw_Shape(canvas,*palette,shp,number,Point2D(w/2,h/2),canvas.Get_Rect(),SHAPE_CENTER);
                Draw_Shape(mask,*palette,shp,number,Point2D(w/2,h/2),mask.Get_Rect(),SHAPE_CENTER);
            };
            draw(frame);
            if (vehicle && !flatDisguise && static_cast<const UnitTypeClass*>(art)->IsTurretEquipped) {
                const auto& type=*static_cast<const UnitTypeClass*>(art);
                const int top=GhostPose::TurretFrame(DirType(facing).As_Dir32(),type.WalkFrames,type.Facings);
                const auto barrel=[&] {
                    GhostPose::MaterialScope material(VoxelDrawSystem::EnableLighting,VoxelDrawSystem::EnableZBuffer,VoxelNormalTranslateTable);
                    auto m=rot;
                    m.Translate_X(type.TurretOffset/8);
                    const auto pivot=m.Get_Translation();
                    const auto muzzle=weapon ? Vector3(weapon->FireFLH.X/-8,0,weapon->FireFLH.Z/-8) : Vector3(0,0,0);
                    auto pitch=u.BarrelPitch.Current();
                    if (invisible)
                        pitch=DirType(Dir256(GhostPose::BarrelPitch256(pitch.As_Dir256())));
                    m.Translate(-pivot);
                    m.Translate(-muzzle);
                    m.Rotate_Y(-pitch.As_Radian32());
                    m.Translate(muzzle);
                    m.Translate(pivot);
                    complete=capture(*mixed,m); // A failed barrel keeps the body but must be retried.
                };
                const bool ahead=GhostPose::BarrelAhead(DirType(facing).As_Dir4());
                if (mixed) GhostPose::MergeShape(w,h,pixels.data(),coverage.data(),layers.data());
                if (mixed && !ahead) barrel();
                if (unsigned(top)<unsigned(shp->Get_Count())) {
                    draw(top);
                    if (mixed) GhostPose::MergeShape(w,h,pixels.data(),coverage.data(),layers.data());
                }
                if (mixed && ahead) barrel();
            }
            bounds=Rect(-w/2,-h/2,w,h);
            // Two backgrounds distinguish transparency from every RGB565 color.
            // Only this bounded sprite is decoded, once per cache rebuild.
            if (!mixed) for (int y=0;y<h;++y)
                for (int x=0;x<w;++x)
                    if (pixels[y*w+x]==coverage[y*w+x]) {
                        dots.push_back({short(x-w/2),short(y-h/2),pixels[y*w+x]});
                    }
            if (mixed) captured=Union(captured,bounds);
        }
        if (!layers.empty()) {
            bounds=captured;
            // Compact only the covered rectangle during a pose change. A mixed
            // model must blend once per pixel, regardless of overlapping parts.
            for (int y=bounds.Y;y<bounds.Y+bounds.Height;++y)
                for (int x=bounds.X;x<bounds.X+bounds.Width;++x)
                    if (auto c=layers[(128+y)*256+128+x];c&0x10000u) dots.push_back({short(x),short(y),uint16_t(c)});
        }
        ready=complete && !dots.empty();
        return !dots.empty();
    }
    bool Paint(const Point2D& center,bool valid,bool large) const {
        if (CompositeSurface->Bytes_Per_Pixel()!=2) return false;
        const auto clip=Intersect(TacticalRect,CompositeSurface->Get_Rect());
        const auto dirty=Intersect(clip,Rect(center.X+bounds.X,center.Y+bounds.Y,bounds.Width,bounds.Height));
        if (dirty.Width<=0 || dirty.Height<=0) return true;
        auto* dst=static_cast<unsigned char*>(CompositeSurface->Lock());
        if (!dst) return false;
        const auto stride=CompositeSurface->Stride();
        for (const auto& p:dots) {
            const int x=center.X+p.x,y=center.Y+p.y;
            if (unsigned(x-dirty.X)>=unsigned(dirty.Width) || unsigned(y-dirty.Y)>=unsigned(dirty.Height)) continue;
            auto& pixel=reinterpret_cast<uint16_t*>(dst+y*stride)[x];
            pixel=Tint565(pixel,p.color,valid,large);
        }
        CompositeSurface->Unlock();
        TacticalMap->Register_Dirty_Area(dirty-TacticalRect.TopLeft,false);
        return true;
    }
};
std::vector<Ghost> ghosts;
struct LineOrder {
    int owner{-1},count{},issued{};
    int ids[256]{};
    Cell start{0,0},end{0,0};
    bool drawing{},enabled{},dirty{},custom{},layoutReady{};
    int startX{},startY{},cursorX{},cursorY{},rawX{},rawY{},pixels{};
    unsigned long long registrations[256]{};
    YR_FormationSlotV1 slots[256]{};
    Cell Position(int lane) const {
        if (custom) return Cell(slots[lane].cell.X,slots[lane].cell.Y);
        const auto p=FlightPath::Formation({start.X,start.Y},{end.X,end.Y},lane,count);
        return Cell(p.x,p.y);
    }
    FootClass* Member(int lane) const {
        if (unsigned(lane)>=unsigned(count) || !PlayerPtr || int(PlayerPtr->HeapID)!=owner) return nullptr;
        auto* entry=TargetTracker.Find_Index(ids[lane]);
        auto* obj=entry && entry->Registration==registrations[lane] ? entry->Data : nullptr;
        if (!obj || !obj->Is_Foot() || obj->Fetch_ID()!=ids[lane]) return nullptr;
        auto* unit=static_cast<FootClass*>(obj);
        if (unit->House!=PlayerPtr || !unit->IsActive || unit->IsInLimbo || unit->Strength<=0 ||
            !unit->IsSelected || unit->IsInTransport || unit->IsALoaner || !unit->TClass) return nullptr;
        if (unit->Fetch_RTTI()==RTTI_AIRCRAFT && (unit->CurrentMission==MISSION_ENTER ||
            unit->Get_Height_AGL()<unit->TClass->GetFlightLevel())) return nullptr;
        return unit;
    }
} line;
const YR_FormationV1* FormationPolicy() {
    const auto* api=Api();
    if (!api || api->struct_size<sizeof(YR_FormationV1)) return nullptr;
    const auto* table=reinterpret_cast<const YR_FormationV1*>(api);
    return table->layout && table->budget ? table : nullptr;
}
int32_t __cdecl CheckLane(void* user,int32_t lane,int32_t x,int32_t y) {
    if (user!=&line || unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return 0;
    const Cell at(x,y);
    if (!Map.Is_Valid(at) || !Map.In_Radar(at)) return 0;
    auto* member=line.Member(lane);
    return member && (member->In_Air() || member->Fetch_RTTI()==RTTI_AIRCRAFT ||
        member->Can_Enter_Cell(&Map[at])!=MOVE_NO);
}
void SnapshotFormation() {
    line.dirty=line.layoutReady=line.custom=false;
    line.count=line.issued=0;
    // Only a new gesture or a selection change needs the ordered lanes.
    // Never scan the world or rebuild the list for each preview frame.
    for (int i=0;i<CurrentObject.Count() && line.count<256;++i) {
        auto* obj=CurrentObject[i];
        if (!obj || !obj->Is_Foot()) continue;
        const int id=obj->Fetch_ID();
        auto* entry=TargetTracker.Find_Index(id);
        if (!entry || !entry->Registration || entry->Data!=obj) continue;
        const int slot=line.count++;
        line.ids[slot]=id;
        line.registrations[slot]=entry->Registration;
        if (!line.Member(slot)) --line.count;
    }
    ghosts.clear();
    // K4.3: a single movable unit may still aim its facing with the gesture.
    if (line.count) ghosts.resize(line.count);
    else line.count=0;
}
// Formation.cpp measures the dead zone in physical client pixels, before
// zoom. Crossing a cell edge by one pixel must not order a whole selection.
constexpr bool FormationDrag(int dx,int dy) {
    return dx<=-6 || dx>=6 || dy<=-6 || dy>=6;
}
static_assert(!FormationDrag(5,-5) && FormationDrag(-6,0) && FormationDrag(0,6));
void LayoutFormation(const Cell& end,int x,int y) {
    if (line.dirty) SnapshotFormation();
    const int pixels=int(std::hypot(double(x)-line.startX,double(y)-line.startY));
    if (line.layoutReady && line.end==end && line.pixels==pixels) return;
    line.end=end;
    line.pixels=pixels;
    line.layoutReady=true;
    line.custom=false;
    if (!line.count || end==line.start) return;
    const auto* api=FormationPolicy();
    if (api) line.custom=api->layout({line.start.X,line.start.Y},{end.X,end.Y},
        pixels,line.count,&line,CheckLane,line.slots)==1;
}
}
void ConfigureFormation(const YR_SidebarConfigV2& cfg)
{
    YR_UnitSwitchV1 plan{};
    if (B3::Bind(YR_PLAN_FORMATION,cfg,"General",plan) && plan.enabled<=1) {
        line.enabled=plan.enabled!=0;
        return;
    }
    char text[32]{};
    if (cfg.read && (cfg.read(cfg.context,YR_INI_MAP,"General","FormationMove.Enable",text,sizeof text) ||
        cfg.read(cfg.context,YR_INI_RULES,"General","FormationMove.Enable",text,sizeof text))) {
        text[31]=0;
        line.enabled=!_stricmp(text,"yes") || !_stricmp(text,"true") || !strcmp(text,"1");
    }
}
void FormationSelectionChanged()
{
    if (line.drawing) line.dirty=true;
}
bool BeginFormation(const Cell& start,int x,int y)
{
    if (!line.enabled || !RulesActive() || !PlayerPtr || Map.IsTargettingMode!=SUPER_NONE ||
        Map.PendingObject || !Map.In_Radar(start) || !CurrentObject.Count()) return false;
    line.count=line.issued=0;
    line.owner=PlayerPtr->HeapID;
    line.start=line.end=start;
    line.cursorX=x;line.cursorY=y;
    GesturePixels::read(x,y);
    line.startX=line.rawX=x;line.startY=line.rawY=y;
    SnapshotFormation();
    line.drawing=line.count>0;
    return line.drawing;
}
bool Forming() { return line.drawing; }
void MoveFormationPointer(int x,int y)
{
    // Use the same mapped window messages as BeginFormation / EndFormation.
    // A sampled hardware cursor can be a frame behind or in a different space.
    line.cursorX=x;
    line.cursorY=y;
    GesturePixels::read(x,y);
    line.rawX=x;line.rawY=y;
}
bool EndFormation(const Cell& end,int x,int y)
{
    if (!line.drawing) return false;
    GesturePixels::read(x,y);
    if (!PlayerPtr || line.owner!=int(PlayerPtr->HeapID) || !RulesActive() ||
        !FormationDrag(x-line.startX,y-line.startY) || end==line.start || !Map.In_Radar(end)) line.count=0;
    else LayoutFormation(end,x,y);
    line.drawing=false;
    ghosts.clear();
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
    return true;
}
namespace { bool assigningLine{}; }
void SupersedeFormation()
{
    if (!assigningLine && !line.drawing) line.count=0;
}
void IssueFormation()
{
    if (line.drawing || line.issued>=line.count) return;
    if (!PlayerPtr || line.owner!=int(PlayerPtr->HeapID) || !RulesActive()) { line.count=0; return; }
    int budget=16;
    if (line.custom) {
        const auto* api=FormationPolicy();
        if (!api) { line.count=0;return; }
        budget=api->budget(OutList.Count,MAX_EVENTS);
        if (budget<0 || budget>16) { line.count=0;return; }
        budget=(std::min)(budget,(std::max)(0,MAX_EVENTS/2-int(OutList.Count)));
    }
    const int stop=(std::min)(line.issued+budget,line.count);
    while (line.issued<stop && OutList.Count<MAX_EVENTS-8) {
        const int slot=line.issued++;
        if (line.custom && line.slots[slot].valid!=1) continue;
        auto* unit=line.Member(slot);
        const auto at=line.Position(slot);
        if (unit && Map.Is_Valid(at) && Map.In_Radar(at)) {
            if (unit->Fetch_RTTI()!=RTTI_AIRCRAFT && !unit->In_Air() &&
                static_cast<FootClass*>(unit)->Can_Enter_Cell(&Map[at])==MOVE_NO) continue;
            assigningLine=true;
            const bool sent=unit->Player_Assign_Mission(unit->CanAttackOnTheMove() ? MISSION_ATTACK_MOVE : MISSION_MOVE,
                                        nullptr,&Map[at]);
            assigningLine=false;
            if (GameTrace::effectEvents)
                std::fprintf(GameTrace::effectEvents,"formation-order %d %d %d %d %d\n",
                    Frame,unit->Fetch_ID(),at.X,at.Y,int(sent));
            if (sent && OutList.Count) {
                // Local rules are disabled for network and replay. Carry the
                // direction with the pending order until it actually executes.
                const auto angle=DirType().Direction(line.start.As_Coord(),line.end.As_Coord()).As_Int();
                OutList[OutList.Count-1].Data.MegaMission.IsPlanningEvent=char(32+(((angle+1024)>>11)&31));
            }
        }
    }
}
void Cancel() { ghosts.clear(); draft={}; line.drawing=false; line.count=0; }
namespace {
bool CurrentAim()
{
    return draft.slot>=0 && PlayerPtr && draft.house==PlayerPtr->HeapID &&
        unsigned(draft.slot)<unsigned(PlayerPtr->SuperWeapon.Count()) &&
        Map.IsTargettingMode==(draft.drag ? int(SUPER_NONE) : draft.slot) &&
        !Map.PendingObject && !Map.IsRepairMode && !Map.IsSellMode && !Map.IsPowerMode &&
        !Map.PlaceBeaconMode && RulesActive() && Api();
}
bool SetDirection(EventClass& order,const Cell& at)
{
    if (at==CELL_NONE || at==draft.first || !Map.In_Radar(at) || !Map.In_Radar(draft.first)) return false;
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"heading %d %d %d %d %d %d\n",Frame,draft.slot,
            draft.first.X,draft.first.Y,at.X,at.Y);
    order.Data.Special.Direction=at;
    order.Data.Special.Where=draft.first;
    return true;
}
struct GuideGrid {
    const CellClass* Find(int x,int y) const {
        const Cell at(x,y);
        const auto* cell=YR::Common::Space::Lookup(Map,at);
        return cell && cell->CellID==at ? cell : nullptr;
    }
    bool Playable(const CellClass& cell) const { return Map.In_Radar(cell.CellID); }
    Point2D Project(const Coord& world) const {
        Point2D pixel;
        TacticalMap->Coord_To_Pixel(world,pixel);
        return pixel;
    }
};
}
bool Dragging() { return draft.drag; }
bool AwaitingDirection()
{
    if (draft.drag || draft.slot<0) return false;
    if (CurrentAim()) return true;
    draft={}; // A replacement tool or owner must not inherit this first point.
    return false;
}
void MovePointer(int x,int y) { draft.x=x; draft.y=y; }
bool CancelAim()
{
    if (draft.slot<0) return false;
    const bool held=draft.drag;
    const bool owns=held || Map.IsTargettingMode==draft.slot;
    if (!held && owns) Map.IsTargettingMode=SUPER_NONE;
    draft={}; // ReleaseCapture may re-enter the window handler.
    if (held) Map.Abort_Drag_Select();
    else if (owns) Map.Set_Default_Mouse(MOUSE_NORMAL,false);
    return owns;
}
void Release(const Cell& at)
{
    if (!draft.drag) return;
    if (CurrentAim()) {
        EventClass order(PlayerPtr->HeapID,EventClass::SPECIAL_PLACE,SuperWeaponType(draft.slot),draft.first);
        if (!SetDirection(order,at) || !OutList.Add(order))
            Map.IsTargettingMode=SuperWeaponType(draft.slot); // retry with a fresh first point
    }
    draft={};
}
double GuideScale(const char* text)
{
    if (!text || !*text) return 1.;
    double scale{};
    const auto end=text+std::strlen(text);
    const auto result=std::from_chars(text,end,scale);
    return result.ec==std::errc{} && result.ptr==end && std::isfinite(scale)
        ? std::clamp(scale,.25,4.) : 1.;
}
void Guide(int x,int y)
{
    // A policy may pump input or request another preview. Keep this query's
    // numeric mapping and its shared layout/ghost buffers under one owner.
    static bool guiding{};
    if (guiding || (!line.drawing && draft.slot < 0)) return;
    guiding=true;
    struct PreviewScope {
        bool& active;
        ~PreviewScope() { active=false; }
    } previewScope{guiding};
#if defined(YR_X64_DX11)
    const auto input=YR::Display::Capture_Battlefield_Input_View();
    if (!input.Valid()) return;
#endif
    if (line.drawing && TacticalMap && CompositeSurface && RulesActive()) {
        x=line.cursorX;
        y=line.cursorY;
        if (!FormationDrag(line.rawX-line.startX,line.rawY-line.startY)) return;
#if defined(YR_X64_DX11)
        if (!input.Contains(x,y)) return;
        input.To_Render(x,y);
#endif
        // Pixel_To_Cell subtracts the tactical origin, just as on release.
        const auto dest=TacticalMap->Pixel_To_Cell(Point2D(x,y));
        if (dest==line.start || !Map.In_Radar(dest)) return;
        const auto gestureStart=line.start;
        const int gestureX=line.startX,gestureY=line.startY;
        const int pointerX=line.rawX,pointerY=line.rawY;
        LayoutFormation(dest,pointerX,pointerY);
#if defined(YR_X64_DX11)
        // layout() is external code. Validate before touching any surface,
        // map cell or member; resolve members afresh only after this guard.
        if (!YR::Display::Battlefield_Input_View_Current(input)) return;
#endif
        if (!line.drawing || !TacticalMap || !CompositeSurface || !RulesActive() ||
            !PlayerPtr || line.owner!=int(PlayerPtr->HeapID) || line.dirty ||
            line.start!=gestureStart || line.startX!=gestureX || line.startY!=gestureY ||
            line.rawX!=pointerX || line.rawY!=pointerY || line.end!=dest) return;
        const int face=dest==line.start ? 0 : (DirType().Direction(line.start.As_Coord(),dest.As_Coord()).As_Int()+1024)&0xf800;
        const int vx=dest.X-line.start.X,vy=dest.Y-line.start.Y;
        const double length=(std::max)(1.,std::hypot(2.*(vx-vy),double(vx+vy)));
        const Point2D tip(int(std::round(20.*(vx-vy)/length)),int(std::round(10.*(vx+vy)/length)));
        for (int i=0;i<line.count;++i) {
            const auto at=line.Position(i);
            if (!Map.Is_Valid(at) || !Map.In_Radar(at)) continue;
            Coord c=at.As_Coord();
            c.Z=Map.Get_Height_GL(c)+(Map[at].IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
            Point2D pixel;
            TacticalMap->Coord_To_Pixel(c,pixel);
            const auto center=pixel+TacticalRect.TopLeft;
            auto* member=line.Member(i);
            if (!member) continue;
            auto& unit=*member;
            const bool valid=(!line.custom || line.slots[i].valid==1) &&
                (unit.In_Air() || unit.Fetch_RTTI()==RTTI_AIRCRAFT || unit.Can_Enter_Cell(&Map[at])!=MOVE_NO);
            if (GameTrace::effectEvents)
                std::fprintf(GameTrace::effectEvents,"formation-preview %d %d %d %d %d %d %d\n",
                    Frame,unit.Fetch_ID(),at.X,at.Y,center.X,center.Y,int(valid));
            if ((!line.custom || line.count<=32) && size_t(i)<ghosts.size() && ghosts[i].Build(unit,at,face) &&
                ghosts[i].Paint(center,valid,line.count>32)) continue;
            const int color=!valid ? DSurface::Build_Hicolor_Pixel(255,75,60)
                                                   : DSurface::Build_Hicolor_Pixel(80,255,95);
            CompositeSurface->Draw_Line(TacticalRect,center-Point2D(5,0),center+Point2D(5,0),color);
            CompositeSurface->Draw_Line(TacticalRect,center-Point2D(0,4),center+Point2D(0,4),color);
            if (line.count<=32) CompositeSurface->Draw_Line(TacticalRect,center,center+tip,color);
            TacticalMap->Register_Dirty_Area(Rect(pixel.X-11,pixel.Y-11,23,23),false);
        }
        return;
    }
    if (!draft.drag || !CurrentAim() || !TacticalMap || !CompositeSurface ||
        TacticalRect.Width<=0 || TacticalRect.Height<=0) return;
    const auto options=dragging.find(draft.slot);
    if (options==dragging.end()) return;
    x=draft.x; y=draft.y;
#if defined(YR_X64_DX11)
    if (!input.Contains(x,y)) return;
    input.To_Render(x,y);
#endif
    const Point2D cursor(x,y);
    if (!TacticalRect.Is_Point_Within(cursor)) return;
    const GuideGrid grid;
    const auto* anchor=grid.Find(draft.first.X,draft.first.Y);
    if (!anchor || !grid.Playable(*anchor)) return;
    const Cell dest=TacticalMap->Pixel_To_Cell(cursor);
    const auto* target=grid.Find(dest.X,dest.Y);
    const bool directed=target && dest!=draft.first && grid.Playable(*target);
    const auto start=anchor->As_Coord(),end=directed ? target->As_Coord() : start;
    const auto origin=grid.Project(start),tip=grid.Project(end);
    const auto art=arrows.find(draft.slot);
    const auto* sprite=directed && MouseDrawer && art!=arrows.end() ? art->second : nullptr;
    canvas.Begin(TacticalRect.Width,TacticalRect.Height);
    if (directed) {
        if (GameTrace::effectEvents)
            std::fprintf(GameTrace::effectEvents,"arrow %d %d %d %d %d %d %d %d %d %d\n",
                Frame,draft.slot,draft.first.X,draft.first.Y,dest.X,dest.Y,
                origin.X+TacticalRect.X,origin.Y+TacticalRect.Y,tip.X+TacticalRect.X,tip.Y+TacticalRect.Y);
        if (!sprite) {
            const auto& config=options->second;
            GuideArt::Pattern(start,end,config.scale,config.style,GetTickCount()-draft.started,
                [&](const GuideArt::Polygon& shape,uint32_t ink){ GuideArt::Terrain(canvas,grid,shape,ink); });
        }
        if (canvas.Empty() && origin!=tip) {
            canvas.Stroke(origin,tip);
            if (!sprite) {
                const auto d=tip-origin;
                const double k=(std::min)(.5,13./std::hypot(double(d.X),double(d.Y)));
                for (int sign:{-1,1})
                    canvas.Stroke(tip-Point2D(int(std::lround(k*(d.X+sign*.55*d.Y))),
                        int(std::lround(k*(d.Y-sign*.55*d.X)))),tip);
            }
        }
    }
    canvas.Anchor(origin);
    uint64_t budget=uint64_t(TacticalRect.Width)*TacticalRect.Height;
    canvas.Paint([&](int left,int top,int w,int h,const uint32_t* pixels) {
        const YR_BRasterV1 raster{sizeof(YR_BRasterV1),left,top,w,h,unsigned(w)*unsigned(h),pixels};
        if (YR::Display::Submit_Extension_Raster(*CompositeSurface,TacticalRect,&raster,budget))
            TacticalMap->Register_Dirty_Area(Rect(left,top,w,h),false);
    });
    if (sprite && tip!=origin) {
        const int frame=FlightPath::ArrowFrame(tip.X-origin.X,tip.Y-origin.Y);
        Draw_Shape(*CompositeSurface,*MouseDrawer,sprite,frame,tip,TacticalRect,ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL));
        const int w=sprite->Get_Width(),h=sprite->Get_Height();
        TacticalMap->Register_Dirty_Area(Rect(tip.X-w/2-2,tip.Y-h/2-2,w+4,h+4),false);
    }
}
bool WantsDrag()
{
    const int slot=Map.IsTargettingMode;
    return slot>=0 && dragging.contains(slot) && PlayerPtr && RulesActive() && Api() &&
        !Map.PendingObject && !Map.IsRepairMode && !Map.IsSellMode && !Map.IsPowerMode && !Map.PlaceBeaconMode &&
        unsigned(slot)<unsigned(PlayerPtr->SuperWeapon.Count());
}
void Press(const Cell& cell,int action,int x,int y)
{
    const int slot=Map.IsTargettingMode;
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"aim %d %d %d %d %d\n",Frame,slot,cell.X,cell.Y,int(dragging.contains(slot)));
    if (!WantsDrag()) return;
    const auto* sw=PlayerPtr->SuperWeapon[slot];
    if (sw && sw->Class && action!=ACTION_NONE && action!=ACTION_NO_FORCE_SHIELD &&
        action==sw->Class->Action && Map.In_Radar(cell)) {
        draft={int(PlayerPtr->HeapID),slot,cell,true,x,y,GetTickCount()};
        // Only the first point uses the normal launch cursor and range ring.
        Map.IsTargettingMode=SUPER_NONE;
        Map.Set_Default_Mouse(MOUSE_NORMAL,false);
    }
}
bool Begin()
{
    line={};
    canvas={};
    spacing.clear();
    routes.clear();
    dragging.clear();
    arrows.clear();
    Cancel();
    return RulesActive() && Api();
}
void BindRoute(const SuperWeaponTypeClass& type,const YR_AirRouteV1& route)
{
    if (type.Type!=SUPER_SPY_PLANE && (route.mode!=YR_AIR_HEADING ||
        (type.Type!=SUPER_PARA_DROP && type.Type!=SUPER_AMER_PARA_DROP))) return;
    routes.insert_or_assign(type.Fetch_Heap_ID(),route);
}
const YR_AirRouteV1* RouteOptions(int index)
{
    if (!RulesActive()) return nullptr;
    const auto it=routes.find(index);
    return it!=routes.end() ? &it->second : nullptr;
}
void Type(const YR_SidebarConfigV2& cfg,const SuperWeaponTypeClass& type)
{
    if (type.Type!=SUPER_SPY_PLANE && type.Type!=SUPER_PARA_DROP && type.Type!=SUPER_AMER_PARA_DROP) return;
    YR_GuidePlanV1 plan{};
    const bool bound=B3::Bind(YR_PLAN_GUIDE,cfg,type.Name(),plan) && B3::Text(plan.arrow) &&
        plan.scale>=.25 && plan.scale<=4. && !std::strpbrk(plan.arrow,"/\\:") && !std::strstr(plan.arrow,"..");
    char arrow[128]{};
    if (bound) std::memcpy(arrow,plan.arrow,sizeof(arrow));
    const auto keyArrow="SW.Directional.ArrowSHP";
    if (bound || (cfg.read && (cfg.read(cfg.context,YR_INI_MAP,type.Name(),keyArrow,arrow,sizeof arrow) ||
        cfg.read(cfg.context,YR_INI_RULES,type.Name(),keyArrow,arrow,sizeof arrow)))) {
        arrow[sizeof arrow-1]=0;
        const auto n=std::strlen(arrow);
        if (n>4 && !_stricmp(arrow+n-4,".shp") && !std::strpbrk(arrow,"/\\:") && !std::strstr(arrow,"..")) {
            const auto* shape=static_cast<const ShapeSet*>(FileSystem::LoadFile(arrow,true));
            if (shape && shape->Get_Count()>=256 && shape->Get_Width()>0 && shape->Get_Height()>0)
                arrows.emplace(type.Fetch_Heap_ID(),shape);
        }
    }
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"air-rule %s %d %d\n",type.Name(),type.Fetch_Heap_ID(),
            RouteOptions(type.Fetch_Heap_ID())!=nullptr);
    const auto bindDrag=[&]() {
        GuideOptions options{plan.scale,GuideArt::DefaultStyle};
        YR_GuideStyleV1 style{};
        if (bound && B3::Bind(YR_PLAN_GUIDE_STYLE,cfg,type.Name(),style) && GuideArt::Valid(style))
            options.style=style;
        if (!bound) {
            char value[64]{};
            const char* key="SW.Directional.GuideScale";
            if (!cfg.read || (!cfg.read(cfg.context,YR_INI_MAP,type.Name(),key,value,sizeof value) &&
                !cfg.read(cfg.context,YR_INI_RULES,type.Name(),key,value,sizeof value))) value[0]=0;
            value[sizeof(value)-1]=0;
            options.scale=GuideScale(value);
        }
        dragging.emplace(type.Fetch_Heap_ID(),options);
    };
    if (auto* route=RouteOptions(type.Fetch_Heap_ID())) {
        spacing.emplace(type.Fetch_Heap_ID(),route->spacing);
        if (route->drag) bindDrag();
        return;
    }
    if (auto* api=Api()) {
        const auto gap=api->spacing(&cfg,type.Name());
        if (unsigned(gap)<=512) spacing.emplace(type.Fetch_Heap_ID(),gap);
        else if (api->struct_size>=sizeof(YR_DirectionalDragV1)) {
            const auto* ext=reinterpret_cast<const YR_DirectionalDragV1*>(api);
            const auto drag=ext->drag_spacing ? ext->drag_spacing(&cfg,type.Name()) : -1;
            if (unsigned(drag)<=512) {
                bindDrag();
                spacing.emplace(type.Fetch_Heap_ID(),drag);
            }
        }
    }
}
const wchar_t* BearingPrompt()
{
    return AresCSF::CommandText("MSG:DirectionalSW_Bearing",
        L"Choose the flight direction. Right-click to cancel.",
        L"\u8bf7\u9009\u62e9\u98de\u673a\u98de\u5f80\u7684\u65b9\u5411\uff08\u53f3\u952e\u53d6\u6d88\uff09");
}
bool Aim(EventClass& e)
{
    auto& data=e.Data.Special;
    if (spacing.empty() || !spacing.contains(data.ID) || !RulesActive() || !Api()) { Cancel(); return true; }
    const Cell at(data.Where.X,data.Where.Y);
    if (draft.house!=e.ID || draft.slot!=data.ID) {
        if (dragging.contains(data.ID)) return false;
        draft={e.ID,data.ID,at};
        if (ScenarioActive && PlayerPtr) {
            const auto* prompt=BearingPrompt();
            if (prompt && *prompt)
                Session.Messages.Add_Message(nullptr,0,prompt,PlayerPtr->Scheme,TextPrintType(0x4046),0xe1,false);
        }
        return false;
    }
    // Only retire a two-click draft after the command entered the queue.
    return AwaitingDirection() && SetDirection(e,at);
}
void Dispatch(HouseClass& owner,const EventClass& e)
{
    const auto& data=e.Data.Special;
    const Cell first(data.Where.X,data.Where.Y);
    Launch launch{};
    const auto* previous=active;
    active=nullptr;
    // Only a local offline command may consume the additional heading.
    // Network and replay packets retain the shorter original payload.
    if (!spacing.empty() && &owner==PlayerPtr && RulesActive() && Api() &&
        unsigned(data.ID)<unsigned(owner.SuperWeapon.Count())) {
        const auto it=spacing.find(data.ID);
        const auto* sw=owner.SuperWeapon[data.ID];
        if (it!=spacing.end() && sw && sw->Class) {
            const Cell second(data.Direction.X,data.Direction.Y);
            if (second!=CELL_NONE && second!=first && Map.In_Radar(first) && Map.In_Radar(second)) {
                launch={&owner,first,second,it->second,sw->Class->Type==SUPER_SPY_PLANE};
                launch.options=RouteOptions(data.ID);
                active=&launch;
            }
        }
    }
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"dispatch %d %d %d %d %d %d %d\n",Frame,int(data.ID),first.X,first.Y,
            int(data.Direction.X),int(data.Direction.Y),int(active!=nullptr));
    owner.Place_Special_Blast(SuperWeaponType(data.ID),first);
    active=previous;
}
bool Route(AircraftClass& aircraft,int lane,int count,Cell& entry,AbstractClass*& target)
{
    if (active && GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"air-target %d %d %d %d %d\n",Frame,int(aircraft.House==active->owner),
            target ? int(target->Fetch_RTTI()) : -1,lane,count);
    if (!active || aircraft.House!=active->owner || !target || target->Fetch_RTTI()!=RTTI_CELL) return false;
    const Cell origin=static_cast<CellClass*>(target)->CellID;
    if (active->spy && origin!=active->first) return false;
    const auto* p=Api();
    if (!p) return false;
    YR_HeadingRouteV1 result{};
    const auto inside=[](int32_t x,int32_t y)->int32_t {
        return unsigned(x)<MAP_CELL_W && unsigned(y)<MAP_CELL_H && Map.In_Radar(Cell(x,y));
    };
    const auto& a=active->first;
    const auto& b=active->second;
    if (!p->route({a.X,a.Y},{b.X,b.Y},lane,count,active->spy ? active->gap : 0,inside,&result)) return false;
    double forwardX=b.X-a.X, forwardY=b.Y-a.Y;
    const bool line=active->spy && active->options && active->options->mode==YR_AIR_LINE;
    if (line && active->options->cross && count>1) {
        const double distance=active->options->cross_distance/std::hypot(forwardX,forwardY);
        const YR_HeadingCellV1 through{short(a.X+std::lround(forwardX*distance)),
                                     short(a.Y+std::lround(forwardY*distance))};
        YR_HeadingRouteV1 crossed{};
        bool routed=p->route(result.target,through,0,1,0,inside,&crossed)!=0;
        if (!routed && !inside(through.X,through.Y)) {
            const auto ends=FlightPath::Ray::ray_ends({result.target.X,result.target.Y},{through.X,through.Y},inside);
            if (ends.valid) {
                crossed.target=result.target;
                crossed.entry={short(ends.reverse.x),short(ends.reverse.y)};
                crossed.exit={short(ends.forward.x),short(ends.forward.y)};
                routed=true;
            }
        }
        if (routed) {
            result=crossed;
            forwardX=through.X-result.target.X;
            forwardY=through.Y-result.target.Y;
        }
    }
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"air-path %d %d %d %d %d %d %d\n",Frame,
            result.entry.X,result.entry.Y,result.target.X,result.target.Y,result.exit.X,result.exit.Y);
    const auto valid=[](YR_HeadingCellV1 c) {
        return unsigned(c.X)<MAP_CELL_W && unsigned(c.Y)<MAP_CELL_H && Map.Array[c.X+MAP_CELL_W*c.Y];
    };
    if (!valid(result.target) || !inside(result.target.X,result.target.Y)) return false;
    // The provider returns the first off-map cell. Some maps have no backing
    // CellClass there. Only in that case clip the same ray to its last
    // playable cell, using at most nine bisections per flight endpoint.
    const auto endpoint=[&](YR_HeadingCellV1& point) {
        if (valid(point)) return true;
        if (unsigned(point.X)>=MAP_CELL_W || unsigned(point.Y)>=MAP_CELL_H ||
            inside(point.X,point.Y)) return false;
        const int dx=point.X-result.target.X,dy=point.Y-result.target.Y;
        const int steps=(std::max)(std::abs(dx),std::abs(dy));
        auto at=[&](int i) {
            const auto offset=[&](int d) {
                const int n=(std::abs(d)*i+steps/2)/steps;
                return d<0 ? -n : n;
            };
            return YR_HeadingCellV1{short(result.target.X+offset(dx)),short(result.target.Y+offset(dy))};
        };
        int low=0,high=steps;
        while (low+1<high) {
            const int mid=(low+high)/2;
            const auto test=at(mid);
            if (inside(test.X,test.Y)) low=mid; else high=mid;
        }
        if (!low) return false;
        point=at(low);
        return valid(point);
    };
    if (!endpoint(result.entry) || !endpoint(result.exit)) return false;
    entry=Cell(result.entry.X,result.entry.Y);
    int leptons{};
    if (AirportExit::DistanceFromTarget(aircraft.Techno_Type_Class(),leptons)) {
        // Fixed distances start at the shifted lane target. Negative values
        // invert approach. Out-of-world points retain the normal edge spawn.
        const double dx=-forwardX,dy=-forwardY;
        const double scale=leptons/(256.*std::hypot(dx,dy));
        Cell fixed(result.target.X+int(std::lround(dx*scale)),result.target.Y+int(std::lround(dy*scale)));
        if (unsigned(fixed.X)<MAP_CELL_W && unsigned(fixed.Y)<MAP_CELL_H &&
            Map.Array[fixed.X+MAP_CELL_W*fixed.Y]) entry=fixed;
    }
    if (active->spy) target=&Map[Cell(result.target.X,result.target.Y)];
    aircraft.DirectionalExit=Cell(result.exit.X,result.exit.Y);
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"flight %d %d %d %d %d %d %d %d %d\n",Frame,aircraft.Fetch_ID(),
            int(active->spy),entry.X,entry.Y,result.target.X,result.target.Y,result.exit.X,result.exit.Y);
    if (active->spy && aircraft.Is_Weapon_Equipped()) {
        aircraft.DirectionalStart=Cell(result.target.X,result.target.Y);
        if (line) aircraft.DirectionalRounds=-1; // override the configured spy mission at dispatch
    }
    return true;
}
}
