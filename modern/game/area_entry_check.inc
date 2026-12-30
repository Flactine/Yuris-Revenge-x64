// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/area_entry.h"

static void CheckAreaEntry()
{
    using namespace YR::ECS;
    struct Options {
        bool AllowZeroDamage=false;
        int EMPDuration=0, CurtainDuration=0;
    } wh;
    Check(!AreaEntry::Ordinary(wh,0,false) && AreaEntry::Ordinary(wh,-1,false),
        "E8 area distinguishes inert zero from healing");
    Check(AreaEntry::Ordinary(wh,0,true) && AreaEntry::Ordinary(Options{true},0,false),
        "E8 research and explicit zero opt in to the ordinary path");
    Check(AreaEntry::Ordinary(Options{false,1},0,false) && AreaEntry::Ordinary(Options{false,0,-1},0,false),
        "E8 EMP and curtain independently require candidates at zero damage");

    struct Host {
        bool ordinary=false, field=false, changed=false, critical=false, spread=false, fracture=false;
        int order=0;
        void Record(int phase) { order=order*10+phase; }
        int MapEffects() { Record(1); return 0; }
        bool Ordinary() { Record(2); return ordinary; }
        int FieldMode() { Record(3); return field ? YR_B_FIELD_CYLINDER : 0; }
        bool ApplyField(int mode) { Record(mode==YR_B_FIELD_CYLINDER ? 4 : 9); return changed; }
        bool Critical() { Record(5); return critical; }
        bool SpreadAmmo() { Record(6); return spread; }
        bool BreakShield() { Record(7); return fracture; }
    } host;
    auto entry=AreaEntry::Begin(host);
    Check(host.order==123567 && entry.oreLevels==0 && !entry.Collect() && entry.EarlyResult()==1,
        "E8 empty blast preserves explicit ore override before early return");
    host={false,true,false,false,true};
    entry=AreaEntry::Begin(host);
    Check(host.order==123457 && !entry.areaAmmo && !entry.Collect() && entry.EarlyResult()==1,
        "E8 opted-in empty field suppresses per-hit ammo");
    host={false,true,true};
    entry=AreaEntry::Begin(host);
    Check(entry.fieldHit && !entry.Collect() && entry.EarlyResult()==0,
        "E8 independent ammo write can be the sole blast result");
    host={false,true,true,true};
    entry=AreaEntry::Begin(host);
    Check(entry.Collect() && !entry.onlyBreak && !entry.ordinary && entry.fieldHit && host.order==123457,
        "E8 critical-only blast keeps field result and still collects victims");
    host={false,false,false,false,true};
    entry=AreaEntry::Begin(host);
    Check(entry.Collect() && entry.areaAmmo && !entry.onlyBreak && !entry.ordinary,
        "E8 spread ammo alone admits candidates without ordinary view events");
    host={false,false,false,false,false,true};
    entry=AreaEntry::Begin(host);
    Check(entry.Collect() && entry.onlyBreak && entry.fracture,
        "E8 fracture alone collects shield targets without normal damage");
    host={true,false,false,false,false,true};
    entry=AreaEntry::Begin(host);
    Check(entry.Collect() && entry.ordinary && !entry.onlyBreak && entry.fracture,
        "E8 fracture with ordinary damage still delivers the hit");

    const Coord origin(400,400,512);
    const AmmoVolume sphere{origin,10.,false}, cylinder{origin,10.,true};
    Check(sphere.SquaredDistance(origin+Coord(6,8,0),false,false)==100. &&
        sphere.SquaredDistance(origin+Coord(6,8,1),false,false)<0.,
        "E8 field checks squared distance before integer truncation");
    Check(cylinder.SquaredDistance(origin+Coord(6,8,400),false,false)==100.,
        "E8 cylindrical ammo ignores height");
    Check(sphere.SquaredDistance(origin+Coord(20,0,0),false,true)==100. &&
        sphere.SquaredDistance(origin+Coord(21,0,0),false,true)<0. &&
        sphere.SquaredDistance(origin+Coord(20,0,0),false,false)<0.,
        "E8 only tracked aircraft get doubled ammo reach");
    Check(sphere.SquaredDistance(origin-Coord(30,0,LEVEL_LEPTON_H),true,false)==0. &&
        sphere.SquaredDistance(origin-Coord(0,0,LEVEL_LEPTON_H+10),true,false)>0. &&
        sphere.SquaredDistance(origin-Coord(0,0,LEVEL_LEPTON_H+11),true,false)<0.,
        "E8 center building ammo tolerance is one level");
    const AreaShape normal{origin,0}, flat{origin,YR_B_BLAST_CYLINDER|YR_B_BLAST_SKIP_AIR};
    const Coord point=origin-Coord(80,0,2*LEVEL_LEPTON_H);
    // Distance(a,b) here can bind the Point2D template. Use the explicit
    // 3D coordinate operation and require a nonzero height contribution.
    Check(normal.GroundDistance(point,true)==0 && origin.Distance_To(point)>80 &&
        normal.GroundDistance(point,false)==origin.Distance_To(point),
        "E8 native center building tolerance is two levels");
    const Coord low=point-Coord(0,0,1);
    Check(normal.GroundDistance(low,true)>0 &&
        normal.GroundDistance(low,true)==origin.Distance_To(low)-2*LEVEL_LEPTON_H &&
        flat.GroundDistance(flat.Project(low),true)==0 && normal.Project(low)==low,
        "E8 native and projected footprints retain separate heights");
    int queries=0;
    auto airborne=[&] { ++queries; return true; };
    Check(normal.Affects(false,airborne) && flat.Affects(true,airborne) && queries==0,
        "E8 neutral and underground paths avoid In_Air queries");
    Check(!flat.Affects(false,airborne) && queries==1 && flat.Affects(false,[] { return false; }),
        "E8 cylindrical blast respects air exclusions");
    const AreaShape groundSkip{origin,YR_B_BLAST_SKIP_GROUND};
    Check(!groundSkip.Affects(false,[] { return false; }) && groundSkip.Affects(false,airborne),
        "E8 ground exclusions retain aircraft");

    struct Node { Node* Next=nullptr; } tail, first{&tail}, deck, hull{&tail}, raised{&first};
    BlastOccupiers<Node> all{&first,&deck,&hull,&raised};
    Check(all.Next()==&first && all.Next()==&tail && all.Next()==&deck && all.Next()==&hull &&
        all.Next()==&raised && !all.Next(),"E8 ground and bridge chains precede singleton hulls");
    BlastOccupiers<Node> onlyDeck{nullptr,&deck};
    Check(onlyDeck.Next()==&deck && !onlyDeck.Next(),"E8 deck chain can be the first occupant");
    BlastOccupiers<Node> onlyHull{nullptr,nullptr,nullptr,&raised};
    Check(onlyHull.Next()==&raised && !onlyHull.Next(),"E8 virtual hull never follows origin links");
    struct Bin {
        int* slot[2]{};
        int Count() const { return 2; }
        int* operator[](int i) const { return slot[i]; }
    };
    struct Tracker {
        Bin TrackerVectors[400]{};
        int GetVectorIndex(Cell c) const { return c.X+20*c.Y; }
    } tracker;
    int a=1,b=2,c=3,d=4,e=5;
    tracker.TrackerVectors[21]={{&a,&b}};
    tracker.TrackerVectors[23]={{nullptr,&c}};
    tracker.TrackerVectors[61]={{&d,nullptr}};
    tracker.TrackerVectors[63]={{&e,nullptr}};
    tracker.TrackerVectors[64]={{&d,nullptr}};
    int visited=0;
    VisitBlastAir(tracker,Cell(2,2),0,[&](int* unit) { visited=visited*10+*unit; });
    Check(visited==12345,"E8 air bins include diagonal neighbors in row order with minimum extent one");
    visited=0;
    VisitBlastAir(tracker,Cell(2,2),2,[&](int* unit) { visited=visited*10+*unit; });
    Check(visited==123454,"E8 larger field coverage includes outer tracker bin");
}
