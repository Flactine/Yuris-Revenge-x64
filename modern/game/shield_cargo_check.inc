// SPDX-License-Identifier: GPL-3.0-or-later
// 314a8b2 Detonate.cpp::ApplyPenetratesTransport calls ReceiveDamage on
// the passenger even in limbo. ShieldClass::BreakShield gates the art,
// not the weapon. Use an occupied cell to observe its real detonation.
{
    ConfigureRuleType(view,*cargoHull);
    ConfigureRuleType(view,*cargoRider);
    FinalizeRules(view);
    const auto savedRandom=Scen->RandomNumber;
    const auto cap=Rule->MaxDamage;
    Rule->MaxDamage=500;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"cargo fixture allocates sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* priorCell=Map.Array[0];
    CellClass cell;
    cell.CellID=Cell(0,0);
    Map.Array[0]=&cell;
    struct Occupant final : UnitClass {
        const WarheadTypeClass* input{};
        const WarheadTypeClass* response{};
        TechnoClass* shooter{};
        int hits{},amount{},left{},shots{},feedback{};
        bool seatedHit{},credited{};
        ResultType Take_Damage(int& n,int d,const WarheadTypeClass* wh,TechnoClass* src,
            bool forced,bool noCrew,HouseClass* house) override {
            if (wh==input) {
                ++hits;
                amount=n;
                seatedHit=Transporter && IsInTransport && IsInLimbo && !forced && noCrew &&
                    src==shooter && house==House && PositionCoord==Transporter->As_Coord();
            }
            if (wh==response) {
                ++shots;
                feedback=n;
                credited=src==Cargo.Attached_Object() && src && !src->ShieldData.HP && house==House;
            }
            const auto result=UnitClass::Take_Damage(n,d,wh,src,forced,noCrew,house);
            if (wh==input) left=n;
            return result;
        }
        ~Occupant() override { IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr; }
    };
    const auto exercise=[&](bool receipt) {
        Occupant carrier,rider;
        auto* wh=receipt ? cargoDirect.get() : cargoArea.get();
        carrier.Class=cargoHull.get();
        rider.Class=cargoRider.get();
        for (auto* unit:{&carrier,&rider}) {
            unit->House=&owner;
            unit->Strength=unit->Class->MaxStrength;
            unit->IsActive=true;
            unit->IsInLimbo=false;
            unit->Position=Coord(cell.CellID);
            unit->input=wh;
            unit->response=cargoFeedback.get();
            unit->shooter=&actor;
            auto* move=new TunnelLocomotionClass;
            unit->Locomotion=move;
            Verify(SUCCEEDED(move->Link_To_Object(unit)),"cargo movement linked");
        }
        carrier.IsDown=true;
        cell.OccupierPtr=&carrier;
        Verify(Shield::Tick(rider) && rider.ShieldData.HP==60 && Shield::Restore(rider),
            "cargo passenger carries a registered intact shield before boarding");
        rider.IsInTransport=rider.IsInLimbo=true;
        rider.Transporter=&carrier;
        carrier.Cargo.Attach(&rider);
        int damage=receipt ? 10 : 65;
        if (receipt) carrier.Take_Damage(damage,0,wh,&actor,false,true,&owner);
        else Explosion_Damage(carrier.PositionCoord,damage,&actor,wh,false,&owner);
        const int expectedShield=receipt ? 50 : 0,expectedLeft=receipt ? 0 : 5;
        const int expectedShots=receipt ? 0 : 1,expectedCarrier=receipt ? 190 : 128;
        std::printf("cargo %s passenger hits=%d raw=%d left=%d SP=%d HP=%d feedback=%d x %d host=%d seated=%d source=%d"
            " expected=1/%d/%d/%d/%d/%d x %d/%d\n",receipt ? "receipt" : "area",
            rider.hits,rider.amount,rider.left,rider.ShieldData.HP,rider.Strength,carrier.shots,carrier.feedback,
            carrier.Strength,int(rider.seatedHit),int(carrier.credited),receipt ? 10 : 65,expectedLeft,
            expectedShield,100-expectedLeft,expectedShots,expectedShots*7,expectedCarrier);
        const bool ok=carrier.hits==1 && rider.hits==1 && rider.amount==(receipt ? 10 : 65) &&
            rider.seatedHit && rider.left==expectedLeft && rider.ShieldData.HP==expectedShield &&
            rider.Strength==100-expectedLeft && carrier.shots==expectedShots &&
            carrier.feedback==expectedShots*7 && (receipt || carrier.credited) && carrier.Strength==expectedCarrier &&
            Shield::Restore(rider) && rider.Transporter==&carrier && rider.IsInTransport && rider.IsInLimbo &&
            carrier.Cargo.How_Many()==1 && carrier.Cargo.Attached_Object()==&rider;
        Verify(carrier.Cargo.Detach_Object()==&rider,"cargo passenger remains aboard");
        rider.Transporter=nullptr;
        rider.IsInTransport=false;
        cell.OccupierPtr=nullptr;
        return ok;
    };
    const bool receipt=exercise(true);
    const bool area=exercise(false);
    Map.Array[0]=priorCell;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Rule->MaxDamage=cap;
    Scen->RandomNumber=savedRandom;
    Verify(receipt,"ApplyPerTargetEffectsOnDetonate=no transfers the nonfatal hit exactly once to the shield");
    Verify(area,"seated shield passes excess to the rider and fires exactly one break weapon at the carrier");
}
