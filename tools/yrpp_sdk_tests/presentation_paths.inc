// SPDX-License-Identifier: GPL-3.0-or-later
// Only the engine objects, event bus and rendering sinks are substitutes.
#include "yrpp_b_api.h"
namespace PathTest {
struct Side {
    bool ally{};
    int Spy_Mask() const { return 4; }
    bool Is_Ally(Side*) const { return ally; }
};
struct Art {
    bool infantry{};
    bool Makes_Infantry() const { return infantry; }
    const char* Name() const { return "FAC"; }
    int Fetch_ID() const { return 73; }
};
struct Anim {
    Side* Owner{};
    bool viaInfantry{},bound{};
    int policy=-1;
    bool remap{};
    void Set_Firing_Owner(Side* h, int kind, bool tint) {
        assert(bound && !Owner);
        Owner=h;
        policy=kind;
        remap=tint;
    }
    void Set_Infantry_Owner(Side* h,void*,Side* original,bool capture) {
        assert(h==original && !capture);
        Owner=h;
        viaInfantry=true;
    }
};
struct TechnoClass { Side* House{}; };
inline bool beam,owner,walking,periodEnabled;
inline int reply,period,queries,wakes,expectedKind=1;
}
namespace GameExtensions::Phase3Rules {
inline bool HasBeam() { return PathTest::beam; }
}
namespace GameExtensions::Battle {
using namespace PathTest;
inline bool Enabled(int stage) {
    return stage==YR_B_FIRE_OWNER ? owner : stage==YR_B_WAKE ? walking :
        stage==YR_B_UNIT_RULE && periodEnabled;
}
inline YR_BEventV1 Native(int stage,int value,Side*,const TechnoClass*,void*) {
    assert(stage==YR_B_FIRE_OWNER && !value);
    return {};
}
inline int Reduce(const YR_BEventV1& event,int low,int high) {
    ++queries;
    assert(event.type_index==73 && !std::strcmp(event.data.scene.type_name,"FAC"));
    return reply>=low && reply<=high && event.kind==expectedKind ? reply : 0;
}
inline void BindInvoker(Anim& a,const TechnoClass*) { a.bound=true; }
#include "fire_query.inc"
inline int UnitRule(int kind,const TechnoClass&,void*,int legacy,int lo,int hi) {
    assert(kind==YR_B_RULE_WALK_PERIOD && legacy==10 && !lo && hi==INT32_MAX);
    return period>=lo ? period : legacy;
}
inline int* Wake(const TechnoClass&,int kind,void*) {
    assert(kind==YR_B_WALKING);
    ++wakes;
    return nullptr;
}
}
namespace PathTest {
constexpr int RTTI_BUILDING=7;
struct Gun : TechnoClass {
    int Fetch_RTTI() const { return RTTI_BUILDING; }
    void fire(Anim* anim,Art* a,Art* weapon) {
        using namespace GameExtensions;
#include "fire_commit.inc"
    }
};
struct Point2D { int X,Y; };
inline int lookups,products,overlays,texts,requests,choice;
inline bool goodImage;
namespace AresUI {
inline int* Selected_Product(const auto&) { ++lookups; return &lookups; }
}
struct Building {
    bool IsSelected=true;
    Side *House,*PlayerPtr;
    Art* Class;
    int SpiedBy=0;
    struct { int MultiplayerObserver{}; } Session;
    void Draw_Text_Overlay(Point2D,Point2D,int) { ++overlays; }
    bool Draw_Production_Cameo(int,Point2D,int,const auto& place) { assert(place()); ++products; return goodImage; }
    void draw(Point2D* location,int* rect) {
#include "intel_commit.inc"
        ++texts;
    }
};
enum { LAND_WATER=1 };
struct Walker : TechnoClass {
    bool IsOnBridge{};
    int Land_Type() const { return LAND_WATER; }
    Walker* Get_Cell_Ptr() { return this; }
    int Get_Coord() const { return 0; }
    bool Is_Really_Moving_Now() const { return true; }
    void step(int Frame) {
        auto* LinkedTo=this;
        using ShapeFlags_Type=int;
        struct AnimClass { AnimClass(int*,int,int,int,int,int,bool) { assert(false); } };
#include "walk_commit.inc"
    }
};
}
static void CheckPresentationPaths() {
    using namespace GameExtensions;
    using namespace PathTest;
    Side player{},other{};
    Gun gun{{&player}};
    Art art{},weapon{};
    for (bool enabled:{false,true}) {
        beam=enabled;
        owner=false;
        art.infantry=true;
        Anim unclaimed{};
        gun.fire(&unclaimed,&art,&weapon);
        assert(!unclaimed.Owner && unclaimed.bound);
        owner=true;
        reply=1;
        gun.fire(&unclaimed,&art,&weapon);
        assert(unclaimed.Owner==&player && unclaimed.viaInfantry);
        Anim existing{&other};
        const int before=queries;
        gun.fire(&existing,&art,&weapon);
        assert(existing.Owner==&other && queries==before);
        art.infantry=false;
        Anim regular{};
        gun.fire(&regular,&art,&weapon);
        assert(!regular.Owner && regular.bound);
        expectedKind=0;
        gun.fire(&regular,&art,&weapon);
        assert(regular.Owner==&player && !regular.viaInfantry);
        expectedKind=1;
        regular={};
        art.infantry=true;
        reply=2;
        gun.fire(&regular,&art,&weapon);
        assert(!regular.Owner);
        expectedKind=2;
        for (bool tint:{false,true}) {
            Art source{tint};
            Anim assigned{};
            reply=32 | (tint ? 16 : 0) | 5;
            const int prior=queries;
            gun.fire(&assigned,&source,&weapon);
            assert(assigned.Owner==&player && !assigned.viaInfantry && assigned.policy==5);
            assert(assigned.remap==tint && queries==prior+1);
        }
        expectedKind=1;
    }
    YR_ClientPresentationV1 service{sizeof(service),[](int32_t,const char*) {
        ++requests; return choice;
    }};
    Building b{true,&other,&player,&art};
    Point2D point{};
    int rect{};
    auto draw=[&] { b.draw(&point,&rect); };
    published=&service;
    extent=sizeof(service);
    GameModule().Stop();
    draw();
    other.ally=true;
    draw();
    assert(overlays==1 && !requests && !lookups && !texts);
    b.SpiedBy=4;
    b.Class=nullptr;
    draw();
    assert(overlays==1 && !requests && !lookups && !texts);
    b.Class=&art;
    goodImage=true;
    draw();
    assert(requests==1 && products==1 && !texts);
    goodImage=false;
    draw();
    assert(products==2 && texts==1);
    choice=YR_INTEL_TEXT;
    goodImage=true;
    draw();
    assert(lookups==2 && texts==2);
    b.SpiedBy=0;
    b.Session.MultiplayerObserver=1;
    choice=YR_INTEL_HIDE;
    draw();
    assert(requests==4 && lookups==2 && texts==2);
    published=nullptr;
    extent=0;
    GameModule().Stop();
    draw();
    assert(requests==4 && products==3 && texts==2);
    Walker walker{};
    walker.step(10);
    assert(!wakes);
    walking=true;
    walker.step(9); walker.step(10);
    assert(wakes==1);
    periodEnabled=true;
    period=3;
    walker.step(9); walker.step(10);
    assert(wakes==2);
    period=0;
    walker.step(10);
    walker.IsOnBridge=true;
    period=1;
    walker.step(11);
    assert(wakes==2);
}
