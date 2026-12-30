// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_burst.h"
#include "game/ares_flight.h"

static void CheckProjectileBurst()
{
    using namespace YR::ECS;
    int draws=0, overrides=0, low=-1, high=-1;
    const auto draw=[&](int a,int b) { ++draws; low=a; high=b; return b; };
    const auto adjust=[&](int radius) { ++overrides; return radius+3; };
    Check(ClusterBurst::Radius((7<<16)|7,draw,adjust)==7 && !draws && !overrides,
        "E8 fixed cluster radius consumes no radius draw");
    Check(ClusterBurst::Radius((9<<16)|5,draw,adjust)==9 && low==5 && high==9 && draws==1 && !overrides,
        "E8 packed cluster range selects one radius and bypasses scalar provider");
    Check(ClusterBurst::Radius(-1,draw,adjust)==2*CELL_LEPTON+3 && low==CELL_LEPTON && draws==2 && overrides==1,
        "E8 native radius is sampled before the scalar override");
    Check(ClusterBurst::Radius((4<<16)|9,draw,adjust)==2*CELL_LEPTON+3 && draws==3 && overrides==2,
        "E8 inverted cluster bounds fall back to native radius");
    const Coord origin(1000,900,600);
    int hits=0, scatters=0;
    bool aligned=true;
    auto scatter=[&](const Coord& base,int index) {
        aligned &= base==origin && index==scatters;
        return base+Coord(++scatters,0,0);
    };
    ClusterBurst::Fire(origin,[] { return 3; },[&](const Coord& p) {
        aligned &= p==origin+Coord(hits,0,0);
        ++hits;
        return true;
    },scatter);
    Check(aligned && hits==3 && scatters==3,
        "E8 each cluster offset uses the original center and draws after the final hit");
    hits=scatters=0;
    ClusterBurst::Fire(origin,[] { return 4; },[&](const Coord&) { return ++hits<2; },scatter);
    Check(aligned && hits==2 && scatters==1, "E8 retired cluster stops before another scatter or detonation");

    const Cell center(10,10);
    int visits=0;
    Cell last;
    const bool completed=AresFlight::AirburstCellsWhile(center,1.5,[&](Cell at) {
        last=at;
        return ++visits<3;
    });
    Check(!completed && visits==3 && last==Cell(11,9), "E8 full airburst stops in row order when its parent retires");
    std::vector<Cell> cells{{11,10},{10,11},{9,10},center,{10,9}};
    draws=0;
    std::vector<Cell> fired;
    const auto launch=[&](Cell cell) { fired.push_back(cell); return true; };
    AirburstPattern::Fire(cells,center,1,3,draw,launch);
    Check(!draws && fired.size()==3 && fired[0]==Cell(11,10) && fired[1]==Cell(9,10) && fired[2]==Cell(10,9),
        "E8 spread retains caller order and both endpoints");
    fired.clear();
    AirburstPattern::Fire(cells,center,1,1,draw,launch);
    Check(fired.size()==1 && fired.front()==center && !draws, "E8 single ordered child uses the center");
    cells={{1,2},{2,2},{3,2}};
    fired.clear();
    bool batched=true;
    AirburstPattern::Fire(cells,center,2,8,draw,[&](Cell cell) {
        batched &= draws==3*(int(fired.size())/3+1) && low==2 && high==2;
        fired.push_back(cell);
        return fired.size()<4;
    });
    Check(batched && draws==6 && fired.size()==4 && fired[0].X==3 && fired[1].X==1 &&
        fired[2].X==2 && fired[3].X==2, "E8 partial shuffle batches draws, wraps in place and stops on retirement");

    struct Contact {
        bool IsActive=true, IsDown=true, IsInLimbo=false, IsSinking=false;
        int Strength=1;
    } candidate;
    Check(SplitOrder::Present(&candidate,false) && !SplitOrder::Present<Contact>(nullptr,false),
        "E8 split keeps a live target and drops a missing generation");
    candidate.IsActive=false;
    Check(!SplitOrder::Present(&candidate,false), "E8 retired candidate is skipped before deferred deletion");
    candidate.IsActive=true;
    candidate.IsDown=false;
    Check(!SplitOrder::Present(&candidate,true), "E8 unplaced candidate is rejected on reuse");
    candidate.IsDown=candidate.IsInLimbo=true;
    Check(!SplitOrder::Present(&candidate,false), "E8 passenger no longer on map is skipped even with valid registration");
    candidate.IsInLimbo=false;
    candidate.IsSinking=true;
    Check(SplitOrder::Present(&candidate,false) && !SplitOrder::Present(&candidate,true),
        "E8 sinking filter remains exclusive to extended targeting");
    candidate.Strength=0;
    Check(!SplitOrder::Present(&candidate,false), "E8 destroyed candidate cannot take another split child");

    using Kind=SplitOrder::Kind;
    draws=0;
    int rolls=0;
    const auto chance=[&] { ++rolls; return .75; };
    const auto other=[](int) { return false; };
    auto empty=SplitOrder::Begin(0,0,false,false,draw);
    Check(empty.Next(true,0.,0.,other,draw,chance,true).kind==Kind::Skip && rolls==1 && !draws,
        "E8 extended split still rolls against a zero accuracy before fallback");
    rolls=0;
    auto order=SplitOrder::Begin(1,3,false,true,draw);
    auto pick=order.Next(true,1.,0.,other,draw,chance);
    Check(pick.kind==Kind::Primary && rolls==1 && !draws && order.available==3,
        "E8 guaranteed primary still rolls accuracy and leaves alternative slots intact");
    pick=order.Next(false,1.,0.,other,draw,chance);
    Check(pick.kind==Kind::Take && pick.index==2 && rolls==1 && draws==1 && order.available==2,
        "E8 lost primary skips accuracy roll and can select an unallocated ground slot");
    pick=order.Next(true,0.,.5,[](int) { return true; },draw,chance);
    Check(pick.kind==Kind::Take && draws==3 && rolls==2 && order.available==1,
        "E8 rejected firer rerolls once before consuming a single slot");
    order=SplitOrder::Begin(0,9,true,false,draw);
    pick=order.Next(false,0.,0.,other,draw,chance);
    Check(pick.kind==Kind::Skip && draws==3 && rolls==2, "E8 no candidates and disabled cells require no fallback draws");
    order=SplitOrder::Begin(3,10,true,true,draw);
    pick=order.Next(false,0.,.5,[](int i) { return i==2; },draw,chance);
    Check(pick.kind==Kind::Repeat && pick.index==0 && order.cursor==1 && order.available==3 && draws==4 && rolls==3,
        "E8 repeating selection skips rejected firer by index and wraps without another draw");
    pick=order.Next(true,.5,1.,other,draw,chance);
    Check(pick.index==1 && order.cursor==2 && rolls==4 && draws==4,
        "E8 failed accuracy roll advances the repeat cursor without shrinking its pool");
    draws=0;
    int checks=0;
    const auto valid=[&](Cell cell) { ++checks; return cell==center; };
    Check(SplitOrder::Fallback(center,2,last,draw,valid) && last==center && draws==2 && checks==2,
        "E8 invalid alternate cell returns to center after exactly two draws");
    Check(!SplitOrder::Fallback(center,-1,last,draw,valid) && draws==2 && checks==2,
        "E8 disabled cell range cannot be passed into random selection");
    Check(!SplitOrder::Fallback(Cell(MAP_CELL_W-1,MAP_CELL_H-1),2,last,draw,valid) && draws==4 && checks==3,
        "E8 out-of-world fallback avoids map lookup and rejects invalid center");
    Check(SplitOrder::Within(origin+Coord(60,80,0),origin,100,false,false,false) &&
        !SplitOrder::Within(origin+Coord(60,80,1),origin,100,false,false,false) &&
        SplitOrder::Within(origin+Coord(60,80,500),origin,100,true,false,false),
        "E8 cylindrical split ignores altitude while spherical reach includes exact radius");
    Check(SplitOrder::Within(origin+Coord(200,0,0),origin,100,false,false,true) &&
        !SplitOrder::Within(origin+Coord(201,0,0),origin,100,false,false,true),
        "E8 airborne aircraft have exactly double extended reach");
    Check(SplitOrder::Within(origin+Coord(200,0,-LEVEL_LEPTON_H),origin,0,false,true,false) &&
        !SplitOrder::Within(origin+Coord(200,0,-LEVEL_LEPTON_H-1),origin,0,false,true,false),
        "E8 directly targeted foundation uses the native signed height exemption");

    int points=0, offsets=0, yaws=0;
    const Coord aim(1200,800,200);
    const auto point=[&] { ++points; return aim; };
    const auto offset=[&](Coord p,int lo,int hi) { ++offsets; return p+Coord(lo,hi,0); };
    Check(ChildFlight::Start(origin,false,true,0,0,point,offset)==origin && !points && !offsets,
        "E8 ordinary child launch reads neither target position nor scatter");
    Check(ChildFlight::Start(origin,true,true,3,7,point,offset)==Coord(1203,807,600) && points==1 && offsets==1,
        "E8 target launch restores parent height before scattering");
    const auto yaw=[&] { ++yaws; return 7; };
    auto v=ChildFlight::Velocity(origin,origin+Coord(3,4,12),26,false,false,0.,true,yaw);
    Check(v.X==6. && v.Y==8. && v.Z==24. && !yaws, "E8 directed child normalizes in three dimensions without yaw");
    v=ChildFlight::Velocity(origin,origin,26,false,false,0.,true,yaw);
    Check(!v.X && !v.Y && !v.Z && !yaws, "E8 zero-length directed shot stays finite");
    v=ChildFlight::Velocity(origin,origin+Coord(120,0,0),26,true,false,10.,true,yaw);
    Check(std::abs(v.X-std::sqrt(1440.))<1.e-9 && !v.Y && v.Z>0. && !yaws,
        "E8 arcing child takes precedence over direct heading");
    v=ChildFlight::Velocity(origin,aim,26,false,false,0.,false,yaw);
    Check(yaws==1 && v.Z==-26. && std::abs(v.X)+std::abs(v.Y)<1.e-10, "E8 undirected child consumes one facing selection and travels down");
    ChildFlight fan;
    v.Set(3.,4.,-7.);
    fan.Fan(v,0.,2);
    Check(fan.radial==1 && std::abs(v.X)<1.e-9 && v.Y==5. && v.Z==-7.,
        "E8 fan rotation preserves horizontal speed and vertical velocity");
    fan.Fan(v,0.,2);
    Check(!fan.radial && v.X==5. && !v.Y && v.Z==-7., "E8 fan cursor wraps after the final segment");
}
