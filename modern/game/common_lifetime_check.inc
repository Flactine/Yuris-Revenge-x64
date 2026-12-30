// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_lifetime.h"
#include "game/engine_relations.h"
#include "examples/active_buildings.h"
#include "capmgr.h"
#include "slavemgr.h"
#include "partsys.h"
#include "particle.h"
#include "ptype.h"
#include "crc.h"
#include <type_traits>
#ifdef YR_COMMON_SYNC_PERF
#include <chrono>
#endif

namespace LifetimeChecks {
using namespace YR::Common;
std::array<ObjectNotice, 12> events;
unsigned count;
bool valid;

void Record(const ObjectNotice& notice) noexcept
{
    if (count >= events.size()) { valid = false; return; }
    events[count++] = notice;
    const auto result = Resolve(notice.subject);
    valid &= notice.frame == Frame && notice.subject.generation == Scenario().generation &&
        (notice.event != ObjectEvent::Removed ? result.status == LookupStatus::Found :
            result.status == LookupStatus::NotRegistered);
}

// One cell, no locomotor or rendering. Keep derived capture, house
// tracking, registration and controller release paths.
template<class Base>
struct TransferObject final : Base {
    using Base::Base;
    bool In_Air() const override { return false; }
    bool Mark(MarkType) override { return true; }
    void vt_entry_48C(bool, bool, bool, HouseClass*) override {}
    void UpdateSight(bool, bool, bool, HouseClass*, int) override {}
    bool Enter_Idle_Mode(bool, bool) override { return true; }
    int Risk() const override { return 0; }
    LightConvertClass* GetRemapColour() const override { return nullptr; }
    void Grand_Opening(bool) {}
    int Refund_Amount() const override { return 37; }
    LayerType In_Which_Layer() const override { return LAYER_NONE; }
    void Hidden() override {}
    void Detach_All(bool) override {}
    bool Limbo() override {
        // No tactical map for shroud updates. Use the base removal and
        // native house tracking, as in TechnoClass::Limbo.
        YR::Common::Engine::WorldChange change(*this, ObjectEvent::LeftWorld);
        if (!this->IsInLimbo) this->House->Tracking_Active_Remove(this, false);
        if (!ObjectClass::Limbo()) return false;
        change.Commit();
        return true;
    }
    void Assign_Destination(AbstractClass*, bool) override {}
    void Assign_Target(AbstractClass*) override {}
    void QueueMission(MissionType, bool) override {}
};
using TransferUnit = TransferObject<UnitClass>;
const HouseClass* sourceHouse;
const HouseClass* targetHouse;
const CaptureManagerClass* manager;
bool checkedCounts;
void CheckOwnerNotice(const ObjectNotice& notice) noexcept
{
    if (notice.event != ObjectEvent::OwnerChanged) return;
    const auto* live = Resolve(notice.subject).object;
    checkedCounts &= live && live->House == targetHouse &&
        notice.previousOwnerId == sourceHouse->Fetch_ID() && notice.ownerId == targetHouse->Fetch_ID() &&
        Owned(*sourceHouse, notice.type) == 0 &&
        Owned(*targetHouse, notice.type) == int(!live->TClass->DontScore && !live->TClass->IsInsignificant) &&
        !Produced(*sourceHouse, notice.type) && !Produced(*targetHouse, notice.type) &&
        TriggerCount(*sourceHouse, *live->TClass) == 0 && TriggerCount(*targetHouse, *live->TClass) == 1 &&
        !Active(*sourceHouse, notice.type) &&
        Active(*targetHouse, notice.type) == int(!live->IsInLimbo && !live->TClass->DontScore);
    if (notice.ownership == OwnerReason::Dependent)
        checkedCounts &= live && static_cast<const UnitClass*>(live)->IsFollowing;
    if (notice.subject.kind == RTTI_BUILDING)
        checkedCounts &= !sourceHouse->Buildings.Count() && targetHouse->Buildings.Count() == 1 &&
            targetHouse->Buildings[0] == live;
    if (notice.ownership == OwnerReason::Control)
        checkedCounts &= live && manager && live->MindControlledBy == manager->Owner && manager->ControlNodes.Count() == 1;
    if (notice.ownership == OwnerReason::Release)
        checkedCounts &= live && !live->MindControlledBy && manager && !manager->ControlNodes.Count();
}

void CheckReuse()
{
    // Cross growth boundaries while querying an older ID after every append.
    IndexClass<int, AbstractClass*> index;
    Check(index.Add_Index(2, nullptr), "register tracker anchor");
    const auto serial = index.Find_Index(2)->Registration;
    index.Find_Index(2)->Sold = true;
    bool preserved = true;
    for (int id = 4; id <= 256; id += 2) {
        const bool added = index.Add_Index(id, nullptr) && index.Find_Index(id);
        const auto* anchor = index.Find_Index(2);
        preserved &= added && anchor && anchor->Registration == serial && anchor->Sold;
    }
    Check(preserved, "interleaved registration preserves registration and sale");
    // An out-of-order insertion must preserve older registrations and sorted access.
    const bool inserted = index.Add_Index(1, nullptr);
    const auto* cached = index.Find_Index(2);
    const bool valid = cached && cached->Registration == serial && cached->Sold;
    if (inserted) (void)index.Fetch_By_Position(0);
    Check(inserted && valid && index.Fetch_ID_By_Position(0) == 1 && index.Remove_Index(1) &&
        index.Find_Index(2)->Sold && index.Remove_Index(2) && !index.Find_Index(2),
        "unordered restore, registration invalidation and compaction");
    // Sparse, out-of-order reuse must never revive a dead payload or sale.
    const auto id8 = index.Find_Index(8)->Registration;
    index.Find_Index(8)->Sold = true;
    Check(index.Remove_Index(8) && !index.Remove_Index(8) && !index.Find_Index(8) &&
        index.Count() == 126 && index.Add_Index(8, nullptr) &&
        index.Find_Index(8)->Registration != id8 && !index.Find_Index(8)->Sold &&
        index.Fetch_ID_By_Position(2) == 8, "interior hole and out-of-order registration reuse");
    bool ordered = true;
    // Consume every ID in the same order as Delete_All_Objects at scenario teardown.
    for (int id = 4; id <= 256; id += 2)
        ordered &= index.Fetch_ID_By_Position(0) == id && index.Remove_Index(id);
    Check(ordered && !index.Count() && !index.Find_Index(256), "tracker retires lowest live ID first");
    // Other classes also consume IDs. An offset hit is only a candidate,
    // including after a hole, a replacement, or an unordered restore.
    index.Add_Index(9, nullptr);
    index.Add_Index(17, nullptr);
    index.Add_Index(18, nullptr);
    index.Add_Index(20, nullptr);
    const auto original = index.Find_Index(17)->Registration;
    Check(!index.Find_Index(19) && index.Remove_Index(17) && !index.Find_Index(17) &&
        index.Add_Index(17, nullptr) && index.Find_Index(17)->Registration != original &&
        index.Find_Index(9) && index.Fetch_ID_By_Position(1) == 17 &&
        index.Fetch_ID_By_Position(2) == 18, "sparse target lookup verifies ID and registration");
    index.Clear();
    Check(!index.Find_Index(2) && index.Add_Index(2, nullptr) &&
        index.Find_Index(2)->Registration != serial && !index.Find_Index(2)->Sold,
        "clear retires registration and sale");
    count = 0;
    UnitClass replacement;
    const auto first = Reference(replacement);
    Check(TargetTracker.Remove_Index(first.id) && !Reference(replacement).registration &&
        TargetTracker.Add_Index(first.id, &replacement) && Resolve(first).status == LookupStatus::Expired,
        "same object and address cannot resurrect an old registration");
    TechnoRef current;
    {
        UnitClass old;
        const auto stale = Reference(old);
        Check(TargetTracker.Remove_Index(stale.id) && TargetTracker.Remove_Index(first.id),
            "retire both tracker entries before forced reuse");
        replacement.ID = stale.id;
        Check(TargetTracker.Add_Index(stale.id, &replacement), "reassign same category and ID");
        current = Reference(replacement);
        Check(!Reference(old).registration && Resolve(stale).status == LookupStatus::Expired &&
            Resolve(current).object == &replacement, "same generation and ID resolve only the new registration");
    }
    Check(count == 2 && Resolve(current).object == &replacement,
        "late destructor cannot unregister the replacement or publish a phantom removal");
    auto bad = current;
    bad.id = -2;
    Check(Resolve(bad).status == LookupStatus::Invalid, "temporary ID rejected");
    bad = current;
    bad.registration = 0;
    Check(Resolve(bad).status == LookupStatus::Invalid, "bare ID is not an identity");
}

template<class Base, class Type>
void CheckFootCapture(HouseClass& from, HouseClass& to, Type& type)
{
    TransferObject<Base> foot;
    foot.Class = &type;
    foot.Set_Owner(&from);
    from.Tracking_Add(&foot);
    const auto ref = Reference(foot);
    const auto key = TypeKey::From(type);
    checkedCounts = true;
    count = 0;
    Check(TriggerCount(from, type) == 1 && !TriggerCount(to, type) &&
        Owned(from, key) == int(!type.DontScore && !type.IsInsignificant) && !Owned(to, key) &&
        foot.Captured(&to, false) && checkedCounts && count == 1 &&
        events[0].ownership == OwnerReason::Capture && events[0].subject.registration == ref.registration &&
        !foot.Captured(&to, false) && count == 1, "limbo foot capture transfers both counter families once");
    foot.House->Tracking_Remove(&foot);
    Check(!TriggerCount(from, type) && !TriggerCount(to, type), "capture cleanup removes trigger ownership");
    foot.Set_Owner(&from);
    from.Tracking_Add(&foot);
    foot.LastAdjacencyCell = Cell(0, 0);
    foot.IsInLimbo = false;
    from.Tracking_Active_Add(&foot, false);
    count = 0;
    Check(Active(from, key) == int(!type.DontScore) && !Active(to, key) &&
        foot.Captured(&to, false) && count == 1 && checkedCounts &&
        events[0].subject.registration == ref.registration, "active foot capture transfers existing counters");
    foot.House->Tracking_Active_Remove(&foot, false);
    foot.House->Tracking_Remove(&foot);
    foot.IsInLimbo = true;
    foot.Class = nullptr;
}

void CheckBuilding(HouseClass& from, HouseClass& to)
{
    using YR::Examples::HasActiveBuildings;
    struct SiteType final : BuildingTypeClass {
        SiteType() : BuildingTypeClass("API_SITE") {}
        int Cost_Of(HouseClass*) const override { return 100; }
    } type;
    type.FactoryPlant = true;
    type.UnitsCostBonus = 0.5f;
    const auto key = TypeKey::From(type);
    const auto running = GameActive;
    GameActive = true;
    ++ScenarioInit;
    count = 0;
    checkedCounts = true;
    {
        TransferObject<BuildingClass> site(&type, &from);
        Check(!HasActiveBuildings(from, type, 1), "API example: an unplaced building does not qualify");
        const Coord at(128, 128, 0);
        YR::Common::Engine::WorldChange placement(site, ObjectEvent::EnteredWorld);
        Check(site.ObjectClass::Unlimbo(at, DIR_N), "building base placement succeeds");
        from.Buildings.Add(&site);
        from.FactoryPlants.Add(&site);
        from.FactoryPlants.Add(&site); // historical duplicate must not leave a bonus after capture
        from.CalculateCostMultipliers();
        from.Tracking_Active_Add(&site, false);
        placement.Commit();
        Check(count == 2 && events[1].event == ObjectEvent::EnteredWorld &&
            events[1].world == WorldReason::Placement, "building placement publishes after active tracking");
        Check(HasActiveBuildings(from, type, 1) && !HasActiveBuildings(from, type, 2) &&
            !HasActiveBuildings(from, type, 0), "API example: placement satisfies only the valid threshold");
        const auto ref = Reference(site);
        Check(from.CostUnitsMult == 0.25f && Owned(from, key) == 1 && Active(from, key) == 1 &&
            !Owned(to, key) && !Active(to, key) &&
            site.Captured(&to, false) && count == 3 && checkedCounts &&
            events[2].ownership == OwnerReason::Capture && events[2].subject.registration == ref.registration &&
            !site.Captured(&to, false) && count == 3, "building capture moves ownership and active counts once");
        Check(!HasActiveBuildings(from, type, 1) && HasActiveBuildings(to, type, 1),
            "API example: capture transfers eligibility");
        Check(!from.FactoryPlants.Count() && from.CostUnitsMult == 1.0f && to.FactoryPlants.Count() == 1 &&
            to.FactoryPlants[0] == &site && to.CostUnitsMult == 0.5f,
            "capture retires duplicate old plant memberships and grants one new bonus");
        const auto credits = to.Credits;
        site.Status = 2; // DURING, after the selling animation
        site.IsReadyToCommence = true;
        site.Do_MISSION_DECONSTRUCTION();
        Check(count == 4 && events[3].event == ObjectEvent::LeftWorld && to.Credits == credits + 37 &&
            !site.IsActive && !Active(to, key) && Owned(to, key) == 1,
            "building sale leaves before deferred destruction");
        Check(!HasActiveBuildings(to, type, 1), "API example: sale ends eligibility before destruction");
        // Delete_Me already dispatched permanent removal before deferred destruction.
        Check(!to.Buildings.Count() && !to.FactoryPlants.Count() &&
            to.CostUnitsMult == 1.0f && !ObjectLinks::Dispatch(&site, true),
            "sale after capture removes the new owner's memberships and cost bonus once");
    }
    Check(valid && count == 5 && events[4].event == ObjectEvent::Removed &&
        events[4].reason == RemovalReason::Sold && !Owned(to, key) && !TriggerCount(to, type),
        "building sale unregisters once and releases ownership");
    --ScenarioInit;
    GameActive = running;
}

static void CheckDockTransfer(HouseClass& from, HouseClass& to)
{
    struct Dock final : UnitClass {
        bool accepts = false;
        int calls = 0;
        RadioMessageType Transmit_Message(RadioMessageType message, RadioClass* target) override {
            ++calls;
            return message == RADIO_HELLO && target && accepts ? RADIO_ROGER : RADIO_NEGATIVE;
        }
    } site;
    site.House = &to;
    UnitTypeClass type("API_DOCKED");
    TransferUnit unit;
    unit.Class = &type;
    unit.Set_Owner(&from);
    from.Tracking_Add(&unit);
    unit.IsTethered = true;
    Relations::Engine::DockTransfer dock(unit);
    Check(dock.Capture(&to) && unit.House == &to, "dock transfer captures the registered dependent");
    unit.IsTethered = site.IsTethered = false;
    Check(!dock.Reconnect(site, &to) && !site.IsTethered && !unit.IsTethered && site.calls == 1,
        "rejected radio reply cannot restore a tether");
    site.accepts = true;
    Check(dock.Reconnect(site, &to) && site.IsTethered && unit.IsTethered && site.calls == 2,
        "accepted radio reply restores the original tether on both ends");
    unit.IsTethered = site.IsTethered = false;
    Check(unit.Captured(&from, false) && !dock.Reconnect(site, &to) && site.calls == 2,
        "owner change before relink rejects a stale dock request");
    Check(TargetTracker.Remove_Index(unit.Fetch_ID()) && TargetTracker.Add_Index(unit.Fetch_ID(), &unit) &&
        !dock.Capture(&to) && unit.House == &from && !dock.ResolveContact(),
        "same-address registration reuse invalidates pending dock capture");
    unit.House->Tracking_Remove(&unit);
    unit.Class = nullptr;
    site.House = nullptr;
}

// Empty infantry have no COM locomotor. Call the real TechnoClass placement
// (including ObjectClass rollback), stopping short of Foot's locomotor step.
namespace RiderReturn {
struct Rider final : InfantryClass {
    bool accept = false;
    void Set_Coord(const Coord& at) override { ObjectClass::Set_Coord(at); }
    bool Mark(MarkType mark) override { return mark != MARK_DOWN || accept; }
    LayerType In_Which_Layer() const override { return LAYER_NONE; }
    void UpdateSight(bool, bool, bool, HouseClass*, int) override {}
    bool Enter_Idle_Mode(bool, bool) override { return true; }
    bool Ready_To_Next_Mission() const override { return false; }
    CellClass* Get_Cell_Ptr() const override { return nullptr; }
    int Risk() const override { return 0; }
};

struct Probe {
    TechnoRef ref{};
    HouseClass *original{}, *carrier{};
    unsigned hidden{}, returned{};
    bool consistent = true, queued = false;
} probe;

bool Counts(const HouseClass& house, const TechnoTypeClass& type, int owned, int active)
{
    const auto key = TypeKey::From(type);
    return Owned(house, key) == owned && Active(house, key) == active &&
        TriggerCount(house, type) == owned && !Produced(house, key);
}

bool Matches(const ObjectNotice& notice)
{
    return notice.event == ObjectEvent::OwnerChanged && notice.subject.id == probe.ref.id &&
        notice.subject.registration == probe.ref.registration && notice.subject.generation == probe.ref.generation;
}

void Observe(const ObjectNotice& notice) noexcept
{
    if (!Matches(notice)) return;
    const auto* p = Resolve(notice.subject).object;
    if (!p || !p->TClass) { probe.consistent = false; return; }
    const bool inside = p->IsInLimbo;
    if (inside) ++probe.hidden;
    else ++probe.returned;
    const auto* source = inside ? probe.original : probe.carrier;
    const auto* target = inside ? probe.carrier : probe.original;
    probe.consistent &= !DirectWritesAllowed() && !CommandsAllowed() && p->House == target &&
        notice.ownership == OwnerReason::Dependent && notice.previousOwnerId == source->Fetch_ID() &&
        notice.ownerId == target->Fetch_ID() && Counts(*source, *p->TClass, 0, 0) &&
        Counts(*target, *p->TClass, 1, int(!inside));
}

void QueueOnReturn(const ObjectNotice& notice) noexcept
{
    if (!Matches(notice) || notice.ownerId != probe.original->Fetch_ID()) return;
    probe.queued = !DirectWritesAllowed() && !CommandsAllowed() &&
        DeferCapture(notice.subject, *probe.carrier, false) == CommandResult::Queued;
}

void Run(HouseClass& a, HouseClass& b)
{
    if (!Engine::CanSave() || !CommandsAllowed() || !DirectWritesAllowed()) {
        Check(false, "P01 N073 requires an idle simulation command queue");
        return;
    }
    InfantryTypeClass type("P01_RETURN");
    type.IsSentient = type.DontScore = type.IsInsignificant = false;
    const auto run = GameActive;
    const auto sight = Rule->LeptonsPerSightIncrease;
    Rule->LeptonsPerSightIncrease = 256;
    ++ScenarioInit;
    Engine::SimulationBatch batch;
    const bool local = ObserveObjects(3, Observe);
    const bool simulation = ObserveSimulationObjects(3, QueueOnReturn);
    Check(local && simulation, "P01 N073 registered count and deferred observers");
    auto place = [&](bool revert) {
        Rider rider;
        rider.Class = &type;
        rider.Set_Owner(&a);
        rider.Strength = 50;
        rider.IsTechnician = false;
        rider.IsActive = rider.IsInLimbo = true;
        a.Tracking_Add(&rider, false);
        probe = {Reference(rider), &a, &b};
        // Mirror Sync_Passengers' two policy outcomes on the hidden rider.
        rider.PassengerOriginalHouse = revert ? &a : nullptr;
        rider.Transfer_Passenger_Owner(&b);
        const bool hidden = probe.ref.registration && probe.hidden == 1 && !probe.returned &&
            probe.consistent && !probe.queued && Counts(a, type, 0, 0) && Counts(b, type, 1, 0);
        GameActive = true;
        const Coord at(128, 128, 0);
        const bool failed = !rider.TechnoClass::Unlimbo(at, DIR_N) && rider.IsInLimbo &&
            rider.PassengerOriginalHouse == (revert ? &a : nullptr) && rider.House == &b &&
            !probe.returned && !probe.queued && Counts(a, type, 0, 0) && Counts(b, type, 1, 0);
        rider.accept = true;
        const bool placed = rider.TechnoClass::Unlimbo(at, DIR_N);
        GameActive = run;
        Check(hidden && failed && placed && !rider.IsInLimbo && !rider.PassengerOriginalHouse &&
            rider.House == (revert ? &a : &b) && probe.hidden == 1 && probe.returned == unsigned(revert) &&
            probe.queued == revert && Counts(a, type, revert, revert) && Counts(b, type, !revert, !revert),
            revert ? "P01 N073 hidden transfer and failed placement retry commit once" :
                "P01 N073 return disabled leaves one active infantry with captor");
        if (revert) Check(probe.consistent, "P01 N073 return notice includes active infantry count");
        if (placed) rider.House->Tracking_Active_Remove(&rider, false);
        rider.House->Tracking_Remove(&rider);
        rider.IsInLimbo = true;
        rider.Class = nullptr;
    };
    place(false);
    place(true);
    // Only after dispatch: normal destruction retired the registration.
    const auto retired = Resolve(probe.ref);
    const auto executed = Engine::DrainCaptures();
    Check(probe.queued && !retired.object && !executed && Engine::CanSave() &&
        Counts(a, type, 0, 0) && Counts(b, type, 0, 0),
        "P01 N073 deferred capture drops the retired rider without charging either owner");
    if (simulation) Check(StopObservingSimulationObjects(3, QueueOnReturn), "P01 N073 removed deferred observer");
    if (local) Check(StopObservingObjects(3, Observe), "P01 N073 removed count observer");
    probe = {};
    --ScenarioInit;
    Rule->LeptonsPerSightIncrease = sight;
}
}

// Exercise native transfer, registration and house tracking. Only the
// synchronous loss action and map sensor writes are replaced.
static void CheckCaptureTurns(HouseClass& from, HouseClass& to)
{
    struct Car : UnitClass {
        int lost{}, added{}, removed{};
        UnitClass *leader{}, *replacement{};
        void (*action)(Car&){};
        bool replaceOnAdd{};
        static bool Replace(UnitClass& actor) {
            return TargetTracker.Remove_Index(actor.Fetch_ID()) &&
                TargetTracker.Add_Index(actor.Fetch_ID(), &actor);
        }
        void RegisterDestruction(TechnoClass* attacker) override {
            ++lost;
            if (action) action(*this);
            else UnitClass::RegisterDestruction(attacker);
        }
        void AddSensorsAt(Cell) override {
            ++added;
            if (replaceOnAdd) Check(Replace(*this), "E12 replace registration during sensor activation");
        }
        void RemoveSensorsAt(Cell) override { ++removed; }
    };
    UnitTypeClass type("API_CHAIN");
    type.SensorsSight = 1;
    TransferObject<Car> engine, car, extra;
    const auto key = TypeKey::From(type);
    for (auto* u : {&engine, &car, &extra}) {
        u->Class = &type;
        u->IsActive = true;
        u->Strength = 100;
        u->Set_Owner(&from);
        from.Tracking_Add(u);
    }
    count = 0;
    Check(!engine.Captured(nullptr, false) && !engine.Captured(&from, false) &&
        !engine.lost && !engine.removed && !engine.added && !count,
        "E12 empty and same-owner capture leave sensors and notices alone");

    engine.FollowingMe = &car;
    car.IsFollowing = true;
    car.leader = &engine;
    car.action = [](Car& c) { Check(Car::Replace(c), "E12 retire and reuse car address and ID"); };
    const auto original = Reference(car);
    Check(engine.Captured(&to, false) && car.lost == 1 && car.removed == 1 && !car.added &&
        !engine.FollowingMe && !car.IsFollowing && car.House == &from &&
        Resolve(original).status == LookupStatus::Expired && count == 1 &&
        events[0].subject.id == engine.Fetch_ID(),
        "E12 the previous car registration cannot restore sensors, relink, or emit ownership");
    Check(Owned(from, key) == 2 && Owned(to, key) == 1 && engine.added == 1 && engine.removed == 1,
        "E12 rejected dependent changes only the leader's owner and sensor accounting");

    count = 0;
    Check(engine.Captured(&from, false), "E12 return the engine for a new independent handoff");
    car.action = [](Car& c) { c.IsActive = false; };
    engine.FollowingMe = &car;
    car.IsFollowing = true;
    Check(engine.Captured(&to, false) && !car.added && !engine.FollowingMe &&
        !car.IsFollowing && !car.IsActive && count == 2,
        "E12 an inactive dependent without a new registration is not reattached");
    car.IsActive = true;
    Check(engine.Captured(&from, false), "E12 restore the leader after a retired dependent");

    count = 0;
    car.action = [](Car& c) {
        c.leader->FollowingMe = c.replacement;
        c.replacement->IsFollowing = true;
    };
    car.replacement = &extra;
    engine.FollowingMe = &car;
    car.IsFollowing = true;
    Check(engine.Captured(&to, false) && engine.FollowingMe == &extra &&
        extra.IsFollowing && extra.House == &from && !extra.lost && !car.IsFollowing &&
        car.House == &to && count == 2 && events[0].ownership == OwnerReason::Dependent &&
        events[1].ownership == OwnerReason::Capture,
        "E12 an attachment changed by the loss action wins and is not traversed again");

    count = 0;
    engine.FollowingMe = &car;
    car.IsFollowing = true;
    extra.IsFollowing = false;
    car.action = [](Car& c) { Check(Car::Replace(*c.leader), "E12 re-register leader during car loss"); };
    const int prior = engine.lost;
    engine.RetainMoveTarget = 7;
    Check(!engine.Captured(&from, false) && engine.lost == prior && engine.RetainMoveTarget == 7 &&
        engine.House == &to && !car.IsFollowing && car.House == &from && count == 1,
        "E12 a replaced leader cannot continue the pending move order or take ownership");
    engine.FollowingMe = nullptr;
    car.action = nullptr;
    count = 0;
    engine.replaceOnAdd = true;
    Check(!engine.Captured(&from, false) && engine.House == &from && engine.RetainMoveTarget == 7 &&
        !count && Owned(from, key) == 3 && Owned(to, key) == 0,
        "E12 a replaced sensor recipient cannot inherit a notification or order reset");
    engine.replaceOnAdd = false;

    count = 0;
    engine.FollowingMe = &car;
    car.FollowingMe = &extra;
    extra.FollowingMe = &engine;
    Check(engine.Captured(&to, false) && count == 3 &&
        events[0].subject.id == extra.Fetch_ID() && events[1].subject.id == car.Fetch_ID() &&
        events[2].subject.id == engine.Fetch_ID() && !engine.IsFollowing &&
        engine.FollowingMe == &car && car.IsFollowing && car.FollowingMe == &extra &&
        extra.IsFollowing && !extra.FollowingMe && !engine.RetainMoveTarget &&
        Owned(to, key) == 3 && !Owned(from, key),
        "E12 terminate a back edge and complete each original train member once in tail-first order");
    Check(engine.Captured(&from, false) && count == 6 && car.IsFollowing && extra.IsFollowing &&
        Owned(from, key) == 3 && !Owned(to, key),
        "E12 a subsequent train transfer starts with an empty recursion path");
    for (auto* u : {&engine, &car, &extra}) {
        u->FollowingMe = nullptr;
        u->IsFollowing = false;
        u->House->Tracking_Remove(u);
        u->Class = nullptr;
    }
}

// The owner's House changes before its dependent actors. During that gap
// an active unit is no longer counted by A, and not yet counted by B.
static void CheckRecapturedMiner(HouseClass& from, HouseClass& intermediate)
{
    struct Worker : InfantryClass {
        HouseClass* destination{};
        bool nested{};
        void RegisterDestruction(TechnoClass* attacker) override {
            if (!destination) return InfantryClass::RegisterDestruction(attacker);
            auto* next = destination;
            destination = nullptr;
            nested = SlaveOwner->Captured(next, false);
        }
    };
    HouseTypeClass lastType("API_LAST");
    HouseClass last(&lastType);
    UnitTypeClass type("API_MINER");
    InfantryTypeClass workerType("API_WORKER");
    type.MaxStrength = type.Cost = 100;
    const auto key = TypeKey::From(type);
    const int before = intermediate.TotalOwnedVehicleCost;
    const int initial = from.TotalOwnedVehicleCost;
    const int final = last.TotalOwnedVehicleCost;
    TransferUnit stay, move;
    TransferObject<Worker> worker;
    SlaveManagerClass manager;
    for (auto* u : {&stay, &move}) {
        auto& house = u == &stay ? intermediate : from;
        u->Class = &type;
        u->Set_Owner(&house);
        u->IsActive = u->IsDown = true;
        u->Strength = 100;
        u->LastAdjacencyCell = Cell(0, 0);
        house.Tracking_Add(u);
        u->IsInLimbo = false;
        house.Tracking_Active_Add(u, false);
    }
    const int withStay = intermediate.TotalOwnedVehicleCost;
    worker.Class = &workerType;
    worker.Set_Owner(&from);
    from.Tracking_Add(&worker);
    worker.SlaveOwner = &move;
    worker.destination = &last;
    manager.Owner = &move;
    manager.SlaveType = &workerType;
    manager.SlaveCount = 1;
    auto* node = new SlaveManagerClass::SlaveControl{};
    node->Slave = &worker;
    node->State = 0;
    manager.SlaveNodes.Add(node);
    move.SlaveManager = &manager;
    count = 0;
    Check(!move.Captured(&intermediate, false) && worker.nested && worker.House == &last &&
        move.House == &last && count == 2 && events[0].subject.id == worker.Fetch_ID() &&
        events[1].subject.id == move.Fetch_ID() && events[0].ownerId == last.Fetch_ID() &&
        events[1].ownerId == last.Fetch_ID(),
        "E12 nested slave loss commits the final ownership pair without an intermediate notice");
    Check(!Active(from, key) && !Owned(from, key) && Active(intermediate, key) == 1 &&
        Owned(intermediate, key) == 1 && Active(last, key) == 1 && Owned(last, key) == 1,
        "E12 an intermediate house cannot debit its existing miner for a pending arrival");
    Check(withStay > before && intermediate.TotalOwnedVehicleCost == withStay &&
        from.TotalOwnedVehicleCost == initial && last.TotalOwnedVehicleCost == final + type.Cost_Of(&last),
        "E12 recapture preserves all three active vehicle budgets");
    move.SlaveManager = nullptr;
    node->Slave = nullptr;
    worker.SlaveOwner = nullptr;
    worker.House->Tracking_Remove(&worker);
    worker.Class = nullptr;
    for (auto* u : {&stay, &move}) {
        u->House->Tracking_Active_Remove(u, false);
        u->House->Tracking_Remove(u);
        u->IsInLimbo = true;
        u->IsDown = false;
        u->Class = nullptr;
    }
    Check(intermediate.TotalOwnedVehicleCost == before && last.TotalOwnedVehicleCost == final &&
        !Active(intermediate, key) && !Active(last, key),
        "E12 retiring both miners after recapture leaves no active ownership debt");
}

void CheckTransfers()
{
    HouseTypeClass fromType("API_FROM"), toType("API_TO");
    HouseClass from(&fromType), to(&toType);
    from.IsHuman = to.IsHuman = true;
    CheckDockTransfer(from, to);
    BuildingTypeClass tunnel("API_TUNNEL");
    BuildingClass site(&tunnel, &from);
    tunnel.Tunnel.ID = 1;
    count = 0;
    Check(!site.Captured(&to, false) && site.House == &from && count == 0,
        "ownership rejected building transfer is silent");
    tunnel.Tunnel.ID = 0;
    UnitTypeClass type("API_VEH"), followerType("API_DEP");
    TransferUnit unit, follower;
    unit.Class = &type;
    follower.Class = &followerType;
    count = 0;
    unit.Set_Owner(&from);
    follower.Set_Owner(&from);
    from.Tracking_Add(&unit);
    from.Tracking_Add(&follower);
    sourceHouse = &from;
    targetHouse = &to;
    Check(ObserveObjects(2, CheckOwnerNotice) && !unit.Captured(&from, false) && !count,
        "ownership initialization and same-house requests are silent");
    checkedCounts = true;
    unit.FollowingMe = &follower;
    Check(unit.Captured(&to, false) && count == 2 && checkedCounts &&
        events[0].ownership == OwnerReason::Dependent && events[0].subject.id == follower.Fetch_ID() &&
        events[1].event == ObjectEvent::OwnerChanged && events[1].ownership == OwnerReason::Capture &&
        events[1].subject.id == unit.Fetch_ID() && !unit.Captured(&to, false) && count == 2,
        "ownership dependent and parent each publish once after the counter handoff");
    unit.FollowingMe = nullptr;
    follower.IsFollowing = false;
    sourceHouse = &to;
    targetHouse = &from;
    checkedCounts = true;
    CaptureManagerClass controller(&follower, 1, false);
    // FreeUnit validates the controller's owner link across both callbacks.
    // Install the same two-way relationship as a native control manager.
    auto* previousManager = follower.CaptureManager;
    manager = &controller;
    auto* node = new ControlNode;
    node->Unit = &unit;
    node->OriginalOwner = &from;
    controller.ControlNodes.Add(node);
    unit.MindControlledBy = &follower;
    const auto sound = Rule->MindClearedSound;
    Rule->MindClearedSound = -1;
    Check(!controller.FreeUnit(&unit) && count == 2 && unit.House == &to &&
        unit.MindControlledBy == &follower && controller.ControlNodes.Count() == 1 &&
        controller.ControlNodes[0] == node, "ownership detached manager cannot begin release");
    follower.CaptureManager = &controller;
    Check(controller.FreeUnit(&unit) && count == 3 && checkedCounts && events[2].ownership == OwnerReason::Release &&
        controller.FreeUnit(&unit) && count == 3, "ownership release observes detached controller and restored counts");
    // Simulate only the controller link (no animation assets). Exercise
    // the real capture and release calls on either side of this boundary.
    sourceHouse = &from;
    targetHouse = &to;
    {
        YR::Common::Engine::OwnerTransfer change(unit, &to, OwnerReason::Control);
        Check(unit.Captured(&to, true) && count == 3, "ownership control waits for the outer operation");
        auto* link = new ControlNode;
        link->Unit = &unit;
        link->OriginalOwner = &from;
        controller.ControlNodes.Add(link);
        unit.MindControlledBy = &follower;
        change.Commit();
        change.Commit();
    }
    Check(count == 4 && checkedCounts && events[3].ownership == OwnerReason::Control,
        "ownership control publishes once with a live controller");
    sourceHouse = &to;
    targetHouse = &from;
    Check(controller.FreeUnit(&unit) && count == 5 && checkedCounts, "ownership release after reacquisition");
    follower.CaptureManager = previousManager;
    Rule->MindClearedSound = sound;
    sourceHouse = &from;
    targetHouse = &to;
    InfantryTypeClass infantry("API_INF");
    AircraftTypeClass plane("API_AIR");
    UnitTypeClass vehicle("API_UNIT");
    from.IsHuman = to.IsHuman = false;
    CellClass tile;
    const int length = Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto* saved = length ? Map.Array[0] : nullptr;
    Map.Array[0] = &tile;
    tile.CellID = Cell(0, 0);
    CheckFootCapture<UnitClass>(from, to, vehicle);
    CheckFootCapture<InfantryClass>(from, to, infantry);
    CheckFootCapture<AircraftClass>(from, to, plane);
    infantry.IsInsignificant = true;
    plane.DontScore = true;
    CheckFootCapture<InfantryClass>(from, to, infantry);
    CheckFootCapture<AircraftClass>(from, to, plane);
    CheckBuilding(from, to);
    Check(StopObservingObjects(2, CheckOwnerNotice) && valid, "ownership snapshots resolve during callback");
    count = 0;
    CheckCaptureTurns(from, to);
    count = 0;
    CheckRecapturedMiner(from, to);
    count = 0;
    RiderReturn::Run(from, to);
    Check(valid, "P01 N073 all rider notifications have live registrations until removal");
    Map.Array[0] = saved;
    if (!length) Map.Array.Resize(0);
    manager = nullptr;
    sourceHouse = targetHouse = nullptr;
    unit.House->Tracking_Remove(&unit);
    follower.House->Tracking_Remove(&follower);
    unit.Class = follower.Class = nullptr;
}

template<class Base>
void CheckWorld(HouseClass& seller)
{
    // Use real placement and rollback, with no map, locomotor or rendering.
    // Empty mobile objects cannot run the locomotor portion of Foot::Unlimbo.
    struct Passenger final : Base {
        bool allow = false;
        void Set_Coord(const Coord& at) override { ObjectClass::Set_Coord(at); }
        bool Mark(MarkType mark) override { return mark != MARK_DOWN || allow; }
        LayerType In_Which_Layer() const override { return LAYER_NONE; }
        void Hidden() override {}
        void Detach_All(bool) override {}
        int Refund_Amount() const override { return 37; }
        void Stun() override {}
        bool Limbo() override {
            // Empty infantry have no animation locomotor.
            if constexpr (std::is_same_v<Base, InfantryClass>) return FootClass::Limbo();
            else return Base::Limbo();
        }
        bool Unlimbo(const Coord& at, Dir256 dir) override {
            YR::Common::Engine::WorldChange change(*this, ObjectEvent::EnteredWorld);
            if (!ObjectClass::Unlimbo(at, dir)) return false;
            change.Commit();
            change.Commit();
            return true;
        }
    };
    count = 0;
    const auto running = GameActive;
    GameActive = true;
    ++ScenarioInit;
    {
        Passenger passenger;
        if constexpr (std::is_same_v<Base, UnitClass>)
            Check(!passenger.UnitClass::Unlimbo(COORD_NONE, DIR_N) && count == 1,
                "native vehicle placement rejects missing coordinates silently");
        passenger.IsActive = true;
        CargoClass hold;
        const Coord first(384, 640, 16), second(640, 896, 32);
        Check(!passenger.Unlimbo(COORD_NONE, DIR_N) && !passenger.Unlimbo(first, DIR_N) &&
            passenger.IsInLimbo && count == 1, "world placement rollback is silent");
        passenger.allow = true;
        Check(passenger.Unlimbo(first, DIR_N) && !passenger.Unlimbo(first, DIR_N) &&
            count == 2 && events[1].event == ObjectEvent::EnteredWorld &&
            events[1].world == WorldReason::Placement && events[1].position == first,
            "world placement publishes the committed coordinates once");
        hold.Attach(&passenger);
        Check(passenger.IsInLimbo && !passenger.Limbo() && count == 3 &&
            events[2].event == ObjectEvent::LeftWorld && events[2].world == WorldReason::Boarding &&
            events[2].position == first && hold.Detach_Object() == &passenger,
            "world boarding and duplicate limbo emit one departure");
        passenger.IsInTransport = true;
        passenger.allow = false;
        Check(!passenger.Unlimbo(second, DIR_N) && count == 3, "world failed unload is silent");
        passenger.allow = true;
        Check(passenger.Unlimbo(second, DIR_N) && count == 4 && events[3].world == WorldReason::Unload &&
            events[3].event == ObjectEvent::EnteredWorld && events[3].position == second &&
            events[1].subject.registration == events[3].subject.registration, "world unload preserves identity");
        passenger.IsInTransport = false;
        Check(passenger.Limbo() && events[4].world == WorldReason::Withdrawal &&
            events[4].position == second && count == 5, "world ordinary withdrawal keeps last position");
        Check(passenger.Unlimbo(first, DIR_N) && count == 6 && events[5].world == WorldReason::Placement,
            "world ordinary reentry is not a transport unload");
        hold.Attach(&passenger);
        {
            YR::Common::Engine::UnloadScope unloading(hold.Detach_Object());
            Check(passenger.Unlimbo(second, DIR_N) && count == 8 &&
                events[6].world == WorldReason::Boarding && events[7].world == WorldReason::Unload &&
                Resolve(events[1].subject).object == &passenger,
                "explicit unload survives early transport flag clearing");
        }
    }
    Check(valid && count == 10 && events[8].event == ObjectEvent::LeftWorld &&
        events[8].world == WorldReason::Removal && events[9].event == ObjectEvent::Removed &&
        events[8].subject.registration == events[9].subject.registration, "world departure precedes permanent removal");
    count = 0;
    {
        Passenger sale;
        sale.Set_Owner(&seller);
        sale.allow = sale.IsActive = true;
        const auto credits = seller.Credits;
        Check(sale.Unlimbo(Coord(384, 640, 16), DIR_N), "place before sale");
        const auto ref = Reference(sale);
        sale.Sell_Back(0);
        Check(count == 2 && seller.Credits == credits, "cancelled sale is silent");
        sale.Sell_Back(1);
        Check(count == 3 && events[2].event == ObjectEvent::LeftWorld && sale.IsInLimbo &&
            !sale.IsActive && Resolve(ref).object == &sale && seller.Credits == credits + 37,
            "sale leaves once and queues deletion after refund");
    }
    Check(valid && count == 4 && events[3].event == ObjectEvent::Removed &&
        events[3].reason == RemovalReason::Sold && events[3].subject.registration == events[2].subject.registration,
        "deferred sale removal retains registration and reason");
    --ScenarioInit;
    GameActive = running;
}

template<class L> concept RawAppend = requires(L& list) { list.Uninitialized_Add(); };
template<class L> concept RawRestore = requires(L& list) { list.LoadSlot(0); };
template<class L> concept RawVector = requires(L& list) { list.data; };
template<class L> concept ConstAppend = requires(const L& list) { list.Add(nullptr); };
template<class L> concept RawReplace = requires(L& list) { list[0] = nullptr; };
template<class L> concept TrackedList = !RawAppend<L> && !RawRestore<L> && !RawVector<L> &&
    !ConstAppend<L> && !RawReplace<L> && !std::is_copy_assignable_v<L> && !std::is_move_assignable_v<L>;
static_assert(TrackedList<decltype(TechnoClass::CurrentTargets)> &&
    TrackedList<decltype(TechnoClass::AttackedTargets)> && TrackedList<decltype(FootClass::NavQueue)> &&
    TrackedList<decltype(BuildingClass::Occupants)> && TrackedList<decltype(HouseClass::Buildings)>);
static_assert(!std::is_base_of_v<DynamicVectorClass<AbstractClass*>, decltype(TechnoClass::AttackedTargets)> &&
    !std::is_constructible_v<decltype(TechnoClass::CurrentTargets), unsigned, AbstractClass**> &&
    !std::is_copy_assignable_v<CargoClass>);
template<class T> concept WriteBorrow = requires(const T& unit) {
    unit.AttackedTargets.Add(nullptr);
};
static_assert(!WriteBorrow<TechnoClass>);

void CheckPassengerOrder(HouseClass& owner)
{
    BuildingTypeClass type("API_BUS");
    UnitTypeClass seat("API_SEAT");
    seat.Size = 1;
    seat.SizeLimit = 1;
    seat.MaxPassengers = 3;
    seat.PassengersBySize = true;
    struct Rider final : UnitClass {
        explicit Rider(UnitTypeClass& type) { Class = &type; }
        ~Rider() override { Class = nullptr; }
        bool Limbo() override { return true; }
    };
    // The same three linked seats with the carrier registered on either side.
    for (bool carrierFirst : {false, true}) {
        std::unique_ptr<BuildingClass> bus;
        if (carrierFirst) bus = std::make_unique<BuildingClass>(&type, &owner);
        Rider head(seat), middle(seat), tail(seat);
        if (!bus) bus = std::make_unique<BuildingClass>(&type, &owner);
        auto& cargo = bus->Cargo;
        for (auto* first : {&head, &middle, &tail}) {
            cargo.Attach(&tail);
            cargo.Attach(&middle);
            cargo.Attach(&head);
            ObjectLinks::Dispatch(bus.get(), true);
            Check(cargo.How_Many() == 3 && cargo.GetTotalSize() == 3 &&
                !seat.Has_Room(cargo, &seat) && cargo.IndexOf(&tail) == 3, "all three seats are occupied");
            cargo.OperatorPresent = 1;
            ObjectLinks::Dispatch(first, true);
            auto* left = first == &head ? &middle : &head;
            auto* right = first == &tail ? &middle : &tail;
            Check(!first->Next && cargo.OperatorPresent < 0 && cargo.How_Many() == 2 &&
                cargo.GetTotalSize() == 2 && seat.Has_Room(cargo, &seat) && cargo.Attached_Object() == left &&
                left->Next == right && !right->Next && !cargo.IndexOf(first) && cargo.IndexOf(right) == 2 &&
                !ObjectLinks::Dispatch(first, true), "head, middle or tail retirement frees exactly one seat");
            ObjectLinks::Dispatch(right, true);
            Check(cargo.How_Many() == 1 && cargo.GetTotalSize() == 1 && !left->Next &&
                cargo.Attached_Object() == left && seat.Has_Room(cargo, &seat), "tail retirement keeps the head");
            Check(ObjectLinks::Dispatch(left, true) == 1 && !cargo.How_Many() && !cargo.GetTotalSize() &&
                !cargo.Attached_Object() && seat.Has_Room(cargo, &seat) && !ObjectLinks::Dispatch(left, true),
                "only passenger retirement empties the carrier in either registration order");
        }
        head.Next = &middle;
        cargo.Attach(&head);
        Check(cargo.How_Many() == 2 && head.Next == &middle && !middle.Next, "batch boarding counts the incoming chain");
        ObjectLinks::Dispatch(&middle, true);
        Check(cargo.How_Many() == 1 && !head.Next && cargo.Detach_Object() == &head && !cargo.How_Many(),
            "two-seat tail retirement cannot lose a decrement to an earlier Next callback");
        ObjectLinks::Dispatch(bus.get(), true);
        head.Next = &middle;
        middle.Next = &tail;
        ObjectLinks::Dispatch(&middle, true);
        Check(head.Next == &tail, "a former passenger's ordinary Next still splices after unload");
        head.Next = middle.Next = nullptr;
        if (!GameActive && bus->CountedAsOwned) owner.Tracking_Remove(bus.get());
    }
}

void CheckTargetLists(HouseClass& owner)
{
    BuildingTypeClass type("API_LIST");
    struct Shooter final : BuildingClass {
        using BuildingClass::BuildingClass;
        AbstractClass* selected{};
        void Assign_Target(AbstractClass* target) override { selected = target; }
    } actor(&type, &owner);
    UnitClass a, b, c;
    auto& current = actor.CurrentTargets;
    auto& threats = actor.CurrentTargetThreatValues;
    auto& past = actor.AttackedTargets;
    auto sample = [&] {
        CRCEngine crc;
        actor.TechnoClass::Compute_CRC(crc);
        return crc();
    };
    current.Add(&a); threats.Add(10);
    current.Add(&b); threats.Add(20);
    past.Add(&a);
    const auto expected = sample();
    current.Clear(); threats.Clear(); past.Clear();
    for (auto* target : {&c, &a, &c, &b, &c}) {
        current.Add(target);
        threats.Add(target == &a ? 10 : target == &b ? 20 : 100);
    }
    past.Add(&c); past.Add(&a); past.Add(&c);
    Check(ObjectLinks::Dispatch(&c, true) == 1 && current.Count() == 2 && threats.Count() == 2 &&
        current[0] == &a && threats[0] == 10 && current[1] == &b && threats[1] == 20 &&
        past.Count() == 1 && past[0] == &a && !ObjectLinks::Dispatch(&c, true),
        "one retirement removes all interleaved targets, threats and attack history in order");
    ++Frame;
    Check(sample() == expected, "next frame CRC matches the same ordered lists without the retired target");
    actor.Distribute_Fire();
    Check(actor.selected == &b, "next selection skips both the retired and the already attacked target");
    --Frame;
    current.Clear(); threats.Clear(); past.Clear();
    ObjectLinks::Dispatch(&c, true);
    Check(past.Add(&a) && past.Add_Head(&b) && past.Replace(1, &c) &&
        !past.Replace(-1, &a) && !past.Replace(2, &a) && !past.Delete_Index(-1) &&
        !past.Set_Active(3) && !ObjectLinks::Dispatch(&a, true) &&
        ObjectLinks::Dispatch(&c, true) == 1 && past.Count() == 1 && past[0] == &b,
        "post-flush add, head insertion and replacement expose only active subscriptions");
    actor.ArchivedTarget = &b;
    ObjectLinks::Dispatch(&a, true);
    Check(past.Delete(&b) && ObjectLinks::Dispatch(&b, true) == 1 && !actor.ArchivedTarget,
        "removing the last list entry preserves a shared field subscription");
    past.Add(&a); past.Add(&b); past.Add(&c);
    Check(past.Replace(0, &c) && past.Set_Active(1) && !ObjectLinks::Dispatch(&a, true) &&
        !ObjectLinks::Dispatch(&b, true) && ObjectLinks::Dispatch(&c, true) == 1 && !past.Count(),
        "bulk compaction drops both the replaced and the truncated references");
    past.Add(&a); past.Add(&b);
    Check(past.Resize(1) && !ObjectLinks::Dispatch(&b, true), "resize retires only discarded entries");
    past.Delete_All();
    Check(!ObjectLinks::Dispatch(&a, true) && past.Add(&a), "reset permits a clean new append");
    past.Clear();
    Check(!ObjectLinks::Dispatch(&a, true), "clear retires all remaining list subscriptions");
    {
        SwizzleLoadScope scope;
        ObjectLinks::Restoring(&actor);
        past.Add(&a);
        Check(!ObjectLinks::Dispatch(&a, true) && SUCCEEDED(Swizzler.Reset()) &&
            ObjectLinks::Dispatch(&a, true) == 1 && !past.Count(), "only completed restore publishes list entries");
        ObjectLinks::Restoring(&actor);
        past.Add(&b);
        Swizzler.Discard();
        Check(!ObjectLinks::Dispatch(&b, true), "cancelled restore publishes no partial list");
        ObjectLinks::Restoring(&actor);
        past.Clear();
        past.Add(&c);
        Check(SUCCEEDED(Swizzler.Reset()) && !ObjectLinks::Dispatch(&b, true) &&
            ObjectLinks::Dispatch(&c, true) == 1 && !past.Count(), "retry registers only the restored list");
    }
    if (!GameActive && actor.CountedAsOwned) owner.Tracking_Remove(&actor);
}

void CheckDetach(HouseClass& owner)
{
    BuildingTypeClass type("API_LINK");
    BuildingClass receiver(&type, &owner), other(&type, &owner);
    UnitClass passenger;
    ParticleSystemClass smoke;
    const auto ref = Reference(other);
    auto wrongKind = ref;
    wrongKind.kind = RTTI_UNIT;
    Check(Resolve(ref).object == &other && Resolve(wrongKind).status == LookupStatus::WrongKind,
        "typed lookup rejects a mismatched kind on a live registration");

    // An engine tag alone cannot establish C++ class membership.
    struct TaggedParticle final : ParticleSystemClass {
        RTTIType Fetch_RTTI() const override { return RTTI_BUILDING; }
    } tagged;
    const int saved = tagged.ID;
    tagged.ID = Scen->Get_Unique_ID();
    const bool registered = TargetTracker.Add_Index(tagged.ID, &tagged);
    const auto* node = registered ? TargetTracker.Find_Index(tagged.ID) : nullptr;
    Check(node && Resolve({ref.generation, tagged.ID, RTTI_BUILDING, node->Registration}).status ==
        LookupStatus::WrongKind, "a non-Techno registration cannot borrow a building tag");
    if (registered) TargetTracker.Remove_Index(tagged.ID);
    tagged.ID = saved;

    const auto particles = Particles.Count();
    {
        ParticleTypeClass dust("API_DUST");
        dust.MaxEC = 8;
        ParticleSystemClass system;
        CellClass tile;
        const int length = Map.Array.Length();
        if (!length) Map.Array.Resize(1);
        auto* saved = length ? Map.Array[0] : nullptr;
        Map.Array[0] = &tile;
        tile.CellID = Cell(0, 0);
        const Coord origin(0, 0, 64);
        system.Spawn_Particle(&dust, origin);
        auto* middle = system.Spawn_Particle(&dust, origin);
        system.Spawn_Particle(&dust, origin);
        delete middle;
        Check(Particles.Count() == particles + 2 && !system.Delete_Particle(2),
            "individually retired particle leaves its system");
        auto* queued = system.Spawn_Particle(&dust, origin);
        const auto pending = ObjectsToDelete.Count();
        Check(!system.Delete_Particle(-1) && system.Delete_Particle(2) && !queued->System &&
            ObjectsToDelete.Count() == pending + 1 && !system.Delete_Particle(2),
            "indexed particle retirement detaches once before deferred deletion");
        delete queued;
        {
            ParticleSystemClass partial;
            SwizzleLoadScope scope;
            IStream* stream = nullptr;
            ULARGE_INTEGER size{};
            const bool savedList = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
                SUCCEEDED(system.Save(stream, FALSE)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_CUR, &size));
            if (savedList && size.QuadPart) --size.QuadPart;
            Check(savedList && SUCCEEDED(stream->SetSize(size)) &&
                SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
                FAILED(partial.Load(stream)) && !partial.Delete_Particle(0),
                "truncated particle list discards saved addresses before destruction");
            if (stream) stream->Release();
        }
        Map.Array[0] = saved;
        if (!length) Map.Array.Clear();
    }
    Check(Particles.Count() == particles, "particle system retires all remaining children exactly once");
    passenger.NavQueue.Add(&smoke);
    passenger.NavQueue.Add(&smoke);
    passenger.RouteQueue.Add(&smoke);
    Check(ObjectLinks::Dispatch(&smoke, false) == 1 && !passenger.NavQueue.Count() &&
        !passenger.RouteQueue.Count(), "temporary invalidation visits a shared queue target once");
    CaptureManagerClass controller(&receiver, 1, false);
    auto* control = new ControlNode;
    control->Unit = &passenger;
    control->OriginalOwner = &owner;
    controller.ControlNodes.Add(control);
    receiver.CaptureManager = &controller;
    Check(ObjectLinks::Dispatch(&passenger, true) == 1 && !controller.ControlNodes.Count(),
        "controlled unit retirement reaches only its controller");
    receiver.CaptureManager = nullptr;
    receiver.Cargo.Attach(&passenger);
    Check(ObjectLinks::Dispatch(&passenger, true) == 1 && !receiver.Cargo.How_Many(),
        "cargo alone subscribes to passenger retirement");
    receiver.Cargo.Attach(&passenger);
    receiver.WhomToRepay = receiver.AnimToTrack = &other;
    receiver.Overpowerers.Add(&other);
    receiver.ParticleSystems[7] = &smoke;
    receiver.CurrentTargets.Add(&other);
    receiver.CurrentTargets.Add(&passenger);
    receiver.CurrentTargetThreatValues.Add(11);
    receiver.CurrentTargetThreatValues.Add(22);
    ObjectLinks::Dispatch(&other, true);
    Check(!receiver.WhomToRepay && !receiver.AnimToTrack && !receiver.Overpowerers.Count() &&
        receiver.ParticleSystems[7] == &smoke && receiver.Cargo.How_Many() == 1 &&
        receiver.CurrentTargets.Count() == 1 && receiver.CurrentTargets[0] == &passenger &&
        receiver.CurrentTargetThreatValues.Count() == 1 && receiver.CurrentTargetThreatValues[0] == 22,
        "building detach preserves other link types and paired target order");
    ObjectLinks::Dispatch(&passenger, true);
    Check(!receiver.Cargo.How_Many() && !receiver.CurrentTargets.Count() &&
        !receiver.CurrentTargetThreatValues.Count(), "foot detach clears cargo and target");
    ObjectLinks::Dispatch(&smoke, true);
    Check(!receiver.ParticleSystems[7], "particle detach still clears the last slot");
}

void CheckBuildingRetirement(HouseClass& owner)
{
    struct Probe final : BuildingClass {
        unsigned& calls;
        mutable unsigned collections{}, examined{};
        Probe* retireNext{};
        Probe* addLater{};
        Probe* dropLater{};
        void Collect_Object_Links(ObjectLinks::Collector& links) const override {
            ++collections;
            examined += CurrentTargets.Count();
            BuildingClass::Collect_Object_Links(links);
        }
        Probe(BuildingTypeClass& type, HouseClass& house, unsigned& total)
            : BuildingClass(&type, &house), calls(total) {}
        ~Probe() override {
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
        void Detach(const AbstractClass* target, bool all) override {
            if (target && target->RTTI == RTTI_BUILDING) ++calls;
            if (addLater) {
                addLater->AttackedTargets.Add(const_cast<AbstractClass*>(target));
                dropLater->AttackedTargets.Clear();
                addLater = dropLater = nullptr;
            }
            if (retireNext) {
                auto* victim = retireNext;
                retireNext = nullptr;
                delete victim;
            }
            BuildingClass::Detach(target, all);
        }
    };
    BuildingTypeClass type("API_RETIRE");
    unsigned calls = 0;
    Probe unrelated(type, owner, calls);
    const auto audience = ObjectLinks::Dispatch(&unrelated, true);
    Check(!audience, "a building absent from all rosters has no house broadcast");
    for (int size : {1, 32, 64, 128}) {
        Probe actor(type, owner, calls);
        std::array<std::unique_ptr<Probe>, 128> targets;
        for (int k = 0; k < size; ++k) {
            targets[k] = std::make_unique<Probe>(type, owner, calls);
            actor.CurrentTargets.Add(targets[k].get());
            actor.CurrentTargetThreatValues.Add(k);
            actor.AttackedTargets.Add(targets[k].get());
        }
        calls = 0;
        bool ordered = true;
        for (int k = 0; k < size; ++k) {
            targets[k].reset();
            const int left = size - k - 1;
            ordered &= actor.CurrentTargets.Count() == left && actor.CurrentTargetThreatValues.Count() == left &&
                actor.AttackedTargets.Count() == left && (!left || (actor.CurrentTargets[0] == targets[k+1].get() &&
                actor.CurrentTargetThreatValues[0] == k+1 && actor.AttackedTargets[0] == targets[k+1].get()));
        }
        Check(ordered && calls == unsigned(size) && actor.collections <= 1 && actor.examined <= unsigned(size),
            "FIFO target retirement keeps paired order and never recollects the shrinking list");
    }
    {
        Probe first(type, owner, calls), dropped(type, owner, calls), added(type, owner, calls);
        first.AttackedTargets.Add(&unrelated);
        dropped.AttackedTargets.Add(&unrelated);
        first.addLater = &added;
        first.dropLater = &dropped;
        Check(ObjectLinks::Dispatch(&unrelated, true) == 2 && !added.AttackedTargets.Count() &&
            !dropped.AttackedTargets.Count() && !ObjectLinks::Dispatch(&unrelated, true),
            "one dispatch sees a later subscription added and another cleared by its first callback");
    }
    // Reproduce the three reported FIFO deletion sizes, observing every
    // receiver through the real tracker without adding production counters.
    for (int size : {32, 64, 128}) {
        std::array<std::unique_ptr<Probe>, 128> sites;
        for (int i = 0; i < size; ++i) sites[i] = std::make_unique<Probe>(type, owner, calls);
        calls = 0;
        Check(ObjectLinks::Dispatch(&unrelated, true) == audience,
            "unlinked buildings do not enlarge the retirement audience");
        const auto first = unrelated.collections;
        for (int i = 0; i < size; ++i) sites[i].reset();
        Check(unrelated.collections == first, "unchanged receiver never rescanned on retirement");
        Check(!calls, "unrelated buildings skip full Detach during FIFO retirement");
    }
    Probe receiver(type, owner, calls);
    {
        Probe target(type, owner, calls);
        receiver.ArchivedTarget = &target;
    }
    Check(calls == 1 && !receiver.ArchivedTarget, "a single archived link still receives building retirement");
    {
        Probe target(type, owner, calls);
        receiver.RadioLinks[0] = &target;
    }
    Check(calls == 2 && !receiver.RadioLinks[0], "single dock releases retired building");
    {
        Probe target(type, owner, calls);
        receiver.SetLinkCount(2);
        receiver.RadioLinks[1] = &target;
        receiver.AttackedTargets.Add(&target);
    }
    Check(calls == 3 && !receiver.RadioLinks[1] && !receiver.AttackedTargets.Count(),
        "multiple docks and target lists preserve full invalidation");
    Probe next(type, owner, calls);
    receiver.ArchivedTarget = &unrelated;
    receiver.AttackedTargets.Add(&unrelated);
    ObjectLinks::Dispatch(&next, true); // publish before replacing both links
    receiver.ArchivedTarget = &next;
    receiver.AttackedTargets.Clear();
    Check(ObjectLinks::Dispatch(&unrelated, true) == audience && receiver.ArchivedTarget == &next,
        "retarget and list clear retire old subscriptions");
    receiver.retireNext = new Probe(type, owner, calls);
    receiver.retireNext->ArchivedTarget = &next;
    Check(ObjectLinks::Dispatch(&next, true) == audience + 1 && !receiver.ArchivedTarget &&
        !receiver.retireNext, "nested retirement removes the next receiver before dispatch resumes");
    Check(ObjectLinks::Dispatch(&next, true) == audience, "retirement leaves no stale subscription");
}

void CheckHouseRetirement()
{
    struct HouseProbe final : HouseClass {
        using HouseClass::HouseClass;
        int calls = 0;
        void Detach(const AbstractClass* target, bool all) override {
            if (target->RTTI == RTTI_BUILDING) ++calls;
            HouseClass::Detach(target, all);
        }
    };
    struct Site final : BuildingClass {
        using BuildingClass::BuildingClass;
        ~Site() override {
            if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
        }
    };
    HouseTypeClass country("API_PLANTS");
    HouseProbe owner(&country), old(&country), other(&country);
    BuildingTypeClass type("API_BONUS"), zero("API_ZERO"), plain("API_PLAIN");
    type.FactoryPlant = zero.FactoryPlant = true;
    type.UnitsCostBonus = 0.5f;
    type.InfantryCostBonus = 0.75f;
    type.AircraftCostBonus = 0.25f;
    type.BuildingsCostBonus = 1.5f;
    type.DefensesCostBonus = 2.0f;
    zero.UnitsCostBonus = 0.0f;
    Site survivor(&type, &owner), moved(&zero, &owner), ordinary(&plain, &owner);
    owner.Buildings.Add(&survivor);
    owner.FactoryPlants.Add(&survivor);
    owner.Buildings.Add(&moved);
    owner.FactoryPlants.Add(&moved);
    owner.CalculateCostMultipliers();
    old.FactoryPlants.Add(&moved);
    old.SecretLabs.Add(&moved);
    old.CalculateCostMultipliers();
    other.CostUnitsMult = 7.0f; // Detect any unconditional refresh, including on unrelated houses.
    Check(!ObjectLinks::Dispatch(&moved, false) && owner.CostUnitsMult == 0 && old.CostUnitsMult == 0,
        "temporary disappearance retains both current and historical memberships");
    old.ToCapture = &moved;
    Check(ObjectLinks::Dispatch(&moved, false) == 1 && !old.ToCapture && old.FactoryPlants.Count() == 1,
        "temporary capture reference clears independently of removal-only rosters");
    Check(ObjectLinks::Dispatch(&moved, true) == 2 && owner.calls == 1 && old.calls == 2 && !other.calls &&
        owner.Buildings.Count() == 1 && owner.Buildings[0] == &survivor && owner.FactoryPlants.Count() == 1 &&
        !old.FactoryPlants.Count() && !old.SecretLabs.Count() && old.CostUnitsMult == 1.0f &&
        owner.CostUnitsMult == 0.5f && owner.CostInfantryMult == 0.75f && owner.CostAircraftMult == 0.25f &&
        owner.CostBuildingsMult == 1.5f && owner.CostDefensesMult == 2.0f && other.CostUnitsMult == 7.0f &&
        !ObjectLinks::Dispatch(&moved, true), "retirement refreshes only actual holders, including a zero multiplier");
    owner.CostUnitsMult = 3.0f;
    owner.Buildings.Add(&ordinary);
    owner.Grinders.Add(&ordinary);
    owner.ConYards.Add(&ordinary);
    owner.UnitRepairStations.Add(&ordinary);
    owner.Absorbers.Add(&ordinary);
    owner.Bunkers.Add(&ordinary);
    owner.Occupiables.Add(&ordinary);
    owner.CloningVats.Add(&ordinary);
    owner.PsychicDetectionBuildings.Add(&ordinary);
    owner.PsychicDetectionBuildings.Add(&ordinary);
    owner.Grinders.Add(&ordinary);
    Check(owner.Grinders.Delete(&ordinary) && owner.Grinders.Count() == 1 &&
        !ObjectLinks::Dispatch(&ordinary, false), "one duplicate deletion retains the surviving roster entry");
    Check(ObjectLinks::Dispatch(&ordinary, true) == 1 && owner.CostUnitsMult == 3.0f &&
        !owner.Grinders.Count() && !owner.ConYards.Count() && !owner.UnitRepairStations.Count() &&
        !owner.Absorbers.Count() && !owner.Bunkers.Count() && !owner.Occupiables.Count() &&
        !owner.CloningVats.Count() && !owner.PsychicDetectionBuildings.Count() && owner.Buildings.Count() == 1 &&
        !ObjectLinks::Dispatch(&ordinary, true), "ordinary removal clears all matching rosters and skips plant recalculation");
    Check(ObjectLinks::Dispatch(&survivor, true) == 1 && !owner.FactoryPlants.Count() &&
        !owner.Buildings.Count() && owner.CostUnitsMult == 1.0f, "last plant removal restores unit costs");
    // Keep a real bonus active during the whole demolition sequence.
    owner.FactoryPlants.Add(&survivor);
    owner.CalculateCostMultipliers();
    std::array<std::unique_ptr<Site>, 32> sites;
    bool balanced = true;
#ifdef YR_COMMON_SYNC_PERF
    constexpr int rounds = 64;
    using Clock = std::chrono::steady_clock;
    Clock::duration create{}, remove{};
    for (int sample = -1; sample < rounds; ++sample) {
        const auto start = Clock::now();
#endif
        owner.calls = old.calls = other.calls = 0;
        for (auto& site : sites) {
            site = std::make_unique<Site>(&plain, &owner);
            owner.Buildings.Add(site.get());
        }
#ifdef YR_COMMON_SYNC_PERF
        const auto built = Clock::now();
#endif
        for (auto& site : sites) site.reset();
        balanced &= owner.calls == 32 && !old.calls && !other.calls && !owner.Buildings.Count() &&
            owner.FactoryPlants.Count() == 1 && owner.CostUnitsMult == 0.5f && other.CostUnitsMult == 7.0f;
#ifdef YR_COMMON_SYNC_PERF
        if (sample >= 0) { create += built - start; remove += Clock::now() - built; }
    }
    auto ns = [](auto d) { return std::chrono::duration_cast<std::chrono::nanoseconds>(d).count(); };
    std::printf("ROSTER_PERF mode=%d sites=32 samples=%d last_callbacks=%d unrelated=%d "
        "create_ns=%lld remove_ns=%lld total_ns=%lld bonus=%.2f\n", YR_COMMON_SYNC_PERF, rounds,
        owner.calls, old.calls + other.calls, ns(create), ns(remove), ns(create + remove), owner.CostUnitsMult);
#endif
    Check(balanced, "successive demolition visits one roster owner per site");
    Check(ObjectLinks::Dispatch(&survivor, true) == 1 && owner.CostUnitsMult == 1.0f,
        "a plant-only roster still receives removal after consecutive unrelated edits");
}

void Run(HouseClass& owner)
{
    count = 0;
    valid = true;
    YR::Common::Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    Check(!ObserveObjects(1, Record), "object registrations closed during initialization");
    start.Commit();
    CheckDetach(owner);
    CheckPassengerOrder(owner);
    CheckTargetLists(owner);
    CheckBuildingRetirement(owner);
    CheckHouseRetirement();
    Check(ObserveObjects(1, Record) && !ObserveObjects(1, Record), "one object observer per priority");

    // The normal empty constructors register a techno without creating
    // a locomotor. None of these test objects needs a map or an asset.
    { UnitClass unit; }
    { InfantryClass infantry; }
    { AircraftClass aircraft; }
    Check(count == 6 && events[0].subject.kind == RTTI_UNIT &&
        events[2].subject.kind == RTTI_INFANTRY && events[4].subject.kind == RTTI_AIRCRAFT,
        "vehicle, infantry and aircraft registration pairs");
    // This fixture has no airport rules. Keep the real construction and
    // factory cancellation paths, without consulting PadAircraft[0].
    struct Order final : BuildingTypeClass {
        Order() : BuildingTypeClass("API_LIFE") {}
        int Cost_Of(HouseClass*) const override { return 100; }
    } type;
    FactoryClass factory;
    struct Refused final : BuildingTypeClass {
        Refused() : BuildingTypeClass("API_FAIL") {}
        ObjectClass* Create_One_Of(HouseClass*) const override { return nullptr; }
    } refused;
    Check(!factory.Set(refused, owner, false) && count == 6 && !factory.Abandon(),
        "failed production creates no lifecycle pair");
    Check(factory.Set(type, owner, false) && count == 7 &&
        CurrentProduct(factory, type) && !CurrentProduct(factory, refused) &&
        events[6].subject.kind == RTTI_BUILDING && events[6].ownerId == owner.Fetch_ID() &&
        events[6].type.id == type.Fetch_Heap_ID() && events[6].type.category == RTTI_BUILDINGTYPE,
        "factory product is registered before placement");
    Check(factory.Abandon() && !factory.Abandon() && !CurrentProduct(factory, type) && count == 8 &&
        events[7].reason == RemovalReason::FactoryAbandoned && events[7].ownerId == events[6].ownerId &&
        events[7].type.id == events[6].type.id, "factory cancellation emits one removal snapshot");
    // Four distinct ordered pairs, checked only in this fixed regression trace.
    for (unsigned i = 0; i < 8; i += 2) {
        valid &= events[i].event == ObjectEvent::Created && events[i + 1].event == ObjectEvent::Removed &&
            events[i].subject.id == events[i + 1].subject.id &&
            events[i].subject.kind == events[i + 1].subject.kind &&
            events[i].reason == RemovalReason::None &&
            (i == 6 || events[i + 1].reason == RemovalReason::Unspecified);
    }
    Check(valid, "creation resolves and permanent removal invalidates before dispatch");
    YR::Common::Engine::Transition load(Phase::Loading);
    load.Begin(GAME_NORMAL);
    { UnitClass loading; }
    load.Commit();
    { UnitClass restored; }
    Check(count == 8 && !StopObservingObjects(1, Record) && ObserveObjects(1, Record),
        "no restore replay or stale subscription");
    {
        CheckReuse();
        CheckTransfers();
        HouseTypeClass sellerType("API_SELL");
        HouseClass seller(&sellerType);
        CheckWorld<UnitClass>(seller);
        CheckWorld<InfantryClass>(seller);
        CheckWorld<AircraftClass>(seller);
        count = 0;
        UnitClass last;
        YR::Common::Engine::ClearingScope clear;
        UnitClass ignored;
    }
    Check(count == 1 && !StopObservingObjects(1, Record), "clear suppresses per-object teardown");
}
}
