// SPDX-License-Identifier: GPL-3.0-or-later
#include "advanced_drive.h"
#include "yrpp_drive_rules.hpp"
#include "game/ares_csf.h"
#include "motlib.h"

namespace GameExtensions::AdvancedDrive {
namespace {
// Standalone hosts and tests may supply a B3 override. Ordinarily both parsers
// produce the same values and no lookup table is needed on the movement path.
std::unordered_map<const TechnoTypeClass*,Profile> types;
void Bind(const TechnoTypeClass& type,const YR_SidebarConfigV2& cfg) {
    if (type.Fetch_RTTI()!=RTTI_UNITTYPE) return;
    types.erase(&type);
    auto& native=static_cast<const UnitTypeClass&>(type).DriveRules;
    Profile plan{};
    auto& rules=static_cast<YR_DrivePlanV1&>(plan);
    if (!B3::Bind(YR_PLAN_DRIVE,cfg,type.Name(),rules) || !YRpp::Drive::Valid(rules))
        rules=YRpp::Drive::Parameters(cfg,type.Name(),native);
    if (plan.enabled && (!B3::Bind(YR_PLAN_DRIVE_DYNAMICS,cfg,type.Name(),plan.dynamics) ||
                         !YRpp::Drive::Valid(plan.dynamics)))
        plan.dynamics=YRpp::Drive::Dynamics(cfg,type.Name(),native.dynamics);
    if (native.enabled!=plan.enabled || (plan.enabled &&
        (std::memcmp(&rules,static_cast<const YR_DrivePlanV1*>(&native),sizeof(rules)) ||
         std::memcmp(&plan.dynamics,&native.dynamics,sizeof(plan.dynamics)))))
        types.emplace(&type,plan);
}
bool Recent(int time,int duration) {
    return time>=0 && unsigned(Frame)-unsigned(time)<=unsigned(duration);
}
bool Eligible(const UnitClass& u,const HouseClass* h) {
    const auto* cfg=Get(u);
    return cfg && cfg->reverse && cfg->ratio>0. && h && u.House==h && u.IsActive && !u.IsInLimbo &&
        !u.TechnoClass::Berzerk && !u.EMPLockRemaining && !u.DestructionSettled && u.Strength>0 &&
        !u.IsAttackedByLocomotor;
}
}
const Profile* Get(const FootClass& actor) {
    if (actor.Fetch_RTTI()!=RTTI_UNIT) return nullptr;
    const auto* type=static_cast<const UnitClass&>(actor).Class;
    if (!type) return nullptr;
    if (!types.empty() && RulesActive()) {
        const auto it=types.find(type);
        if (it!=types.end()) return it->second.enabled ? &it->second : nullptr;
    }
    return type->DriveRules.enabled ? &type->DriveRules : nullptr;
}
void Reset(UnitClass& u) {
    u.DriveSeen=u.DriveHurt=u.DriveTick=-1;
    u.DriveX=u.DriveY=u.DriveZ=u.DriveDistance=u.DriveAltitude=0;
    u.DriveLift=u.DriveBoost=0.;
    u.DriveUnpowered=0;
    u.DriveSpin=0;
    u.ReverseOrder=u.DriveBack=u.DriveShift=u.DriveBrake=0;
    u.DriveHeading=8;
}
void Damaged(UnitClass& u) {
    const auto* cfg=Get(u);
    if (cfg && cfg->reverse) u.DriveHurt=Frame;
}
bool Chasing(const UnitClass& u,const AbstractClass* target) {
    if (!target || u.TarCom!=target || u.CurrentMission!=MISSION_ATTACK ||
        (u.MissionQueue!=MISSION_NONE && u.MissionQueue!=MISSION_ATTACK) || !u.Class || u.Class->Locomotor!=CLSID_DriveLocomotion || !u.NavCom || !u.Locomotion ||
        u.IsAttackedByLocomotor || u.MegaMissionIsAttackMove() || u.SpeedHeld ||
        u.IsInLimbo || u.IsFalling || u.IsSinking || u.DriverKilled) return false;
    // Only reached for a repeated, direct attack. A temporary locomotor may
    // have taken ownership of this unit even if the type says Drive.
    IPersistPtr active(u.Locomotion);
    CLSID id{};
    return active && SUCCEEDED(active->GetClassID(&id)) && id==CLSID_DriveLocomotion;
}
void EmergencyStop(UnitClass& u) {
    const auto* cfg=Get(u);
    if (cfg && cfg->dynamics.enabled && !u.IsAttackedByLocomotor) u.DriveBrake=1;
}
void Selection() {
    if (!PlayerPtr || Session.MultiplayerObserver) return;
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
    unsigned sent=0;
    for (auto* u:chosen) if (reverse!=bool(u->ReverseOrder)) {
        EventClass packet(PlayerPtr->HeapID,TargetClass(u),MISSION_MOVE,TargetClass(),TargetClass(),TargetClass());
        packet.Data.MegaMission.IsPlanningEvent=reverse ? Reverse : Forward;
        if (!FUN_006521C0(packet)) break;
        ++sent;
    }
    if (sent && ScenarioActive) {
        std::wstring text=reverse ?
            AresCSF::CommandText("MSG:REVERSING_STANCE_ON",L"%i unit(s) entered Reversing Stance.",L"%i \u4e2a\u5355\u4f4d\u5f00\u542f\u5012\u8f66\u59ff\u6001\u3002") :
            AresCSF::CommandText("MSG:REVERSING_STANCE_OFF",L"%i unit(s) ceased Reversing Stance.",L"%i \u4e2a\u5355\u4f4d\u5173\u95ed\u5012\u8f66\u59ff\u6001\u3002");
        auto pos=text.find(L"%i");
        if (pos==std::wstring::npos) pos=text.find(L"%d");
        if (pos!=std::wstring::npos) text.replace(pos,2,std::to_wstring(sent));
        Session.Messages.Add_Message(nullptr,0,text.c_str(),PlayerPtr->Scheme,TextPrintType(0x4046),0xe1,false);
    }
}
bool Order(TechnoClass& actor,HouseClass* h,bool reverse) {
    if (actor.Fetch_RTTI()!=RTTI_UNIT) return false;
    auto& u=static_cast<UnitClass&>(actor);
    if (!Eligible(u,h)) return false;
    u.ReverseOrder=reverse;
    return true;
}
bool Reversed(const FootClass& obj) {
    return obj.Fetch_RTTI()==RTTI_UNIT && static_cast<const UnitClass&>(obj).DriveBack && Get(obj);
}
double Speed(const FootClass& obj,double speed) {
    if (speed<=0. || obj.Fetch_RTTI()!=RTTI_UNIT || !static_cast<const UnitClass&>(obj).DriveBack) return speed;
    const auto* cfg=Get(obj);
    return cfg ? speed*cfg->ratio : speed;
}
bool Tilts(const FootClass& obj) {
    const auto* cfg=Get(obj);
    return !cfg || !cfg->hover || cfg->tilt;
}
float SignedTilt(const FootClass& obj,float amount) {
    if (!Tilts(obj)) return 0.f;
    return Reversed(obj) ? -amount : amount;
}
int WalkFrame(const UnitClass& u,int frame) {
    if (!Reversed(u)) return frame+1;
    if (frame>0) return frame-1;
    const auto* motion=u.Class->IsVoxel ? u.Class->Voxel.MotLib : nullptr;
    const int count=motion ? motion->Get_Frame_Count() : int(u.Class->WalkFrames);
    return 256*std::clamp(count,1,INT_MAX/256)-1;
}
bool Backing(FootClass& obj,int facing) {
    const auto* cfg=Get(obj);
    if (!cfg || unsigned(facing)>=8) return false;
    auto& u=static_cast<UnitClass&>(obj);
    bool reverse=false;
    if (cfg->reverse && u.House && cfg->ratio>0.) {
        if (u.House->IsHuman) reverse=u.ReverseOrder!=0;
        else {
            const auto* link=u.Contact_With_Whom();
            const bool tracked=Recent(u.DriveSeen,cfg->duration);
            const bool retreat=Recent(u.DriveHurt,cfg->duration) || (u.NavCom && u.Distance(u.NavCom)<=cfg->minimum);
            if ((!link || link->Fetch_RTTI()!=RTTI_BUILDING) && (tracked || retreat)) {
                const auto aim=tracked && cfg->face ? u.Direction(Coord(u.DriveX,u.DriveY,u.DriveZ)) : u.PrimaryFacing.Current();
                const int turn=std::abs(int(short(DirType(FacingType(facing)).As_Int()-aim.As_Int())));
                reverse=turn>16384;
                if (RulesActive()) reverse=B3::Choice(YR_DECIDE_REVERSE,u.Class->Name(),u.Fetch_ID(),Frame,
                    reverse,0,1,turn,tracked,retreat)!=0;
            }
        }
    }
    u.DriveBack=reverse;
    return reverse;
}
void Update(UnitClass& u) {
    const auto* cfg=Get(u);
    if (!cfg || !cfg->reverse || u.IsInLimbo || !u.IsActive || !u.House || u.Strength<=0) return;
    if (!Recent(u.DriveHurt,cfg->duration)) u.DriveHurt=-1;
    if (u.TarCom && !u.MegaMissionIsAttackMove() && u.Distance(u.TarCom)<=cfg->range) {
        const auto p=u.TarCom->Center_Coord();
        u.DriveX=p.X; u.DriveY=p.Y; u.DriveZ=p.Z; u.DriveSeen=Frame; u.DriveDistance=0;
    } else if (u.DriveSeen>=0) {
        const int d=u.Distance(Coord(u.DriveX,u.DriveY,u.DriveZ));
        if (!Recent(u.DriveSeen,cfg->duration) || d>cfg->range || d<u.DriveDistance) u.DriveSeen=-1;
        u.DriveDistance=d;
    }
}
void PowerLost(UnitClass& u) {
    const auto* cfg=Get(u);
    if (!cfg || !cfg->hover || u.DriveUnpowered || !u.IsActive || u.IsInLimbo) return;
    if (u.CurrentMission==MISSION_SLEEP || u.CurrentMission==MISSION_ENTER || !Scen) {
        u.DriveUnpowered=2;
        return;
    }
    // Use the simulation RNG exactly once per power transition, even when
    // Spin=no. The spin timer also determines when contact with water is lethal.
    u.DriveUnpowered=1;
    const int magnitude=Scen->RandomNumber(10,15);
    u.DriveSpin=static_cast<signed char>(Scen->RandomNumber(0,99)<50 ? -magnitude : magnitude);
}
void Hover(UnitClass& u,bool powered) {
    const auto* cfg=Get(u);
    if (!cfg || !cfg->hover || !u.IsActive || u.IsInLimbo || u.Strength<=0 || !u.IsDown ||
        u.CurrentTube>=0 || u.IsSinking || u.DiveDepth || u.IsCrashing || u.IsFalling || !Rule) return;
    powered=powered && !u.IsDeactivated() && !u.EMPLockRemaining;
    if (powered) u.DriveUnpowered=0;
    else PowerLost(u);
    const int h=std::clamp(cfg->height<0 ? int(Rule->HoverHeight) : cfg->height,0,2048);
    const int old=u.Get_Height_AGL();
    const bool free=!u.BunkerLinkedItem;
    int height=0;
    if (free && h) {
        int clearance=old;
        if (unsigned(u.Path[0])<8) {
            const auto here=u.Get_Coord();
            const int floor=Map.Get_Height_GL(here)+(u.IsOnBridge ? BRIDGE_LEPTON_HEIGHT : 0);
            if (Map.Get_Height_GL(Adjacent_Cell(here,u.Path[0]))>floor) clearance-=h;
        }
        const unsigned id=unsigned(u.Fetch_ID());
        const double bob=cfg->bob<0 ? double(Rule->HoverBob) : cfg->bob;
        const double period=(id&1 ? 1. : 1.1)*bob*TICKS_PER_MINUTE;
        const int wave=period>=1. && period<=INT_MAX ?
            int(2.*std::sin(((unsigned(Frame)+2*id)%unsigned(period))/period*6.283185307179586)) : 0;
        const int next=wave+int(old+u.DriveLift);
        height=std::clamp(next,0,2*h);
        if (height!=next) u.DriveLift=0.;
        const double g=Rule->Gravity;
        if (clearance<h) {
            if (powered) u.DriveLift+=double(2*h-clearance)/h*g;
            if (clearance<h/4) u.DriveLift+=g/3.;
        }
        const double damp=cfg->damp<0 ? std::clamp(double(Rule->HoverDampen),0.,1.) : cfg->damp;
        const int weight=height>h*7/4 ? 3 : (height>h*3/2 ? 2 : 1);
        u.DriveLift=std::clamp((u.DriveLift-g*weight)*damp,-65536.,65536.);
    } else u.DriveLift=0.;
    if (height!=old) {
        u.IsDown=false;
        u.Set_Height_AGL(height);
        u.IsDown=true;
    }
    u.DriveAltitude=height;
    if (!u.DriveSpin && u.DriveUnpowered!=1) return;
    if (u.DriveSpin && (powered || height>0)) {
        if (cfg->spin && free)
            u.PrimaryFacing.Set(DirType(u.PrimaryFacing.Current().As_Int()+int(u.DriveSpin)*256));
        u.DriveSpin+=u.DriveSpin>0 ? -1 : 1;
    } else u.DriveSpin=0;
    if (u.DriveSpin) return;
    if (free && !u.IsOnBridge && cfg->sink && !powered && height>=LEVEL_LEPTON_H &&
        Map[u.Get_Coord()].Land_Type()==LAND_WATER) return; // finish a high descent first
    if (!powered) u.DriveUnpowered=2;
    if (!free || u.IsOnBridge) return;
    auto& cell=Map[u.Get_Coord()];
    cell.Trigger_Veins();
    if (!powered && cfg->sink && height<LEVEL_LEPTON_H && cell.Land_Type()==LAND_WATER &&
        u.IsActive && !u.IsInLimbo && !u.IsFalling) u.Fall_From_Height();
}

namespace {
// Keep FootClass::Speed in the vanilla 0..1 range. Only a positive excess
// (e.g. a 110% downhill run) needs separate storage.
void Throttle(UnitClass& u,double v) {
    u.Set_Speed(v);
    u.DriveBoost=std::max(0.,v-1.);
}
int Bend(int from,int to) {
    if (unsigned(from)>=8 || unsigned(to)>=8) return 0;
    const int difference=std::abs(to-from);
    return std::min(difference,8-difference);
}
}
void EnterTrack(UnitClass& u,const Profile& cfg,int start,int end,int following) {
    const auto& d=cfg.dynamics;
    if (!d.enabled || unsigned(start)>=8 || unsigned(end)>=8) return;
    // Only committed tracks reach here. A shallow A-B-A raster staircase
    // represents a straight diagonal course, not two successive corners.
    int turn=Bend(u.DriveHeading,start);
    if (Bend(start,end)==1 && following==start) {
        u.DriveHeading=static_cast<unsigned char>(start);
    } else {
        turn=std::max(turn,Bend(start,end));
        u.DriveHeading=static_cast<unsigned char>(end);
    }
    if (turn) Throttle(u,(u.Speed+u.DriveBoost)*d.turn[turn-1]/10000.);
}
void Advance(UnitClass& u,const Profile& cfg,double cap,int distance,int baseSpeed) {
    const auto& d=cfg.dynamics;
    if (!d.enabled || u.DriveTick==Frame) return;
    u.DriveTick=Frame;
    if (baseSpeed<=0 || u.SpeedHeld) {
        Throttle(u,0.);
        return;
    }
    const double v=u.Speed+u.DriveBoost;
    const double brake=(u.DriveBrake ? d.emergency : d.braking)/10000.;
    cap=std::clamp(cap,0.,4.);
    // Once a segment is reserved it must finish. S drops the route immediately
    // but must not leave an occupying vehicle parked halfway between cells.
    if (u.DriveBrake) {
        // Do not accelerate a unit that was still starting up when S was pressed.
        // A committed, stationary track still needs a non-zero step to clear.
        cap=std::min(cap,v>0. ? std::min(v,0.30) : 1./baseSpeed);
    } else if (distance>=0) {
        // 23 track samples at 7 units each cover one cardinal cell.
        constexpr double travel=double(CELL_LEPTON_W)/(23.*((PIXEL_LEPTON_W+PIXEL_LEPTON_H)/2));
        const double stop=std::sqrt(2.*brake*distance/(baseSpeed*travel));
        cap=std::min(cap,std::max(1./baseSpeed,stop));
    }
    const auto basis=unsigned(v*10000.+.5);
    const int stage=(basis>=d.stages[0])+(basis>=d.stages[1])+(basis>=d.stages[2]);
    const double next=v<cap ? std::min(cap,v+d.acceleration[stage]/10000.) : std::max(cap,v-brake);
    Throttle(u,next);
}
} // namespace GameExtensions::AdvancedDrive
