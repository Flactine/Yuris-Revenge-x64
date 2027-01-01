// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the native production pass, not an isolated scheduling model.
static void CheckFactoryDispatch()
{
    Check(!Factories.Count(), "E10 owner dispatch starts without unrelated production");
    if (Factories.Count()) return;
    struct RestoreFrame {
        int saved;
        ~RestoreFrame() { Frame=saved; }
    } restore{Frame};
    Frame=2300;
    HouseTypeClass faction("E10GRID");
    faction.CostUnitsMult=faction.BuildtimeUnitsMult=1;
    HouseClass owner(&faction), rival(&faction);
    for (auto* h : {&owner,&rival}) {
        h->IsHuman=true;
        h->CostUnitsMult=1;
        h->Power=h->Drain=100;
        h->UnitFactories=1;
        h->Credits=108;
    }
    VehicleOrder type("E10LANE");
    type.BuildLimit=INT_MAX;
    type.Cost=108;
    type.BuildTime.Cost=600;
    type.BuildTime.Speed=type.BuildTime.MultipleFactory=type.BuildTimeMultiplier=1;
    type.BuildTime.LowPowerPenalty=type.BuildTime.MinLowPower=type.BuildTime.MaxLowPower=0.5;
    const auto start=[&](FactoryClass& f,HouseClass& h) { return f.Set(type,h,false) && f.Start(false); };
    {
        using Orders=YR::Common::Production::Engine::Orders;
        const auto oldControl=owner.IsPlayerControl;
        owner.IsPlayerControl=true;
        FactoryClass lane;
        const int savedFrame=Frame;
        bool reserved=start(lane,owner) && lane.Abandon();
        Frame+=(16-(Frame+lane.Fetch_ID())%15)%15;
        reserved=reserved && Orders::Enqueue(lane,type);
        Check(reserved && Orders::ClockDelay(lane)==14 && !ProductionIndex::Advance(),
            "idle factory with a reservation sleeps until its staggered preorder deadline");
        Frame+=14;
        Check(Orders::ClockDelay(lane)==0 && ProductionIndex::Advance()==1 && !ProductionIndex::Advance() &&
            Orders::ClockDelay(lane,true)==15,"a preorder wakes only once on its 15-frame phase");
        Check(Orders::Remove(lane,0,type).Removed==1,"cancel the last reserved order without a product");
        Frame+=15;
        Check(!ProductionIndex::Advance(),"cancelling the last preorder parks its lane");
        owner.IsPlayerControl=oldControl;
        Frame=savedFrame;
    }
    {
        FactoryClass first, later;
        owner.Credits=2;
        const bool armed=start(later,owner);
        ++Frame;
        const bool alsoArmed=start(first,owner);
        const int rate=first.Build_Rate();
        // Add dormant registrations after the heap has borrowed both records.
        // Even a rehash must leave the two live clocks in registration order.
        std::array<FactoryClass,129> empty;
        Frame+=rate;
        Check(armed && alsoArmed && ProductionIndex::Advance()==2 && first.Completion()==1 &&
            later.Completion()==0 && later.Is_On_Hold() && !owner.Credits &&
            ProductionIndex::Producing(owner,&type)==&first,
            "E10 the first registered factory wins the last installment even if a later lane was due earlier");
        owner.Refund_Money(2);
        first.Set_Local_Power(false);
        Check(first.Is_Suspended() && !ProductionIndex::Advance() && owner.Credits==2,
            "E10 refund does not advance the blocked lane early or resume a stopped producer");
        Frame+=rate-1;
        {
            // Random-map regeneration reaches Delete_All_Objects directly.
            // Do not destroy the actual test world: keep these addresses for
            // the rebuild and prove that no old callback can write through.
            using namespace YR::Common::Engine;
            YR::ECS::FactoryTurn::Lane visit(&first);
            YR::ECS::FactoryTurn::Delivery delivery(&later);
            YR::ECS::FactoryTurn::Payee payee(&owner);
            AresFirestorm::Restore(&owner);
            const bool ready=visit.Live() && delivery.Live() && payee.Live() &&
                AresFirestorm::ActiveCount && !MapDisposal::Active();
            {
                const WorldDisposal teardown;
                Check(ready && MapDisposal::Active() && !visit.Live() && !delivery.Live() &&
                    !payee.Live() && !AresFirestorm::ActiveCount && !ProductionIndex::Producing(owner,&type),
                    "E12 direct world disposal invalidates both orders and house state before object deletion");
            }
            YR::ECS::FactoryTurn::Delivery replacement(&later);
            Check(!MapDisposal::Active() && replacement.Live() && !delivery.Live(),
                "E12 a new world can reuse a factory without reopening an old delivery callback");
        }
        const bool clear=!ProductionIndex::Producing(owner,&type) && !ProductionIndex::Advance();
        BuildingIndex::Rebuild();
        ProductionIndex::Rebuild();
        ProductionIndex::Rebuild();
        Check(clear && !ProductionIndex::Advance() && ProductionIndex::Producing(owner,&type)==&first,
            "E10 rebuilding twice keeps the unpaid timer and the paused lane without extra callbacks");
        ++Frame;
        Check(ProductionIndex::Advance()==1 && later.Completion()==1 && !later.Is_On_Hold() &&
            first.Completion()==1 && !owner.Credits,
            "E10 restored unfunded order spends on its original deadline and clears hold once");
        first.Set_Local_Power(true);
        later.Suspend(true);
        later.Set_Local_Power(true);
        owner.Refund_Money(2);
        Frame+=rate;
        Check(ProductionIndex::Advance()==1 && first.Completion()==2 && later.Completion()==1 &&
            later.Is_Suspended() && !owner.Credits,
            "E10 automatic power recovery respects manual suspension and arms an unaffordable restart");
        first.Abandon();
        later.Abandon();
        Check(owner.Credits==6 && !ProductionIndex::Advance(),
            "E10 cancellations refund only successful installments and leave no inactive callbacks");
    }
    {
        owner.Credits=108;
        FactoryClass local, other;
        const bool active=start(local,owner) && start(other,rival);
        const int normal=local.Build_Rate();
        ++Frame;
        owner.Power=0;
        // Make a cross-house reprice observable without notifying the rival.
        rival.Power=0;
        Recalc_House_Factories(&owner);
        const int slow=local.Build_Rate();
        Frame+=normal-1;
        Check(active && slow>normal && ProductionIndex::Advance()==2 && local.Completion()==1 &&
            other.Completion()==1, "E10 a grid event preserves both current deadlines");
        Frame+=normal;
        Check(ProductionIndex::Advance()==1 && local.Completion()==1 && other.Completion()==2,
            "E10 power reprices the affected owner only, starting after its pending installment");
        owner.Power=rival.Power=100;
        Recalc_House_Factories(&owner);
        other.Suspend(true);
        Frame+=slow-normal;
        Check(ProductionIndex::Advance()==1 && local.Completion()==2,
            "E10 restored power retains the already running low-power interval");
        Frame+=normal;
        Check(ProductionIndex::Advance()==1 && local.Completion()==3,
            "E10 restored power takes effect on the following interval");
        ProductionIndex::Forget(owner);
        Frame+=normal;
        Check(!ProductionIndex::Advance() && !ProductionIndex::Producing(owner,&type) &&
            ProductionIndex::Producing(rival,&type)==&other,
            "E10 retiring an owner revokes its live clock and keeps the rival product");
        ProductionIndex::Rebuild();
        Check(ProductionIndex::Advance()==1 && local.Completion()==4 && !ProductionIndex::Advance(),
            "E10 restoring a past deadline runs once without replaying the skipped installments");
        auto* product=local.Get_Object();
        local.Detach(product,true);
        delete product;
        Frame+=normal;
        Check(!local.Is_Building() && !local.Outstanding() && !ProductionIndex::Advance() &&
            !ProductionIndex::Producing(owner,&type) && owner.Credits==100 && start(local,owner),
            "E10 detaching a product retires its timer without refund and frees the lane for reuse");
        local.Abandon();
        other.Abandon();
    }
    {
        // Repricing also depends on the production roster. A stable full
        // power ratio must not hide the contribution of a second factory.
        owner.Credits=108;
        owner.AuxiliaryPower=100;
        type.BuildTime.MultipleFactory=0.5;
        FactoryClass shared;
        const bool active=start(shared,owner);
        const int normal=shared.Build_Rate();
        owner.UnitFactories=2;
        owner.Recalc_Power_Drain();
        const int fast=shared.Build_Rate();
        Frame+=normal-1;
        const bool pending=!ProductionIndex::Advance();
        ++Frame;
        const int first=ProductionIndex::Advance();
        Frame+=fast;
        Check(active && fast<normal && owner.Power_Fraction()==1. && pending && first==1 &&
            ProductionIndex::Advance()==1 && shared.Completion()==2 && owner.Credits==104,
            "E10 full power still reprices the next installment after the factory bonus changes");
        shared.Abandon();
        owner.UnitFactories=1;
        owner.AuxiliaryPower=0;
        owner.Credits=100;
        type.BuildTime.MultipleFactory=1.;
    }
    {
        // Only heap factories participate in the takeover/destruction path.
        auto* active=new FactoryClass;
        auto* empty=new FactoryClass;
        auto* rebound=new FactoryClass;
        const bool armed=start(*active,owner) && start(*empty,owner) && empty->Abandon() &&
            start(*rebound,owner) && rebound->Abandon() && start(*rebound,rival);
        const int rate=rebound->Build_Rate();
        Frame+=rate;
        Check(armed && ProductionIndex::Advance()==2 && owner.Credits==98 && rival.Credits==106,
            "E10 an emptied and reassigned lane charges its new owner once");
        ProductionIndex::Rebuild();
        ProductionIndex::CancelOwner(owner);
        Frame+=rate;
        Check(Factories.Count()==1 && Factories[0]==rebound && owner.Credits==100 &&
            !ProductionIndex::Producing(owner,&type) && ProductionIndex::Advance()==1 &&
            rival.Credits==104, "E10 takeover removes empty and active lanes without touching a reassigned lane");
        ProductionIndex::CancelOwner(rival);
        Check(!Factories.Count() && !ProductionIndex::Advance() && rival.Credits==108,
            "E10 owner cancellation leaves no ghost timers or duplicate refunds");
    }
    // Outside a match the building destructor skips Tracking_Remove. Retire
    // each test object before its type slot is reused by the next case.
    const auto retire = [&](const TechnoClass* object) {
        if (!GameActive && object && object->CountedAsOwned) owner.Tracking_Remove(object);
    };
    {
        namespace Job=GameExtensions::LineJob;
        BuildingTypeClass plant("E10LOCAL");
        plant.MaxStrength=100;
        plant.ToBuild=RTTI_UNITTYPE;
        BuildingClass site(&plant,&owner);
        site.IsActive=site.IsOn=site.IsPoweredOn=true;
        site.IsInLimbo=false;
        site.Strength=100;
        site.CurrentMission=MISSION_GUARD;
        site.MissionQueue=MISSION_NONE;
        owner.Credits=108;
        const bool armed=Job::Start(site,type,10000.,false);
        auto* f=Job::Slot(site,0);
        Check(armed && f && f->Is_Building() && f->Build_Rate()==1,
            "E10 independent producer installs its own one-frame interval");
        if (f) {
            ++Frame;
            const int before=ProductionIndex::Advance();
            Job::Tick(site);
            Job::Tick(site);
            Check(!before && f->Completion()==1 && owner.Credits==106 && !ProductionIndex::Advance(),
                "E10 independent producer pays exactly once across two local ticks and the global pass");
            site.IsPoweredOn=false;
            ++Frame;
            ProductionIndex::Rebuild();
            Recalc_House_Factories(&owner);
            Job::Tick(site);
            Check(!ProductionIndex::Advance() && f->Completion()==1 && owner.Credits==106,
                "E10 restore and grid changes cannot steal a local clock from an offline building");
            site.IsPoweredOn=true;
            ++Frame;
            Job::Tick(site);
            Check(!ProductionIndex::Advance() && f->Completion()==2 && owner.Credits==104,
                "E10 independent power recovery bills its own second installment");
            Job::Cancel(site,true);
            Check(!Job::Slot(site,0) && !ProductionIndex::Advance() && owner.Credits==108,
                "E10 cancelling a local order detaches its job and returns the two installments");
        }
        site.IsInLimbo=true;
        site.IsDown=false;
        retire(&site);
    }
    {
        namespace Site=GameExtensions::Site;
        faction.CostBuildingsMult=faction.BuildtimeBuildingsMult=owner.CostBuildingsMult=1;
        owner.BuildingFactories=1;
        owner.Credits=108;
        BuildingTypeClass typeSite("E10SITE");
        typeSite.Cost=108;
        typeSite.MaxStrength=100;
        typeSite.BuildLimit=INT_MAX;
        typeSite.BuildTime.Cost=600;
        typeSite.BuildTime.Speed=typeSite.BuildTime.MultipleFactory=typeSite.BuildTimeMultiplier=1;
        FactoryClass job;
        const bool assigned=job.Set(typeSite,owner,false);
        Check(assigned && YR::Common::TriggerCount(owner,typeSite)==1 &&
            !GameExtensions::Battle::Cameo::PresentCount(owner,typeSite),
            "building under production consumes ownership but not the sidebar badge");
        job.Bind_AI_Site();
        const bool armed=job.Start(false);
        const int rate=job.Build_Rate();
        auto* site=Site::Waiting(&job);
        typeSite.BuildCat=0;
        Check(site && Site::ForTab(owner,&job,false)==site && !Site::ForTab(owner,&job,true) &&
            !Site::ForTab(rival,&job,false), "Q recalls only an owned pending structure");
        typeSite.BuildCat=5;
        Check(site && Site::ForTab(owner,&job,true)==site && !Site::ForTab(owner,&job,false),
            "W recalls a pending defense without a completed-product pointer");
        typeSite.BuildCat=0;
        Frame+=rate;
        Check(assigned && armed && site && ProductionIndex::Advance()==1 &&
            !job.Completion() && owner.Credits==108, "E10 pending yard foundation waits without paying");
        Frame+=4*rate;
        Check(!ProductionIndex::Advance() && owner.Credits==108,
            "E10 pending foundation sleeps without periodic global retries");
        ProductionIndex::RulesChanged();
        Check(ProductionIndex::Advance()==1 && !ProductionIndex::Advance() && owner.Credits==108,
            "E10 a rules transition reevaluates a pending foundation once and parks it again");
        if (site) {
            // Simulate just the placement state change, with no map footprint.
            site->IsInLimbo=false;
            site->ActuallyPlacedOnMap=false;
            Check(!Site::ForTab(owner,&job,false), "a placed foundation is not a new placement order");
            auto* linked=Site::Order(*site);
            if (linked) ProductionIndex::ClockChanged(*linked);
            Check(linked==&job && ProductionIndex::Advance()==1 && !ProductionIndex::Advance() &&
                job.Completion()==1 && owner.Credits==106 && !GameExtensions::Battle::Cameo::PresentCount(owner,typeSite),
                "E10 placed foundation resumes the overdue native stage immediately and only once");
            site->IsInLimbo=true;
        }
        retire(job.Get_Object());
        job.Abandon();
        Check(!Site::ForTab(owner,&job,false), "cancelling an order clears its hotkey candidate");
        Check(!YR::Common::TriggerCount(owner,typeSite) && !ProductionIndex::Advance() && owner.Credits==108,
            "E10 cancelled yard order leaves no placement waiter");
        using GameExtensions::Battle::Cameo::PresentCount;
        BuildingClass built(&typeSite,&owner);
        built.IsInLimbo=false;
        built.IsDown=true;
        built.Strength=100;
        owner.Tracking_Active_Add(&built,false);
        Check(job.Set(typeSite,owner,false) && job.Start(false) && PresentCount(owner,typeSite)==1 &&
            !PresentCount(rival,typeSite) && YR::Common::TriggerCount(owner,typeSite)==2,
            "a second building in production leaves the placed badge at one and the build limit at two");
        retire(job.Get_Object());
        Check(job.Abandon() && PresentCount(owner,typeSite)==1 && YR::Common::TriggerCount(owner,typeSite)==1,
            "abandoning a second order never decrements the placed badge");
        owner.Tracking_Active_Remove(&built,false);
        built.IsInLimbo=true;
        built.IsDown=false;
        retire(&built);
        Check(!PresentCount(owner,typeSite),"no badge after the last placed structure is removed");
    }
    {
        using GameExtensions::Battle::Cameo::PresentCount;
        BuildingTypeClass unscored("E10NOSCORE");
        unscored.DontScore=true;
        unscored.MaxStrength=100;
        BuildingClass one(&unscored,&owner), two(&unscored,&owner);
        for (auto* site : {&one,&two}) {
            site->IsInLimbo=false;
            site->IsDown=true;
            site->Strength=100;
            BuildingIndex::Synchronize(site);
            BuildingIndex::Synchronize(site);
        }
        Check(PresentCount(owner,unscored)==2 && !PresentCount(rival,unscored),
            "unscored structures use the placed index without duplication");
        for (auto* site : {&one,&two}) {
            site->IsInLimbo=true;
            site->IsDown=false;
            BuildingIndex::Synchronize(site);
            retire(site);
        }
        Check(!PresentCount(owner,unscored),"unscored badge clears on removal");
    }
}
