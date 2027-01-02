// SPDX-License-Identifier: GPL-3.0-or-later
// Isolated behavior checks. check.ps1 extracts the production functions
// between named boundaries, without compiling or linking a host target.
#include "production_admission.h"
#include "extensions/client_site.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <chrono>
#include <initializer_list>
template<class T> struct List : std::vector<T> {
    using std::vector<T>::vector;
    int Count() const {return int(this->size());}
};
struct Point {int X{},Y{};};
struct FlyLocomotionClass {
    bool stationary=true;
    bool IsStationaryOnPad() const {return stationary;}
    FlyLocomotionClass* GetInterfacePtr(){return this;}
};
class BuildingTypeClass {public: int HeapID,NumberOfDocks;};
class AircraftTypeClass {
public:
    int HeapID;
    List<BuildingTypeClass*> Dock;
    bool IsAirportBound=true;
    bool proxy=false;
};
class BuildingClass {
public:
    BuildingTypeClass* Class;
    int Strength=10;
    bool IsActive=true,IsInLimbo=false,linked=true;
    int Get_Mission()const{return 0;}
    bool ContainsLink(AircraftClass*)const{return linked;}
    Point Docking_Coord(AircraftClass*)const{return {};}
};
class AircraftClass {
public:
    BuildingClass* DockNowHeadingTo{};
    FlyLocomotionClass Locomotion;
    Point pos;
    bool ContainsLink(BuildingClass*)const{return true;}
    int Get_Height_AGL()const{return 0;}
    int Landing_Altitude()const{return 0;}
    Point Get_Coord()const{return pos;}
};
List<AircraftTypeClass*> AircraftTypes;
enum {MISSION_CONSTRUCTION=1,MISSION_DECONSTRUCTION=2};
namespace GameExtensions::AirportExit {
bool Proxy(const AircraftTypeClass* t){return t->proxy;}
}
namespace ProductionAdmission {
#include "dock.inc"
}
#include "decisions.inc"
struct Group;
struct MemberStub {Group* Team; bool IsAutocreateRecruitable{};};
struct Group {
    bool IsHasBeen{},IsMoving{},IsFullStrength{},IsForcedActive{},IsLeaveMap{},IsAltered{};
    MemberStub* Member{};
    int Total{};
    void Remove(MemberStub* m){assert(Member==m);--Total;Member=nullptr;m->Team=nullptr;}
};
struct PoolStub {int clears{}; void Clear(){++clears;}};
namespace Entry {
using TEventType=int;
enum {TEVENT_SPIED=2,CELL_NONE=-1};
void* TargetTracker[2]{};
struct TagStub {
    std::vector<int> calls;
    int removeAt=0;
    void Spring(int id,void*,int) {
        calls.push_back(id);
        if (id==removeAt) TargetTracker[1]=nullptr;
    }
};
struct SiteStub {
    TagStub* Tag;
    bool IsActive=true,IsInLimbo=false;
    int Fetch_ID()const{return 1;}
};
struct AgentStub {
    bool IsActive=true,IsInLimbo=false;
    int Fetch_ID()const{return 0;}
    void Enter(SiteStub* tech) {
        TargetTracker[0]=this;TargetTracker[1]=tech;
        if (tech->Tag) {
#include "spy.inc"
        }
        tech->Tag->calls.push_back(100); // infiltration reached
    }
};
void Check(){
    AgentStub spy;
    TagStub log;
    SiteStub site{&log};
    spy.Enter(&site);
    assert((log.calls==std::vector<int>{2,53,54,100}));
    log.calls.clear();log.removeAt=53;spy.Enter(&site);
    assert((log.calls==std::vector<int>{2,53}));
    log.calls.clear();log.removeAt=2;spy.Enter(&site);
    assert((log.calls==std::vector<int>{2}));
}
}
#include <string>
namespace Ownership {
enum {RTTI_BUILDINGTYPE=1};
struct Type {bool DontScore=true; const char* Name()const{return "SITE";}};
struct Event {std::string String="SITE";bool TypeLookedUp=false;const Type* ResolvedType=nullptr;};
struct Context {Event event;};
List<const Type*> TechnoTypes;
int registrySlot=0;
const int* Resolve(int id) {return id==1 ? &registrySlot : nullptr;}
namespace YR::Common {
struct TypeKey {
    int category=1,id=0;
    static TypeKey From(const Type&){return {};}
};
int Active(int,TypeKey){return 0;}
int Owned(int,TypeKey){return 0;}
}
namespace BuildingIndex {
bool HasUnscored(const int*,int){return true;}
}
#include "owns.inc"
void Check(){
    Type type;
    TechnoTypes.push_back(&type);
    Context ctx;
    assert(Owns(&ctx,1,"OTHER")==-1 && !ctx.event.TypeLookedUp);
    assert(Owns(&ctx,1,"SITE")==1 && ctx.event.TypeLookedUp);
    assert(Owns(&ctx,1,"OTHER")==-1 && Owns(&ctx,0,"SITE")==-1);
    type.DontScore=false;
    assert(Owns(&ctx,1,"SITE")==0);
    TechnoTypes.clear();ctx.event={};
    assert(Owns(&ctx,1,"SITE")==-1);
}
}
#include "extensions/yrpp_b2_followup.h"
namespace Scenarios {
enum {YR_CT_SUPER_CHECK,YR_CT_SUPER,YR_CT_DENY=1,NoFunds,RTTI_UNIT,YR_LIFT_ENABLE=1,MISSION_MOVE};
struct Type {
    int HeapID=1;
    int Fetch_Heap_ID()const{return HeapID;}
    const char* Name()const{return "test";}
};
struct Side {
    int HeapID=0;
    bool human=true;
    bool Is_Human_Player()const{return human;}
};
struct SuperClass {
    Side* House;
    Type* Class;
    bool IsOneTime=false,Firing=false,ready=false,funds=true;
};
bool Ready(const SuperClass& sw){return sw.ready;}
bool Affordable(const SuperClass& sw){return sw.funds;}
void Notify(SuperClass&,int){}
namespace SWAPI {bool Available(const SuperClass&){return true;}}
enum class Result {Activated,Rejected,NormalDebit};
struct Config {bool AI=true;};
bool allowed=true,active=true;
int requests=0;
YR_WorldChoicesV1 table{};
namespace GameExtensions {
namespace B2 {
using ::GameExtensions::B2::Decision;
using ::GameExtensions::B2::SaveFlags;
const YR_WorldChoicesV1* Choices(){return active ? &table : nullptr;}
int Choose(int op,int a,int b,int c,int d,int old){return Decision(Choices(),op,a,b,c,d,old);}
}
namespace Counters {
bool Active(int){return false;}
int Run(int,Side*,const char*,void* =nullptr,void* =nullptr,int=0){return 0;}
void ApplySuperLinks(SuperClass&){}
}
namespace MissionActions { bool RequestSuperSave(){++requests;return allowed;} }
namespace Battle {void SuperPlan(SuperClass&,int,int,bool,bool){}}
namespace Phase3Rules {void ApplyLimboKill(Side&,Type&){}}
namespace MapRules {bool Active(){return true;}}
namespace MapEvents {constexpr int ShieldBroken=600; bool Available(){return allowed;}}
namespace Units {
struct TraitsStub {int flags=YR_LIFT_ENABLE;};
const TraitsStub* Traits(const char*){static TraitsStub cfg;return &cfg;}
}
}
Result Order(SuperClass& sw,bool automatic,SuperClass*& committed){
    Config cfg;
    const bool save=true,player=true;
#include "save.inc"
    return Result::NormalDebit;
}
struct TechnoClass {
    struct { int HP; } ShieldData;
    bool Is_Techno()const{return true;}
    int Fetch_ID()const{return 5;}
};
bool Broken(int event,const TechnoClass* object){
    const int Event=600;
#include "shield.inc"
    return false;
}
namespace ProductionAdmission {
int calls=0;
bool enabled=false;
bool Enabled(){++calls;return enabled;}
}
bool played=false;
void Exit(bool infantry,bool roof){
    Type entry;
    const auto* type=&entry;
    struct Site {Type* Class;} site{&entry};
#include "exit.inc"
    played=true;
}
struct Movement {bool moving=false;bool Is_Moving_Now()const{return moving;}};
struct UnitClass {
    int id;
    Type* Class;
    Movement* Locomotion;
    UnitClass* Member=nullptr;
    bool House=true,IsActive=true,IsInLimbo=false,DestructionSettled=false;
    int Strength=10,LiftRequest=-1,LiftedUnit=-1,BoardingRider=-1;
    int Fetch_RTTI()const{return RTTI_UNIT;}
    int Fetch_ID()const{return id;}
    bool IsDeactivated()const{return false;}
    bool Drop_Lift(){LiftedUnit=-1;return true;}
    bool Can_Lift_Unit(const UnitClass& u)const{return u.id!=id;}
    void QueueMission(int,bool){}
    void Assign_Destination(UnitClass* u,bool){LiftRequest=u->id;}
};
struct Grid {
    UnitClass* target;
    int queries=0;
    bool In_Radar(int)const{return true;}
    Grid& operator[](int){return *this;}
    UnitClass* Cell_Unit(bool){++queries;return target;}
};
struct Squad {
    UnitClass* first;
    int Fetch_ID()const{return 19;}
    UnitClass* Get_Member(){return first;}
    bool Run(Grid& Map,bool collect) {
        const int at=7,wp=1;
        bool IsNextMission=true;
#include "carrier.inc"
        return IsNextMission;
    }
};
void Check(){
    table.base.base.base.struct_size=sizeof(table);
    table.base.base.base.semantics=1;
    table.choose=[](int op,int a,int b,int c,int,int* out){
        if (op==YR_B2_MANUAL_SAVE) *out=a;
        else if (op==YR_B2_SHIELD_EVENT) *out=1;
        else if (op==YR_B2_LIFT_MEMBER) *out=b==42;
        else if (op==YR_B2_EXIT_ANIM) *out=c;
        else return 0;
        return 1;
    };
    Side side;
    Type type;
    SuperClass sw{&side,&type};
    SuperClass* committed=nullptr;
    type.HeapID=3;
    assert(Order(sw,true,committed)==Result::Rejected && !requests);
    side.human=false;
    assert(Order(sw,false,committed)==Result::Rejected && !requests);
    side.human=true;sw.funds=false;
    assert(Order(sw,false,committed)==Result::Rejected && !requests);
    sw.funds=true;allowed=false;
    assert(Order(sw,false,committed)==Result::Rejected && requests==1 && !committed);
    allowed=true;
    assert(Order(sw,false,committed)==Result::Activated && requests==2 && committed==&sw && !sw.Firing);
    sw.IsOneTime=true;
    assert(Order(sw,false,committed)==Result::NormalDebit && requests==3);
    sw.IsOneTime=false;type.HeapID=0;
    assert(Order(sw,false,committed)==Result::Rejected && requests==3);
    sw.ready=true;
    assert(Order(sw,false,committed)==Result::NormalDebit && requests==4);
    TechnoClass shield{30};
    assert(!Broken(599,&shield) && !Broken(600,nullptr) && Broken(600,&shield));
    allowed=false;assert(!Broken(600,&shield));allowed=true;
    Movement m;
    UnitClass x{11,&type,&m},y{42,&type,&m},rider{8,&type,&m};
    Grid grid{&rider};
    x.Member=&y;
    Squad squad{&x};
    assert(!squad.Run(grid,true) && x.LiftRequest<0 && y.LiftRequest==8);
    assert(!squad.Run(grid,true) && grid.queries==1);
    y.LiftRequest=-1;y.Member=&x;x.Member=nullptr;squad.first=&y;
    assert(!squad.Run(grid,true) && y.LiftRequest==8);
    y.LiftRequest=-1;y.LiftedUnit=8;m.moving=true;
    assert(!squad.Run(grid,false) && y.LiftedUnit==8);
    m.moving=false;assert(squad.Run(grid,false) && y.LiftedUnit<0);
    for(bool enabled:{true,false}){
        ProductionAdmission::enabled=enabled;
        played=false;Exit(true,true);assert(played);
        played=false;Exit(true,false);assert(!played);
    }
    assert(!ProductionAdmission::calls);
    active=false;
    assert(!Broken(600,&shield));shield.ShieldData.HP=0;assert(Broken(600,&shield));
    played=false;Exit(true,true);assert(!played && ProductionAdmission::calls==1);
    ProductionAdmission::enabled=true;Exit(true,false);assert(played);
}
}
int main(){
    Scenarios::Check();
    Entry::Check(); Ownership::Check();
    BuildingTypeClass a{0,1},b{1,1};
    BuildingClass pad{&a},other{&b};
    AircraftClass plane{};
    plane.DockNowHeadingTo=&pad;
    plane.pos={128,0};assert(Parked(plane));
    plane.pos={128,1};assert(!Parked(plane));
    plane.pos={-129,0};assert(!Parked(plane));
    plane.pos={0,0};pad.linked=false;assert(!Parked(plane));
    pad.linked=true;plane.Locomotion.stationary=false;assert(!Parked(plane));
    AircraftTypeClass both{0,{&a,&b}},onlyA{1,{&a}},onlyB{2,{&b}};
    AircraftTypes={&both,&onlyA,&onlyB};
    using ProductionAdmission::Docks;
    Docks p;
    p.Add(pad);p.Add(other);p.Reserve(both,1);
    assert(p.Accept(onlyA) && p.Accept(onlyB) && p.Accept(onlyA));
    Docks full;
    full.Add(pad);full.Add(other);full.Reserve(both,1);full.Reserve(onlyA,1);
    assert(!full.Accept(onlyB) && !full.Accept(onlyA));
    onlyB.proxy=true;assert(full.Accept(onlyB));onlyB.proxy=false;
    Docks lost;
    pad.IsInLimbo=true;lost.Add(pad);assert(!lost.Accept(onlyA));pad.IsInLimbo=false;
    Group g;
    MemberStub m{&g},n{&g};
    g.Member=&m;g.Total=2;
    assert(Apply(g,2,&m) && m.IsAutocreateRecruitable && !g.IsHasBeen && g.Total==1);
    g.Member=&n;g.IsMoving=true;assert(!Apply(g,2,&n));
    g.IsMoving=false;assert(Apply(g,2,&n) && g.IsHasBeen && g.IsAltered);
    PoolStub pool;
    int best=0;bool special=false;
    assert(Admit(pool,best,special,4));special=true;
    assert(Admit(pool,best,special,4) && special && !Admit(pool,best,special,3));
    assert(Admit(pool,best,special,5) && !special && pool.clears==2);
    assert(Deploy(0,false,7,7) && !Deploy(2,true,7,7) && Deploy(1,true,7,8));
    using namespace GameExtensions::Client;
    assert(Anchor(0xe4,0,3)==2 && Anchor(0x11b,0,3)==0);
    int visits=0;
    assert(Perimeter(0xe4,1,4,1,4,[&](int x,int y){++visits;return x==1 && y==1;}));
    assert(visits==2);
    visits=0;
    assert(Perimeter(0x11b,1,4,1,4,[&](int x,int y){++visits;return x==1 && y==2;}));
    assert(visits==1);
    const auto start=std::chrono::steady_clock::now();
    int passed=0;
    for(int i=0;i<10000;++i) {
        Docks q;
        q.Add(pad);q.Add(other);q.Reserve(both,1);
        passed+=q.Accept(onlyA);
    }
    assert(passed==10000);
    const auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start);
    std::printf("B2 cases OK. 10000 two-pool fixtures including setup and destruction: %lld us\n",static_cast<long long>(us.count()));
}
