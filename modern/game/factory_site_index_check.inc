// SPDX-License-Identifier: GPL-3.0-or-later
// The harness includes production_admission.h at global scope.
static void CheckFactorySiteIndex(HouseClass& owner)
{
    const auto before = std::array{Buildings.Count(), BuildingTypes.Count(),
        AircraftTypes.Count(), Houses.Count(), owner.Buildings.Count()};
    {
        HouseClass rival(owner.Class);
        BuildingTypeClass pad("E10INDEXPAD"), firstType("E10INDEXFIRST"), laterType("E10INDEXLATER");
        AircraftTypeClass plane("E10INDEXPLANE");
        pad.MaxStrength = firstType.MaxStrength = laterType.MaxStrength = 100;
        pad.ToBuild = RTTI_NONE;
        pad.NumberOfDocks = 1;
        firstType.ToBuild = laterType.ToBuild = RTTI_UNITTYPE;
        firstType.Naval = laterType.Naval = false;
        firstType.NumberOfDocks = laterType.NumberOfDocks = 0;
        plane.IsAirportBound = true;
        plane.Dock.Add(&pad);

        struct Site final : BuildingClass {
            Site(BuildingTypeClass& type, HouseClass& house) : BuildingClass(&type, &house)
            {
                IsActive = true;
                IsInLimbo = false;
                Strength = 100;
                CurrentMission = MISSION_GUARD;
                MissionQueue = MISSION_NONE;
                // These fixtures have no map footprint. The owner list is the
                // authoritative restored source used by BuildingIndex::Rebuild.
                house.Buildings.Add(this);
                BuildingIndex::Synchronize(this);
            }
            ~Site() override
            {
                BuildingIndex::Remove(this);
                House->Buildings.Delete(this);
                IsInLimbo = true;
                IsDown = false;
            }
            void Transfer(HouseClass& destination)
            {
                House->Buildings.Delete(this);
                const bool counted = CountedAsOwned;
                if (counted) House->Tracking_Remove(this);
                House = &destination;
                if (counted) House->Tracking_Add(this, false);
                House->Buildings.Add(this);
                BuildingIndex::Synchronize(this);
            }
        } north(pad, owner), south(pad, owner), first(firstType, rival), later(laterType, rival);

        const auto canDock = [&](const HouseClass& house, int reserved) {
            ProductionAdmission::Docks docks;
            BuildingIndex::AvailableDocks(house, docks);
            docks.Reserve(plane, reserved);
            return docks.Accept(plane);
        };
        Check(canDock(owner, 1) && !canDock(owner, 2),
            "E10 two non-factory docks contribute separate capacities");
        BuildingIndex::Synchronize(&north);
        BuildingIndex::Synchronize(&south);
        Check(canDock(owner, 1) && !canDock(owner, 2),
            "E10 repeated dock registration does not duplicate capacity");
        BuildingIndex::Remove(&south);
        BuildingIndex::Remove(&south);
        Check(canDock(owner, 0) && !canDock(owner, 1),
            "E10 removing the later pure dock retains the earlier dock");
        BuildingIndex::Synchronize(&south);
        north.IsInLimbo = true;
        BuildingIndex::Synchronize(&north);
        Check(canDock(owner, 0) && !canDock(owner, 1),
            "E10 limbo removes only that dock's capacity");
        north.IsInLimbo = false;
        BuildingIndex::Synchronize(&north);
        south.Transfer(rival);
        Check(canDock(owner, 0) && !canDock(owner, 1) &&
            canDock(rival, 0) && !canDock(rival, 1),
            "E10 dock capture moves one capacity between owners");
        south.Transfer(owner);
        Check(canDock(owner, 1) && !canDock(rival, 0),
            "E10 returning a dock removes the destination owner's stale link");

        const auto initial = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0);
        const auto second = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, initial.Token);
        Check(initial.Building == &first && second.Building == &later && initial.Token && second.Token > initial.Token,
            "E10 factory candidates retain physical registration order");
        firstType.NumberOfDocks = 1;
        BuildingIndex::Synchronize(&first);
        const auto withDock = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0);
        Check(withDock.Building == &first && withDock.Token == initial.Token &&
            BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, withDock.Token).Building == &later,
            "E10 adding a role keeps the factory's candidate position");
        firstType.NumberOfDocks = 0;
        BuildingIndex::Synchronize(&first);
        const auto withoutDock = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0);
        Check(withoutDock.Building == &first && withoutDock.Token == initial.Token,
            "E10 removing a role keeps the factory's candidate position");

        const auto oldLaneEnd = BuildingIndex::LastToken();
        firstType.ToBuild = RTTI_INFANTRYTYPE;
        BuildingIndex::Synchronize(&first);
        const auto newLane = BuildingIndex::NextFactory(&rival, RTTI_INFANTRYTYPE, false, 0);
        Check(newLane.Building == &first && newLane.Token > oldLaneEnd &&
            BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0).Building == &later,
            "E10 entering another factory lane receives a fresh bounded candidate token");
        firstType.ToBuild = RTTI_UNITTYPE;
        BuildingIndex::Synchronize(&first);

        first.Transfer(owner);
        Check(BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0).Building == &later,
            "E10 capture removes the factory from the old owner's candidates");
        first.Transfer(rival);
        const auto afterCapture = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, second.Token);
        Check(BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0).Building == &later &&
            afterCapture.Building == &first && afterCapture.Token > second.Token,
            "E10 a captured factory registers after the destination owner's existing factories");
        BuildingIndex::Remove(&later);
        rival.Buildings.Delete(&later);
        rival.Buildings.Add(&later);
        BuildingIndex::Synchronize(&later);
        Check(BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0).Building == &first,
            "E10 actual removal and registration establish a new candidate order");

        BuildingIndex::Rebuild();
        const auto restored = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0);
        const auto restoredSecond = BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, restored.Token);
        Check(restored.Building == &first && restoredSecond.Building == &later &&
            !BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, restoredSecond.Token),
            "E10 restored factory order comes from the owner's building list");
        Check(canDock(owner, 1) && !canDock(owner, 2) && !canDock(rival, 0),
            "E10 restore rebuilds each pure dock once under its current owner");
        YR::Common::Engine::WorldDisposal::ClearIndices();
        Check(!canDock(owner, 0) && !BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0),
            "E10 failed restore cleanup retires dock and factory references");
        ProductionIndex::Rebuild();
        BuildingIndex::Rebuild();
        BuildingIndex::Rebuild();
        Check(canDock(owner, 1) && !canDock(owner, 2) &&
            BuildingIndex::NextFactory(&rival, RTTI_UNITTYPE, false, 0).Building == &first,
            "E10 repeated restore does not duplicate docks or reorder factories");
    }
    Check(before == std::array{Buildings.Count(), BuildingTypes.Count(),
        AircraftTypes.Count(), Houses.Count(), owner.Buildings.Count()},
        "E10 site index fixtures release their native registrations");
}


// The source cursor is the one used by HouseClass::AI. A native production
// eligibility check, Map.Add and the module callbacks still run at each slot.
static void CheckBuildableSlots(HouseClass& seed)
{
    using Cursor = YR::ECS::BuildableSlots::Cursor;
    HouseClass player(seed.Class), other(seed.Class);
    BuildingTypeClass wall("E10WALL"), yard("E10YARD"), pad("E10AIR"), war("E10WAR"), barracks("E10BARR");
    wall.ToBuild = RTTI_NONE;
    yard.ToBuild = RTTI_BUILDINGTYPE;
    pad.ToBuild = RTTI_AIRCRAFTTYPE;
    war.ToBuild = RTTI_UNITTYPE;
    barracks.ToBuild = RTTI_INFANTRYTYPE;
    BuildingClass plain(&wall, &player), west(&pad, &player), east(&pad, &player), base(&yard, &player);
    BuildingClass hangar(&war, &player), training(&barracks, &player), rival(&war, &other);
    auto& list = player.Buildings;
    const auto matches = [](HouseClass& house, std::initializer_list<int> positions) {
        Cursor cursor{house.Buildings.Count()};
        for (int i : positions)
            if (BuildingIndex::NextBuildableSlot(house, cursor) != i) return false;
        return BuildingIndex::NextBuildableSlot(house, cursor) < 0;
    };
    list.Add(&plain);
    list.Add(&west);
    list.Add(&base);
    list.Add(nullptr);
    list.Add(&east);
    list.Add(&hangar);
    list.Add(&training);
    Check(matches(player, {1,2,4,5,6}) && matches(player, {1,2,4,5,6}),
        "E10 sidebar keeps the two airports interleaved with all other factory classes");
    // Neither availability nor lane ownership is a cached decision.
    west.IsOn = false;
    east.EMPLockRemaining = 30;
    training.MissionQueue = MISSION_DECONSTRUCTION;
    war.Naval = true;
    Check(matches(player, {1,2,4,5,6}), "E10 live power, EMP, sale and naval flags never reorder source slots");
    Cursor callbacks{list.Count()};
    const bool first = BuildingIndex::NextBuildableSlot(player, callbacks) == 1;
    list.Delete(&plain);
    const bool afterRemoval = BuildingIndex::NextBuildableSlot(player, callbacks) == 3;
    list.Add(&plain);
    list.Add(&base);
    Check(first && afterRemoval && BuildingIndex::NextBuildableSlot(player, callbacks) == 4 &&
        BuildingIndex::NextBuildableSlot(player, callbacks) == 5 &&
        BuildingIndex::NextBuildableSlot(player, callbacks) == -1,
        "E10 callback removals resume at the next numeric position under the original size limit");
    Check(matches(player, {0,1,3,4,5,7}), "E10 next refresh sees newly appended producers");
    Check(list.RemoveAll(&base) == 2 && matches(player, {0,2,3,4}),
        "E10 compacting duplicate sources preserves unrelated factory order");
    Check(list.RemoveAll(&west) == 1 && matches(player, {1,2,3}),
        "E10 removing a single supplier shifts only subsequent slots");
    list.Add_Head(&base);
    list.Replace(1, &west);
    list.Replace(2, &plain);
    Check(matches(player, {0,1,3,4}), "E10 roster head insertion and replacement update the exact suffix");
    list.Set_Active(3);
    list.Add(&training);
    Check(matches(player, {0,1,3}), "E10 truncation and reuse cannot revive a stale producer");
    other.Buildings.Add(&rival);
    Check(matches(other, {0}) && matches(player, {0,1,3}),
        "E10 switching the viewed house never borrows another house's positions");
    CCINIClass change;
    change.Put_RTTIType(wall.Name(), "Factory", RTTI_UNITTYPE);
    Check(wall.Read_INI(change) && matches(player, {0,1,2,3}),
        "E10 changing Factory through layered rules refreshes an existing non-producer");
    list.Clear();
    list.Add(nullptr);
    list.Add(&base);
    Check(matches(player, {1}), "E10 cleared building storage has no old cameo positions");
    list.Clear();
    other.Buildings.Clear();

    YR::ECS::BuildableSlots projection;
    int probes = 0;
    const auto count = [&](int length) {
        Cursor cursor{length};
        int found = 0;
        const auto classify = [&](int pos) { ++probes; return pos == 1 || pos == 511 || pos == 1024; };
        while (projection.Next(player, length, cursor, classify) >= 0) ++found;
        return found;
    };
    Check(count(1024) == 2 && probes == 1024 && count(1024) == 2 && probes == 1024 &&
        count(1025) == 3 && probes == 1025,
        "E10 a warm 1024-slot sidebar refresh reclassifies no old positions and one append costs one probe");
    projection.Edit(&player, 2, true);
    Check(count(1024) == 3 && probes == 1025,
        "E10 a single stable deletion needs no new building classification");
}
