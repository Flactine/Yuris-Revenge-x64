// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "placing.h"
#include "yrpp_b2_followup_access.h"
#include "placement_forms.h"
#include "velocity.h"
#include "build_limits.h"
#include "../engine_lifetime.h"
extern CCINIClass RA2MDINI;
#include "rule_views.h"
#include "construction_cover.h"
#include "placing_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_build.h"
#include "placing_selection.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "techno_policy.h"
#include "production_lines.h"
#include "line_placement.h"
#include "site.h"
#include "globals.h"
#include "ccini.h"
#include "_rules.h"
#include "house.h"
#include "factory.h"
#include "building.h"
#include "builtype.h"
#include "foot.h"
#include "unit.h"
#include "animtype.h"
#include "infatype.h"
#include <charconv>
#include "unittype.h"
#include <unordered_map>
#include "cell.h"
#include "_map.h"
#include "mouse.h"
#include "session.h"
#include "vox.h"
#include "inline.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace GameExtensions::Placing {
namespace {
struct Request {
    int owner, product, order, category;
    bool naval;
    Cell origin;
    uint32_t started;
};
std::vector<Request> pending;
std::unordered_map<const TechnoTypeClass*,Visual> visuals;
bool enabled{};
uint64_t placingRevision{};
const PhobosPlacingAutoV1* autoPolicy{};
Selection::Selector candidatePolicy{};
int replaying=-1;

const PhobosPlacingV1* Api() {
    const auto* p=Lookup<PhobosPlacingV1>(PH_PLACING_SERVICE,1);
    return p && p->assign && p->schedule ? p : nullptr;
}
bool Ordinary(const BuildingTypeClass& type) {
    return enabled && !Debug_Map && !ScenarioInit && RulesActive() &&
        !type.IsCanPlaceAnywhere && !*type.PowersUpBuilding && !type.ToTile && !type.ToOverlay &&
        !type.IsGate && !type.IsLaserFence && !type.IsLaserFencePost && !type.IsFirestormWall && !type.IsWall;
}
bool Eligible(const BuildingTypeClass& type,const HouseClass& h) {
    return &h==PlayerPtr && Ordinary(type);
}
bool Movable(FootClass& unit,HouseClass& h) {
    if (!unit.House || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0 ||
        unit.IsOnBridge || unit.IsInTransport || unit.Transporter || unit.IsDeploying ||
        unit.Is_Immobilized() || unit.Deactivated || unit.TemporalTargetingMe ||
        unit.BunkerLinkedItem || unit.SlaveOwner) return false;
    if (unit.RTTI==RTTI_UNIT && unit.CurrentMission==MISSION_UNLOAD &&
        static_cast<UnitClass&>(unit).Class && static_cast<UnitClass&>(unit).Class->DeploysInto) return false;
    if (!unit.House->Is_Ally(&h) && !(Session.Type==GAME_NORMAL &&
        unit.House->Is_Human_Player() && h.Is_Human_Player())) return false;
    const auto* type=unit.Techno_Type_Class();
    return type && type->MaxSpeed>0 && !type->IsTrain && !type->Spawned &&
        !TechnoFlag(type,PH_NO_MANUAL_MOVE) && (&h!=PlayerPtr || unit.House!=&h || unit.Can_Player_Move());
}

// The ground test skips no terrain restrictions. Inspect the entire local
// chain before planning: a friendly infantryman can hide an enemy on the same cell.
bool CanVacate(const CellClass& tile,BuildingTypeClass& type,HouseClass& h,
               Selection::Batch* batch,const UnitClass* deployer=nullptr) {
    if (!tile.OccupierPtr || !tile.Is_Clear_To_Build(type.Speed,&type,&h,nullptr,true)) return false;
    bool blocker=false;
    for (auto* obj=tile.OccupierPtr;obj;obj=obj->Next) {
        if (obj==deployer || GameExtensions::RuleViews::CanCover(obj)) continue;
        blocker=true;
        if (obj->RTTI!=RTTI_INFANTRY && obj->RTTI!=RTTI_UNIT) return false;
        auto& u=*static_cast<FootClass*>(obj);
        if (!Movable(u,h)) return false;
        if (batch) {
            uint32_t motion = u.NavCom ? YR_FOOT_HAS_DESTINATION : 0u;
            // No destination already implies a candidate. Keep the native
            // short circuit, including for idle units with no locomotor.
            if (motion && u.Locomotion && u.Locomotion->Is_Moving_Now()) motion |= YR_FOOT_MOVING;
            batch->Add(&u,{obj->RTTI==RTTI_INFANTRY ? YR_TECHNO_INFANTRY : YR_TECHNO_UNIT,motion,0});
        }
    }
    return blocker;
}
enum class State { Clear, Waiting, Impossible };
int Index(Cell c) { return int(c.Y)*MAP_CELL_W+c.X; }

// Only build this graph when a placement command actually needs to move
// blockers. Candidate cells are the one-cell border of the true foundation,
// including concave edges. No world object scans or random draws.
bool Evacuate(const PhobosPlacingV1& api,BuildingTypeClass& type,Cell origin,
              std::vector<FootClass*>& units) {
    if (units.size()>1) {
        std::sort(units.begin(),units.end(),[](const auto* a,const auto* b){return a->Fetch_ID()<b->Fetch_ID();});
        units.erase(std::unique(units.begin(),units.end()),units.end());
    }
    std::vector<int> footprint, border;
    for (auto* p=type.Occupy_List(true); *p!=REFRESH_EOL; ++p)
        footprint.push_back(Index(origin+*p));
    std::sort(footprint.begin(),footprint.end());
    for (const int pos:footprint) {
        const Cell center=Map.Array[pos]->CellID;
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
            const Cell at=center+Cell(x,y);
            if (!Map.Is_Valid(at) || std::binary_search(footprint.begin(),footprint.end(),Index(at))) continue;
            border.push_back(Index(at));
        }
    }
    std::sort(border.begin(),border.end());
    border.erase(std::unique(border.begin(),border.end()),border.end());
    std::erase_if(border,[](int index) {
        const auto& tile=*Map.Array[index];
        return tile.OccupierPtr || tile.BridgeOccupierPtr || (tile.Flag.Composite&0x3f) ||
            !Map.In_Local_Radar(&tile,true) || tile.Is_Bridge_Here();
    });
    if (border.size()<units.size()) return false;
    std::vector<uint32_t> offsets{0}, choices, destinations(units.size(),UINT32_MAX);
    for (auto* unit:units) {
        const Cell from=unit->Get_Cell();
        const auto start=choices.size();
        for (uint32_t i=0;i<border.size();++i) {
            const auto* tile=Map.Array[border[i]];
            if (unit->Can_Enter_Cell(tile,FACING_NONE,-1,nullptr,false)==MOVE_OK &&
                unit->Is_In_Same_Zone(Coord(tile->CellID))) choices.push_back(i);
        }
        if (start==choices.size() || choices.size()>UINT32_MAX) return false;
        const auto distance=[&](uint32_t index) {
            const Cell c=Map.Array[border[index]]->CellID;
            const int dx=c.X-from.X, dy=c.Y-from.Y;
            return dx*dx+dy*dy;
        };
        std::sort(choices.begin()+start,choices.end(),[&](uint32_t a,uint32_t b){
            const int da=distance(a), db=distance(b);
            return da!=db ? da<db : a<b;
        });
        offsets.push_back(uint32_t(choices.size()));
    }
    if (api.assign(uint32_t(units.size()),uint32_t(border.size()),uint32_t(choices.size()),
                   offsets.data(),choices.data(),destinations.data())!=1) return false;
    if (!Selection::ValidAssignment(offsets,choices,destinations,border.size())) return false;
    for (size_t i=0;i<units.size();++i) {
        auto& u=*units[i];
        auto* dest=Map.Array[border[destinations[i]]];
        if (u.NavCom==dest && u.MissionQueue==MISSION_MOVE) continue;
        u.QueueMission(MISSION_MOVE,true);
        u.Assign_Destination(dest,true);
    }
    return true;
}

Selection::Selector CandidatePolicy() {
    return placingRevision==GameModule().ServiceRevision() ? candidatePolicy : nullptr;
}

State Scan(HouseClass& h,BuildingTypeClass& type,Cell origin,
           std::vector<FootClass*>* stationary,const UnitClass* deployer) {
    const auto* p=type.Occupy_List(true);
    if (!p || *p==REFRESH_EOL || origin==CELL_NONE) return State::Impossible;
    Selection::Batch batch(stationary,stationary ? CandidatePolicy() : nullptr);
    bool occupied=false;
    for (; *p!=REFRESH_EOL; ++p) {
        const Cell at=origin+*p;
        if (!Map.Is_Valid(at)) return State::Impossible;
        auto& tile=Map[at];
        if (tile.Is_Clear_To_Build(type.Speed,&type,&h,deployer)) continue;
        if (!CanVacate(tile,type,h,stationary ? &batch : nullptr,deployer)) return State::Impossible;
        occupied=true;
    }
    batch.Flush();
    return occupied ? State::Waiting : State::Clear;
}

State Inspect(const PhobosPlacingV1& api,HouseClass& h,BuildingTypeClass& type,Cell origin,bool move,bool retry=false) {
    std::vector<FootClass*> units;
    const auto state=Scan(h,type,origin,move ? &units : nullptr,nullptr);
    if (state==State::Impossible) return state;
    const bool occupied=state==State::Waiting;
    // A PLACE event may run after the original click has lost its range or
    // visibility. Revalidate before issuing even the first movement order.
    if (occupied || retry) {
        const auto* list=type.Occupy_List(true);
        if (!Map.Passes_Proximity_Check(&type,HousesType(h.HeapID),list,origin) ||
            !Map.Passes_Shroud_Check(&type,HousesType(h.HeapID),list,origin)) return State::Impossible;
    }
    if (!occupied) return State::Clear;
    if (!units.empty() && !Evacuate(api,type,origin,units)) return State::Impossible;
    return State::Waiting;
}

// Timers live on the active native mission / factory, never on a house-wide
// scan. A product owns its retry even when two yards finish the same type.
struct Retry {
    int owner, type, mission;
    Cell origin;
    uint32_t start, lastMove, delay;
};
std::unordered_map<const MissionClass*,Retry> automatic;
const PhobosPlacingAutoV1* AutoApi() {
    return enabled && placingRevision==GameModule().ServiceRevision() ? autoPolicy : nullptr;
}

int RetryDelay(const PhobosPlacingAutoV1& api,TechnoClass& actor,BuildingTypeClass& type,
               Cell origin,const UnitClass* deployer) {
    const auto now=uint32_t(Frame);
    auto& h=*actor.House;
    const auto it=automatic.find(&actor);
    const auto kind=deployer ? PH_AUTO_DEPLOY : PH_AUTO_AI;
    Retry job{h.Fetch_ID(),type.HeapID,actor.CurrentMissionStartTime,origin,now,now,0};
    uint32_t since=UINT32_MAX;
    if (it!=automatic.end()) {
        const auto& prior=it->second;
        if (prior.owner==job.owner && prior.type==job.type && prior.origin==origin &&
            prior.mission==job.mission) {
            job=prior;
            since=now-job.lastMove;
        } else if (deployer) {
            automatic.erase(it);
            return -1;
        }
    }
    // Avoid collecting movers between evacuation orders. The DLL owns the
    // cadence, including the final check when the native timer fires late.
    uint32_t delay=0;
    const auto elapsed=now-job.start;
    const auto attempt=api.decide(kind,PH_AUTO_MOBILE,elapsed,since,&delay);
    std::vector<FootClass*> units;
    const auto state=Scan(h,type,origin,attempt==PH_AUTO_MOVE ? &units : nullptr,deployer);
    const auto action=state==State::Waiting ? attempt :
        api.decide(kind,state==State::Clear ? PH_AUTO_CLEAR : PH_AUTO_BLOCKED,elapsed,since,&delay);
    if (action==PH_AUTO_MOVE && !units.empty() && !Evacuate(api.base,type,origin,units)) {
        EndAuto(actor);
        return -1;
    }
    if ((action==PH_AUTO_WAIT || action==PH_AUTO_MOVE) && delay>0 && delay<=INT32_MAX) {
        if (action==PH_AUTO_MOVE) job.lastMove=now;
        job.delay=delay;
        automatic.insert_or_assign(&actor,job);
        return int(delay);
    }
    EndAuto(actor);
    return action==PH_AUTO_PLACE ? 0 : -1;
}

void ClearCopy(int product) {
    if (!Map.CurrentBuildingCopy || Map.CurrentBuildingCopy->Fetch_ID()!=product) return;
    Map.FUN_004A8D50(nullptr);
    Map.CurrentBuildingCopy=nullptr;
    Map.CurrentBuildingTypeCopy=nullptr;
    Map.CurrentBuildingOwnerArrayIndexCopy=HOUSE_NONE;
}
BuildingClass* Resolve(HouseClass& h,const Request& r) {
    auto* factory=r.order<=-2 ? Lines::ReadyBuilding(h,r.product).factory :
        h.Fetch_Factory(RTTI_BUILDINGTYPE,r.naval,r.category);
    if (!factory || !factory->Has_Completed() || factory->Get_House()!=&h) return nullptr;
    auto* obj=factory->Get_Object();
    if (!obj || obj->Fetch_ID()!=r.product || !obj->IsInLimbo || obj->House!=&h ||
        obj->Fetch_RTTI()!=RTTI_BUILDING) return nullptr;
    auto* b=static_cast<BuildingClass*>(obj);
    return b->Class && (r.order<0 || b->Class->HeapID==r.order) ? b : nullptr;
}
}

#include "placement_forms.inc"

bool EndAuto(const MissionClass& actor) {
    return !automatic.empty() && automatic.erase(&actor)!=0;
}
BuildingTypeClass* Deployment(const UnitClass& u,const Cell& center) {
    auto* t=u.Class ? u.Class->DeploysInto : nullptr;
    const auto* view=t ? RuleViews::Type(t) : nullptr;
    if (!view || (!view->deploy_water && !view->deploy_land) || !Map.In_Radar(center)) return t;
    auto* selected=Map[center].Land_Type()==LAND_WATER ? view->deploy_water : view->deploy_land;
    return selected ? selected : t;
}
bool DeployPreview(const UnitClass& u,const Cell& origin) {
    auto* t=Deployment(u,u.PositionCell);
    return t && u.House && Eligible(*t,*u.House) && AutoApi() &&
        Scan(*u.House,*t,origin,nullptr,&u)==State::Waiting;
}
bool ScriptDeploy(UnitClass& u) {
    if (!RulesActive() || !Api() || !u.Class || !u.Class->DeploysInto || !u.House) return false;
    if (u.CurrentMission==MISSION_UNLOAD || u.MissionQueue==MISSION_UNLOAD ||
        (u.CurrentMission==MISSION_HUNT && (u.Status==2 || u.Status==1 || u.NavCom))) return true;
    auto* form=Deployment(u,u.PositionCell);
    const Cell at=form->Width()>2 || form->Height(false)>2 ? Adjacent_Cell(u.PositionCell,FACING_NW) : u.PositionCell;
    if (form->IsCanPlaceAnywhere || form->Legal_Placement_Except(at,u.House,&u) || DeployPreview(u,at)) {
        u.Assign_Destination(nullptr,true);
        u.Assign_Target(nullptr);
        u.QueueMission(MISSION_UNLOAD,false);
    } else {
        const int action=B2::Deploy(B2::Build(),u.Class->HeapID,form->HeapID);
        if (action==YR_B2_DEPLOY_NATIVE) return false;
        if (action==YR_B2_DEPLOY_WAIT) return true;
        // Let the native hunt handler run its existing clear-spot search.
        // This is one request, never a second scan from the team update.
        u.Set_Mission(MISSION_HUNT);
        u.Status=2;
    }
    return true;
}
int DeployDelay(UnitClass& u) {
    auto* t=Deployment(u,u.PositionCell);
    const auto* api=t && Ordinary(*t) ? AutoApi() : nullptr;
    if (!api || !u.House || u.CurrentMission!=MISSION_UNLOAD) {
        EndAuto(u);
        return 0;
    }
    if (!u.IsActive || u.Strength<=0 || u.IsInLimbo || u.IsSinking || u.TemporalTargetingMe ||
        u.IsInTransport || u.NavCom || u.Deactivated || u.ParasiteEatingMe || !u.Can_Deploy_Now()) {
        EndAuto(u);
        return -1;
    }
    Cell origin=u.PositionCell;
    if (t->Width()>2 || t->Height(false)>2) origin=Adjacent_Cell(origin,FACING_NW);
    return RetryDelay(*api,u,*t,origin,&u);
}
int AIPlacement(BuildingClass& product,const Cell& origin) {
    auto* t=product.Class;
    const auto* api=t && Ordinary(*t) ? AutoApi() : nullptr;
    if (!api || !product.House || product.House->Is_Human_Player() || !product.IsInLimbo) {
        EndAuto(product);
        return -1;
    }
    const int delay=RetryDelay(*api,product,*t,origin,nullptr);
    return delay>0 ? 1 : delay==0 ? 0 : 2;
}
int AIDelay(const MissionClass& actor) {
    const auto it=automatic.find(&actor);
    return it==automatic.end() ? 0 : int(it->second.delay);
}

void BindVisual(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type)
{
    if (!cfg.read || !RulesActive()) return;
    const bool unit=type.Fetch_RTTI()==RTTI_UNITTYPE;
    if (unit) {
        if (!static_cast<const UnitTypeClass&>(type).DeploysInto) return;
    } else if (type.Fetch_RTTI()!=RTTI_INFANTRYTYPE || !static_cast<const InfantryTypeClass&>(type).IsEngineer) return;
    Visual style{};
    auto read=[&](const char* section,const char* key,char (&field)[128]) {
        char text[128]{};
        if (!cfg.read(cfg.context,YR_INI_MAP,section,key,text,sizeof text) &&
            !cfg.read(cfg.context,YR_INI_RULES,section,key,text,sizeof text)) return;
        text[sizeof text-1]=0;
        if (_stricmp(text,"none")==0) *text=0;
        strcpy_s(field,text);
    };
    YR_DeployStyleV1 v{};
    bool fromOverride=false;
    auto preview=[&]() {
        if (!unit) return false;
        if (B2::OverridePreview(cfg,type.Name(),v)) { fromOverride=true; return true; }
        const auto* plan=B2::Build();
        if (!plan || !plan->preview) return false;
        v.struct_size=sizeof(v);
        try { return plan->preview(&cfg,type.Name(),&v)==1 && B2::Preview(v); }
        catch (...) { return false; }
    };
    if (preview()) {
        style.anim=B2::PreviewAnimation(v.animation,[](const char* name) {
            const int id=int(AnimTypeClass::From_Name(name));
            return unsigned(id)<unsigned(AnimTypes.Count()) && AnimTypes[id] ? id : -1;
        },[&](YR_DeployStyleV1& fallback) {
            return fromOverride && B2::OverridePreview(cfg,"",fallback);
        });
        strcpy_s(style.shape,v.shape);
        strcpy_s(style.palette,v.palette);
        style.x=v.x;
        style.y=v.y;
        style.z=v.z;
    } else if (unit) {
        char animation[128]{};
        read("General","DeployPlanning.Anim",animation);
        read(type.Name(),"DeployPlanning.Anim",animation);
        if (*animation) style.anim=int(AnimTypeClass::From_Name(animation));
        auto apply=[&](const char* section) {
            read(section,"DeployPreview.PlaceImage",style.shape);
            read(section,"DeployPreview.PlacePalette",style.palette);
            char text[128]{};
            read(section,"DeployPreview.Offset",text);
            const char* p=text;
            const char* end=p+strlen(p);
            // Each of the three authored components can inherit independently.
            for (int* component:{&style.x,&style.y,&style.z}) {
                while (p!=end && (*p==' ' || *p=='\t' || *p=='+')) ++p;
                int value{};
                auto parsed=std::from_chars(p,end,value);
                if (parsed.ec==std::errc{}) *component=std::clamp(value,-8192,8192);
                p=std::find(p,end,',');
                if (p==end) break;
                ++p;
            }
        };
        apply("AudioVisual");
        apply(type.Name());
    } else {
        if (const auto* api=RuleViews::BuildingService())
            api->capture_art(&cfg,type.Name(),style.shape,style.palette,sizeof(style.shape));
    }
    if (*style.shape || *style.palette || style.anim>=0 || style.x || style.y || style.z)
        visuals.insert_or_assign(&type,style);
    else visuals.erase(&type);
}
const Visual* Style(const TechnoTypeClass* type)
{
    if (visuals.empty() || !RulesActive()) return nullptr;
    const auto it=visuals.find(type);
    return it==visuals.end() ? nullptr : &it->second;
}
void Clear() {
    ResetDrag(true);
    visuals.clear();
    automatic.clear();
    for (const auto& job:pending) ClearCopy(job.product);
    pending.clear();
    enabled=false;
    placingRevision=0;
    candidatePolicy=nullptr;
    autoPolicy=nullptr;
    replaying=-1;
}
void Configure(CCINIClass* map) {
    enabled=false;
    placingRevision=0;
    candidatePolicy=nullptr;
    autoPolicy=nullptr;
    const auto* base=Api();
    if (!base) return;
    initial=direction=0;
    enabled=RuleViews::PlacementMode(initial);
    direction=initial;
    // Bind each optional prefix once per rules session. Never carry a
    // callback across a module revision or infer length from a longer sibling.
    const auto optional=[&](uint32_t size) {
        return base->struct_size>=size && GameModule().FindService(PH_PLACING_SERVICE,1,size)==base;
    };
    if (optional(sizeof(PhobosPlacingAutoV1))) {
        const auto* ext=reinterpret_cast<const PhobosPlacingAutoV1*>(base);
        if (ext->decide) autoPolicy=ext;
    }
    if (optional(sizeof(PhobosSiteSelectionV1)))
        candidatePolicy=reinterpret_cast<const PhobosSiteSelectionV1*>(base)->select;
    placingRevision=GameModule().ServiceRevision();
}
bool Preview(const CellClass& tile,BuildingTypeClass& type,HouseClass& h) {
    if (!Eligible(type,h) || !CanVacate(tile,type,h,nullptr)) return false;
    if (Map.PendingObjectPtr && Map.PendingObjectPtr->RTTI==RTTI_BUILDING) {
        const auto& b=*static_cast<BuildingClass*>(Map.PendingObjectPtr);
        auto* f=Lines::FoundationFactory(b);
        if (!f) f=h.Fetch_Factory(RTTI_BUILDINGTYPE,type.Naval,type.BuildCat);
        if (Site::Waiting(f)==&b) return false;
    }
    return true;
}
bool Waiting(const BuildingClass& b) {
    for (const auto& job:pending) if (job.product==b.Fetch_ID()) return true;
    return false;
}
void Cancel(const BuildingClass& b) {
    EndAuto(b);
    if (!Waiting(b)) return;
    const int id=b.Fetch_ID();
    std::erase_if(pending,[id](const Request& r){return r.product==id;});
    ClearCopy(id);
}
bool Wait(HouseClass& h,BuildingClass& b,int order,const Cell& pos) {
    if (!enabled || !b.Class || !Eligible(*b.Class,h) || b.House!=&h || !b.IsInLimbo ||
        (order!=b.Class->HeapID && Lines::DecodePlacement(order)!=b.Fetch_ID()) ||
        replaying==b.Fetch_ID()) return false;
    for (const auto& r:pending) if (r.product==b.Fetch_ID() && r.origin==pos) return true;
    Cancel(b);
    const auto* api=Api();
    if (!api || Inspect(*api,h,*Selected(b),pos,true)!=State::Waiting) return false;
    pending.push_back({h.Fetch_ID(),b.Fetch_ID(),order,int(b.Class->BuildCat),b.Class->Naval,pos,uint32_t(Frame)});
    return true;
}
bool PreserveCursor() {
    return replaying>=0 && (Map.PendingObjectPtr ||
        (Map.CurrentBuildingCopy && Map.CurrentBuildingCopy->Fetch_ID()!=replaying));
}
void Tick(HouseClass& h) {
    if (pending.empty() || &h!=PlayerPtr) return;
    const auto* api=Api();
    if (!api || !RulesActive()) { Clear(); return; }
    for (size_t i=0;i<pending.size();) {
        const auto job=pending[i];
        const auto step=api->schedule(uint32_t(Frame)-job.started);
        if (job.owner!=h.Fetch_ID()) { Clear(); return; }
        if (!(step&PH_PLACE_CHECK) || uint32_t(Frame)==job.started) { ++i; continue; }
        auto* b=Resolve(h,job);
        auto state=State::Impossible;
        if (b && Eligible(*b->Class,h) && (job.order<=-2 || b->Who_Can_Build_Me(false,false))) {
            state=Inspect(*api,h,*Selected(*b),job.origin,(step&PH_PLACE_MOVE)!=0,true);
        }
        if (state==State::Waiting && !(step&PH_PLACE_LAST)) { ++i; continue; }
        // Native placement may release the factory, start the next queue entry
        // and trigger removal callbacks. Retire this request before handing off.
        pending.erase(pending.begin()+i);
        if (state==State::Clear) {
            replaying=job.product;
            h.Place_Object(RTTI_BUILDING,job.order,job.naval,job.origin);
            replaying=-1;
            ClearCopy(job.product);
        } else {
            ClearCopy(job.product);
            if (b) VoxClass::Play("EVA_CannotDeployHere",-1,-1);
        }
    }
}
}
