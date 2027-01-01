// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#ifdef YR_COMMON_SYNC_PERF
// Compare the manual path (including cold classification and invalidation)
// with the uncached execution check over identical moving cells.
static void BenchmarkCursor(SuperClass &sw)
{
    using Clock = std::chrono::steady_clock;
    using namespace CommonSyncChecks;
    auto ns = [](auto delta) { return std::chrono::duration_cast<std::chrono::nanoseconds>(delta).count(); };
    constexpr int requests = 1024;
    auto &cfg = sw.Class->SW;
    VehicleOrder idle("SWIDLE");
    AircraftOrder plane("SWAIR");
    idle.DesignatorRange = 0;
    plane.DesignatorRange = 2;
    for (int count : {32, 512}) {
        Product air(plane, *sw.House, RTTI_AIRCRAFT);
        air.Position = Coord(Cell(8,8));
        air.Position.Z = 3 * CELL_LEPTON;
        air.IsActive = true;
        air.IsInLimbo = false;
        air.Strength = 100;
        std::vector<std::unique_ptr<Product>> units;
        for (int i = 0; i < count; ++i) {
            auto &unit = *units.emplace_back(std::make_unique<Product>(idle, *sw.House, RTTI_UNIT));
            unit.Position = Coord(Cell(3,3));
            unit.IsActive = true;
            unit.IsInLimbo = false;
            unit.Strength = 100;
        }
        for (int probes : {1, 16}) for (int mode = 0; mode < 5; ++mode) {
            const int passes = requests / probes;
            const bool hit = mode == 1 || mode == 3;
            cfg.AnyDesignator = mode >= 3;
            cfg.Designators.Words.Clear();
            if (mode == 1 || mode == 2) {
                CCINIClass ini;
                ini.Put_String(sw.Class->Name(), "SW.Designators", plane.Name());
                cfg.Designators.Read(ini, sw.Class->Name(), "SW.Designators", true);
            }
            int indexed = 0, direct = 0;
            const auto cell = [&](int n) { return hit ? Cell(8 + (n & 1),8) : Cell(13 + (n & 1),12); };
            allocations = requested = 0;
            const auto begin = Clock::now();
            AresSW::ResetHover();
            for (int i = 0; i < passes; ++i) {
                YR::Common::Engine::InputScope input;
                for (int n = 0; n < probes; ++n) indexed += AresSW::PreviewTarget(sw, cell(i * probes + n));
            }
            AresSW::ResetHover();
            const auto end = Clock::now();
            const auto calls = allocations, bytes = requested;
            for (int i = 0; i < passes; ++i)
                for (int n = 0; n < probes; ++n) direct += AresSW::Valid(sw, cell(i * probes + n), false);
            const auto plain = ns(Clock::now() - end);
            Check(indexed == direct && indexed == (mode == 0 || hit ? requests : 0),
                "cursor benchmark agrees with fresh launch checks");
            std::printf("CURSOR_PERF mode=%d other_units=%d passes=%d probes=%d hits=%d "
                "preview_ns=%lld direct_ns=%lld cpp_new_calls=%lld cpp_requested_bytes=%lld\n",
                mode, count, passes, probes, indexed, ns(end - begin), plain,
                YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(calls) : -1LL,
                YR_COMMON_SYNC_PERF == 2 ? static_cast<long long>(bytes) : -1LL);
        }
        cfg.AnyDesignator = false;
        cfg.Designators.Words.Clear();
        for (auto &unit : units) unit->IsInLimbo = true;
        air.IsInLimbo = true;
    }
}
#endif

static void SWProviderIndexChecks()
{
    SuperWeaponTypeClass first("SWIDX_FIRST"), second("SWIDX_SECOND"), extra("SWIDX_EXTRA"),
        installed("SWIDX_INSTALLED"), firestorm("SWIDX_FIRESTORM"), automatic("SWIDX_AUTOMATIC");
    firestorm.Type=SUPER_FIRESTORM;
    automatic.SW.Always=true;
    BuildingTypeClass source("SWIDX_SOURCE"), upgrade("SWIDX_UPGRADE"), duplicate("SWIDX_DUPLICATE");
    source.SuperWeapon=static_cast<SuperWeaponType>(first.HeapID);
    source.SuperWeapon2=static_cast<SuperWeaponType>(second.HeapID);
    source.ExtraSupers.Add(extra.HeapID);
    source.IsPowered=true;
    source.DontScore=true; // Give the generic role index an independent record to retire below.
    source.Drain=10;
    source.MaxStrength=duplicate.MaxStrength=100;
    upgrade.SuperWeapon=static_cast<SuperWeaponType>(installed.HeapID);
    upgrade.SuperWeapon2=static_cast<SuperWeaponType>(firestorm.HeapID);
    upgrade.ExtraSupers.Add(extra.HeapID);
    duplicate.SuperWeapon=static_cast<SuperWeaponType>(first.HeapID);
    duplicate.ExtraSupers.Add(firestorm.HeapID);
    HouseTypeClass country("SWIDX_COUNTRY");
    HouseClass owner(&country), captor(&country);
    owner.IsDefeated=captor.IsDefeated=false;
    owner.Power=captor.Power=100;
    owner.Drain=captor.Drain=0;
    BuildingClass site(&source,&owner), mirror(&duplicate,&owner);
    const auto prepare=[](BuildingClass& building) {
        building.IsInLimbo=false;
        building.IsActive=building.IsDown=building.IsOn=building.IsPoweredOn=true;
        building.Strength=100;
        building.CurrentMission=MISSION_GUARD;
        building.MissionQueue=MISSION_NONE;
    };
    prepare(site);
    site.Upgrades[2]=&upgrade;
    site.UpgradeLevel=0; // Native provider folding reads all three installed pointers.
    owner.Buildings.Add(&site);
    BuildingIndex::SuperMembership(owner,site,true);
    const auto fold=[](HouseClass const& house) {
        std::vector<unsigned char> states(house.SuperWeapon.Count());
        BuildingIndex::SuperProviders(house,states.data(),int(states.size()));
        return states;
    };
    const auto allPhysical=[&](const std::vector<unsigned char>& states,unsigned char value) {
        return states[first.HeapID]==value && states[second.HeapID]==value && states[extra.HeapID]==value &&
            states[installed.HeapID]==value && states[firestorm.HeapID]==value;
    };
    auto states=fold(owner);
    Check(allPhysical(states,2) && !states[automatic.HeapID],
        "E10 physical provider folding includes native slots, extras and third upgrade at level zero without always-granted types");
    site.UpgradeLevel=1;
    BuildingIndex::SuperMembership(owner,site,true);
    states=fold(owner);
    Check(states[installed.HeapID]==2 && states[firestorm.HeapID]==2,
        "E10 third upgrade providers remain independent of the declared upgrade level");
    {
        BuildingTypeClass plain("SWIDX_PLAIN");
        BuildingClass fixed(&plain,&owner);
        prepare(fixed);
        fixed.Upgrades[2]=&upgrade;
        fixed.UpgradeLevel=0;
        owner.Buildings.Add(&fixed);
        BuildingIndex::SuperMembership(owner,fixed,true);
        site.IsInLimbo=true;
        states=fold(owner);
        const bool levelZero=!states[first.HeapID] && states[installed.HeapID]==2 && states[firestorm.HeapID]==2;
        fixed.UpgradeLevel=1;
        BuildingIndex::SuperMembership(owner,fixed,true);
        states=fold(owner);
        Check(levelZero && !states[first.HeapID] && states[installed.HeapID]==2 && states[extra.HeapID]==2,
            "E10 a host with only a third-slot upgrade enrolls its native and extra providers at either upgrade level");
        fixed.UpgradeLevel=3;
        Check(fixed.Remove_Upgrade() && !fixed.Upgrades[2] && allPhysical(fold(owner),0),
            "E10 removing the only supplying upgrade refreshes membership without retiring the host");
        BuildingIndex::SuperMembership(owner,fixed,false);
        owner.Buildings.Delete(&fixed);
        fixed.IsInLimbo=true;
        fixed.IsDown=false;
        site.IsInLimbo=false;
    }
    site.CurrentMission=MISSION_CONSTRUCTION;
    BuildingIndex::Synchronize(&site);
    BuildingIndex::Remove(&site);
    states=fold(owner);
    const bool construction=states[first.HeapID]==2 && states[installed.HeapID]==2 && states[firestorm.HeapID]==1;
    site.CurrentMission=MISSION_GUARD;
    BuildingIndex::Synchronize(&site);
    BuildingIndex::Remove(&site);
    Check(construction && allPhysical(fold(owner),2),
        "E10 generic role removal during construction or a tunnel handoff cannot retire physical superweapon membership");

    site.IsOn=false;
    const bool switchedOff=allPhysical(fold(owner),1);
    site.IsOn=true;
    site.EMPLockRemaining=5;
    Check(switchedOff && allPhysical(fold(owner),1),
        "E10 switched-off and EMP providers retain physical presence without online availability");
    site.EMPLockRemaining=0;
    site.IsPoweredOn=false;
    states=fold(owner);
    const bool localPower=states[first.HeapID]==2 && states[installed.HeapID]==2 && states[firestorm.HeapID]==1;
    site.IsPoweredOn=true;
    owner.Power=0; owner.Drain=100;
    states=fold(owner);
    Check(localPower && states[first.HeapID]==2 && states[firestorm.HeapID]==1,
        "E10 firestorm checks local and grid power while ordinary provider folding leaves house-wide gating to its caller");
    owner.Power=100; owner.Drain=0;

    prepare(mirror);
    owner.Buildings.Add(&mirror);
    BuildingIndex::SuperMembership(owner,mirror,true);
    site.IsOn=false;
    states=fold(owner);
    const bool laterOnline=states[first.HeapID]==2 && states[firestorm.HeapID]==2 && states[second.HeapID]==1;
    site.IsOn=true;
    mirror.IsOn=false;
    Check(laterOnline && allPhysical(fold(owner),2),
        "E10 multiple physical sources merge online availability without a later offline source downgrading it");
    site.IsOn=false;
    states.assign(states.size(),0);
    states[first.HeapID]=states[firestorm.HeapID]=states[automatic.HeapID]=2;
    BuildingIndex::SuperProviders(owner,states.data(),int(states.size()));
    Check(states[first.HeapID]==2 && states[firestorm.HeapID]==2 && states[automatic.HeapID]==2 &&
        states[second.HeapID]==1 && states[installed.HeapID]==1,
        "E10 physical folding preserves prefilled virtual online sources and unrelated entries");

    BuildingIndex::SuperMembership(owner,mirror,false);
    owner.Buildings.Delete(&mirror);
    mirror.IsInLimbo=true;
    site.IsInLimbo=true;
    Check(allPhysical(fold(owner),0),"E10 removing physical providers clears their indexed availability");
    prepare(site);
    BuildingIndex::SuperMembership(owner,site,false);
    const bool retired=allPhysical(fold(owner),0);
    owner.Buildings.Delete(&site);
    site.House=&captor;
    captor.Buildings.Add(&site);
    BuildingIndex::SuperMembership(captor,site,true);
    Check(retired && allPhysical(fold(owner),0) && allPhysical(fold(captor),2),
        "E10 provider ownership transfer retires the old owner and registers only the new owner");
    BuildingIndex::Clear();
    const bool cleared=allPhysical(fold(captor),0);
    BuildingIndex::Rebuild();
    const bool rebuilt=allPhysical(fold(captor),2) && allPhysical(fold(owner),0);
    BuildingIndex::Rebuild();
    Check(cleared && rebuilt && allPhysical(fold(captor),2),
        "E10 index clear and repeated reference rebuilding recover physical providers once under their restored owner");
    BuildingIndex::Forget(&captor);
    const bool forgotten=allPhysical(fold(captor),0);
    BuildingIndex::SuperMembership(captor,site,true);
    Check(forgotten && allPhysical(fold(captor),2),
        "E10 house cleanup drops provider aliases and permits fresh registration");

    captor.Detach(&site,true);
    Check(!captor.Buildings.Count() && allPhysical(fold(captor),0),
        "E10 native building detachment retires the provider even before the object is destroyed");
    site.House=&owner;
    site.Upgrades[2]=nullptr;
    site.UpgradeLevel=0;
    site.IsInLimbo=true;
    site.IsDown=mirror.IsDown=false;
}

static void SWChecks(RulesClass &)
{
    SWProviderIndexChecks();
    HouseTypeClass country("SWNAT"), other("SWOTHER");
    SuperWeaponTypeClass power("SWPOWER"), pulse("SWWAVE"), invalid("SWFAIL");
    BuildingTypeClass provider("SWPROV");
    CCINIClass ini;
    ini.Put_String(power.Name(),"Type","Battery");
    ini.Put_String(power.Name(),"Text.Active","TXT_BATTERY");
    ini.Put_String(power.Name(),"SW.RequiredHouses",country.Name());
    ini.Put_String(power.Name(),"SW.AITargeting","NoTarget");
    ini.Put_String(power.Name(),"SW.InitialReady","yes");
    ini.Put_String(power.Name(),"IsPowered","no");
    ini.Put_String(power.Name(),"SW.AutoFire","yes");
    ini.Put_String(power.Name(),"SW.ManualFire","no");
    ini.Put_String(power.Name(),"SW.ShowCameo","no");
    ini.Put_String(power.Name(),"Money.Amount","-50");
    ini.Put_String(power.Name(),"Money.DrainAmount","-10");
    ini.Put_String(power.Name(),"Money.DrainDelay","3");
    ini.Put_String(power.Name(),"Battery.Power","200");
    ini.Put_String(pulse.Name(),"Type","SonarPulse");
    ini.Put_String(pulse.Name(),"SW.Range","-1");
    ini.Put_String(pulse.Name(),"SW.AlwaysGranted","yes");
    ini.Put_String(pulse.Name(),"SW.VirtualCharge","yes");
    ini.Put_String(pulse.Name(),"SW.Shots","1");
    ini.Put_String(pulse.Name(),"IsPowered","no");
    ini.Put_String(pulse.Name(),"Money.Amount","15");
    ini.Put_String(invalid.Name(),"Type","GenericWarhead");
    ini.Put_String(invalid.Name(),"Money.Amount","-5");
    ini.Put_String(provider.Name(),"SuperWeapons","SWPOWER,SWPOWER,SWFAIL");
    Check(power.Read_INI(ini) && pulse.Read_INI(ini) && invalid.Read_INI(ini) &&
        provider.Read_INI(ini) && provider.ExtraSupers.Count() == 2 && power.SW.Required.Count() == 1 &&
        !strcmp(power.SW.Overlay[3],"TXT_BATTERY") &&
        pulse.Type == SUPER_SONAR_PULSE && AresSW::Instant(pulse) && invalid.Action == ACTION_NUKE_BOMB,
        "Ares extra providers, full-map sonar and default targeted action");
    IStream *stream = nullptr;
    LARGE_INTEGER start{};
    AresSW::Config restored;
    Check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(power.SW.Save(stream)) &&
        SUCCEEDED(stream->Seek(start, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(restored.Load(stream)) &&
        restored.Required.Count() == 1 && restored.Required[0] == country.HeapID,
        "super weapon country filters survive stream round trip");
    if (stream) stream->Release();
    power.RechargeTime = pulse.RechargeTime = 100;
    HouseClass owner(&country), rival(&other);
    owner.IsHuman = true;
    BuildingClass site(&provider,&owner);
    site.IsInLimbo = false;
    site.IsActive = site.IsOn = true;
    site.Strength = 100;
    owner.Buildings.Add(&site);
    BuildingIndex::SuperMembership(owner,site,true);
    auto &battery = *owner.SuperWeapon[power.HeapID];
    auto &sonar = *owner.SuperWeapon[pulse.HeapID];
    auto &failed = *owner.SuperWeapon[invalid.HeapID];
    owner.AISupers();
    Check(sonar.IsPresent && !sonar.IsReady && battery.IsReady && failed.IsPresent &&
        !AresSW::Visible(battery) && !AresSW::Available(*rival.SuperWeapon[power.HeapID]),
        "additional slots grant to eligible countries and always-granted SW needs no slot");
    int now = Frame;
    sonar.Control = 45;
    sonar.Lose();
    Frame += 20;
    sonar.Grant(false,false,false);
    Check(sonar.Control.Value() == 25, "virtual recharge advances while the source is unavailable");
    owner.Credits = 60;
    Check(!battery.CanFire() && !owner.Place_Special_Blast(power.HeapID,CELL_NONE) && owner.Credits == 60,
        "manual fire disabled does not consume charge or funds");
    Check(battery.AI(false) && owner.Credits == 10 && owner.AuxiliaryPower == 200 &&
        battery.ShotsFired == 1 && owner.ActiveBatteryCount == 1, "automatic charge drain activates once");
    Frame += 3;
    battery.AI(false);
    Check(!owner.Credits && owner.ActiveBatteryCount == 1, "periodic cost deducted only when due");
    Frame += 3;
    battery.AI(false);
    Check(!owner.ActiveBatteryCount && !owner.AuxiliaryPower && !battery.IsReady,
        "insufficient periodic funds remove battery effects exactly once");
    sonar.Forced_Charge(false);
    Check(owner.Place_Special_Blast(pulse.HeapID,CELL_NONE) && !sonar.IsPresent && owner.Credits == 15 &&
        !AresSW::Available(sonar) && !owner.Place_Special_Blast(pulse.HeapID,CELL_NONE),
        "last successful shot removes the weapon and prevents further grants");
    failed.Forced_Charge(false);
    const auto oldRect = Map.PlayRect;
    Map.PlayRect = Rect(0,0,10,10);
    Check(!owner.Place_Special_Blast(invalid.HeapID,Cell(8,8)) && failed.IsReady &&
        !failed.ShotsFired && owner.Credits == 15 && !owner.Place_Special_Blast(SUPER_NONE,CELL_NONE),
        "failed launches and invalid indices cannot consume charge or credits");
    auto *savedPlayer = PlayerPtr;
    PlayerPtr = &owner;
    const bool shroud = invalid.SW.Shroud;
    invalid.SW.Shroud = true;
    auto preview = [&](Cell cell) {
        const bool allowed = invalid.What_Action(cell, nullptr) == invalid.Action;
        Check(allowed == AresSW::Valid(failed, cell, false), "cursor and uncached launch eligibility agree");
        return allowed;
    };
    Check(preview(Cell(9,8)), "manual targeting without coverage rules");
#ifdef YR_COMMON_SYNC_PERF
    BenchmarkCursor(failed);
#endif
    {
        VehicleOrder beacon("SWBEACON");
        beacon.DesignatorRange = 2;
        beacon.InhibitorRange = 1;
        Product scout(beacon,owner,RTTI_UNIT), blocker(beacon,rival,RTTI_UNIT);
        scout.IsActive = blocker.IsActive = true;
        scout.Strength = blocker.Strength = 100;
        scout.Position = Coord(Cell(8,8));
        blocker.Position = Coord(Cell(11,8));
        scout.IsInLimbo = blocker.IsInLimbo = false;
        CCINIClass targets;
        targets.Put_String(invalid.Name(),"SW.Designators",beacon.Name());
        targets.Put_String(invalid.Name(),"SW.Inhibitors",beacon.Name());
        invalid.SW.Read(targets,invalid);
        Check(AresSW::Valid(failed,Cell(9,8),false) && !AresSW::Valid(failed,Cell(10,8),false),
            "enemy inhibition overrides a friendly designator at the inclusive boundary");
        Check(preview(Cell(9,8)) && !preview(Cell(10,8)) && !preview(Cell(14,12)),
            "moving pointer distinguishes a nearby hit, inhibitor and uncovered area");
        blocker.Position = Coord(Cell(9,8));
        Check(!preview(Cell(9,8)), "moving inhibitor invalidates the old result in the same frame");
        blocker.House = &owner;
        Check(preview(Cell(9,8)), "captured inhibitor can become a designator");
        blocker.House = &rival;
        blocker.IsActive = false;
        Check(preview(Cell(9,8)), "inactive sources stop inhibiting");
        blocker.IsActive = true;
        blocker.IsInLimbo = true;
        Check(AresSW::Valid(failed,Cell(10,8),false) && !AresSW::Valid(failed,Cell(11,8),false),
            "a removed inhibitor restores only the area covered by the designator");
        scout.IsInLimbo = true;
        Check(!AresSW::Valid(failed,Cell(9,8),false), "removing the last designator revokes its coverage");
        Check(!preview(Cell(9,8)), "limbo designator is not a live source");
        AircraftOrder plane("SWPLANE");
        plane.DesignatorRange = 2;
        targets.Put_String(invalid.Name(), "SW.Designators", plane.Name());
        targets.Put_String(invalid.Name(), "SW.Inhibitors", provider.Name());
        invalid.SW.Read(targets, invalid);
        invalid.SW.Shroud = true;
        Check(!preview(Cell(9,8)), "changed masks discard the old candidates");
        {
            Product air(plane, owner, RTTI_AIRCRAFT);
            air.Strength = 100;
            air.IsActive = true;
            air.IsInLimbo = false;
            air.Position = Coord(Cell(8,8));
            air.Position.Z = 3 * CELL_LEPTON;
            Check(preview(Cell(9,8)), "airborne designator works without ground occupancy");
            air.Position = Coord(Cell(14,12));
            Check(!preview(Cell(9,8)), "moving away immediately revokes coverage");
            air.Position = Coord(Cell(8,8));
            BuildingClass jammer(&provider, &rival);
            jammer.IsInLimbo = false;
            jammer.IsActive = jammer.IsOn = true;
            jammer.Strength = 100;
            jammer.CurrentMission = MISSION_GUARD;
            jammer.Position = Coord(Cell(9,8));
            provider.InhibitorRange = 3;
            Check(!preview(Cell(9,8)), "new hostile building overrides the airborne designator");
            jammer.EMPLockRemaining = 5;
            Check(preview(Cell(9,8)), "disabled inhibitor loses coverage");
            jammer.EMPLockRemaining = 0;
            Check(!preview(Cell(9,8)), "recovered inhibitor regains coverage");
            jammer.IsInLimbo = true;
            invalid.SW.Inhibitors.Words.Clear();
            invalid.SW.AnyDesignator = true;
            plane.DesignatorRange = 0;
            Check(!preview(Cell(8,8)) && !AresSW::Valid(failed,Cell(8,8),false),
                "zero-range aircraft cannot designate the cell directly below for a defense delivery");
            plane.DesignatorRange = 2;
            air.Deactivated = true;
            Check(!preview(Cell(8,8)), "an inactive aircraft cannot designate despite a positive radius");
            air.Deactivated = false;
            {
                YR::Common::Engine::InputScope pass;
                Check(preview(Cell(9,8)) && preview(Cell(10,8)) && !preview(Cell(14,12)) && preview(Cell(9,8)),
                    "wildcard coverage resumes after an early hit and retains the prefix");
            }
            air.IsInLimbo = true;
            {
                YR::Common::Engine::InputScope pass;
                Check(!preview(Cell(9,8)) && !preview(Cell(9,8)) && !preview(Cell(9,8)),
                    "a new input pass discards coverage from a retired airborne source");
            }
            invalid.SW.AnyDesignator = false;
        }
        Check(!preview(Cell(9,8)), "destroying sources drops cached registry positions");
    }
    invalid.SW.Shroud = shroud;
    PlayerPtr = savedPlayer;
    Map.PlayRect = oldRect;
    TActionClass change;
    change.Action = TActionType(129);
    change.Value2 = 25;
    change.Data.Value = owner.SuperWeapon.Count();
    Check(!change(&owner,nullptr,nullptr,CELL_NONE) && failed.IsReady,
        "map charge action rejects an index exactly one past the last slot");
    change.Data.Value = invalid.HeapID;
    invalid.RechargeTime = 100;
    Check(change(&owner,nullptr,nullptr,CELL_NONE) && !failed.IsReady && failed.Control.Value() == 75,
        "a map action can lower the charge of a previously ready weapon");
    change.Action = TActionType(33);
    change.Data.Special = pulse.HeapID;
    Check(!change(&owner,nullptr,nullptr,CELL_NONE) && !sonar.IsPresent,
        "one-time map grants obey an exhausted shot limit");
    Frame = now;
    BuildingIndex::SuperMembership(owner,site,false);
    owner.Buildings.Delete(&site);
    site.IsInLimbo = true;
}
