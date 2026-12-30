// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_production.h"
#include "game/common_super.h"
#include "game/team_production.h"
#include "game/production_index.h"

#ifdef YR_COMMON_SYNC_PERF
// Opt-in only. Vary one source at a time, then combine them. Include
// construction, queue writes, transfers, rollback and teardown in the total.
static void BenchmarkLimits(HouseClass &owner)
{
    using Clock = std::chrono::steady_clock;
    using namespace CommonSyncChecks;
    using Orders = YR::Common::Production::Engine::Orders;
    auto ns = [](auto delta) { return std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count(); };
    struct Size { int models, factories, waiting, thieves; };
    constexpr int queries = 2048;
    const int maxQueue = Rule->MaximumQueuedObjects;
    Rule->MaximumQueuedObjects = 64;
    for (auto size : {Size{1,1,1,1}, Size{24,1,1,1}, Size{1,32,1,1}, Size{1,1,48,1},
                      Size{1,1,1,64}, Size{24,32,48,64}}) {
        HouseClass local(owner.Class);
        VehicleOrder hull("PERFHULL");
        InfantryOrder thief("PERFTHIEF");
        thief.IsVehicleThief = true;
        thief.BuildLimit = size.thieves;
        const int original = Rule->PadAircraft.Count();
        std::vector<std::unique_ptr<AircraftOrder>> models;
        for (int i = 0; i < size.models; ++i) {
            char name[24];
            std::snprintf(name, sizeof(name), "PERFPAD%d", i);
            auto &model = *models.emplace_back(std::make_unique<AircraftOrder>(name));
            model.IsAirportBound = true;
            model.BuildLimit = INT_MAX;
            Rule->PadAircraft.Add(&model);
        }
        auto &first = *models.front();
        local.AirportDocks = size.waiting + 1;
        bool valid = true;
        int hits = 0, expected = 0;
        std::int64_t build, indexed, reference;
        allocations = requested = 0;
        const auto start = Clock::now();
        {
            std::vector<std::unique_ptr<RegisteredUnit>> cars;
            std::vector<std::unique_ptr<FactoryClass>> orders;
            for (int i = 0; i < size.thieves; ++i) {
                auto &car = *cars.emplace_back(std::make_unique<RegisteredUnit>(hull, owner));
                car.EnteredByInfType = thief.HeapID;
                car.Set_Owner(&local);
            }
            for (int i = 1; i < size.factories; ++i)
                valid &= orders.emplace_back(std::make_unique<FactoryClass>())->Set(hull, local, false);
            Queue queue(local, first);
            for (int i = 0; i < size.waiting; ++i) valid &= queue.Add(*models[i % size.models]);
            const auto built = Clock::now();
            for (int i = 0; i < queries; ++i) {
                hits += local.FUN_0050B370(&thief);
                hits += local.FUN_0050B370(&first);
                hits += local.Factory_Producing_This(&first) == &queue.factory;
            }
            const auto queried = Clock::now();
            // Test-only oracle reproduces the three original lookups.
            for (int i = 0; i < queries; ++i) {
                int hidden = 0, pads = 0;
                for (int j = 0; j < Units.Count(); ++j)
                    hidden += Units[j]->House == &local && Units[j]->EnteredByInfType == thief.HeapID;
                expected += hidden >= thief.BuildLimit;
                for (int j = 0; j < Rule->PadAircraft.Count(); ++j) {
                    auto *model = Rule->PadAircraft[j];
                    pads += local.AAQuantity.Peek(model->HeapID) + (queue.factory.Get_Object()->TClass == model);
                    for (int k = 0; k < size.waiting; ++k) pads += Orders::Queued(queue.factory, k) == model;
                }
                expected += pads >= local.AirportDocks;
                for (int j = 0; j < Factories.Count(); ++j) {
                    auto *f = Factories[j];
                    if (f->Get_House() == &local && f->Get_Object() && f->Get_Object()->TClass == &first) {
                        expected += f == &queue.factory;
                        break;
                    }
                }
            }
            build = ns(built - start);
            indexed = ns(queried - built);
            reference = ns(Clock::now() - queried);
            for (auto &order : orders) valid &= order->Abandon();
        }
        const auto total = ns(Clock::now() - start) - reference;
        const auto calls = allocations, bytes = requested;
        Check(valid && hits == 3 * queries && hits == expected && !ProductionIndex::Hidden(local, thief.HeapID),
            "production benchmark matches direct counts and retires all reservations");
        std::printf("LIMIT_PERF models=%d factories=%d waiting=%d thieves=%d queries=%d build_ns=%lld "
            "indexed_ns=%lld scan_ns=%lld total_ns=%lld cpp_new_calls=%lld cpp_requested_bytes=%lld\n",
            size.models, size.factories, size.waiting, size.thieves, queries, build, indexed, reference, total,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(calls) : -1LL,
            YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(bytes) : -1LL);
        Rule->PadAircraft.Set_Active(original);
        ProductionIndex::InvalidatePads();
    }
    Rule->MaximumQueuedObjects = maxQueue;
}
#endif

static void CheckCommonProduction(HouseClass &owner)
{
#ifdef YR_COMMON_SYNC_PERF
    BenchmarkLimits(owner);
#endif
    namespace P = YR::Common::Production;
    namespace S = YR::Common::SuperWeapons;
    using Orders = P::Engine::Orders;
    VehicleOrder car("GVEH"), other("GALT"), last("GLAST");
    BuildingTypeClass yard("GYARD"), upgrade("GUP");
    car.BuildLimit = 4;
    other.BuildLimit = last.BuildLimit = INT_MAX;
    other.IsUnbuildable = true;
    other.Prerequisite.Add(yard.HeapID);
    Check(P::Prerequisites(owner, other) == P::Reason::MissingPrerequisite &&
        P::Build(owner, other, false) == P::Reason::Restricted &&
        P::Visible(owner, other) == P::Reason::NoFactory &&
        P::Sidebar(owner, yard, true) == P::Reason::BuildingBusy,
        "G1 missing prerequisites, disabled type, absent producer and busy structure are distinct");
    const auto spent = owner.CreditsSpent;
    const int credits = owner.Credits;
    {
        // Enter via an actual duration query so rate calculation, ownership
        // indexing and the native order timer all participate in the callback.
        struct TimedOrder final : UnitTypeClass {
            enum class Change { None, Pause, Remove, Reset, Forget };
            mutable Change action{};
            mutable int queries{};
            HouseClass* owner{};
            FactoryClass* current{};
            using UnitTypeClass::UnitTypeClass;
            ObjectClass* Create_One_Of(HouseClass* h) const override { return new Product(*this,*h,RTTI_UNIT); }
            int Time_To_Build() const override {
                ++queries;
                const auto request=action;
                action=Change::None;
                if (request==Change::Pause) current->Suspend(true);
                if (request==Change::Remove) {
                    ProductionIndex::Retime(*owner);
                    ProductionIndex::Remove(*current);
                    ProductionIndex::Register(*current);
                    ProductionIndex::ProductChanged(*current);
                }
                if (request==Change::Reset) ProductionIndex::Rebuild();
                if (request==Change::Forget) ProductionIndex::Forget(*owner);
                return 108;
            }
        } timed("E12_RATE");
        timed.Cost=100;
        timed.BuildLimit=INT_MAX;
        timed.owner=&owner;
        FactoryClass first,later;
        timed.current=&first;
        Check(first.Set(timed,owner,false) && later.Set(timed,owner,false),
            "E12 two native orders share the callback rate policy");
        timed.action=TimedOrder::Change::Pause;
        Check(Orders::TryStart(first,false)==P::StartResult::Rejected && first.Is_Suspended() &&
            !first.Is_Building() && !first.Completion(),"E12 pausing in a speed query revokes its pending start");
        Check(Orders::Start(first,false) && Orders::Start(later,false),
            "E12 paused orders can start normally after the callback");
        timed.queries=0;
        timed.action=TimedOrder::Change::Remove;
        ProductionIndex::Retime(owner);
        Check(timed.queries==2 && owner.Factory_Producing_This(&timed)==&later,
            "E12 nested power refresh cannot repeat the old lane or visit a replacement in the same pass");
        timed.queries=0;
        timed.action=TimedOrder::Change::Reset;
        ProductionIndex::Retime(owner);
        Check(timed.queries==1 && owner.Factory_Producing_This(&timed)==&first,
            "E12 restore during a rate query stops the detached owner pass");
        timed.queries=0;
        timed.action=TimedOrder::Change::Forget;
        ProductionIndex::Retime(owner);
        Check(timed.queries==1 && !owner.Factory_Producing_This(&timed),
            "E12 owner retirement stops the active rate query before the remaining lanes");
        ProductionIndex::Rebuild();
        Check(first.Abandon() && later.Abandon() && owner.Credits==credits && owner.CreditsSpent==spent,
            "E12 re-entrant speed queries leave both unbilled orders cancellable");
    }
    {
        HouseClass rival(owner.Class);
        InfantryOrder thief("IDXTHIEF");
        thief.IsVehicleThief = true;
        thief.BuildLimit = 1;
        RegisteredUnit stolen(car, owner);
        stolen.EnteredByInfType = thief.HeapID;
        stolen.IsInLimbo = true;
        Check(P::Limit(owner, thief) == P::Reason::QueueLimit &&
            P::Limit(rival, thief) == P::Reason::Allowed, "hidden passenger stays owned during limbo");
        stolen.Set_Owner(&rival);
        Check(P::Limit(owner, thief) == P::Reason::Allowed &&
            P::Limit(rival, thief) == P::Reason::QueueLimit, "limbo ownership transfer moves the reservation");
        FactoryClass first, later;
        car.ResourceGatherer = true;
        Check(later.Set(car, owner, false) && first.Set(car, owner, false) &&
            owner.Factory_Producing_This(&car) == &first && !rival.Factory_Producing_This(&car),
            "parallel factories resolve by registration order, independent of start order");
        auto *product = first.Get_Object();
        auto countProgress = [](const HouseClass& house) {
            static int count;
            count = 0;
            ProductionIndex::VisitProgress(house, [](const TechnoTypeClass&, int) { ++count; });
            return count;
        };
        Check(product && ProductionIndex::Gatherer(owner) == &first && !ProductionIndex::Gatherer(rival) &&
            !ProductionIndex::InProduction(*product) && Orders::Start(first, false) &&
            ProductionIndex::InProduction(*product) && countProgress(owner)==1 && !countProgress(rival) &&
            Orders::Pause(first, true) && !countProgress(owner) &&
            !ProductionIndex::InProduction(*product), "only running orders are visible, once per gatherer and owner");
        Check(Orders::Enqueue(later, other) && Orders::Enqueue(later, other) &&
            later.Total(&other) == 2 && later.Is_Queued(&other), "duplicate reservations use the selected factory");
        ProductionIndex::Clear();
        Check(!owner.Factory_Producing_This(&car) && !ProductionIndex::Hidden(rival, thief.HeapID) &&
            !later.Is_Queued(&other), "failed restore leaves no production references");
        ProductionIndex::Rebuild();
        Check(owner.Factory_Producing_This(&car) == &first && later.Total(&other) == 2 &&
            ProductionIndex::Hidden(rival, thief.HeapID) == 1, "restore reconstructs sources in registry order");
        stolen.EnteredByInfType = INFANTRY_NONE;
        Check(P::Limit(rival, thief) == P::Reason::Allowed &&
            Orders::RemoveMatching(later, other, true).Removed == 2 && !later.Is_Queued(&other),
            "passenger escape and batch cancellation release only their own reservations");
        Check(first.Abandon() && owner.Factory_Producing_This(&car) == &later &&
            ProductionIndex::Gatherer(owner) == &later && later.Abandon() &&
            !owner.Factory_Producing_This(&car) && !ProductionIndex::Gatherer(owner),
            "cancel promotes the next producing factory and retires its gatherer alias");
        car.ResourceGatherer = false;
    }
    {
        AircraftOrder a("IDXPADA"), b("IDXPADB");
        a.IsAirportBound = b.IsAirportBound = true;
        a.BuildLimit = b.BuildLimit = INT_MAX;
        const int types = Rule->PadAircraft.Count(), docks = owner.AirportDocks;
        Rule->PadAircraft.Add(&a);
        Rule->PadAircraft.Add(&b);
        ProductionIndex::InvalidatePads();
        owner.AirportDocks = 3;
        {
            Queue q(owner, a);
            Check(q.Add(b) && ProductionIndex::Pads(owner, &q.factory) == 2,
                "pad totals include an active order and a different queued model");
            owner.AAQuantity.Increment(b.HeapID);
            Check(!q.Add(a) && ProductionIndex::Pads(owner, &q.factory) == 3,
                "active aircraft exhaust the shared dock count");
            owner.AAQuantity.Decrement(b.HeapID);
            Check(q.Add(a) && !q.Add(b) && q.factory.Remove_From_Queue(&b) &&
                ProductionIndex::Pads(owner, &q.factory) == 2, "withdrawal and removal restore pad capacity");
            ProductionIndex::Rebuild();
            Check(ProductionIndex::Pads(owner, &q.factory) == 2 &&
                q.factory.Total(&a) == 2 && !q.factory.Is_Queued(&b), "pad totals survive index restoration");
        }
        Rule->PadAircraft.Set_Active(types);
        ProductionIndex::InvalidatePads();
        owner.AirportDocks = docks;
    }
    {
        const int frame = Frame;
        owner.Credits = 0;
        Queue queue(owner, car);
        auto &f = queue.factory;
        Check(Orders::TryStart(f, false) == P::StartResult::WaitingForFunds &&
            Orders::State(f) == P::Phase::Running && !f.Completion() &&
            Orders::TryStart(f, false) == P::StartResult::Rejected,
            "G2 armed and waiting is distinct from a rejected repeat");
        Frame += f.Build_Rate();
        f.AI();
        Check(!f.Completion() && f.Is_On_Hold() && !owner.Credits &&
            Orders::Pause(f, true) && Orders::Start(f, false) && !Orders::Start(f, false),
            "G2 unpaid tick keeps the stage and acceptance never arms twice");
        owner.Credits = 100;
        Frame += f.Build_Rate();
        f.AI();
        const int paid = 100 - owner.Credits;
        Check(f.Completion() == 1 && paid > 0 && !f.Is_On_Hold() &&
            Orders::Pause(f, true) && Orders::TryStart(f, true) == P::StartResult::Held &&
            Orders::State(f) == P::Phase::Suspended && owner.Credits == 100 - paid,
            "G2 first funded tick charges once, explicit hold does not charge");
        Check(Orders::Cancel(f).Refund == paid && !Orders::Cancel(f).Removed &&
            owner.Credits == 100 && Orders::TryStart(f, false) == P::StartResult::Rejected,
            "G2 cancellation refunds the first payment once");
        Frame = frame;
        owner.CreditsSpent = spent;
    }
    {
        owner.Credits = 0;
        Queue queue(owner, car);
        auto &f = queue.factory;
        Check(!f.Start(false) && Orders::State(f) == P::Phase::Running &&
            !Orders::Cancel(f).Refund && !owner.Credits && Orders::State(f) == P::Phase::Empty,
            "G2 legacy affordability result preserves the waiting timer and zero refund");
    }
    owner.Credits = 10000;
    {
        Queue queue(owner, car);
        auto &f = queue.factory;
        Check(queue.Add(car) && queue.Add(other) && queue.Add(car) && queue.Add(last) && queue.Add(car) &&
            P::Limit(owner, car) == P::Reason::QueueLimit && !Orders::Enqueue(f, car),
            "G2 waiting and active copies consume one slot each");
        Check(!Orders::Remove(f, -1, car).Removed && !Orders::Remove(f, 1, car).Removed &&
            Orders::Remove(f, 2, car).Removed && Orders::Queued(f, 2) == &last,
            "G2 cancel the middle duplicate only, reject wrong type or position");
        const auto batch = Orders::RemoveMatching(f, car, true);
        Check(batch.Removed == 2 && !batch.Refund && Orders::Queued(f, 0) == &other &&
            Orders::Queued(f, 1) == &last && !Orders::Queued(f, 2) &&
            f.Remove_From_Queue(&other) && f.Remove_From_Queue(&last) && !f.Remove_From_Queue(&last),
            "G2 batch keeps unrelated orders in FIFO order without refunding waiting slots");
        Check(Orders::Start(f, false) && !Orders::Start(f, false) && Orders::Pause(f, true) &&
            !Orders::Pause(f, true) && Orders::Start(f, false) && Orders::State(f) == P::Phase::Running &&
            Orders::Deliver(f) == P::Delivery::Pending && f.Get_Object(),
            "G2/G3 start, pause, resume and reject premature delivery");
        const int frame = Frame;
        Frame += f.Build_Rate();
        f.AI();
        Frame = frame;
        const int paid = 10000 - owner.Credits;
        const auto cancel = Orders::Cancel(f);
        Check(paid > 0 && cancel.Removed && cancel.Refund == paid && owner.Credits == 10000 &&
            !Orders::Cancel(f).Removed && !Orders::Start(f, false) && Orders::State(f) == P::Phase::Empty,
            "G2 cancellation reports the payment once and cannot resume an empty slot");
    }
    {
        FactoryClass f;
        auto *product = new Product(car, owner, RTTI_UNIT);
        product->PurchasePrice = 10;
        f.Set(*product);
        owner.Credits = INT_MAX;
        auto rejected = Orders::Cancel(f);
        Check(rejected.Removed && !rejected.Refund && owner.Credits == INT_MAX,
            "G2 overflowing refund reports zero credited");
        auto *nearLimit = new Product(car, owner, RTTI_UNIT);
        nearLimit->PurchasePrice = 1000;
        f.Set(*nearLimit);
        owner.Credits = INT_MAX - 1000;
        const auto capped = Orders::Cancel(f);
        Check(capped.Removed == 1 && capped.Refund == 873 && owner.Credits == 2147483520 &&
            owner.Available_Money() == owner.Credits && !Orders::Cancel(f).Removed,
            "G2 near-limit factory cancellation reports safe cash once");
        auto* invalid = new Product(car, owner, RTTI_UNIT);
        invalid->PurchasePrice = INT_MIN;
        f.Set(*invalid);
        const auto malformed = Orders::Cancel(f);
        Check(malformed.Removed && !malformed.Refund && owner.Credits == 2147483520,
            "G2 invalid payment cannot debit the owner on cancellation");
        owner.Credits = credits;
        owner.CreditsSpent = spent;
        Product unit(car, owner, RTTI_UNIT);
        f.Set(unit);
        Check(Orders::State(f) == P::Phase::Ready && f.Has_Completed() &&
            Orders::Deliver(f) == P::Delivery::Mobile && !f.Completed(),
            "G3 repeated readiness checks preserve the product for a single exit");
        BuildingClass site(&yard, &owner), module(&upgrade, &owner);
        using GameExtensions::Battle::Cameo::PresentCount;
        const int before=PresentCount(owner,yard);
        const int installed=PresentCount(owner,upgrade);
        f.Set(site);
        Check(f.Has_Completed() && PresentCount(owner,yard)==before,
            "sidebar excludes a finished building still waiting on the cursor");
        Check(Orders::Deliver(f) == P::Delivery::Building, "G3 placement commits once");
        upgrade.PowersUpBuilding[0] = 'G';
        f.Set(module);
        Check(Orders::Deliver(f) == P::Delivery::Upgrade && !f.Completed(),
            "G3 upgrade delivery is distinct from a new structure");
        site.IsInLimbo=false;
        site.IsDown=true;
        site.Strength=100;
        owner.Tracking_Active_Add(&site,false);
        Check(PresentCount(owner,yard)==before+1 && PresentCount(owner,upgrade)==installed,
            "placement adds the building but not an unattached upgrade");
        site.Upgrades[0]=&upgrade;
        site.UpgradeLevel=1;
        BuildingIndex::Synchronize(&site);
        Check(PresentCount(owner,upgrade)==installed+1,"sidebar includes an installed upgrade once");
        owner.Tracking_Active_Remove(&site,false);
        site.IsInLimbo=true;
        site.IsDown=false;
        site.Upgrades[0]=nullptr;
        site.UpgradeLevel=0;
        Check(PresentCount(owner,yard)==before && PresentCount(owner,upgrade)==installed,
            "building removal clears both badge contributions");
    }
    {
        struct Blocked final : BuildingClass {
            using BuildingClass::BuildingClass;
            int attempts = 0;
            int Exit_Object(TechnoClass *, Cell) override { ++attempts; return 1; }
        } site(&yard, &owner);
        struct Routed final : UnitTypeClass {
            using UnitTypeClass::UnitTypeClass;
            BuildingClass *site = nullptr;
            BuildingClass *Who_Can_Build_Me(bool theory, bool, bool, HouseClass *) const override
            {
                return theory ? nullptr : site;
            }
        } routed("GROUTE");
        routed.site = &site;
        yard.ToBuild = RTTI_UNITTYPE;
        yard.Ownable = routed.Ownable = 1;
        site.IsInLimbo = site.IsOn = false;
        site.IsActive = true;
        site.CurrentMission = MISSION_GUARD;
        site.MissionQueue = MISSION_NONE;
        BuildingIndex::Synchronize(&site);
        Check(P::FindProducer(owner, routed, P::FactoryUse::Visibility).Site == &site &&
            P::FindProducer(owner, routed, P::FactoryUse::Sidebar).Status == P::Reason::NoFactory,
            "G1 sidebar availability requires powered legal factory, visibility does not");
        {
            BuildingClass second(&yard, &owner);
            second.IsActive = true;
            second.IsInLimbo = second.IsLeader = site.IsLeader = false;
            second.CurrentMission = MISSION_GUARD;
            second.MissionQueue = MISSION_NONE;
            BuildingIndex::Synchronize(&second);
            auto visible = [&] { return P::FindProducer(owner, routed, P::FactoryUse::Visibility).Site; };
            Check(visible() == &second, "G1 last matching nonleader wins");
            site.IsLeader = true;
            Check(visible() == &site, "G1 leader wins in factory order");
            site.MissionQueue = MISSION_DECONSTRUCTION;
            Check(visible() == &second, "G1 queued sale disqualifies leader");
            routed.Naval = true;
            Check(!visible(), "G1 ships cannot use land factories");
            routed.Naval = false;
            BuildingIndex::Remove(&second);
            second.IsInLimbo = true;
            site.IsLeader = false;
            site.MissionQueue = MISSION_NONE;
        }
        site.IsOn = true;
        routed.BuildLimit = 1;
        {
            Product owned(routed, owner, RTTI_UNIT);
            const auto capped = P::FindProducer(owner, routed, P::FactoryUse::Sidebar);
            Check(!capped.Site && capped.Status == P::Reason::AtLimit &&
                P::Sidebar(owner, routed, false) == P::Reason::AtLimit &&
                P::FindProducer(owner, routed, P::FactoryUse::Visibility).Site == &site,
                "G1 owned cap does not report a missing powered factory");
            site.IsOn = false;
            Check(P::Sidebar(owner, routed, false) == P::Reason::NoFactory,
                "G1 no powered factory still takes precedence over the cap");
            site.IsOn = true;
        }
        routed.BuildLimit = -1;
        owner.PUQuantity.Increment(routed.HeapID);
        Check(P::Sidebar(owner, routed, false) == P::Reason::AtLimit &&
            P::Visible(owner, routed) == P::Reason::Restricted,
            "G1 lifetime cap keeps the exhausted product hidden");
        owner.PUQuantity.Decrement(routed.HeapID);
        Check(P::FindProducer(owner, routed, P::FactoryUse::Sidebar).Site == &site,
            "G1 factory remains available after clearing the cap");
        routed.IsUnbuildable = true;
        routed.BuildLimit = INT_MAX;
        Check(P::FindProducer(owner, routed, P::FactoryUse::Sidebar).Site == &site &&
            P::Limit(owner, routed) == P::Reason::Allowed &&
            P::Sidebar(owner, routed, false) == P::Reason::Restricted,
            "G1 a powered producer and free queue cannot override a build restriction");
        BuildingIndex::Remove(&site);
        site.IsInLimbo = true;
        routed.IsUnbuildable = false;
        Product item(routed, owner, RTTI_UNIT);
        FactoryClass factory;
        factory.Set(item);
        owner.Set_Factory(&factory, RTTI_UNITTYPE, false, 0);
        Check(!owner.Place_Object(RTTI_UNITTYPE, -1, false, CELL_NONE) &&
            !owner.Place_Object(RTTI_UNITTYPE, -1, false, CELL_NONE) && site.attempts == 2 &&
            factory.Get_Object() == &item && factory.Has_Completed(),
            "G3 blocked exits keep the same paid product ready for retry");
        owner.Set_Factory(nullptr, RTTI_UNITTYPE, false, 0);
        Check(factory.Completed() && !factory.Completed(), "G3 one commit after blocked retries");
    }
    {
        SuperWeaponTypeClass battery("GBATT");
        SuperWeaponTypeClass pulse("GPULSE"), sphere("GSPHERE"), warp("GWARP");
        CCINIClass ini;
        ini.Put_String(battery.Name(), "Type", "Battery");
        ini.Put_String(battery.Name(), "SW.AutoFire", "yes");
        ini.Put_String(battery.Name(), "SW.ManualFire", "no");
        ini.Put_String(battery.Name(), "SW.AITargeting", "NoTarget");
        ini.Put_String(pulse.Name(), "Type", "SonarPulse");
        ini.Put_String(pulse.Name(), "SW.Range", "-1");
        ini.Put_String(sphere.Name(), "Type", "ChronoSphere");
        ini.Put_String(sphere.Name(), "SW.PostDependent", warp.Name());
        ini.Put_String(warp.Name(), "Type", "ChronoWarp");
        Check(battery.Read_INI(ini) && pulse.Read_INI(ini) && sphere.Read_INI(ini) && warp.Read_INI(ini), "G4 configure orders");
        HouseClass local(owner.Class);
        auto &power = *local.SuperWeapon[battery.HeapID];
        power.Grant(false, false, false);
        power.Forced_Charge(false);
        Check(!AresSW::Fire(power, CELL_NONE, false) && AresSW::Tick(power) && power.ShotsFired == 1 &&
            local.ActiveBatteryCount == 1 && S::Engine::End(power) && !S::Engine::End(power) &&
            !local.ActiveBatteryCount, "G4 automatic activation and a single continuous-effect end");
        auto &sw = *local.SuperWeapon[pulse.HeapID];
        sw.Grant(false, false, false);
        sw.Forced_Charge(false);
        Check(sw.SetOnHold(true) && !S::Ready(sw) && !AresSW::Fire(sw, CELL_NONE, false) &&
            !sw.ShotsFired && sw.SetOnHold(false), "G4 power hold blocks execution without consuming a shot");
        sw.Lose();
        sw.Grant(true, false, false);
        bool denied = false;
        std::thread worker([&] {
            denied = !S::Held(sw) && !S::Available(sw) && !S::Ready(sw) &&
                !S::Target(sw, CELL_NONE, false) &&
                P::FindProducer(owner, car, P::FactoryUse::Visibility).Status == P::Reason::Restricted &&
                P::Sidebar(owner, yard, true) == P::Reason::Restricted &&
                P::Limit(owner, car) == P::Reason::Restricted;
        });
        worker.join();
        Check(denied, "worker cannot inspect live production and superweapon state");
        Check(S::Held(sw) && S::Available(sw) && S::Ready(sw) &&
            S::Engine::ExecuteOrder(sw, CELL_NONE, false, false) == S::Result::Activated &&
            !S::Held(sw) && !AresSW::Fire(sw, CELL_NONE, false) && sw.ShotsFired == 1,
            "G4 one-time authorization consumed exactly once");
        auto &source = *local.SuperWeapon[sphere.HeapID];
        auto &dest = *local.SuperWeapon[warp.HeapID];
        Check(AresPowers::Launch(source, Cell(8,8), false) && AresPowers::ChronoSource(dest) == &source,
            "G4 source selection alone does not execute the warp");
        Check(!S::Target(source, Cell(-100,-100), false), "G4 off-map target rejected");
        source.Reset();
        Check(!AresPowers::ChronoSource(dest) && !AresSW::Fire(dest, Cell(8,8), false) &&
            !source.ShotsFired && !S::Engine::End(source), "G4 reset cancels the paired target and rejects stale completion");
    }
    {
        HouseClass rival(owner.Class);
        struct Plan { bool IsReinforcable; int *TaskForce; };
        int task = 1;
        Plan plan{false, &task};
        struct TeamState {
            HouseClass *House;
            Plan *Class;
            bool IsFullStrength, IsForcedActive, IsHasBeen;
        } team{&owner, &plan, false, false, false};
        Check(TeamProduction::Task(team, &owner) == TeamProduction::TaskStatus::Needed &&
            TeamProduction::Task(team, &rival) == TeamProduction::TaskStatus::Foreign,
            "J4 tasks only contribute demand to the owning house");
        team.IsHasBeen = true;
        Check(TeamProduction::Task(team, &owner) == TeamProduction::TaskStatus::Inactive,
            "J4 inactive team no longer asks for members");
        struct Recruit {
            HouseClass *House;
            bool assigned;
            bool Is_Recruitable(HouseClass const *) const { return !assigned; }
        } recruit{&owner, false};
        Check(TeamProduction::Recruitable(recruit, &owner), "J4 free recruit");
        recruit.assigned = true;
        Check(!TeamProduction::Recruitable(recruit, &owner), "J4 transfer removes recruit");
        recruit.assigned = false;
        recruit.House = &rival;
        Check(!TeamProduction::Recruitable(recruit, &owner) && TeamProduction::Recruitable(recruit, &rival),
            "J4 capture changes the recruiting house");
        TeamProduction::Demand demand;
        std::vector<int> choices;
        demand.Add(0, 1, 4, 2);
        demand.Add(1, 1, 2, 2);
        auto eligible = [](int id) { return id == 0; };
        Check(demand.Candidates(choices, eligible) == 0 && choices.size() == 1, "J4 filter before selection");
        demand.Reset();
        Check(demand.Candidates(choices, eligible) == -1 && choices.empty(), "J4 vanished demand clears prior choices");
    }
}
