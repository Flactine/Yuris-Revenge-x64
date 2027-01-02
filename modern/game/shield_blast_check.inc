// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Recya 314a8b2, WarheadType/Body.cpp PossibleCellSpreadDetonate,
// Detonate.cpp Detonate + DetonateOnOneUnit and Hooks.ReceiveDamage.cpp.
// Observe the actual nested warhead's receipt, not a hand-built hit plan.
{
    const auto savedRandom=Scen->RandomNumber;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"blast fixture allocates sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* priorCell=Map.Array[0];
    CellClass center;
    center.CellID=Cell(0,0);
    Map.Array[0]=&center;
    struct Observer final:UnitClass {
        int receipts{},shieldAtReturn=-1,lastAmount{};
        int returnSource[6]{};
        const WarheadTypeClass* received{};
        ResultType Take_Damage(int& amount,int,const WarheadTypeClass* wh,TechnoClass* shooter,bool,bool,HouseClass*) override {
            if (receipts<6) returnSource[receipts]=shooter ? shooter->Fetch_ID() : 0;
            ++receipts;
            received=wh;
            lastAmount=amount;
            if (shooter) shieldAtReturn=shooter->ShieldData.HP;
            return RESULT_LIGHT;
        }
        ~Observer() override {Next=nullptr;IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr;}
    } firstTarget,secondTarget,attacker;
    for (auto* u:{&firstTarget,&secondTarget,&attacker}) {
        u->Class=&model;u->House=&owner;u->IsActive=true;u->IsInLimbo=false;
        u->Position=Coord(center.CellID);u->Strength=100;u->IsDown=true;
    }
    FinalizeRules(view);
    Shield::Tick(firstTarget);Shield::Tick(secondTarget);
    Verify(firstTarget.ShieldData.HP==100 && secondTarget.ShieldData.HP==100,
        "Mix detonation starts with two independently bound shields");
    const bool resetOnly=!Shield::ProbesBreak(*shieldReset);
    auto blast=[&](WarheadTypeClass& wh,int draws,int damage=0) {
        Scen->RandomNumber=Random2Class(123);
        for (int i=0;i<draws;++i) (void)Random_Double(0.,1.);
        const auto expected=Scen->RandomNumber.Diagnostic_State_Hash();
        Scen->RandomNumber=Random2Class(123);
        Explosion_Damage(firstTarget.PositionCoord,damage,&attacker,&wh,false,&owner);
        return Scen->RandomNumber.Diagnostic_State_Hash()==expected;
    };
    const bool emptyBlast=blast(*shieldRadius,2) && blast(*shieldSingle,1);
    const bool noDraw=blast(*shieldLocal,0) && blast(*shieldReset,0);
    center.OccupierPtr=&firstTarget;
    firstTarget.Next=&secondTarget;
    shieldRadius->MaxAffect=0;
    const bool areaDraw=blast(*shieldRadius,2);
    const bool capIndependent=!firstTarget.ShieldData.HP && !secondTarget.ShieldData.HP &&
        !firstTarget.receipts && !secondTarget.receipts;
    firstTarget.Next=nullptr;
    Observer reflected;
    reflected.Class=&model;reflected.House=&owner;reflected.IsActive=reflected.IsDown=true;
    reflected.IsInLimbo=false;reflected.Position=Coord(center.CellID);reflected.Strength=100;
    center.OccupierPtr=&reflected;
    Shield::Tick(reflected);
    const bool bounceDraw=blast(*shieldBounce,2,7);
    const bool reflectedFirst=attacker.receipts==1 && attacker.received==shieldReply.get() &&
        attacker.lastAmount==9 && attacker.shieldAtReturn==100 && !reflected.ShieldData.HP &&
        reflected.receipts==1 && reflected.received==shieldBounce.get();
    Observer direct,primary,second,edge;
    for (auto* u:{&direct,&primary,&second,&edge}) {
        u->Class=&model;u->House=&owner;u->IsActive=true;u->IsInLimbo=false;
        u->Position=Coord(center.CellID);u->Strength=100;u->IsDown=true;
        Shield::Tick(*u);
    }
    center.OccupierPtr=&direct;
    const bool noReceipt=blast(*shieldReceipt,0) && direct.ShieldData.HP==100 && attacker.receipts==1;
    int amountBack=7;
    direct.TechnoClass::Take_Damage(amountBack,0,shieldReceipt.get(),&attacker,false,true,&owner);
    const bool receiptFirst=attacker.receipts==2 && attacker.lastAmount==9 &&
        attacker.shieldAtReturn==100 && !direct.ShieldData.HP;
    // Encounter the higher ID first. Then reverse the chain, placing the
    // newer target closest to the epicenter for the Traction exception.
    center.OccupierPtr=&second;second.Next=&primary;
    const bool idOrder=blast(*shieldBounce,2) && attacker.receipts==4 &&
        attacker.returnSource[2]==primary.Fetch_ID() && attacker.returnSource[3]==second.Fetch_ID();
    second.Next=nullptr;primary.Next=&second;center.OccupierPtr=&primary;
    primary.Position.X+=32;
    const bool distanceOrder=blast(*shieldPull,2) && attacker.receipts==6 &&
        attacker.returnSource[4]==second.Fetch_ID() && attacker.returnSource[5]==primary.Fetch_ID();
    primary.Next=nullptr;
    const auto fire=[&](Observer& target,WarheadTypeClass& wh,int offset) {
        struct Shot final:BulletClass {
            bool Mark(MarkType) override {return true;}
            void Delete_Me() override {IsActive=false;IsInLimbo=true;}
        } round;
        round.Construct(&bomb,&target,&attacker,7,&wh,20,false);
        round.IsActive=true;
        round.PositionCoord=target.PositionCoord+Coord(offset,0,0);
        round.Detonate(round.PositionCoord);
    };
    Observer mainHit,neighbor;
    for (auto* u:{&mainHit,&neighbor}) {
        u->Class=&model;u->House=&owner;u->IsActive=true;u->IsInLimbo=false;
        u->Position=Coord(center.CellID);u->Strength=100;u->IsDown=true;
        Shield::Tick(*u);
    }
    center.OccupierPtr=&mainHit;mainHit.Next=&neighbor;
    fire(mainHit,*shieldSingle,0);
    const bool independent=!mainHit.ShieldData.HP && !neighbor.ShieldData.HP &&
        mainHit.receipts==1 && !neighbor.receipts;
    mainHit.Next=nullptr;
    center.OccupierPtr=&edge;
    fire(edge,*shieldPoint,64);
    const bool strictBoundary=edge.ShieldData.HP==100 && edge.receipts==1;
    fire(edge,*shieldPoint,63);
    const bool pointInside=!edge.ShieldData.HP && edge.receipts==2;
    Observer deck,below;
    for (auto* u:{&deck,&below}) {
        u->Class=&model;u->House=&owner;u->IsActive=true;u->IsInLimbo=false;
        u->Position=Coord(center.CellID);u->Strength=100;u->IsDown=true;
        Shield::Tick(*u);
    }
    center.IsUnderBridge=true;
    center.OccupierPtr=&below;
    center.BridgeOccupierPtr=&deck;
    const bool bridge=blast(*shieldRadius,2) && !deck.ShieldData.HP && below.ShieldData.HP==100;
    center.IsUnderBridge=false;
    center.BridgeOccupierPtr=nullptr;
    center.OccupierPtr=nullptr;
    Map.Array[0]=priorCell;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Scen->RandomNumber=savedRandom;
    Verify(resetOnly,"Mix pure restart is absent from PossibleCellSpreadDetonate");
    Verify(emptyBlast && noDraw && areaDraw,"Mix two shared draws before enumeration and no per-target draws without consumers");
    Verify(capIndependent,"Mix MaxAffect limits hull receipts independently of the shield footprint");
    Verify(reflectedFirst && bounceDraw,"Mix return hits once while the recipient shield is still intact");
    Verify(noReceipt && receiptFirst,"Mix nonzero receipt returns before shield edits without a second detonation");
    Verify(independent,"Mix NoCellSpread does not narrow the shield radius");
    Verify(strictBoundary && pointInside,"Mix bullet uses a strict 64-lepton effects threshold inside the physical snap radius");
    Verify(idOrder && distanceOrder,"Mix hit order is unsigned UniqueID except Traction uses nearest first");
    Verify(bridge,"Mix GetContent takes only the bridge deck for shield effects");
}
