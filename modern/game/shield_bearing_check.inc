// SPDX-License-Identifier: GPL-3.0-or-later
// 314a8b2 Bullet/Hooks.DetonateLogics.cpp records the +X velocity as
// direction 16384 until DamageArea returns. Techno/Hooks.ReceiveDamage.cpp
// applies per-target effects before directional multiplication. Its seventh
// argument is bulletWasIntercepted. Distance defaults to -1, so the
// passenger uses distance from the receipt's (0,0,0), not the hull's 0.
const bool cargoBearingOK=[&] {
    ConfigureRuleType(view,*dirHull);
    ConfigureRuleType(view,*dirRider);
    FinalizeRules(view);
    const auto savedRandom=Scen->RandomNumber;
    const int cap=Rule->MaxDamage;
    Rule->MaxDamage=500;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"bearing cargo sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* prior=Map.Array[0];
    CellClass cell;
    cell.CellID=Cell(0,0);
    Map.Array[0]=&cell;
    struct Target final:UnitClass {
        int hits{},raw{},distance{-1},remainder{};
        ResultType Take_Damage(int& n,int d,const WarheadTypeClass* wh,TechnoClass* src,
            bool forced,bool noCrew,HouseClass* house) override {
            ++hits;
            raw=n;
            distance=d;
            const auto result=UnitClass::Take_Damage(n,d,wh,src,forced,noCrew,house);
            remainder=n;
            return result;
        }
        ~Target() override { IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr; }
    };
    const auto fire=[&](const Coord& at,int expectedDistance,int expectedShield) {
        Target carrier,rider;
        carrier.Class=dirHull.get();
        rider.Class=dirRider.get();
        for (auto* u:{&carrier,&rider}) {
            u->House=&owner;
            u->Strength=u->Class->MaxStrength;
            u->IsActive=true;
            u->IsInLimbo=false;
            u->Position=at;
            auto* move=new TunnelLocomotionClass;
            u->Locomotion=move;
            Verify(SUCCEEDED(move->Link_To_Object(u)),"bearing cargo movement linked");
        }
        carrier.IsDown=true;
        cell.OccupierPtr=&carrier;
        carrier.PrimaryFacing.Set(DirType(49152)); // front x2
        rider.PrimaryFacing.Set(DirType(0)); // side x3 when distance <=64
        Verify(Shield::Tick(rider) && rider.ShieldData.HP==60,"bearing passenger intact before boarding");
        rider.IsInTransport=rider.IsInLimbo=true;
        rider.Transporter=&carrier;
        carrier.Cargo.Attach(&rider);
        struct Shot final:BulletClass {
            bool Mark(MarkType) override { return true; }
            void Delete_Me() override { IsActive=false;IsInLimbo=true; }
        } shot;
        shot.Construct(dirRound.get(),&carrier,&actor,10,dirPenetration.get(),20,false);
        shot.IsActive=true;
        shot.PositionCoord=shot.TargetCoords=at;
        shot.SourceCoords=at-Coord(256,0,0);
        shot.Velocity.X=20.;
        shot.Velocity.Y=shot.Velocity.Z=0.;
        shot.Detonate(at);
        std::printf("cargo bearing host=%d raw=%d hits=%d passengerDistance=%d/%d SP=%d/%d HP=%d\n",
            carrier.Strength,rider.raw,rider.hits,rider.distance,expectedDistance,
            rider.ShieldData.HP,expectedShield,rider.Strength);
        const bool ok=carrier.hits==1 && carrier.distance==0 && carrier.raw==10 && carrier.Strength==180 &&
            rider.hits==1 && rider.raw==10 && rider.distance==expectedDistance && rider.ShieldData.HP==expectedShield &&
            rider.Strength==100 && !rider.remainder && rider.Transporter==&carrier && rider.IsInLimbo;
        Verify(carrier.Cargo.Detach_Object()==&rider,"bearing passenger remains seated");
        rider.IsInTransport=false;
        rider.Transporter=nullptr;
        cell.OccupierPtr=nullptr;
        return ok;
    };
    const bool nearShot=fire(Coord(3,4,0),5,30);
    const bool farShot=fire(Coord(128,128,0),181,50);
    Map.Array[0]=prior;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Rule->MaxDamage=cap;
    Scen->RandomNumber=savedRandom;
    return nearShot && farShot;
}();
