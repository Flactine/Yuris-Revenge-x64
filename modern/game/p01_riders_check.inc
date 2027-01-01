// SPDX-License-Identifier: GPL-3.0-or-later
// Opt-in in the real Phobos check. No additional objects for the default run.
#include "game/extensions/yrpp_a.h"
#include "game/extensions/slot_runtime.h"
namespace P01Riders {
namespace M=GameExtensions::Modules;
struct Passenger final : InfantryClass {
    int placements=0;
    bool accept=true;
    Coord at{};
    bool In_Air() const override { return false; }
    bool Limbo() override { IsInLimbo=true;return true; }
    void Assign_Destination(AbstractClass* obj,bool) override { NavCom=obj; }
    void QueueMission(MissionType m,bool) override { CurrentMission=m; }
    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override {
        return MOVE_OK;
    }
    bool Unlimbo(const Coord& where,Dir256) override {
        ++placements;
        if (!accept) return false;
        at=where;
        IsInLimbo=false;
        return true;
    }
    ~Passenger() override { House=nullptr; Class=nullptr; IsInLimbo=true; }
};
struct SpawnType final : InfantryTypeClass {
    using InfantryTypeClass::InfantryTypeClass;
    mutable int calls=0,during=-1;
    mutable std::unique_ptr<Passenger> made;
    bool fail=false;
    ObjectClass* Create_One_Of(HouseClass* house) const override {
        ++calls; during=ScenarioInit;
        if (fail || made) return nullptr;
        made=std::make_unique<Passenger>();
        made->Class=const_cast<SpawnType*>(this);
        made->House=house; made->Strength=37;
        made->IsActive=made->IsInLimbo=true;
        return made.get();
    }
};
struct Transport final : UnitClass {
    bool In_Air() const override { return false; }
    int Get_Height_AGL() const override { return 0; }
    bool Limbo() override { IsInLimbo=true;return true; }
    ~Transport() override { House=nullptr; Class=nullptr; IsInLimbo=true; }
};
struct Site final : BuildingClass {
    bool Mark(MarkType) override { return true; }
    ~Site() override { House=nullptr;Class=nullptr;IsInLimbo=true; }
};
struct Types {
    InfantryTypeClass squad{"P01_SQUAD"};
    SpawnType child{"P01_CHILD"};
    UnitTypeClass boat{"P01_BOAT"},ordinary{"P01_PLAIN"};
    BuildingTypeClass depot{"P01_SITE"};
    explicit Types(CCINIClass& rules) {
        squad.MaxPassengers=2;
        squad.InitialPayload.Types.Add(&child);
        child.Speed=SPEED_HOVER;
        child.Size=1.;
        boat.MaxPassengers=ordinary.MaxPassengers=2;
        boat.SizeLimit=ordinary.SizeLimit=10.;
        boat.Speed=SPEED_HOVER;
        boat.EnterTransportSound=boat.LeaveTransportSound=-1;
        ordinary.Size=1.;ordinary.Speed=SPEED_TRACK;ordinary.MZone=MZONE_NORMAL;
        if (std::getenv("YR_P01_REBOARD")) {
            ordinary.EnterTransportSound=ordinary.LeaveTransportSound=-1;
            rules.Put_String("P01_PLAIN","NoQueueUpToEnter","yes");
            rules.Put_String("P01_PLAIN","NoQueueUpToEnter.BoardDistance","384");
            rules.Put_String("P01_PLAIN","NoQueueUpToUnload","yes");
        }
        depot.Size=BSIZE_11;depot.UnitAbsorb=true;depot.SizeLimit=10.;
        depot.MaxPassengers=1;
        rules.Put_String("P01_BOAT","Passengers.SyncOwner","yes");
        rules.Put_String("P01_BOAT","Passengers.SyncOwner.RevertOnExit","yes");
        rules.Put_String("P01_BOAT","AmphibiousUnload","yes");
        rules.Put_String("P01_BOAT","NoQueueUpToUnload","yes");
        rules.Put_String("P01_SITE","NoQueueUpToEnter","yes");
        rules.Put_String("P01_SITE","NoQueueUpToEnter.BoardDistance","384");
    }
};
// The pp1 caller has installed cells (10,10) and (9,10). Keep the
// retry on land, without the water unload or passenger owner extensions.
static void Reboard(Types& t,HouseClass& owner) {
    struct Carrier final : UnitClass {
        CellClass* home{};
        int admits{};
        CellClass* Get_Cell_Ptr() const override { return home; }
        bool In_Air() const override { return false; }
        int Get_Height_AGL() const override { return 0; }
        RadioMessageType Receive_Message(RadioClass* from,RadioMessageType msg,RadioMessageParam& value) override {
            if (msg==RADIO_CAN_LOAD) { ++admits;return RADIO_ROGER; }
            return UnitClass::Receive_Message(from,msg,value);
        }
        ~Carrier() override { House=nullptr;Class=nullptr;IsInLimbo=true; }
    };
    const auto saved=Scen->RandomNumber;
    const bool active=GameActive;
    const int depth=ScenarioInit;
    const int slot=10*MAP_CELL_W+10;
    auto* const previous=Map.Array[slot-2];
    CellClass farWest;
    farWest.CellID=Cell(8,10);
    Map.Array[slot-2]=&farWest;
    auto transport=std::make_unique<Carrier>();
    auto guest=std::make_unique<Passenger>();
    auto& bus=*transport;auto& p=*guest;
    bus.home=Map.Array[slot];
    const Coord center(bus.home->CellID);
    bus.Class=&t.ordinary;bus.House=&owner;bus.Strength=100;
    bus.IsActive=true;bus.IsInLimbo=false;bus.CurrentMission=MISSION_GUARD;
    bus.MissionQueue=MISSION_NONE;
    bus.ObjectClass::Set_Coord(center);
    bus.PrimaryFacing.Set(DirType(FACING_E));
    p.Class=&t.child;p.House=&owner;p.Strength=37;
    p.IsActive=true;p.IsInLimbo=false;
    p.ObjectClass::Set_Coord(Coord(center.X-256,center.Y,center.Z));
    GameActive=true;
    auto enter=[&] {
        p.NavCom=&bus;p.CurrentMission=MISSION_ENTER;p.MissionQueue=MISSION_NONE;
        return M::MissionBoard(bus,p);
    };
    const auto first=enter();
    const bool boarded=first==1 && bus.admits==1 && bus.Cargo.How_Many()==1 &&
        bus.Cargo.Attached_Object()==&p && p.Transporter==&bus && p.IsInTransport && p.IsInLimbo;
    const bool ready=boarded && GameExtensions::Counters::Slots::FastTransfer(bus,p,true);
    Verify(ready,
        "P01 N094 ground fast board fills one seat");
    if (ready) {
        bus.CurrentMission=MISSION_UNLOAD;bus.Status=0;
        p.accept=false;
        const int failed=bus.Do_MISSION_UNLOAD();
        Verify(failed==15 && p.placements==1 && p.IsInTransport && p.IsInLimbo &&
            p.Transporter==&bus && bus.Cargo.Attached_Object()==&p &&
            bus.Cargo.How_Many()==1 && ScenarioInit==depth,
            "P01 N094 rejected ground placement retains the original seat");
        p.accept=true;
        const int placed=bus.Do_MISSION_UNLOAD();
        const bool out=placed==15 && p.placements==2 && !p.IsInLimbo && !p.Transporter &&
            !bus.Cargo.How_Many() && ScenarioInit==depth;
        Verify(out && !p.IsInTransport,
            "P01 N094 ground retry clears the in-transport flag");
        bus.CurrentMission=MISSION_GUARD;
        const int next=out ? enter() : 0;
        const int again=next==1 ? M::MissionBoard(bus,p) : 0;
        Verify(next==1 && again==1 && bus.admits==2 && p.IsInTransport && p.IsInLimbo &&
            p.Transporter==&bus && bus.Cargo.How_Many()==1 && bus.Cargo.Attached_Object()==&p,
            "P01 N094 reboard and duplicate admission keep a single rider");
        auto queued=std::make_unique<Passenger>();
        auto& second=*queued;
        second.Class=&t.child;second.House=&owner;second.Strength=37;
        second.IsActive=true;second.IsInLimbo=false;second.accept=true;
        second.CurrentMission=MISSION_MOVE;second.MissionQueue=MISSION_NONE;
        second.QueueUpToEnter=&bus;
        second.ObjectClass::Set_Coord(Coord(center.X+384,center.Y,center.Z));
        Verify(M::MissionBoard(bus,second)<0 && bus.Cargo.How_Many()==1,
            "queued rider respects exclusive board distance");
        second.ObjectClass::Set_Coord(Coord(center.X+256,center.Y,center.Z));
        Verify(M::MissionBoard(bus,second)==1 && !second.QueueUpToEnter &&
            second.Transporter==&bus && bus.Cargo.How_Many()==2,
            "waiting passenger can board before obtaining a radio link");
        bus.CurrentMission=MISSION_UNLOAD;bus.Status=0;
        Verify(bus.Do_MISSION_UNLOAD()==15 && !bus.Cargo.How_Many() &&
            !p.IsInTransport && !second.IsInTransport && !second.Transporter &&
            !p.Transporter && second.placements==1 && p.placements==3 && ScenarioInit==depth,
            "two ground passengers exit during one unload update");
    }
    if (bus.Cargo.Attached_Object()==&p) bus.Cargo.Detach_Object();
    p.NavCom=nullptr;p.Transporter=nullptr;
    Map.Array[slot-2]=previous;
    Scen->RandomNumber=saved;
    GameActive=active;
}
static void Load(Types& t,HouseClass& owner) {
    if (std::getenv("YR_P01_REBOARD")) Reboard(t,owner);
    auto a=std::make_unique<Passenger>(),b=std::make_unique<Passenger>();
    a->Class=b->Class=&t.squad;
    a->House=b->House=&owner;
    a->Strength=b->Strength=100;
    a->IsActive=b->IsActive=true;
    const int before=ScenarioInit;
    ScenarioInit=3;
    t.child.fail=true;
    t.squad.InitialPayload.Apply(*a);
    const bool cleaned=ScenarioInit==3 && !t.child.during;
    ScenarioInit=before;
    Verify(cleaned && a->InitialPayloadApplied && t.child.calls==1 && !a->Cargo.How_Many(),
        "P01 D412 failed create restores scenario depth and consumes the initial placement");
    t.child.fail=false;
    t.squad.InitialPayload.Apply(*a);
    t.squad.InitialPayload.Apply(*b);
    auto* p=t.child.made.get();
    Verify(t.child.calls==2 && p && p->Transporter==b.get() && p->House==&owner &&
        p->IsInLimbo && p->IsInPlayfield && p->IsInTransport && b->Cargo.How_Many()==1 &&
        b->Cargo.Attached_Object()==p && b->InitialPayloadApplied,
        "P01 D412 actual infantry cargo and transporter both written");
    Verify(b->Cargo.Detach_Object()==p,"P01 D412 detach original seat");
    p->Transporter=nullptr;
    p->IsInTransport=false;
    t.squad.InitialPayload.Apply(*b);
    Verify(!b->Cargo.How_Many() && t.child.calls==2 && b->InitialPayloadApplied,
        "P01 D412 empty hold never refilled by repeated placement");
    t.child.made.reset();
}
// Independent of the H01/H02 amphibious and absorber changes. Walk
// real ENTER, native radio refusal, Captured, roster accounting and Detach.
static void Capture(Types& t,CellClass& cell,HouseClass& a,HouseClass& b) {
    struct Carrier final : UnitClass {
        CellClass* home{};
        HouseClass* interrupt{};
        int admits{};
        Passenger* redirect{};
        InfantryTypeClass* convert{};
        CellClass* Get_Cell_Ptr() const override { return home; }
        bool In_Air() const override { return false; }
        void Assign_Target(AbstractClass* obj) override { TarCom=obj; }
        void Assign_Destination(AbstractClass* obj,bool) override { NavCom=obj; }
        void QueueMission(MissionType m,bool) override { MissionQueue=m; }
        RadioMessageType Receive_Message(RadioClass* from,RadioMessageType msg,RadioMessageParam& value) override {
            if (msg==RADIO_CAN_LOAD) {
                ++admits;
                if (redirect) {
                    auto* guest=redirect;
                    redirect=nullptr;
                    if (convert) guest->Class=convert;
                    else guest->NavCom=nullptr;
                    return RADIO_ROGER;
                }
                if (interrupt) {
                    House=interrupt;
                    interrupt=nullptr;
                    return RADIO_ROGER;
                }
            }
            return UnitClass::Receive_Message(from,msg,value);
        }
        ~Carrier() override { House=nullptr; Class=nullptr; IsInLimbo=true; }
    };
    auto transport=std::make_unique<Carrier>();
    auto passenger=std::make_unique<Passenger>();
    auto& bus=*transport;
    auto& p=*passenger;
    const auto originalRng=Scen->RandomNumber;
    const bool active=GameActive;
    const bool noScore=t.boat.DontScore;
    const auto hurt=a.WhoLastHurtMe;
    const auto score=b.PointTotal;
    const int from=a.CurInfantry,to=b.CurInfantry;
    GameActive=true;
    t.boat.DontScore=true;
    bus.Class=&t.boat;bus.House=&a;bus.Strength=100;bus.home=&cell;
    bus.IsActive=true;bus.IsInLimbo=false;bus.CurrentMission=MISSION_GUARD;
    bus.MissionQueue=MISSION_NONE;
    const Coord start(cell.CellID);
    bus.ObjectClass::Set_Coord(start);
    p.Class=&t.child;p.House=&a;p.Strength=37;
    p.IsActive=true;p.IsInLimbo=false;p.CurrentMission=MISSION_ENTER;
    p.MissionQueue=MISSION_NONE;p.NavCom=&bus;
    p.ObjectClass::Set_Coord(Coord(start.X-384,start.Y,start.Z));
    Verify(M::FastBoardDistance(t.boat)==384 && M::MissionBoard(bus,p)<0 &&
        bus.admits==0 && !p.IsInLimbo && !bus.Cargo.How_Many(),
        "P01 N094 384 rejects before vehicle radio");
    p.ObjectClass::Set_Coord(Coord(start.X-383,start.Y,start.Z));
    if (std::getenv("YR_P01_REDIRECT")) {
        bus.redirect=&p;
        Verify(p.FootClass::Do_MISSION_ENTER()==1 && bus.admits==1 && !p.NavCom &&
            !p.Transporter && !p.IsInTransport && !p.IsInLimbo && !bus.Cargo.How_Many() &&
            !p.PassengerOriginalHouse,"P01 N094 radio cancellation preserves the empty hold");
        p.NavCom=&bus;
        bus.redirect=&p;bus.convert=&t.squad;
        Verify(p.FootClass::Do_MISSION_ENTER()==1 && bus.admits==2 && p.Class==&t.squad &&
            p.NavCom==&bus && !p.Transporter && !p.IsInTransport && !p.IsInLimbo &&
            !bus.Cargo.How_Many() && !p.PassengerOriginalHouse,
            "P01 N094 radio type replacement requires a fresh admission");
        p.Class=&t.child;bus.convert=nullptr;bus.admits=0;
    }
    bus.interrupt=&b;
    Verify(p.FootClass::Do_MISSION_ENTER()==1 && bus.admits==1 && bus.House==&b &&
        !bus.Cargo.How_Many() && !p.IsInTransport && !p.IsInLimbo && !p.Transporter &&
        !p.PassengerOriginalHouse,"P01 N094 owner changed in RADIO_CAN_LOAD aborts without writes");
    bus.House=&a;
    a.Tracking_Add(&p,false);
    Verify(p.FootClass::Do_MISSION_ENTER()==1 && bus.admits==2 && bus.Cargo.How_Many()==1 &&
        bus.Cargo.Attached_Object()==&p && p.Transporter==&bus && p.IsInTransport &&
        p.IsInLimbo && p.PassengerOriginalHouse==&a && p.House==&a &&
        a.CurInfantry==from+1 && b.CurInfantry==to,
        "P01 N094 383 real ENTER stores rider and original house once");
    // Capture while off the map to avoid sight/radar work in this fixture.
    bus.IsInLimbo=true;
    a.Tracking_Add(&bus,false);
    Verify(bus.Captured(&b,false) && bus.House==&b && p.House==&b &&
        p.PassengerOriginalHouse==&a && p.Transporter==&bus && p.IsInTransport &&
        bus.Cargo.Attached_Object()==&p && a.CurInfantry==from && b.CurInfantry==to+1,
        "P01 N073 Captured moves one counted rider and keeps first owner");
    Verify(!bus.Captured(&b,false) && b.CurInfantry==to+1 && p.PassengerOriginalHouse==&a,
        "P01 N073 repeat capture is inert");
    p.TechnoClass::Detach(&a,false);
    Verify(p.PassengerOriginalHouse==&a && p.House==&b,
        "P01 N073 temporary detach preserves origin");
    p.TechnoClass::Detach(&a,true);
    Verify(!p.PassengerOriginalHouse && p.House==&b && bus.Cargo.How_Many()==1,
        "P01 N073 invalidated origin cleared without changing live seat");
    Verify(bus.Cargo.Detach_Object()==&p && !bus.Cargo.How_Many(),
        "P01 N073 invalidated rider detached once");
    p.Transporter=nullptr;p.IsInTransport=false;p.NavCom=nullptr;
    p.Restore_Passenger_Owner();
    Verify(p.House==&b && !p.PassengerOriginalHouse && a.CurInfantry==from && b.CurInfantry==to+1,
        "P01 N073 expired original house cannot be restored on exit");
    b.Tracking_Remove(&p);
    b.Tracking_Remove(&bus);
    Verify(a.CurInfantry==from && b.CurInfantry==to,
        "P01 N073 both rosters balanced after teardown");
    a.WhoLastHurtMe=hurt;b.PointTotal=score;
    t.boat.DontScore=noScore;
    GameActive=active;
    Scen->RandomNumber=originalRng;
}
static void Run(Types& t,CellClass& center,CellClass& west,HouseClass& a,HouseClass& b,HouseClass& c) {
    const auto rng=Scen->RandomNumber;
    auto* const prior=center.OccupierPtr;
    const auto oldLand=center.Land,oldWest=west.Land;
    const auto original=Ground[LAND_WATER].Cost[SPEED_HOVER];
    const int slot=int(center.CellID.Y)*MAP_CELL_W+center.CellID.X;
    auto* const priorFar=Map.Array[slot-2];
    CellClass farWest;
    farWest.CellID=Cell(8,10);
    Map.Array[slot-2]=&farWest;
    const auto start=Coord(center.CellID);
    auto transport=std::make_unique<Transport>();
    auto guest=std::make_unique<Passenger>();
    auto& bus=*transport;auto& rider=*guest;
    bus.Class=&t.boat;bus.House=&a;bus.Strength=100;
    bus.IsActive=true;bus.IsInLimbo=false;bus.CurrentMission=MISSION_UNLOAD;
    bus.MissionQueue=MISSION_NONE;bus.Status=0;
    bus.ObjectClass::Set_Coord(start);
    bus.PrimaryFacing.Set(DirType(FACING_E));
    rider.Class=&t.child;rider.House=&a;rider.Strength=37;
    rider.IsActive=rider.IsInLimbo=rider.IsInTransport=true;
    rider.Transporter=&bus;
    bus.AddPassenger(&rider);
    Verify(rider.PassengerOriginalHouse==&a && bus.Cargo.Attached_Object()==&rider,
        "P01 N073 first owner stored on AddPassenger");
    bus.Set_Owner(&b);bus.Set_Owner(&c);
    Verify(rider.House==&c && rider.PassengerOriginalHouse==&a && bus.Cargo.How_Many()==1,
        "P01 N073 two transfers retain the original passenger owner");
    center.Land=west.Land=farWest.Land=LAND_WATER;
    Ground[LAND_WATER].Cost[SPEED_HOVER]=1;
    const auto depth=ScenarioInit;
    Verify(M::Movement(t.boat,YR_MOVE_AMPHIBIOUS_UNLOAD,-1)==1 &&
        GameExtensions::Counters::Slots::FastTransfer(bus,rider,true),
        "P01 N121 active water and instant transfer before real UNLOAD mission");
    rider.accept=false;
    const int failed=bus.Do_MISSION_UNLOAD();
    Verify(failed==15 && rider.placements==1 && rider.House==&c && rider.PassengerOriginalHouse==&a &&
        rider.IsInTransport && rider.IsInLimbo && rider.Transporter==&bus &&
        bus.Cargo.Attached_Object()==&rider && bus.Cargo.How_Many()==1 && ScenarioInit==depth,
        "P01 N121 failed water placement rolls back seat owner and scenario depth");
    rider.accept=true;
    const int ok=bus.Do_MISSION_UNLOAD();
    Verify(ok==15 && rider.placements==2 && rider.at.As_Cell()==west.CellID &&
        !rider.IsInLimbo && !rider.IsInTransport && !rider.Transporter && !bus.Cargo.How_Many() &&
        rider.HiddenTick==TechnoClass::HiddenRole::None && rider.CurrentMission==MISSION_GUARD &&
        ScenarioInit==depth,"P01 N121 successful water placement commits the west seat exactly once");
    Verify(rider.House==&a && !rider.PassengerOriginalHouse && bus.House==&c,
        "P01 N073 custom Unlimbo restores the original house on commit only");
    Ground[LAND_WATER].Cost[SPEED_HOVER]=original;
    center.Land=oldLand;west.Land=oldWest;
    Map.Array[slot-2]=priorFar;
    const bool active=GameActive;
    GameActive=true;
    auto site=std::make_unique<Site>(); auto unit=std::make_unique<Transport>();
    site->Class=&t.depot;site->House=&a;site->Strength=100;
    site->IsOn=site->IsActive=true;site->IsInLimbo=false;
    site->CurrentMission=MISSION_GUARD;
    site->ObjectClass::Set_Coord(start);center.OccupierPtr=site.get();
    unit->Class=&t.ordinary;unit->House=&a;unit->Strength=100;
    unit->IsActive=true;unit->IsInLimbo=false;unit->CurrentMission=MISSION_ENTER;
    unit->MissionQueue=MISSION_NONE;unit->NavCom=site.get();
    unit->ObjectClass::Set_Coord(Coord(start.X-384,start.Y,start.Z));
    Verify(M::FastBoardDistance(t.depot)==384 && !M::MissionBoard(*site,*unit) &&
        !site->Cargo.How_Many() && !unit->IsInLimbo,
        "P01 N094 exact distance rejected without touching the real building hold");
    unit->ObjectClass::Set_Coord(Coord(start.X-383,start.Y,start.Z));
    Verify(unit->FootClass::Do_MISSION_ENTER()==1 && unit->IsInLimbo &&
        site->Cargo.How_Many()==1 && site->Cargo.Attached_Object()==unit.get(),
        "P01 N094 ENTER puts the nearby vehicle in the actual absorber hold");
    Verify(site->Cargo.Detach_Object()==unit.get() && !site->Cargo.How_Many(),
        "P01 N094 exactly one rider detached from absorber");
    unit->NavCom=nullptr;
    center.OccupierPtr=prior;GameActive=active;
    Scen->RandomNumber=rng;
}
}
