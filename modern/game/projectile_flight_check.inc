// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_flight.h"

static void CheckProjectileFlight()
{
    using namespace YR::ECS;
    using Result = FlightControl::Result;
    using Target = FlightControl::Target;
    const Coord start(800,800,50), original(1300,900,30), target(1700,1060,180);
    Coord aim = original;
    TVelocity3D<double> v(10.,0.,1.);
    FuseClass fuse;
    fuse.Arm_Fuse(start,original,0);
    const FlightControl control{v,aim,fuse};
    YR_BReplyV1 reply{};
    reply.dx=901; reply.dy=840; reply.count=unsigned(-1);
    int cells=0, points=0, objects=0;
    bool valid=true;
    Target kind=Target::Missing;
    const auto read = [&](const YR_BReplyV1& r, Coord& point) {
        return ReadFlightPoint(r,point,[&](Cell) { ++cells; return valid; });
    };
    const auto apply = [&](int action, bool hasWarhead=true) {
        reply.value=action;
        return control.Apply(reply,hasWarhead,start,8,
            [&](Coord& point) { ++points; return read(reply,point); },
            [&](Coord& point) { ++objects; point=target; return kind; });
    };
    Check(apply(YR_B_REMOVE,false)==Result::Remove && apply(YR_B_EXPLODE)==Result::Explode &&
        apply(YR_B_EXPLODE,false)==Result::Continue && !objects && !points,
        "E8 explicit removal needs no warhead and termination never resolves targets");
    reply.vx=7.; reply.vy=-4.; reply.vz=3.;
    Check(apply(YR_B_VELOCITY)==Result::Continue && v.X==7. && v.Y==-4. && v.Z==3. &&
        !points && !objects && fuse.Fuse_Target()==original && aim==original,
        "E8 in-flight velocity override retains the old target and fuse");
    Check(apply(YR_B_RETARGET)==Result::Continue && objects==1 && !points &&
        aim==original && fuse.Fuse_Target()==original,
        "E8 stale target resolution cannot commit its proposed center");
    reply.count=unsigned(-32768);
    apply(YR_B_RETARGET_POINT);
    reply.count=32768;
    apply(YR_B_RETARGET_POINT);
    reply.count=unsigned(-1); reply.dx=MAP_CELL_W*CELL_LEPTON;
    apply(YR_B_RETARGET_POINT);
    Check(points==3 && !cells && aim==original && fuse.Fuse_Target()==original,
        "E8 invalid altitude or map extent avoids cell lookup and rearming");
    reply.dx=901; valid=false;
    apply(YR_B_RETARGET_POINT);
    Check(cells==1 && aim==original && fuse.Fuse_Checkup(original)==FUSE_EXPLODE_CLOSE,
        "E8 absent map cell preserves live fuse state");
    valid=true;
    apply(YR_B_RETARGET_POINT);
    Check(aim==Coord(901,840,-1) && fuse.Fuse_Target()==aim && fuse.Fuse_Checkup(aim)==FUSE_WAIT,
        "E8 precise point retains signed altitude and resets arming delay");
    kind=Target::Aircraft;
    apply(YR_B_RETARGET);
    Check(aim==target && fuse.Fuse_Target()==aim && fuse.Fuse_Checkup(aim)==FUSE_EXPLODE_CLOSE,
        "E8 aircraft target cancels the previous point delay immediately");
    kind=Target::Ordinary;
    apply(YR_B_RETARGET);
    Check(fuse.Fuse_Checkup(target)==FUSE_WAIT && objects==3 && points==5,
        "E8 ordinary object re-arms even at unchanged coordinates");

    const FlightSegment falling(true);
    Check(falling.Falling() && !falling.Native() && falling.Managed() && !falling.Final() && !falling.Rebased(),
        "E8 drop is already integrated and does not own a terminal or trail reset");
    Coord end=start, origin=start;
    int turns=0, rebases=0;
    bool alive=true, ordered=true;
    const auto step = [&](FlightSegment& segment, int action, bool warhead=true, bool canTurn=true) {
        reply.value=action;
        return segment.Apply(reply,warhead,canTurn,end,v,read,[&] {
            ++turns;
            ordered &= end==start && origin==start && v.Z==3.;
            return alive;
        },[&](const Coord& next) {
            ++rebases;
            ordered &= turns==2 && v.Z==3.;
            origin=next;
        });
    };
    FlightSegment segment(false);
    const int before=cells;
    Check(step(segment,YR_B_NATIVE) && step(segment,YR_B_END_SEGMENT,false) &&
        segment.Native() && cells==before, "E8 ignored flight decisions never read the proposed cell");
    valid=false;
    reply.vx=reply.vy=reply.vz=0.;
    Check(step(segment,YR_B_MANAGED_ORIGIN) && segment.Native() && !turns && !rebases && end==start && v.X==7.,
        "E8 invalid rebase preserves native velocity and skips turn art");
    valid=true; alive=false;
    Check(!step(segment,YR_B_MANAGED_ORIGIN) && segment.Native() && turns==1 && !rebases &&
        end==start && v.X==7. && v.Z==3., "E8 retirement during turn aborts before writing the origin or velocity");
    alive=true;
    Check(step(segment,YR_B_MANAGED_ORIGIN) && segment.Rebased() && segment.Managed() && !segment.Final() &&
        ordered && rebases==1 && end==Coord(901,840,-1) && origin==end && v.Magnitude()==0.,
        "E8 live turn precedes origin update and zero velocity commit");
    reply.vz=-4.; origin=end=start; v.Z=3.;
    FlightSegment ordinary(false);
    Check(step(ordinary,YR_B_SEGMENT) && !ordinary.Native() && !ordinary.Managed() && !ordinary.Final() &&
        turns==3 && ordered && v.Z==-4., "E8 descending ordinary segment turns and retains native fuse processing");
    FlightSegment managed(false);
    Check(step(managed,YR_B_MANAGED) && turns==3 && managed.Managed() && !managed.Final() && !managed.Rebased(),
        "E8 continuous descent does not retrigger the turning animation");
    v.Z=0.;
    FlightSegment terminal(false);
    Check(step(terminal,YR_B_END_SEGMENT,true,false) && terminal.Final() && terminal.Managed() && turns==3,
        "E8 end segment respects consumed turn art and bypasses another fuse check");

    int lock=0, samples=0;
    double closure=0.;
    bool launching=true;
    const HomingMotion homing{launching,lock,samples,closure};
    v.Set(10.,0.,0.);
    homing.Accelerate(v,30,0,8,1);
    Check(launching && v.X==10. && !homing.Stalled(start,target,target,4) && !samples && !closure,
        "E8 unlocked launch coasts on odd frames and takes no closure samples");
    homing.Accelerate(v,30,0,8,2);
    Check(launching && v.X==11., "E8 unlocked launch accelerates by one on even frames");
    homing.Accelerate(v,40,0,8,3);
    Check(!launching && v.X==19., "E8 fast missile leaves launch before applying configured acceleration");
    launching=true;
    homing.Accelerate(v,20,2,7,4);
    Check(launching && lock==1 && v.X==20., "E8 timed lock ignores speed threshold and caps acceleration");
    homing.Accelerate(v,10,2,7,5);
    Check(!launching && lock==2 && v.X==17., "E8 lock expires on the exact tick and deceleration truncates half rate");
    homing.Accelerate(v,10,2,40,6);
    Check(v.X==0. && lock==2, "E8 over-speed braking cannot reverse the missile");
    Check(!homing.Stalled(start,Coord(800,800,52),Coord(800,800,60),2) && closure==2. &&
        !homing.Stalled(start,start,target,2) && samples==2,
        "E8 closure window tracks vertical distance and waits for the full sample count");
    Check(homing.Stalled(start,start,target,2) && closure==1. && samples==2,
        "E8 first post-window sample applies native decay before checking stall");
    closure=4.;
    Check(!homing.Stalled(start,start,target,2) && closure==2.,
        "E8 closure equal to the threshold does not force a hit");
    closure=-2.;
    Check(!homing.Stalled(start,start,target,2) && closure==-1.,
        "E8 negative closure retains native overshoot behavior");
}
