// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_terminal.h"
#include "persistence/stream_fixture.h"

static void CheckProjectileTerminal()
{
    using namespace YR::ECS;
    int samples=0, firers=0;
    const auto sample=[&] { ++samples; return FUSE_EXPLODE_FAR; };
    const auto jump=[&] { ++firers; return true; };
    const auto spent=ProjectileFuse::Evaluate(true,true,true,false,sample,jump);
    Check(spent.detonate && spent.result==FUSE_WAIT && !samples && !firers,
        "E8 terminal step skips native fuse and firer lookup");
    auto coast=ProjectileFuse::Evaluate(false,false,false,false,sample,jump);
    int damage=6;
    coast.Decay(true,damage);
    coast.Decay(true,damage);
    Check(!coast.detonate && !samples && !firers && damage==5,
        "E8 unguided unfueled shot skips sampling and stops decaying at five");
    auto overshot=ProjectileFuse::Evaluate(false,true,false,false,sample,jump);
    damage=7;
    overshot.Decay(true,damage);
    Check(overshot.detonate && overshot.result==FUSE_EXPLODE_CLOSE && samples==1 && firers==1 && damage==7,
        "E8 jumpjet converts one far sample to a close hit without decay");
    const auto dropped=ProjectileFuse::Evaluate(false,true,false,true,[] { return FUSE_EXPLODE_CLOSE; },jump);
    Check(!dropped.detonate && firers==1, "E8 dropping shot waits for landing even with a close fuse");
    Check(ProjectileFuse::Evaluate(false,true,true,true,sample,[] { return false; }).detonate && samples==2,
        "E8 forced landing still advances a nonterminal guided fuse exactly once");

    BulletTypeClass type("E8_AIM");
    type.IsInaccurate=type.IsAirburst=type.Splits=type.IsInvisible=type.FlakScatter=false;
    const auto accurate=ImpactAim::Read(type,false);
    const auto clipped=ImpactAim::Read(type,true);
    const Coord start(700,800,100);
    int targets=0, speeds=0;
    Coord target=start+Coord(32,0,0);
    const auto center=[&] { ++targets; return target; };
    const auto speed=[&] { ++speeds; return 65.; };
    Coord at=start;
    clipped.NearCenter(at,center);
    Check(!clipped.Snap(start,FUSE_EXPLODE_CLOSE,true,center,speed) && !clipped.AdjustAllowed(false) &&
        !targets && !speeds && at==start, "E8 clipped hit never reads a drifting target or restores the original aim");
    Check(accurate.Snap(start,FUSE_EXPLODE_CLOSE,false,center,speed) && !targets && !speeds,
        "E8 close fuse needs no midpoint or velocity sample");
    Check(!accurate.Snap(start,FUSE_EXPLODE_FAR,false,center,speed) && !targets,
        "E8 far fuse alone does not center a hit");
    accurate.NearCenter(at,center);
    Check(at==start, "E8 center correction excludes exactly 32 leptons");
    target.X--;
    accurate.NearCenter(at,center);
    Check(at==target, "E8 close center correction uses the latest target point");
    target=start+Coord(0,0,772);
    Check(accurate.Snap(start,FUSE_WAIT,true,center,speed) && !speeds,
        "E8 integer midpoint and collision division admit 386 leptons without speed lookup");
    // Native table sqrt rounds down before integer distance and division by three.
    target=start+Coord(393,0,0);
    Check(start.Distance_To(target)==392 && accurate.Snap(start,FUSE_WAIT,true,center,speed) && speeds==1,
        "E8 native truncated distance at 393 leptons includes exactly twice projectile speed");
    ++target.X;
    Check(start.Distance_To(target)/3==131 && !accurate.Snap(start,FUSE_WAIT,true,center,speed) && speeds==2,
        "E8 distant collision does not pull a hit onto its target");
    Check(ImpactAim::InReach(true,127) && !ImpactAim::InReach(true,128) &&
        ImpactAim::InReach(false,41) && !ImpactAim::InReach(false,42),
        "E8 terminal correction keeps distinct strict air and ground bounds");
    type.IsAirburst=true;
    Check(!ImpactAim::Read(type,false).CenterAllowed() && !ImpactAim::Read(type,false).AdjustAllowed(false),
        "E8 ordinary airburst suppresses center and fuse corrections");
    type.IsInvisible=true;
    Check(ImpactAim::Read(type,false).CenterAllowed() && ImpactAim::Read(type,false).AdjustAllowed(true),
        "E8 invisible direct airburst preserves electromagnetic exception");
    type.FlakScatter=true;
    Check(!ImpactAim::Read(type,false).CenterAllowed(), "E8 invisible flak scatter retains the scattered hit");
    type.IsAirburst=type.FlakScatter=false;
    type.Splits=true;
    Check(ImpactAim::Read(type,false).CenterAllowed() && !ImpactAim::Read(type,false).AdjustAllowed(false),
        "E8 split shot retains near center but cannot restore fuse destination");
    type.IsInaccurate=true;
    Check(!ImpactAim::Read(type,false).CenterAllowed(), "E8 inaccurate shot keeps the dispersed impact");
    at=start;
    int reads=0;
    const auto fuse=[&] { ++reads; return target; };
    ImpactAim::RestoreFuse(at,true,false,false,fuse);
    ImpactAim::RestoreFuse(at,false,true,false,fuse);
    ImpactAim::RestoreFuse(at,false,false,true,fuse);
    Check(at==start && !reads, "E8 forced, arcing and homing hits do not sample a saved fuse point");
    ImpactAim::RestoreFuse(at,false,false,false,[] { return COORD_NONE; });
    Check(at==start, "E8 absent fuse destination keeps the contact point");
    ImpactAim::RestoreFuse(at,false,false,false,fuse);
    Check(at==target && reads==1, "E8 ordinary unforced shot restores a valid fuse point once");

    YR_BReplyV1 reply{};
    reply.value=1; reply.impact_damage=0; reply.dx=600; reply.dy=700; reply.count=unsigned(-21);
    const auto point=[](const YR_BReplyV1& r, Coord& p) {
        return ReadFlightPoint(r,p,[](Cell) { return true; });
    };
    damage=37;
    reply.dx=-1;
    Check(ImpactAim::ApplyTerminal(reply,at,damage,point) && at==target && damage==37,
        "E8 invalid terminal override cannot partially apply damage");
    reply.dx=600;
    Check(ImpactAim::ApplyTerminal(reply,at,damage,point) && at==Coord(600,700,-21) && !damage,
        "E8 valid terminal override commits signed altitude and zero damage together");
    reply.value=2; reply.impact_damage=50;
    Check(!ImpactAim::ApplyTerminal(reply,at,damage,point) && !damage,
        "E8 terminal cancellation prevents the detonation stage");

    using Phase=DelayedImpact::Phase;
    bool pending=true;
    Check(DelayedImpact::Consume(pending,true)==Phase::Waiting && pending &&
        DelayedImpact::Consume(pending,false)==Phase::Ready && !pending &&
        DelayedImpact::Consume(pending,false)==Phase::Flying,
        "E8 pending animation completion can be consumed only once");
    struct Options { bool HasPreAnim; int PreAnim; };
    int fallbacks=0;
    auto fallback=[&] { ++fallbacks; return 17; };
    Check(!DelayedImpact::Animation(Options{true,0},true,fallback) &&
        DelayedImpact::Animation(Options{true,3},true,fallback)==3 &&
        !DelayedImpact::Animation(Options{false,0},false,fallback) && !fallbacks,
        "E8 explicit empty or custom pre-impact animation suppresses NUKEBALL lookup");
    Check(DelayedImpact::Animation(Options{false,0},true,fallback)==17 && fallbacks==1,
        "E8 only an implicit nuclear pre-impact animation uses the default");
    reads=0;
    at=start;
    const auto commit=[&](const Coord& p) { at=p; };
    const auto outside=[](const Coord&) { return false; };
    DelayedImpact::Detach(true,true,fuse,outside,commit);
    DelayedImpact::Detach(false,false,fuse,outside,commit);
    Check(!reads && at==start, "E8 stationary or clipped delay skips animation position lookup");
    DelayedImpact::Detach(false,true,fuse,outside,commit);
    Check(reads==1 && at==start, "E8 off-map animation endpoint cannot move the explosion");
}

static void CheckDelayedImpactLinks()
{
    BulletTypeClass shell("E8_DELAY");
    WarheadTypeClass wh("E8_WAIT");
    AnimClass original, restored, unrelated;
    const int tracked=AnimPtrTracker.Count();
    {
        BulletClass early;
        early.NextAnim=&original;
        early.SpawnNextAnim=true;
        Check(!ObjectLinks::Dispatch(&unrelated,true) && early.NextAnim==&original,
            "E8 unrelated animation destruction skips waiting projectile");
    }
    Check(!ObjectLinks::Dispatch(&original,true) && AnimPtrTracker.Count()==tracked,
        "E8 projectile destruction removes its pending animation subscription");

    StreamFixture stream;
    {
        BulletClass shot;
        shot.Construct(&shell,nullptr,nullptr,10,&wh,40,false);
        shot.NextAnim=&original;
        shot.SpawnNextAnim=true;
        shot.ImpactClipped=1;
        Check(SUCCEEDED(shot.Save(&stream,FALSE)), "E8 pending clipped impact saves with its original animation");
    }
    {
        BulletClass copy;
        SwizzleLoadScope scope;
        const auto loaded=SUCCEEDED(stream.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(copy.Load(&stream));
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&shell),&shell);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&wh),&wh);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&original),&restored);
        Check(loaded && SUCCEEDED(Swizzler.Reset()) && copy.NextAnim==&restored &&
            copy.SpawnNextAnim && copy.ImpactClipped && AnimPtrTracker.Count()==tracked,
            "E8 restore relocates waiting shot without adding a global animation tracker");
        Check(!ObjectLinks::Dispatch(&original,true) && copy.NextAnim==&restored &&
            ObjectLinks::Dispatch(&restored,true)==1 && !copy.NextAnim && copy.SpawnNextAnim &&
            !ObjectLinks::Dispatch(&restored,true),
            "E8 restored delay receives only one detach from the relocated animation");
    }
    {
        BulletClass failed;
        SwizzleLoadScope scope;
        const bool loaded=SUCCEEDED(stream.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(failed.Load(&stream));
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&shell),&shell);
        Swizzle_Here_I_Am(reinterpret_cast<SwizzleID>(&wh),&wh);
        Check(loaded && FAILED(Swizzler.Reset()) && !ObjectLinks::Dispatch(&original,true) &&
            !ObjectLinks::Dispatch(&restored,true) && AnimPtrTracker.Count()==tracked,
            "E8 missing animation fixup rejects the load without publishing a stale subscription");
    }
}
