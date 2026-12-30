// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/projectile_shrapnel.h"

static void CheckProjectileShrapnel()
{
    using Volley=YR::ECS::ShrapnelVolley;
    using Result=Volley::Result;
    int reads=0;
    const auto distance=[&] { ++reads; return 3*CELL_LEPTON-1; };
    Check(Volley::Count(5,true,distance)==5 && !reads,"E8 fixed fragment count avoids distance query");
    Check(!Volley::Count(0,true,distance) && !reads,"E8 zero fragments avoid distance query");
    Check(Volley::Count(-7,false,distance)==3 && !reads,"E8 absent firer defaults to three fragments");
    Check(Volley::Count(-7,true,distance)==5 && reads==1,"E8 fragment decay uses whole cells");
    Check(!Volley::Count(-2,true,distance) && !Volley::Count(-1,true,distance),
        "E8 exhausted fragment decay stops at zero");
    Check(!Volley::Count(INT_MIN,true,distance) && reads==3,"E8 unrepresentable magnitude avoids signed overflow");
    Check(Volley::DefaultSpawn(true,false) && !Volley::DefaultSpawn(false,false) &&
        !Volley::DefaultSpawn(true,true),"E8 ground and building impacts require explicit permission");

    struct Body { bool IsActive=true, IsInLimbo=false; } source,target,other;
    Check(!Volley::Candidate<Body>(nullptr,&source) && !Volley::Candidate(&source,&source) &&
        Volley::Candidate(&target,&source),"E8 empty cells and firer are excluded before fragment policy");
    target.IsInLimbo=true;
    Check(!Volley::Candidate(&target,&source),"E8 post-filter limbo candidate is excluded");
    target={false,false};
    Check(!Volley::Candidate(&target,&source),"E8 deferred deletion prevents a fragment launch");
    target={};
    const Volley::Building primary{&source,1},a{&target,2},b{&other,3};
    Volley ordinary(1),unique(3);
    ordinary.Remember(a);
    Check(ordinary.Blocked(primary,primary) && !ordinary.Blocked(a,primary),
        "E8 primary building excluded even with repeat hits");
    Check(!unique.Blocked(a,primary) && !unique.Blocked(a,primary),
        "E8 refused building does not consume a footprint");
    unique.Remember(a);
    Check(unique.Blocked(a,primary) && !unique.Blocked({a.address,5},primary),
        "E8 first building hit uses registration identity");
    unique.Remember(b);
    Check(unique.Blocked(a,primary) && unique.Blocked(b,primary) &&
        !unique.Blocked({b.address,6},primary) && !unique.Blocked({primary.address,7},primary),
        "E8 secondary and primary footprint slots may be recycled");

    struct Ring {
        int cursor=0;
        bool Next(Cell& c) { if (cursor==4) return false; c=Cell(++cursor,3); return true; }
    } ring;
    int draws=0, attempts=0, ground=0;
    bool aligned=true;
    const auto center=[] { return Cell(1,1); };
    const auto draw=[&](int lo,int hi) {
        aligned &= lo==-2 && hi==2;
        return ++draws%2 ? -2 : 2;
    };
    const auto fallback=[&](Cell c) {
        ++ground;
        aligned &= c==Cell(-1,3) && draws==ground*2;
        return Result::Skip;
    };
    const auto attempt=[&](Cell c,int fired) {
        ++attempts;
        aligned &= c.X==attempts && fired==(attempts-1)/2;
        return attempts%2 ? Result::Skip : Result::Fired;
    };
    Volley::Fire(0,ring,attempt,center,draw,fallback);
    Check(!ring.cursor && !draws,"E8 no candidate scan with zero fragments");
    Volley::Fire(1,ring,attempt,center,draw,fallback);
    Check(aligned && ring.cursor==2 && !draws,"E8 failed launch preserves ordinal and next success ends scan");
    ring={}; attempts=0;
    Volley::Fire(5,ring,attempt,center,draw,fallback);
    Check(aligned && attempts==4 && draws==6 && ground==3,
        "E8 remaining ground slots draw X then Y once per slot even outside map");
    ring={}; draws=0;
    Volley::Fire(5,ring,[](Cell,int) { return Result::Stop; },center,draw,fallback);
    Check(ring.cursor==1 && !draws,"E8 retired parent stops candidate scan before fallback");
    ring.cursor=4;
    Volley::Fire(4,ring,attempt,center,draw,[](Cell) { return Result::Stop; });
    Check(draws==2,"E8 retired parent stops ground scatter immediately");
    const Coord from(100,300,500), end(140,780,0);
    for (bool cell : {false,true}) {
        TVelocity3D<double> reference;
        reference.Set(0,0,0);
        reference.Set_Yaw(::Direction(from,end));
        if (cell) reference.Set_Speed(40);
        reference.Set_Pitch(DirType(DIR_NE));
        if (!cell) reference.Set_Speed(40);
        const auto v=Volley::Velocity(from,end,40,cell);
        Check(v.X==reference.X && v.Y==reference.Y && v.Z==reference.Z,
            cell ? "E8 ground fragment speed precedes pitch" : "E8 object fragment pitch precedes speed");
    }
}
