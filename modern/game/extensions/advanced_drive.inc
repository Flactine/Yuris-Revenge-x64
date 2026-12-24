// SPDX-License-Identifier: GPL-3.0-or-later
#include "advanced_drive.h"
#include "unit_config.h"
namespace GameExtensions::AdvancedDrive {
namespace {
struct Drive {
    bool reverse,face,hover,sink,spin,tilt;
    int range,minimum,duration,height;
    double ratio,damp,bob;
};
std::unordered_map<const TechnoTypeClass*,Drive> types;
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    if (type.Fetch_RTTI()!=RTTI_UNITTYPE) return;
    types.erase(&type);
    YR_DrivePlanV1 p{};
    if (B3::Bind(YR_PLAN_DRIVE,cfg,type.Name(),p)) {
        if (!p.enabled) return;
        if ((p.enabled|p.reverse|p.face|p.hover|p.sink|p.spin|p.tilt)<=1 &&
            unsigned(p.range)<=131072 && unsigned(p.minimum)<=131072 &&
            unsigned(p.duration)<=1000000 && p.height>=-1 && p.height<=2048 &&
            p.ratio>=0 && p.ratio<=4 && (p.damp==-1 || (p.damp>=0 && p.damp<=1)) &&
            (p.bob==-1 || (p.bob>=0 && p.bob<=120))) {
            types.emplace(&type,Drive{bool(p.reverse),bool(p.face),bool(p.hover),bool(p.sink),
                bool(p.spin),bool(p.tilt),p.range,p.minimum,p.duration,p.height,p.ratio,p.damp,p.bob});
            return;
        }
    }
    UnitConfig c{cfg,type.Name()};
    if (!c.Read("Locomotor") || (_stricmp(c.text,"AdvancedDrive") &&
        _stricmp(c.text,"{4A582751-9839-11D1-B709-00A024DDAFD1}"))) return;
    types.emplace(&type,Drive{
        c.Flag("AdvancedDrive.Reverse",true),c.Flag("AdvancedDrive.Reverse.FaceTarget",true),
        c.Flag("AdvancedDrive.Hover",false),c.Flag("AdvancedDrive.Hover.Sink",true),
        c.Flag("AdvancedDrive.Hover.Spin",true),c.Flag("AdvancedDrive.Hover.Tilt",true),
        int(c.Number("AdvancedDrive.Reverse.FaceTargetRange",16.,0.,512.)*256),
        int(c.Number("AdvancedDrive.Reverse.MinimumDistance",2.5,0.,512.)*256),
        c.Number("AdvancedDrive.Reverse.RetreatDuration",150,0,1000000),
        c.Number("AdvancedDrive.Hover.Height",-1,0,2048),
        c.Number("AdvancedDrive.Reverse.Speed",.85,0.,4.),
        c.Number("AdvancedDrive.Hover.Dampen",-1.,0.,1.),
        c.Number("AdvancedDrive.Hover.Bob",-1.,0.,120.)});
}
const Drive* Get(const FootClass& actor) {
    if (types.empty() || actor.Fetch_RTTI()!=RTTI_UNIT || !RulesActive()) return nullptr;
    auto it=types.find(static_cast<const UnitClass&>(actor).Class);
    return it==types.end() ? nullptr : &it->second;
}
bool Eligible(const UnitClass& u,const HouseClass* h) {
    auto* cfg=Get(u);
    return cfg && cfg->reverse && h && u.House==h && u.IsActive && !u.IsInLimbo &&
        !u.TechnoClass::Berzerk && !u.EMPLockRemaining && !u.DestructionSettled && u.Strength>0;
}
}
void Selection() {
    if (types.empty() || !PlayerPtr || !RulesActive() || Session.MultiplayerObserver) return;
    bool reverse=true;
    std::vector<UnitClass*> chosen;
    // One pass over the selection: a mixed selection always requests forward.
    for (int i=0;i<CurrentObject.Count();++i) {
        auto* obj=CurrentObject[i];
        if (!obj || obj->Fetch_RTTI()!=RTTI_UNIT) continue;
        auto* unit=static_cast<UnitClass*>(obj);
        if (!Eligible(*unit,PlayerPtr)) continue;
        if (unit->ReverseOrder) reverse=false;
        chosen.push_back(unit);
    }
    for (auto* u:chosen) if (reverse!=bool(u->ReverseOrder)) {
        EventClass packet(PlayerPtr->HeapID,TargetClass(u),MISSION_MOVE,TargetClass(),TargetClass(),TargetClass());
        packet.Data.MegaMission.IsPlanningEvent=reverse ? Reverse : Forward;
        if (!FUN_006521C0(packet)) break;
    }
}
bool Order(TechnoClass& actor,HouseClass* h,bool reverse) {
    if (actor.Fetch_RTTI()!=RTTI_UNIT || !RulesActive()) return false;
    auto& u=static_cast<UnitClass&>(actor);
    if (!Eligible(u,h)) return false;
    u.ReverseOrder=reverse;
    return true;
}
bool Reversed(const FootClass& obj) {
    return obj.Fetch_RTTI()==RTTI_UNIT && static_cast<const UnitClass&>(obj).DriveBack && Get(obj);
}
int Speed(const FootClass& obj,int speed) {
    if (speed<=0 || !Reversed(obj)) return speed;
    const auto ratio=Get(obj)->ratio;
    return ratio>0. ? std::max(1,int(speed*ratio)) : 0;
}
bool Tilts(const FootClass& obj) {
    auto* cfg=Get(obj);
    return !cfg || !cfg->hover || cfg->tilt;
}
bool Backing(FootClass& obj,int facing) {
    auto* cfg=Get(obj);
    if (!cfg) return false;
    auto& u=static_cast<UnitClass&>(obj);
    bool reverse=false;
    if (cfg->reverse && u.House && cfg->ratio>0.) {
        if (u.House->IsHuman) reverse=u.ReverseOrder!=0;
        else if (!u.HasAnyLink()) {
            const bool tracked=u.DriveSeen>=0 && unsigned(Frame-u.DriveSeen)<=unsigned(cfg->duration);
            const bool closeBy=u.NavCom && u.Distance(u.NavCom)<=cfg->minimum;
            if (tracked || closeBy) {
                const auto aim=tracked && cfg->face ? u.Direction(Coord(u.DriveX,u.DriveY,0)) : u.PrimaryFacing.Current();
                const int turn=std::abs(int(short(DirType(FacingType(facing)).As_Int()-aim.As_Int())));
                reverse=B3::Choice(YR_DECIDE_REVERSE,u.Class->Name(),u.Fetch_ID(),Frame,
                    turn>16384,0,1,turn,tracked,closeBy)!=0;
            }
        }
    }
    u.DriveBack=reverse;
    return reverse;
}
void Update(UnitClass& u) {
    const auto* cfg=Get(u);
    if (!cfg || u.IsInLimbo || !u.IsActive || !u.House || u.Strength<=0) return;
    if (cfg->reverse && !u.House->IsHuman) {
        if (u.TarCom && !u.MegaMissionIsAttackMove() && u.Distance(u.TarCom)<=cfg->range) {
            const auto p=u.TarCom->Center_Coord();
            u.DriveX=p.X; u.DriveY=p.Y; u.DriveSeen=Frame; u.DriveDistance=0;
        } else if (u.DriveSeen>=0) {
            const int d=u.Distance(Coord(u.DriveX,u.DriveY,u.PositionCoord.Z));
            if (unsigned(Frame-u.DriveSeen)>unsigned(cfg->duration) || d>cfg->range || d<u.DriveDistance) u.DriveSeen=-1;
            u.DriveDistance=d;
        }
    }
    if (!cfg->hover || u.IsSinking || u.DiveDepth || !u.IsDown || u.IsCrashing) return;
    const bool off=u.IsDeactivated() || u.EMPLockRemaining;
    const int height=cfg->height<0 ? int(Rule->HoverHeight) : cfg->height;
    const double bob=cfg->bob<0 ? Rule->HoverBob : cfg->bob;
    const double damp=cfg->damp<0 ? Rule->HoverDampen : cfg->damp;
    const int cycle=std::max(2,int(bob*TICKS_PER_MINUTE));
    const int phase=(unsigned(Frame)+unsigned(u.Fetch_ID()))%cycle;
    const int delta=bob>0 ? int(4*std::sin(6.283185307179586*phase/cycle)) : 0;
    const int goal=off && cfg->sink ? 0 : std::max(0,height+delta);
    const int diff=goal-u.DriveAltitude;
    if (diff) u.DriveAltitude+=(diff>0 ? 1:-1)*std::clamp(int(std::abs(diff)*(1.-damp)),1,std::abs(diff));
    if (u.Get_Height_AGL()!=u.DriveAltitude) u.Set_Height_AGL(u.DriveAltitude);
    if (off && cfg->spin && u.DriveAltitude>0) u.PrimaryFacing.Set(DirType(u.PrimaryFacing.Current().As_Int()+512));
}
}
