// SPDX-License-Identifier: GPL-3.0-or-later
// Sensor projections retain positions only. The live receiver checks still
// belong to HouseClass, including extension satellite decisions.
static void CheckRadarSources(HouseClass& seed)
{
    using Cursor = YR::ECS::BuildableSlots::Cursor;
    HouseClass owner(seed.Class), other(seed.Class);
    BuildingTypeClass plainType("E12SENSORPLAIN"), radarType("E12SENSORRADAR"),
        satelliteType("E12SENSORSAT"), hostType("E12SENSORHOST");
    for (auto* type : {&plainType, &radarType, &satelliteType, &hostType}) {
        type->IsRadar = type->SpySat = false;
        type->Upgrades = 0;
        type->MaxStrength = 100;
    }
    radarType.IsRadar = true;
    satelliteType.SpySat = true;
    hostType.Upgrades = 1;
    BuildingClass plain(&plainType, &owner), radar(&radarType, &owner),
        satellite(&satelliteType, &owner), host(&hostType, &owner), rival(&radarType, &other);
    auto& list = owner.Buildings;
    const auto matches = [](HouseClass& house, std::initializer_list<int> positions) {
        Cursor cursor{house.Buildings.Count()};
        for (int expected : positions)
            if (BuildingIndex::NextRadarSlot(house, cursor) != expected) return false;
        return BuildingIndex::NextRadarSlot(house, cursor) < 0;
    };
    list.Add(&plain);
    list.Add(&radar);
    list.Add(nullptr);
    list.Add(&satellite);
    list.Add(&host);
    Check(matches(owner, {1,3,4}) && matches(owner, {1,3,4}),
        "E12 sensor refresh reuses ordered receivers and potential satellite hosts");
    radar.IsOn = false;
    satellite.EMPLockRemaining = 9;
    satellite.MissionQueue = MISSION_DECONSTRUCTION;
    Check(matches(owner, {1,3,4}),
        "E12 sensor candidates retain offline EMP and sale states for live receiver checks");
    host.UpgradeLevel = 1;
    host.Upgrades[0] = &satelliteType;
    BuildingIndex::Synchronize(&host);
    Check(matches(owner, {1,3,4}),
        "E12 installing a satellite upgrade keeps its potential host in the projection");
    host.Upgrades[0] = nullptr;
    host.UpgradeLevel = 0;
    BuildingIndex::Synchronize(&host);
    Check(matches(owner, {1,3,4}),
        "E12 removing the last satellite upgrade retains the potential host for live checks");

    Cursor rebinding{list.Count()};
    const bool started = BuildingIndex::NextRadarSlot(owner, rebinding) == 1;
    plainType.IsRadar = true;
    BuildingIndex::InvalidateRadarSlots();
    Check(started && BuildingIndex::NextRadarSlot(owner, rebinding) == 3 &&
        BuildingIndex::NextRadarSlot(owner, rebinding) == 4 && matches(owner, {0,1,3,4}),
        "E12 rebind during a receiver pass preserves numeric progress and refreshes new queries");
    plainType.IsRadar = false;
    BuildingIndex::InvalidateRadarSlots();

    Cursor callbacks{list.Count()};
    const bool first = BuildingIndex::NextRadarSlot(owner, callbacks) == 1;
    list.Delete_Index(0);
    list.Add(&satellite);
    Check(first && BuildingIndex::NextRadarSlot(owner, callbacks) == 2 &&
        BuildingIndex::NextRadarSlot(owner, callbacks) == 3 &&
        BuildingIndex::NextRadarSlot(owner, callbacks) == 4 &&
        BuildingIndex::NextRadarSlot(owner, callbacks) == -1,
        "E12 sensor callbacks resume at the next numeric slot within the original bound");
    list.Add_Head(&plain);
    list.Replace(2, &radar);
    Check(matches(owner, {1,2,3,4,5}),
        "E12 sensor head insertion and replacement invalidate the changed suffix");
    Check(list.RemoveAll(&satellite) == 2 && matches(owner, {1,2,3}),
        "E12 sensor duplicate compaction removes all old receiver positions");
    other.Buildings.Add(&rival);
    Check(matches(other, {0}) && matches(owner, {1,2,3}) && matches(other, {0}),
        "E12 sensor projections keep different houses independent");
    BuildingIndex::Rebuild();
    BuildingIndex::Rebuild();
    Check(matches(owner, {1,2,3}) && matches(other, {0}),
        "E12 repeated index restore rebuilds sensor positions from native house lists");
    BuildingIndex::Forget(&owner);
    Check(matches(owner, {1,2,3}),
        "E12 a forgotten sensor projection lazily reconstructs the authoritative roster");
    plainType.IsRadar = true;
    BuildingIndex::InvalidateRadarSlots();
    Check(matches(owner, {0,1,2,3}),
        "E12 changed radar rules invalidate existing ordinary building positions");
    plainType.IsRadar = false;
    plainType.SpySat = true;
    BuildingIndex::InvalidateRadarSlots();
    Check(matches(owner, {0,1,2,3}),
        "E12 changed satellite rules rebuild the same house projection");
    plainType.SpySat = false;
    BuildingIndex::InvalidateRadarSlots();
    list.Clear();
    list.Add(nullptr);
    list.Add(&satellite);
    Check(matches(owner, {1}), "E12 clearing a sensor roster cannot retain old positions");
    list.Clear();
    other.Buildings.Clear();
    host.Upgrades[0] = nullptr;
    host.UpgradeLevel = 0;

    // Conversion keeps the same building and the same House::Buildings slot.
    // Warm both cursors before changing the role, without using list edits.
    list.Add(&radar);
    list.Add(&plain);
    list.Add(&satellite);
    plain.Strength = plainType.MaxStrength;
    plain.IsInLimbo = false;
    plain.CurrentMission = MISSION_GUARD;
    plain.MissionQueue = MISSION_NONE;
    owner.Tracking_Active_Add(&plain, false);
    Cursor converting{list.Count()};
    const bool warm = matches(owner, {0,2}) && BuildingIndex::NextRadarSlot(owner, converting) == 0;
    Check(warm && Convert_Actor_Type(plain, radarType) && plain.Class == &radarType &&
        list.Count() == 3 && list[1] == &plain && BuildingIndex::NextRadarSlot(owner, converting) == 1 &&
        matches(owner, {0,1,2}), "E12 in-place conversion adds a receiver to the warm owner roster");
    Check(Convert_Actor_Type(plain, satelliteType) && plain.Class == &satelliteType &&
        matches(owner, {0,1,2}), "E12 radar to satellite conversion keeps a live receiver");
    Check(Convert_Actor_Type(plain, plainType) && plain.Class == &plainType &&
        matches(owner, {0,2}), "E12 converting back removes the receiver without a list edit");
    owner.Tracking_Active_Remove(&plain, false);
    plain.IsInLimbo = true;
    list.Clear();

    bool on = false;
    owner.MapRadarMode = 1;
    owner.RadarBlackoutTimer = 4;
    Check(owner.Radar_Override(on) && !on,
        "E12 free radar override respects a live blackout");
    owner.MapRadarMode = 2;
    Check(owner.Radar_Override(on) && on,
        "E12 forced radar override takes priority over a live blackout");
    owner.MapRadarMode = 3;
    Check(owner.Radar_Override(on) && !on,
        "E12 forced radar shutdown takes priority over physical receiver state");
    owner.MapRadarMode = 0;
    owner.RadarBlackoutTimer = 0;
    Check(!owner.Radar_Override(on), "E12 clearing control restores normal sensor selection");

    // Always report temporal removal so these real satellite consumer calls
    // cannot reveal or reshroud the map, even when an assertion fails.
    struct Receiver final : BuildingClass {
        mutable int reads{};
        mutable bool eraseHead{};
        Receiver(BuildingTypeClass& type, HouseClass& house) : BuildingClass(&type, &house) {
            IsInLimbo = false;
            IsDown = IsOn = true;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
        }
        ~Receiver() override { IsInLimbo = true; IsDown = false; }
        bool IsBeingWarpedOut() const override {
            ++reads;
            if (eraseHead) { eraseHead = false; House->Buildings.Delete_Index(0); }
            return true;
        }
    } west(satelliteType, owner), east(satelliteType, owner), potential(hostType, owner);
    list.Add(&plain);
    list.Add(&west);
    list.Add(&east);
    list.Add(&potential);
    owner.SpySatActive = false;
    owner.Recalc_Spy_Satellite();
    Check(west.reads == 1 && east.reads == 1 && !potential.reads && !owner.SpySatActive,
        "E12 satellite consumer checks each current source without touching map visibility");
    west.IsOn = false;
    east.EMPLockRemaining = 3;
    owner.Recalc_Spy_Satellite();
    Check(west.reads == 1 && east.reads == 1,
        "E12 warm satellite positions reread current power and EMP before temporal state");
    west.IsOn = true;
    east.EMPLockRemaining = 0;
    west.IsDown = false;
    east.IsInLimbo = true;
    owner.Recalc_Spy_Satellite();
    Check(west.reads == 1 && east.reads == 1,
        "E12 warm satellite positions reread current placement and limbo state");
    west.IsDown = true;
    east.IsInLimbo = false;
    west.eraseHead = true;
    owner.Recalc_Spy_Satellite();
    Check(west.reads == 2 && east.reads == 1 && list.Count() == 3 && !potential.reads,
        "E12 satellite callback removal preserves native numeric-position continuation");
    owner.Recalc_Spy_Satellite();
    Check(west.reads == 3 && east.reads == 2,
        "E12 the following satellite refresh sees both shifted receivers");
    list.Clear();
}
