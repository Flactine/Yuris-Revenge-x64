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

static void SWChecks(RulesClass &)
{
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
    owner.Buildings.Delete(&site);
    site.IsInLimbo = true;
}
