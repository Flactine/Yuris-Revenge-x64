// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/placing.h"
#include "game/extensions/placing_api.h"
#include "game/extensions/rules_session.h"

namespace EvacuationChecks {
// Observe orders without instantiating a COM locomotor or video renderer.
struct Mover final : UnitClass {
    int moves{};
    AbstractClass* goal{};
    bool movable=true;
    bool Can_Deploy_Now() const override { return true; }
    bool Can_Player_Move() const override { return movable; }
    bool Is_In_Same_Zone(const Coord&) const override { return true; }
    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override { return MOVE_OK; }
    void QueueMission(MissionType m,bool) override { if (m==MISSION_MOVE) ++moves; }
    void Assign_Destination(AbstractClass* to,bool) override { goal=to; }
};
struct Product final : BuildingClass {
    BuildingClass* yard{};
    int placements{};
    Product(const BuildingTypeClass* t,HouseClass* h,BuildingClass* y) : BuildingClass(t,h),yard(y) {}
    BuildingClass* Who_Can_Build_Me(bool,bool) const override { return yard; }
    bool Unlimbo(const Coord&,Dir256) override { ++placements; IsInLimbo=false; return true; }
    ~Product() override { IsInLimbo=true; }
};
struct ProductType final : BuildingTypeClass {
    BuildingClass* yard{};
    ProductType(const char* name,BuildingClass* y):BuildingTypeClass(name),yard(y) {
        BuildCat=1; Cost=120; BuildLimit=20; Size=BSIZE_11; Speed=SPEED_TRACK; Adjacent=0;
    }
    BuildingClass* Who_Can_Build_Me(bool,bool,bool,HouseClass*) const override { return yard; }
    ObjectClass* Create_One_Of(HouseClass* h) const override { return new Product(this,h,yard); }
};
}

static void CheckPlacingOrders(HouseClass& h) {
    namespace P=GameExtensions::Placing;
    using namespace EvacuationChecks;
    using namespace GameExtensions;
    const auto active=GameActive;
    const auto record=Session.Record;
    const auto mode=Session.Type;
    const int now=Frame, init=ScenarioInit, maxOrders=Rule->MaximumQueuedObjects;
    const auto play=Map.PlayRect, local=Map.LocalRect;
    const auto cost=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    auto* prior=RuleINI;
    auto* view=TacticalMap;
    CCINIClass rules, overlay;
    RuleINI=&rules;
    Session.Type=GAME_SKIRMISH;
    Session.Record=false;
    GameActive=false;
    ScenarioInit=0;
    Frame=200;
    Rule->MaximumQueuedObjects=8;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
    Map.PlayRect=Map.LocalRect=Rect(0,0,12,12);
    const int length=Map.Array.Length(), slot=10+10*MAP_CELL_H;
    if (length<=slot+MAP_CELL_H+1) {
        Map.Array.Resize(slot+MAP_CELL_H+2);
        for (int i=length;i<Map.Array.Length();++i) Map.Array[i]=nullptr;
    }
    const int ids[]={slot,slot-1,slot+1,slot-MAP_CELL_H,slot+1-MAP_CELL_H,slot+MAP_CELL_H};
    CellClass* previous[6]{};
    {
        Tactical tactical;
        CellClass tiles[6];
        for (int i=0;i<6;++i) {
            previous[i]=Map.Array[ids[i]];
            Map.Array[ids[i]]=&tiles[i];
            tiles[i].CellID=Cell(ids[i]%MAP_CELL_H,ids[i]/MAP_CELL_H);
            tiles[i].Land=LAND_CLEAR;
            tiles[i].IsMapped=true;
        }
        BuildingTypeClass yardType("P6YARD");
        yardType.IsBase=true;
        BuildingClass yard(&yardType,&h);
        yard.IsInLimbo=false;
        yard.IsActive=true;
        tiles[1].OccupierPtr=&yard;
        ProductType type("P6SITE",&yard);
        Cell shape[]={Cell(0,0),REFRESH_EOL};
        type.OccupyList=shape;
        UnitTypeClass vehicle("P6MOVE");
        vehicle.MaxSpeed=MPHType(5);
        Mover a,b;
        for (auto* u:{&a,&b}) {
            u->Class=&vehicle;
            u->House=&h;
            u->IsActive=true;
            u->IsInLimbo=false;
            u->Strength=60;
            u->ObjectClass::Set_Coord(Coord(tiles[0].CellID));
        }
        tiles[0].OccupierPtr=&a;
        a.Next=&b;
        Product product(&type,&h,&yard), replacement(&type,&h,&yard);
        product.IsDiscoveredByPlayer=true;
        auto* priorFactory=h.Fetch_Factory(RTTI_BUILDINGTYPE,false,1);
        auto* f=new FactoryClass;
        h.Set_Factory(f,RTTI_BUILDINGTYPE,false,1);
        f->Set(product);
        const auto pos=tiles[0].CellID;
        const int id=type.HeapID;
        const auto place=[&] {return h.Place_Object(RTTI_BUILDING,id,false,pos);};
        const auto tick=[&](int delta) {Frame+=delta; P::Tick(h);};
        const auto preview=[&]{return P::Preview(tiles[0],type,h);};
        ConfigureScenarioDisplay(nullptr);
        Verify(!preview(),"extended placement default disabled");
        rules.Put_String("General","ExtendedBuildingPlacing","yes");
        rules.Put_String("General","BuildingProductionQueue","yes");
        rules.Put_String(type.Name(),"Adjacent.Allowed","P6YARD");
        overlay.Put_String("General","ExtendedBuildingPlacing","no");
        ConfigureScenarioDisplay(&overlay);
        Verify(!preview(),"map disables evacuation");
        ConfigureScenarioDisplay(nullptr);
        Verify(preview() && !a.moves && !b.moves && !P::Waiting(product),"cursor checks do not move units");
        Session.Record=true;
        Verify(!preview(),"no offline movement commands in a recording");
        Session.Record=false;
        GameActive=true;
        tiles[0].IsMapped=false;
        Verify(!P::Wait(h,product,id,pos) && !a.moves && !b.moves,"stale click cannot move units in shroud");
        tiles[0].IsMapped=true;
        tiles[1].OccupierPtr=nullptr;
        Verify(!P::Wait(h,product,id,pos) && !a.moves && !b.moves,"stale click cannot move units out of range");
        tiles[1].OccupierPtr=&yard;
        b.movable=false;
        Verify(!preview() && !P::Wait(h,product,id,pos) && !a.moves,"immobile blocker prevents partial movement");
        b.movable=true;
        // Reject the entire shared cell, including an otherwise movable first occupant.
        {
            GameActive=false;
            HouseTypeClass enemyType("P6ENEMY");
            HouseClass enemy(&enemyType);
            b.House=&enemy;
            GameActive=true;
            Verify(!enemy.Is_Ally(&h) && !P::Wait(h,product,id,pos) &&
                a.moves==0 && b.moves==0 && !a.goal && !b.goal,
                "friendly first occupant cannot hide an enemy in the same cell");
            b.House=&h;
            GameActive=false;
        }
        GameActive=true;
        b.IsOnBridge=true;
        Verify(!P::Wait(h,product,id,pos) && a.moves==0 && b.moves==0 && !a.goal && !b.goal,
            "bridge occupant prevents every ground evacuation order");
        b.IsOnBridge=false;
        // With no exits, a blocker already driving to its own destination
        // must keep that order. Losing the destination makes it stationary
        // for placement purposes even if its locomotor is still turning.
        struct Turning final : JumpjetLocomotionClass {
            boolean STDMETHODCALLTYPE Is_Moving_Now() override { return true; }
        };
        a.Next=nullptr;
        a.Locomotion=static_cast<ILocomotion*>(new Turning);
        a.Locomotion->Link_To_Object(&a);
        a.NavCom=&tiles[1];
        tiles[2].Flag.Composite|=0x20;
        tiles[4].Flag.Composite|=0x20;
        tiles[3].Flag.Composite|=0x20;
        tiles[5].Flag.Composite|=0x20;
        Verify(P::Wait(h,product,id,pos) && !a.moves && a.NavCom==&tiles[1],
            "moving occupant keeps its destination without a new order");
        P::Cancel(product);
        a.NavCom=nullptr;
        Verify(!P::Wait(h,product,id,pos) && !a.moves,"turning in place still needs an exit");
        a.Locomotion=nullptr;
        a.Next=&b;
        Verify(!P::Wait(h,product,id,pos) && a.moves==0 && b.moves==0,
            "zero exits issues no movement to either occupant");
        tiles[2].Flag.Composite&=~0x20;
        tiles[4].Flag.Composite&=~0x20;
        tiles[3].Flag.Composite&=~0x20;
        tiles[5].Flag.Composite&=~0x20;

        // The missing upper-left corner belongs to the bounding box, not the L.
        Cell irregular[]={Cell(0,0),Cell(1,0),Cell(1,-1),REFRESH_EOL};
        type.OccupyList=irregular;
        a.Next=nullptr;
        b.movable=false;
        tiles[3].OccupierPtr=&b;
        Verify(P::Wait(h,product,id,pos) && a.moves==1 && b.moves==0 &&
            a.goal==&tiles[5] && !b.goal,
            "L footprint ignores its immobile notch occupant and orders only its actual blocker");
        P::Cancel(product);
        a.moves=0; a.goal=nullptr;
        tiles[3].OccupierPtr=nullptr;
        tiles[4].OccupierPtr=&b;
        Verify(!P::Wait(h,product,id,pos) && a.moves==0 && b.moves==0 && !a.goal && !b.goal,
            "immobile non-origin L footprint blocker prevents partial evacuation");
        tiles[4].OccupierPtr=nullptr;
        b.movable=true;
        a.Next=&b;
        type.OccupyList=shape;
        // Keep the original two-exit fixture for the following timeout checks.
        tiles[5].Flag.Composite|=0x20;
        tiles[4].Flag.Composite|=0x20;
        tiles[3].Flag.Composite|=0x20;
        Verify(!P::Wait(h,product,id,pos) && !a.moves && !b.moves,"insufficient exits leave all blockers untouched");
        tiles[3].Flag.Composite&=~0x20;
        Verify(!place() && P::Waiting(product) && f->Has_Completed() && a.moves==1 && b.moves==1 &&
            a.goal && b.goal && a.goal!=b.goal,"ready order waits and issues distinct evacuation destinations");
        Verify(!place() && a.moves==1 && b.moves==1,"duplicate place does not restart pending evacuation");
        Verify(h.Fetch_Factory(RTTI_BUILDINGTYPE,type.Naval,type.BuildCat)==f && f->Get_House()==&h &&
            f->Get_Object()==&product && product.IsInLimbo,"primary factory still owns pending product");
        Verify(Map.Passes_Proximity_Check(&type,HousesType(h.HeapID),shape,pos),"pending site has yard range");
        Verify(Map.Passes_Shroud_Check(&type,HousesType(h.HeapID),shape,pos),"pending site visible");
        tick(8);
        Verify(P::Waiting(product) && a.moves==1,"eight-frame recheck does not spam moves");
        tick(32);
        Verify(P::Waiting(product) && a.moves==2,"stationary blockers receive forty-frame retry");
        tick(200);
        Verify(!P::Waiting(product) && f->Get_Object()==&product && f->Has_Completed() && !product.placements,
            "timeout leaves completed product available");
        Verify(!place() && P::Waiting(product),"begin producer loss check");
        product.yard=nullptr;
        const int beforeLoss=a.moves;
        tick(40);
        Verify(!P::Waiting(product) && a.moves==beforeLoss && f->Has_Completed(),
            "lost producer stops evacuation without consuming the building");
        product.yard=&yard;
        Verify(!place() && P::Waiting(product),"retry after timeout");
        P::Cancel(product);
        tick(8);
        Verify(!P::Waiting(product) && f->Has_Completed(),"reselection cancels pending work only");
        Verify(!place() && P::Waiting(product) && f->Completed(),"begin replacement check");
        f->Set(replacement);
        tick(8);
        Verify(!P::Waiting(product) && !replacement.placements && f->Get_Object()==&replacement,
            "same-type replacement never inherits the old placement");
        f->Completed();
        f->Set(product);
        Verify(!place() && P::Waiting(product),"new placement after replacing factory product");
        tiles[0].IsMapped=false;
        tick(8);
        Verify(!P::Waiting(product) && f->Has_Completed(),"loss of sight invalidates the waiting location");
        tiles[0].IsMapped=true;
        if (std::getenv("YR_CHECK_LEGACY_PLACING")) {
            Verify(!GameModule().FindService(PH_PLACING_SERVICE,1,sizeof(PhobosPlacingAutoV1)),
                "legacy plugin publishes only manual placing");
            vehicle.DeploysInto=&type;
            a.Set_Mission(MISSION_UNLOAD);
            Verify(!P::DeployPreview(a,pos) && !P::DeployDelay(a) && P::AIPlacement(product,pos)==-1,
                "short service keeps native deploy and AI paths");
            a.Set_Mission(MISSION_GUARD);
            vehicle.DeploysInto=nullptr;
        } else {
            // Deploying over a shared cell must exclude the vehicle without
            // mutating the ground chain or asking the vehicle itself to move.
            vehicle.DeploysInto=&type;
            Verify(a.PositionCell==pos,"deployer occupies the tested origin");
            a.Set_Mission(MISSION_UNLOAD);
            const int own=a.moves, peer=b.moves;
            Verify(P::DeployPreview(a,pos) && a.moves==own && b.moves==peer && tiles[0].OccupierPtr==&a,
                "deploy preview ignores the vehicle without moving it");
            Verify(P::DeployDelay(a)==8 && a.moves==own && b.moves==peer+1 && !a.IsDeploying,
                "deploy only orders the other occupant to move");
            Frame+=8;
            Verify(P::DeployDelay(a)==8 && b.moves==peer+1,"deploy timer rechecks without repeating movement");
            Frame+=32;
            Verify(P::DeployDelay(a)==8 && b.moves==peer+2,"deploy renews blocked orders at forty frames");
            a.Set_Mission(MISSION_MOVE);
            Verify(!P::EndAuto(a),"new mission discards pending deployment");
            a.Set_Mission(MISSION_UNLOAD);
            Verify(P::DeployDelay(a)==8 && b.moves==peer+3,"new deployment starts with a fresh timer");
            a.Next=nullptr;
            Verify(!P::DeployDelay(a) && !P::EndAuto(a),"clear deploy returns to native conversion");
            tiles[0].OccupierPtr=&a;
            a.Next=&b;
            b.movable=false;
            Verify(!P::DeployPreview(a,pos) && P::DeployDelay(a)<0 && a.moves==own && b.moves==peer+3,
                "hard deployment blocker stops without scatter");
            a.Set_Mission(MISSION_GUARD);
            Verify(P::ScriptDeploy(a) && a.CurrentMission==MISSION_HUNT && a.Status==2 &&
                P::ScriptDeploy(a) && b.moves==peer+3 && a.moves==own,
                "A082 blocked deploy schedules the native clear-spot search once without reissuing a scatter");
            b.movable=true;
            a.Set_Mission(MISSION_UNLOAD);
            Session.Record=true;
            Verify(!P::ScriptDeploy(a) && P::DeployDelay(a)==0 && !P::DeployPreview(a,pos),"recording uses native deployment");
            Session.Record=false;
            a.Set_Mission(MISSION_GUARD);
            vehicle.DeploysInto=nullptr;

            const bool human=h.IsHuman, control=h.IsPlayerControl;
            const auto build=h.BuildStructure;
            h.IsHuman=h.IsPlayerControl=false;
            Session.Type=GAME_NORMAL;
            const int node=h.Base.Nodes.Count();
            h.Base.Nodes.Add(BaseNodeClass(type.HeapID,pos));
            yard.Factory=f;
            Verify(yard.Exit_Object(&product,CELL_NONE)==1 && P::AIDelay(product)==8 &&
                h.Base.Nodes[node].Attempts==0 && f->Get_Object()==&product && f->Has_Completed(),
                "AI retains a completed building without charging a failed base node");
            const int moved=a.moves;
            Frame+=8;
            Verify(yard.Exit_Object(&product,CELL_NONE)==1 && a.moves==moved &&
                h.Base.Nodes[node].Attempts==0,"AI waits without native scatter or node retries");
            Frame+=32;
            Verify(yard.Exit_Object(&product,CELL_NONE)==1 && a.moves==moved+1,
                "AI reassigns exits only after forty frames");
            Frame+=200;
            Verify(P::AIPlacement(product,pos)==2 && !P::AIDelay(product) && a.moves==moved+1,
                "AI blocked at deadline returns to native rejection");
            Verify(P::AIPlacement(product,pos)==1,"new AI placement can retry");
            Verify(P::AIPlacement(replacement,pos)==1 && P::AIDelay(replacement)==8,
                "parallel AI yards maintain separate same-type timers");
            P::Cancel(replacement);
            Verify(!P::AIDelay(replacement) && P::AIDelay(product)==8,"cancelling one AI product preserves its peer");
            tiles[0].OccupierPtr=nullptr;
            Verify(yard.Exit_Object(&product,CELL_NONE)==2 && product.placements==1 && !P::AIDelay(product),
                "AI clear footprint reaches native placement once");
            yard.Factory=nullptr;
            h.Base.Nodes.Delete_Index(node);
            h.BuildStructure=build;
            h.IsHuman=human;
            h.IsPlayerControl=control;
            Session.Type=GAME_SKIRMISH;
            product.IsInLimbo=true;
            product.placements=0;
            tiles[0].OccupierPtr=&a;
        }

        Verify(f->Completed() && f->Set(type,h,false) && f->Set(type,h,false) &&
            f->Total(&type)==2,"create native duplicate building queue before completion");
        f->Set(product);
        Verify(f->Total(&type)==2 && !place() && P::Waiting(product),"start final placement with one waiting copy");
        tiles[0].OccupierPtr=nullptr;
        a.Next=nullptr;
        Map.PendingObjectPtr=&replacement;
        Map.PendingObject=&type;
        tick(8);
        Verify(!P::Waiting(product) && product.placements==1 && Map.PendingObjectPtr==&replacement &&
            h.Fetch_Factory(RTTI_BUILDINGTYPE,false,1)==f,"native placement delivered once and preserves a newer cursor");
        Verify(f->Total(&type)==1 && f->Get_Object() && f->Get_Object()!=&product && f->Is_Building(),
            "one queued copy advances after delayed placement");
        Map.PendingObjectPtr=nullptr;
        Map.PendingObject=nullptr;
        tick(8);
        Verify(product.placements==1,"no duplicate delivery on following check");
        f->Abandon();
        delete f;
        GameActive=false;
        h.Set_Factory(priorFactory,RTTI_BUILDINGTYPE,false,1);
        ClearScenarioDisplay();
        Verify(!preview(),"scenario clear retires placement settings");
        tiles[1].OccupierPtr=nullptr;
        yard.IsInLimbo=true;
        for (auto* u:{&a,&b}) {
            u->IsInLimbo=true; u->House=nullptr; u->Class=nullptr;
        }
        type.OccupyList=nullptr;
        for (int i=0;i<6;++i) Map.Array[ids[i]]=previous[i];
    }
    if (Map.Array.Length()!=length) Map.Array.Resize(length);
    TacticalMap=view;
    Map.PlayRect=play; Map.LocalRect=local;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=cost;
    Rule->MaximumQueuedObjects=maxOrders;
    RuleINI=prior; Frame=now; ScenarioInit=init;
    Session.Type=mode; Session.Record=record; GameActive=active;
}
