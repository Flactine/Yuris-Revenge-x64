// SPDX-License-Identifier: GPL-3.0-or-later
// 314a8b2 DetonateOnOneUnit checks eligibility before changing ownership.
// Passengers take damage before shield modifiers, even on the new owner.
{
    ConfigureRuleType(view,*cargoHull);
    ConfigureRuleType(view,*cargoRider);
    ConfigureRuleType(view,*cargoGuard);
    FinalizeRules(view);
    const auto savedRandom=Scen->RandomNumber;
    const auto cap=Rule->MaxDamage;
    Rule->MaxDamage=500;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"cargo order sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* priorCell=Map.Array[0];
    CellClass cell;
    cell.CellID=Cell(0,0);
    Map.Array[0]=&cell;
    struct CargoSubject final : UnitClass {
        const WarheadTypeClass* input{};
        const WarheadTypeClass* response{};
        int hits{},raw{},left{},shots{},shieldAtFeedback=-1,shieldAtHull=-1;
        bool seated{},credited{};
        // No screen, radar or sight map. Keep UnitClass capture and damage.
        bool Mark(MarkType) override { return true; }
        void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
        void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
        int Risk() const override { return 0; }
        ResultType Take_Damage(int& n,int d,const WarheadTypeClass* wh,TechnoClass* src,
            bool forced,bool noCrew,HouseClass* house) override {
            if (wh==input) {
                ++hits;
                raw=n;
                shieldAtHull=ShieldData.HP;
                seated=Transporter && Transporter->House==house && src && src->House==house &&
                    IsInTransport && IsInLimbo && !forced && noCrew;
            }
            if (wh==response) {
                ++shots;
                shieldAtFeedback=ShieldData.HP;
                credited=src && src==Cargo.Attached_Object() && !src->ShieldData.HP && n==7;
            }
            const auto result=UnitClass::Take_Damage(n,d,wh,src,forced,noCrew,house);
            if (wh==input) left=n;
            return result;
        }
        ~CargoSubject() override {IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr;}
    };
    const auto exercise=[&](bool capture) {
        HouseClass enemy(owner.Class);
        CargoSubject carrier,rider;
        auto* wh=capture ? cargoCapture.get() : cargoBreak.get();
        carrier.Class=capture ? cargoHull.get() : cargoGuard.get();
        rider.Class=cargoRider.get();
        for (auto* u:{&carrier,&rider}) {
            u->House=capture ? &enemy : &owner;
            u->Strength=u->Class->MaxStrength;
            u->IsActive=true;
            u->IsInLimbo=false;
            u->Position=Coord(cell.CellID);
            u->LastAdjacencyCell=cell.CellID;
            u->input=wh;
            u->response=cargoFeedback.get();
            auto* move=new TunnelLocomotionClass;
            u->Locomotion=move;
            Verify(SUCCEEDED(move->Link_To_Object(u)),"cargo order movement linked");
        }
        carrier.IsDown=true;
        cell.OccupierPtr=&carrier;
        if (capture) {
            Verify(!owner.Is_Ally(&enemy),"capture starts on an enemy");
            enemy.Tracking_Add(&carrier);
            enemy.Tracking_Active_Add(&carrier,false);
        }
        Verify(Shield::Tick(carrier) && carrier.ShieldData.HP==(capture ? 0 : 100) &&
            Shield::Tick(rider) && rider.ShieldData.HP==60,"order case original shields");
        rider.IsInTransport=rider.IsInLimbo=true;
        rider.Transporter=&carrier;
        carrier.Cargo.Attach(&rider);
        int damage=10;
        if (capture) carrier.Take_Damage(damage,0,wh,&actor,false,true,&owner);
        else Explosion_Damage(carrier.PositionCoord,65,&actor,wh,false,&owner);
        std::printf("cargo order %s owner=%d seat=%d hits=%d raw=%d left=%d SP=%d HP=%d feedback=%d shieldAtFeedback=%d shieldAtHull=%d host=%d\n",
            capture ? "capture" : "break",int(carrier.House==&owner),int(rider.seated),rider.hits,
            rider.raw,rider.left,rider.ShieldData.HP,rider.Strength,carrier.shots,carrier.shieldAtFeedback,
            carrier.shieldAtHull,carrier.Strength);
        const bool ok=carrier.House==&owner && carrier.hits==1 && rider.hits==1 && rider.seated &&
            rider.raw==(capture ? 10 : 65) && rider.left==(capture ? 0 : 5) && rider.Strength==(capture ? 100 : 95) &&
            rider.ShieldData.HP==(capture ? 50 : 0) && carrier.shots==int(!capture) &&
            (capture || (carrier.credited && carrier.shieldAtFeedback==100 && carrier.shieldAtHull==0 &&
                carrier.Strength==135 && !carrier.ShieldData.HP)) && rider.Transporter==&carrier && rider.IsInLimbo;
        Verify(carrier.Cargo.Detach_Object()==&rider,"order passenger remains aboard");
        rider.Transporter=nullptr;
        rider.IsInTransport=false;
        if (capture) {
            carrier.House->Tracking_Active_Remove(&carrier,false);
            carrier.House->Tracking_Remove(&carrier);
        }
        cell.OccupierPtr=nullptr;
        return ok;
    };
    const bool captured=exercise(true);
    const bool broken=exercise(false);
    Map.Array[0]=priorCell;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Rule->MaxDamage=cap;
    Scen->RandomNumber=savedRandom;
    Verify(broken,"passenger feedback lands before Shield.Break and then the ordinary hull hit");
    Verify(captured,"ChangeOwner preserves enemy qualification for the nonfatal passenger hit");
}
