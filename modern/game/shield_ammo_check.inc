// SPDX-License-Identifier: GPL-3.0-or-later
// 314a8b2 WarheadType/Detonate.cpp::DetonateOnOneUnit. The enemy
// qualifies once. ChangeOwner runs before ApplyAmmoModifier, then
// ApplyPenetratesTransport calls the passenger's real damage entry.
const auto cargoAmmoResults=[&] {
    ConfigureRuleType(view,*ammoCarrier);
    ConfigureRuleType(view,*cargoRider);
    FinalizeRules(view);
    const auto savedRandom=Scen->RandomNumber;
    const int cap=Rule->MaxDamage;
    Rule->MaxDamage=500;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"cargo ammo sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* prior=Map.Array[0];
    CellClass cell;
    cell.CellID=Cell(0,0);
    Map.Array[0]=&cell;
    struct SubjectWithAmmo final : UnitClass {
        int captures{},before=-1,after=-1,hits{},atSeat=-1,seatDistance=-1,raw{},left{};
        bool seated{};
        const WarheadTypeClass* feedback{};
        int shots{};
        bool riderAtCarrier{},feedbackAtCarrier{};
        // The fixture has no renderer, sight map or threat map.
        bool Mark(MarkType) override { return true; }
        void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
        void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
        int Risk() const override { return 0; }
        bool Captured(HouseClass* next,bool announce) override {
            ++captures;
            before=Ammo;
            const bool changed=UnitClass::Captured(next,announce);
            after=Ammo;
            return changed;
        }
        ResultType Take_Damage(int& n,int distance,const WarheadTypeClass* wh,TechnoClass* src,
            bool forced,bool noCrew,HouseClass* house) override {
            if (Transporter) {
                ++hits;
                raw=n;
                atSeat=Transporter->Ammo;
                seatDistance=distance;
                riderAtCarrier=PositionCoord==Transporter->As_Coord();
                seated=IsInTransport && IsInLimbo && !forced && noCrew && src && src->House==house &&
                    Transporter->House==house && Transporter->Cargo.Attached_Object()==this;
            }
            if (feedback && wh==feedback) {
                ++shots;
                feedbackAtCarrier=n==7 && src && src==Cargo.Attached_Object() && !src->ShieldData.HP &&
                    src->PositionCoord==PositionCoord;
            }
            const auto result=UnitClass::Take_Damage(n,distance,wh,src,forced,noCrew,house);
            left=n;
            return result;
        }
        ~SubjectWithAmmo() override { IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr; }
    };
    const auto fire=[&](WarheadTypeClass& wh,bool offset=false) {
        HouseClass enemy(owner.Class);
        SubjectWithAmmo carrier,rider;
        carrier.Class=ammoCarrier.get();
        carrier.Ammo=carrier.Class->InitialAmmo;
        rider.Class=cargoRider.get();
        for (auto* u:{&carrier,&rider}) {
            u->House=&enemy;
            u->Strength=u->Class->MaxStrength;
            u->IsActive=true;
            u->IsInLimbo=false;
            u->Position=Coord(cell.CellID);
            if (offset && u==&rider) u->Position=Coord(28,28,7);
            u->LastAdjacencyCell=cell.CellID;
            auto* move=new TunnelLocomotionClass;
            u->Locomotion=move;
            Verify(SUCCEEDED(move->Link_To_Object(u)),"cargo ammo movement linked");
        }
        carrier.IsDown=true;
        cell.OccupierPtr=&carrier;
        enemy.Tracking_Add(&carrier);
        enemy.Tracking_Active_Add(&carrier,false);
        Verify(!owner.Is_Ally(&enemy) && carrier.Ammo==4 && carrier.Class->MaxAmmo==6 &&
            Shield::Tick(rider) && rider.ShieldData.HP==60,"enemy carrier starts loaded with a shielded rider");
        rider.IsInTransport=rider.IsInLimbo=true;
        rider.Transporter=&carrier;
        carrier.Cargo.Attach(&rider);
        // 314a8b2 Detonate.cpp:957,998-1001. The stored passenger
        // position is outside the 128-lepton break weapon radius.
        // SetLocation must run before the nested damage and feedback.
        if (offset) {
            carrier.feedback=cargoFeedback.get();
            Verify(rider.PositionCoord==Coord(28,28,7) && carrier.PositionCoord==Coord(128,128,0),
                "boarded rider and carrier start at distinct positions");
        }
        // DetonateOnOneUnit uses the actual blast center for both
        // detonation paths. Receipt passes the origin and defaults to
        // distance -1, so (128,128,0) is 181 leptons from that origin.
        const auto blast=carrier.PositionCoord+Coord(3,4,offset ? 12 : 0);
        const int expectedDistance=offset ? 13 : (&wh==ammoReceipt.get() ? 181 : 5);
        if (&wh==ammoReceipt.get()) {
            int damage=10;
            carrier.Take_Damage(damage,0,&wh,&actor,false,true,&owner);
        } else if (&wh==ammoPoint.get()) {
            struct Shot final:BulletClass {
                bool Mark(MarkType) override { return true; }
                void Delete_Me() override { IsActive=false;IsInLimbo=true; }
            } shot;
            shot.Construct(dirRound.get(),&carrier,&actor,10,&wh,20,false);
            shot.IsActive=true;
            shot.PositionCoord=blast;
            shot.TargetCoords=carrier.PositionCoord;
            shot.SourceCoords=shot.TargetCoords-Coord(256,0,0);
            shot.Velocity.X=20.;
            shot.Velocity.Y=shot.Velocity.Z=0.;
            shot.Detonate(shot.PositionCoord);
        } else Explosion_Damage(blast,offset ? 65 : 10,&actor,&wh,false,&owner);
        std::printf("cargo ammo %s owner=%d captures=%d atCapture=%d/%d atSeat=%d final=%d expected=4/4/3/3"
            " seat=%d distance=%d/%d hits=%d raw=%d left=%d SP=%d HP=%d\n",wh.Name(),int(carrier.House==&owner),
            carrier.captures,carrier.before,carrier.after,rider.atSeat,carrier.Ammo,int(rider.seated),rider.seatDistance,expectedDistance,
            rider.hits,rider.raw,rider.left,rider.ShieldData.HP,rider.Strength);
        if (offset) std::printf("cargo offset hitAtCarrier=%d feedbackAtCarrier=%d shots=%d distance=%d/13\n",
            int(rider.riderAtCarrier),int(carrier.feedbackAtCarrier),carrier.shots,rider.seatDistance);
        const bool ok=carrier.House==&owner && carrier.captures==1 && carrier.before==4 && carrier.after==4 &&
            rider.atSeat==3 && carrier.Ammo==3 && rider.seated && rider.seatDistance==expectedDistance &&
            rider.hits==1 && rider.raw==(offset ? 65 : 10) &&
            (offset ? rider.left==5 && !rider.ShieldData.HP && rider.Strength==95 &&
                rider.riderAtCarrier && carrier.shots==1 && carrier.feedbackAtCarrier :
                !rider.left && rider.ShieldData.HP==50 && rider.Strength==100) && rider.Transporter==&carrier &&
            rider.IsInTransport && rider.IsInLimbo && carrier.Cargo.How_Many()==1;
        Verify(carrier.Cargo.Detach_Object()==&rider,"cargo ammo passenger remains aboard");
        rider.Transporter=nullptr;
        rider.IsInTransport=false;
        carrier.House->Tracking_Active_Remove(&carrier,false);
        carrier.House->Tracking_Remove(&carrier);
        cell.OccupierPtr=nullptr;
        return ok;
    };
    const bool receipt=fire(*ammoReceipt);
    const bool point=fire(*ammoPoint);
    const bool area=fire(*ammoArea);
    const bool offset=fire(*ammoArea,true);
    Map.Array[0]=prior;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Rule->MaxDamage=cap;
    Scen->RandomNumber=savedRandom;
    struct Results { bool receipt,point,area,offset; };
    return Results{receipt,point,area,offset};
}();

// Shared sparse map for the two additional native capture cases.
struct EdgeWorld {
    int priorSize=Map.Array.Length();
    CellClass cell,outlet;
    int slot=7+7*MAP_CELL_W;
    CellClass* prior{};
    CellClass* priorOutlet{};
    decltype(Map.PlayRect) rect=Map.PlayRect,local=Map.LocalRect;
    decltype(Scen->RandomNumber) random=Scen->RandomNumber;
    EdgeWorld() {
        if (priorSize<MAP_CELL_TOTAL) {
            Verify(Map.Array.Resize(MAP_CELL_TOTAL),"targeted impact sparse map");
            for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
        }
        cell.CellID=Cell(7,7);
        outlet.CellID=Cell(8,7);
        prior=Map.Array[slot];
        priorOutlet=Map.Array[slot+1];
        Map.Array[slot]=&cell;
        Map.Array[slot+1]=&outlet;
        Map.PlayRect=Map.LocalRect=Rect(0,0,12,12);
    }
    ~EdgeWorld() {
        Map.PlayRect=rect;
        Map.LocalRect=local;
        Map.Array[slot]=prior;
        Map.Array[slot+1]=priorOutlet;
        if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
        Scen->RandomNumber=random;
    }
};
struct EdgeUnit final:UnitClass {
    int transfers{},ammoAtCapture=-1,shieldAtCapture=-1;
    CellClass& cell;
    EdgeUnit(UnitTypeClass& type,HouseClass& h,CellClass& at):cell(at) {
        Class=&type;
        House=&h;
        Strength=type.MaxStrength;
        Ammo=type.InitialAmmo;
        Position=Coord(at.CellID);
        LastAdjacencyCell=at.CellID;
        IsActive=IsDown=true;
        IsInLimbo=false;
        CurrentMission=MISSION_SLEEP;
        auto* move=new TunnelLocomotionClass;
        Locomotion=move;
        Verify(SUCCEEDED(move->Link_To_Object(this)),"targeted impact movement linked");
        cell.OccupierPtr=this;
        h.Tracking_Add(this);
        h.Tracking_Active_Add(this,false);
    }
    bool Mark(MarkType) override { return true; }
    void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
    void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
    int Risk() const override { return 0; }
    bool Captured(HouseClass* next,bool announce) override {
        const bool changed=UnitClass::Captured(next,announce);
        if (changed) {
            ++transfers;
            ammoAtCapture=Ammo;
            shieldAtCapture=ShieldData.HP;
        }
        return changed;
    }
    ~EdgeUnit() override {
        House->Tracking_Active_Remove(this,false);
        House->Tracking_Remove(this);
        cell.OccupierPtr=nullptr;
        IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr;
    }
};
// 314a8b2 Detonate.cpp:232-245 compares bullet distance strictly, but
// DamageAreaWithTarget includes the 64-lepton boundary. Zero raw damage
// isolates the ordered ownership, ammo and shield effects from hull hits.
const bool explicitTargetOK=[&] {
    ConfigureRuleType(view,*edgeCarrier);
    FinalizeRules(view);
    EdgeWorld world;
    HouseClass enemy(owner.Class);
    const auto detonate=[&](bool bullet,int dx,bool accepted) {
        EdgeUnit target(*edgeCarrier,enemy,world.cell);
        Verify(!owner.Is_Ally(&enemy) && target.Ammo==4 && Shield::Tick(target) &&
            target.ShieldData.HP==100,"targeted impact starts on an enemy with ammo and shield");
        const int priorBreak=target.ShieldData.LastBreakFrame;
        const auto point=target.PositionCoord+Coord(dx,0,0);
        if (bullet) {
            struct Round final:BulletClass {
                bool Mark(MarkType) override { return true; }
                void Delete_Me() override { IsActive=false;IsInLimbo=true; }
            } shot;
            shot.Construct(dirRound.get(),&target,&actor,0,edgeImpact.get(),20,false);
            shot.IsActive=true;
            shot.PositionCoord=point;
            shot.TargetCoords=target.PositionCoord;
            shot.Detonate(point);
        } else {
            Directional::Explosion intended(&target);
            Explosion_Damage(point,0,&actor,edgeImpact.get(),false,&owner);
        }
        std::printf("shield target %s dx=%d accept=%d owner=%d transfers=%d beforeAmmo=%d beforeSP=%d ammo=%d SP=%d HP=%d\n",
            bullet ? "bullet" : "explicit",dx,int(accepted),int(target.House==&owner),target.transfers,
            target.ammoAtCapture,target.shieldAtCapture,target.Ammo,target.ShieldData.HP,target.Strength);
        return target.Strength==200 && target.House==(accepted ? &owner : &enemy) &&
            target.transfers==int(accepted) && target.ammoAtCapture==(accepted ? 4 : -1) &&
            target.shieldAtCapture==(accepted ? 100 : -1) && target.Ammo==(accepted ? 3 : 4) &&
            target.ShieldData.HP==(accepted ? 0 : 100) &&
            target.ShieldData.LastBreakFrame==(accepted ? Frame : priorBreak);
    };
    const bool boundary=detonate(false,64,true);
    const bool outside=detonate(false,65,false);
    const bool strict=detonate(true,64,false);
    const bool inside=detonate(true,63,true);
    return boundary && outside && strict && inside;
}();
