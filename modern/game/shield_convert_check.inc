// SPDX-License-Identifier: GPL-3.0-or-later
// 314a8b2 DetonateOnOneUnit qualifies the old house. TypeConvertGroup
// tests the new house. UpdateTypeData runs ConvertCheck before the
// new-shield-only fracture. RemoveMindControl changes pHouse only when
// the victim actually has a controller.
{
    ConfigureRuleType(view,*cargoGuard);
    ConfigureRuleType(view,*convertedGuard);
    FinalizeRules(view);
    const int savedFrame=Frame;
    const auto savedRandom=Scen->RandomNumber;
    const int priorSize=Map.Array.Length();
    if (priorSize<MAP_CELL_TOTAL) {
        Verify(Map.Array.Resize(MAP_CELL_TOTAL),"conversion sparse map");
        for (int i=priorSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
    }
    auto* prior=Map.Array[0];
    CellClass cell;
    cell.CellID=Cell(0,0);
    Map.Array[0]=&cell;
    const auto hit=[&](WarheadTypeClass& wh) {
        HouseClass enemy(owner.Class);
        struct Candidate final : UnitClass {
            int captures{},shieldAtCapture{};
            const UnitTypeClass* typeAtCapture{};
            bool Mark(MarkType) override { return true; }
            void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
            void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
            int Risk() const override { return 0; }
            bool Captured(HouseClass* next,bool announce) override {
                ++captures;
                const bool changed=UnitClass::Captured(next,announce);
                typeAtCapture=Class;
                shieldAtCapture=ShieldData.HP;
                return changed;
            }
            ~Candidate() override { IsDown=false;IsInLimbo=true;Class=nullptr;House=nullptr; }
        } target;
        target.Class=cargoGuard.get();
        target.House=&enemy;
        target.Strength=target.Class->MaxStrength;
        target.IsActive=target.IsDown=true;
        target.IsInLimbo=false;
        target.Position=Coord(cell.CellID);
        target.LastAdjacencyCell=cell.CellID;
        auto* move=new TunnelLocomotionClass;
        target.Locomotion=move;
        Verify(SUCCEEDED(move->Link_To_Object(&target)),"conversion movement linked");
        cell.OccupierPtr=&target;
        enemy.Tracking_Add(&target);
        enemy.Tracking_Active_Add(&target,false);
        const bool ready=Shield::Tick(target);
        std::printf("shield convert initial type=%s active=%d ally=%d controlled=%d tick=%d profile=%d SP=%d due=%d frame=%d\n",
            target.Class->Name(),int(target.IsActive),int(owner.Is_Ally(&enemy)),int(target.IsMindControlled()),
            int(ready),target.ShieldProfile,target.ShieldData.HP,target.ShieldDeadline(),Frame);
        // 314a8b2 ShieldClass.cpp:455-465 resumes the positive-HP clock
        // even on the first full-shield tick. YRpp-Mix 240f599 Timer.h
        // keeps zero time left. Default SelfHealing is 0 (ShieldTypeClass.h:86),
        // so line 809 leaves the clock completed at this frame, not stopped.
        const auto& heal=target.ShieldData.Timers.SelfHealing;
        Verify(!owner.Is_Ally(&enemy) && !target.IsMindControlled() && ready &&
            target.ShieldData.HP==100 && heal.StartTime==Frame && heal.TimeLeft==0 && heal.Completed() &&
            target.ShieldDeadline()==Frame && !target.ShieldData.Timers.Respawn.HasStarted(),
            "enemy starts with the unbroken original shield and a resumed zero-duration heal clock");
        const auto identity=target.ShieldData.identity;
        const int impact=Frame;
        int damage=10;
        target.Take_Damage(damage,0,&wh,&actor,false,true,&owner);
        const bool captured=target.House==&owner && target.captures==1 &&
            target.typeAtCapture==cargoGuard.get() && target.shieldAtCapture==100;
        const bool converted=target.Class==convertedGuard.get() && identity!=target.ShieldData.identity &&
            Shield::Restore(target);
        const int hp=target.ShieldData.HP,due=target.ShieldDeadline();
        const bool broken=!hp && target.ShieldData.LastBreakFrame==impact && due==impact+45;
        Frame=impact+44;
        Shield::Tick(target);
        const int early=target.ShieldData.HP;
        ++Frame;
        Shield::Tick(target);
        std::printf("shield convert %s capture=%d oldSP=%d converted=%d SP=%d due=%d frame=%d before=%d respawn=%d\n",
            wh.Name(),int(captured),target.shieldAtCapture,int(converted),hp,due,impact,early,target.ShieldData.HP);
        const bool ok=captured && converted && broken && !early && target.ShieldData.HP==100 &&
            target.House==&owner && target.Class==convertedGuard.get() && Shield::Restore(target);
        target.House->Tracking_Active_Remove(&target,false);
        target.House->Tracking_Remove(&target);
        cell.OccupierPtr=nullptr;
        return ok;
    };
    const bool capture=hit(*convertCapture);
    const bool release=hit(*convertFree);
    Map.Array[0]=prior;
    if (priorSize<MAP_CELL_TOTAL) Map.Array.Resize(priorSize);
    Frame=savedFrame;
    Scen->RandomNumber=savedRandom;
    Verify(capture,"transfer selects the owner conversion before fracturing the new shield");
    Verify(release,"RemoveMindControl on an uncontrolled unit preserves transfer, conversion and fracture");
}

// 314a8b2 Detonate.cpp:609-659. FreeUnit replaces the invoker house
// with the victim's restored owner. A no-op SetOwningHouse still sets
// the permanent-control flag and creates the configured attachment.
const bool releasedRingOK=[&] {
    EdgeWorld world;
    auto original=std::make_unique<HouseClass>(owner.Class);
    auto enemy=std::make_unique<HouseClass>(owner.Class);
    original->IsHuman=enemy->IsHuman=true;
    EdgeUnit controller(*cargoHull,*enemy,world.outlet);
    EdgeUnit target(*cargoGuard,*original,world.cell);
    Verify(!owner.Is_Ally(enemy.get()) && !target.IsMindControlled() &&
        !target.Class->ImmuneToPsionics && Shield::Tick(target) && target.ShieldData.HP==100,
        "uncontrolled shielded unit eligible for native mind control");
    auto* manager=new CaptureManagerClass(&controller,1,false);
    controller.CaptureManager=manager;
    Verify(manager->CaptureUnit(&target) && manager->ControlNodes.Count()==1 &&
        manager->ControlNodes[0]->OriginalOwner==original.get() && target.MindControlledBy==&controller &&
        target.House==enemy.get() && target.transfers==1 && !target.MindControlledByAUnit,
        "native capture links the controller and records the distinct original owner");
    const bool active=GameActive;
    GameActive=true;
    ++ScenarioInit;
    int damage=10;
    target.Take_Damage(damage,0,releaseAndMark.get(),&actor,false,true,&owner);
    auto* ring=target.MindControlRingAnim;
    const bool attached=ring && !ring->IsInLimbo && ring->OwnerObject==&target && ring->Type==releasedRing.get();
    const bool freed=!manager->ControlNodes.Count() && !target.MindControlledBy &&
        target.House==original.get() && target.transfers==2 && target.shieldAtCapture==100;
    std::printf("shield control freed=%d original=%d transfers=%d links=%d permanent=%d ring=%d SP=%d\n",
        int(freed),int(target.House==original.get()),target.transfers,manager->ControlNodes.Count(),
        int(target.MindControlledByAUnit),int(attached),target.ShieldData.HP);
    const bool ok=freed && target.MindControlledByAUnit && target.IsMindControlled() && attached &&
        !target.ShieldData.HP && target.ShieldData.LastBreakFrame==Frame;
    if (manager->ControlNodes.Count()) manager->FreeAll();
    if (target.MindControlRingAnim) target.MindControlRingAnim->Delete_Me();
    --ScenarioInit;
    GameActive=active;
    return ok;
}();
