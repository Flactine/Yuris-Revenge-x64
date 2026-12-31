// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_contact.h"

static void CheckProjectileContact()
{
    using namespace YR::ECS;
    using Visit = ProjectileSweep::Visit;
    using Outcome = ProjectileContact::Outcome;
    const Coord start(640,640,100);
    YR_BContactRulesV1 contactRules{};
    auto& profile=contactRules.bombard.base;
    contactRules.target_snap_distance=CELL_LEPTON;
    profile.struct_size=sizeof(profile);
    Check(!ProjectileContact::SnapRadius(profile),"legacy flight prefix keeps the clipped endpoint");
    profile.struct_size=sizeof(contactRules.bombard);
    Check(!ProjectileContact::SnapRadius(profile),"legacy Bombard prefix keeps the clipped endpoint");
    profile.struct_size=sizeof(contactRules)-1;
    Check(!ProjectileContact::SnapRadius(profile),"truncated contact profile ignores the incomplete tail");
    profile.struct_size=sizeof(contactRules);
    Check(ProjectileContact::SnapRadius(profile)==CELL_LEPTON,"complete contact profile supplies a radius");
    contactRules.target_snap_distance=-1;
    Check(!ProjectileContact::SnapRadius(profile),"negative contact radius is disabled");
    contactRules.target_snap_distance=32767*CELL_LEPTON+1;
    Check(!ProjectileContact::SnapRadius(profile),"out-of-domain contact radius is disabled");
    int reads=0;
    Coord first=start, second=start, third=start;
    const auto sample = [&](Cell cell, const Coord& at) {
        if (cell != at.As_Cell()) return Visit::Invalid;
        ++reads;
        if (reads==1) first=at;
        if (reads==2) second=at;
        if (reads==3) third=at;
        return Visit::Next;
    };
    Check(ProjectileSweep::Boundaries(start,Coord(1152,1152,-100),sample)==Visit::Next &&
        reads==3 && first==start && second==Coord(768,768,50) && third==Coord(1024,1024,-50),
        "E8 diagonal sweep enters both axes at a corner without extra side contacts");
    reads=0;
    Check(ProjectileSweep::Boundaries(Coord(1024,850,200),Coord(512,850,-312),sample)==Visit::Next &&
        reads==3 && second==Coord(1023,850,199) && third==Coord(767,850,-57),
        "E8 reverse sweep enters the preceding cell one lepton past its edge");
    reads=0;
    Check(ProjectileSweep::Boundaries(start,Coord(640,640,-400),sample)==Visit::Next && reads==1 && first==start,
        "E8 vertical sweep visits only the start tile before endpoint floor correction");
    reads=0;
    Check(ProjectileSweep::Boundaries(start,Coord(1152,896,100),[&](Cell cell,const Coord& at) {
        ++reads;
        if (reads==3 && cell==Cell(3,3) && at==Coord(896,768,100)) return Visit::Hit;
        return Visit::Next;
    })==Visit::Hit && reads==3, "E8 oblique sweep stops at first blocking boundary");
    reads=0;
    Check(ProjectileSweep::Boundaries(start,Coord(2000,640,100),[&](Cell,const Coord&) {
        return ++reads==2 ? Visit::Invalid : Visit::Next;
    })==Visit::Invalid && reads==2, "E8 sparse map hole stops the sweep without creating a contact");

    Coord end=start+Coord(-300,0,400);
    ImpactType impact=IMPACT_NORMAL;
    bool forced=false, collided=true;
    ProjectileContact shortShot{end,impact,forced,collided};
    int range=125;
    shortShot.SpendRange(start,range);
    Check(!range && end==start+Coord(-75,0,100) && shortShot.exhausted && forced && !collided &&
        shortShot.Finish(false), "E8 short fuel cuts all axes and cancels the farther collision");
    const auto live=[] { return true; };
    const auto through=[] { return YR_B_PIERCE; };
    Check(shortShot.Dispatch(live,live,through)==Outcome::Proceed && !shortShot.pierced &&
        !shortShot.ContinueFlight(true) && impact==IMPACT_NORMAL && forced,
        "E8 piercing cannot extend a segment beyond its fuel limit");
    ProjectileContact exact{end,impact,forced,collided};
    collided=true; forced=false; range=125;
    exact.SpendRange(start,range);
    Check(!range && exact.exhausted && forced && collided && end==start+Coord(-75,0,100),
        "E8 exact exhaustion preserves a collision at the reached endpoint");
    end=start+Coord(10,20,-30);
    range=-1;
    ProjectileContact negative{end,impact,forced,collided};
    negative.SpendRange(start,range);
    Check(!range && negative.exhausted && end==start, "E8 negative remaining range clamps to origin");

    impact=IMPACT_NONE; forced=collided=false;
    ProjectileContact path{end,impact,forced,collided};
    reads=0;
    Check(!path.Buildings(start,[&](const Coord& at) { ++reads; return at!=start; }) && reads==1 &&
        !forced, "E8 stationary projectile still samples its own cell exactly once");
    end=start+Coord(513,-257,33);
    reads=0;
    Check(path.Buildings(start,[&](const Coord& at) {
        ++reads;
        if (reads==1) first=at;
        return reads==2;
    }) && reads==2 && first==start+Coord(171,-85,11) && end==start+Coord(342,-171,22) &&
        forced && !collided && path.clipped, "E8 solid sampling keeps integer interpolation and stops on first accepted hit");
    end=start+Coord(0,0,-90);
    reads=0;
    Check(path.Buildings(start,[&](const Coord& at) { ++reads; return at.Z==10; }) && reads==1,
        "E8 vertical building check samples endpoint height");
    end=start+Coord(512,0,0);
    range=900;
    forced=false;
    ProjectileContact continuing{end,impact,forced,collided};
    continuing.SpendRange(start,range);
    Check(range==388 && !forced && !continuing.exhausted, "E8 sufficient range pays only the original step");
    continuing.LastContact(start,start+Coord(60,80,0));
    Check(end==start+Coord(100,0,0) && forced && continuing.clipped && range==388,
        "E8 final proximity contact shortens along the original line without a range refund");
    continuing.LastContact(start,start+Coord(140,0,0));
    Check(end==start+Coord(100,0,0), "E8 outlying proximity target cannot extend a clipped path");
    impact=IMPACT_NORMAL; collided=true;
    Check(continuing.Dispatch(live,live,through)==Outcome::Proceed && continuing.pierced &&
        !continuing.Finish(true) && continuing.ContinueFlight(false) && !collided && !forced && impact==IMPACT_NONE,
        "E8 pierced terminal segment clears impact ownership and skips another fuse check");
    const Coord boundary=end;
    continuing.SnapToObstacle(boundary+Coord(1,0,0),CELL_LEPTON);
    Check(end==boundary,"pierced contact never moves the next flight origin");
    ProjectileContact stopped{end,impact,forced,collided};
    stopped.SnapToObstacle(boundary+Coord(1,0,0),CELL_LEPTON);
    Check(end==boundary,"ordinary flight keeps the proposed endpoint");
    stopped.Clip();
    stopped.SnapToObstacle(boundary+Coord(1,0,0),0);
    stopped.SnapToObstacle(boundary+Coord(60,1,80),100);
    Check(end==boundary,"zero snap and a 3D miss below one lepton stay at the contact");
    stopped.SnapToObstacle(boundary+Coord(60,0,80),100);
    Check(end==boundary+Coord(60,0,80),"the exact 3D contact radius is inclusive");
    forced=false;

    ProjectileContact callback{end,impact,forced,collided};
    int order=0;
    const auto travel=[&] { order=order*10+1; return true; };
    const auto notify=[&] { order=order*10+2; return true; };
    const auto remove=[&] { order=order*10+3; return YR_B_REMOVE; };
    Check(callback.Dispatch(travel,notify,remove)==Outcome::Proceed && order==12 &&
        callback.ContinueFlight(true) && !callback.ContinueFlight(false),
        "E8 clean managed step notifies travel but skips collision and native fuse");
    order=0; collided=true;
    Check(callback.Dispatch([] { return false; },notify,remove)==Outcome::Retired && !order,
        "E8 retirement on proximity damage prevents later notifications and duplicate deletion");
    Check(callback.Dispatch(travel,[] { return false; },remove)==Outcome::Retired && order==1,
        "E8 retirement on travel notification suppresses collision");
    order=0;
    Check(callback.Dispatch(travel,notify,remove)==Outcome::Remove && order==123,
        "E8 collision requests one removal after both prior stages");
    impact=IMPACT_EDGE; order=0;
    Check(callback.Dispatch(travel,notify,remove)==Outcome::Proceed && !order,
        "E8 off-map removal does not dispatch contact events");
    impact=IMPACT_NORMAL;
    Check(callback.Dispatch(live,live,[] { return YR_B_EXPLODE; })==Outcome::Proceed && forced,
        "E8 accepted explosion forces native terminal handling");
    impact=IMPACT_NONE; forced=collided=false;
    Check(!callback.Finish(true) && forced && !callback.ContinueFlight(true),
        "E8 clean terminal segment forces impact without claiming a clipped point");
}

static void CheckContactBuilding(CellClass& source, CellClass& barrier, CellClass& target,
    BulletTypeClass& type, TechnoClass& farther)
{
    const Coord start=source.Center_Coord();
    Coord end=target.Center_Coord();
    bool forced=false, collided=true;
    ImpactType impact=IMPACT_NORMAL;
    YR::ECS::ProjectileContact contact{end,impact,forced,collided};
    contact.obstacle=&farther;
    int reads=0;
    const bool intercepted=contact.Buildings(start,[&](const Coord& point) {
        ++reads;
        auto* tile=&Map[point];
        if (!AresDefence::Obstacle(&source,&target,tile,point.Z,&type,nullptr)) return false;
        contact.InterceptedBy(tile->Cell_Building());
        return true;
    });
    Check(intercepted && reads==1 && end.As_Cell()==barrier.CellID && !contact.obstacle &&
        forced && !collided, "E8 nearer solid building cancels the farther direct obstacle hit");
    contact.obstacle=barrier.Cell_Building();
    contact.InterceptedBy(barrier.Cell_Building());
    Check(contact.obstacle!=nullptr, "E8 matching sweep and solid hits retain the same blocker");
}
