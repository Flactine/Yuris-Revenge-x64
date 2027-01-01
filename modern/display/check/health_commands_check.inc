// SPDX-License-Identifier: GPL-3.0-or-later
// Included by unit_hud_check.cpp. Use the normal layer walk, precompiled
// GPU raster and both CPU replays. No issuer or actor is shared across frames.
void CheckHealthCommands(Scene& scene, HouseClass& owner, BuildingTypeClass& buildingType,
    HudFoot<UnitClass>& vehicle, HudFoot<InfantryClass>& passenger, Shapes& rle, Shapes& raw)
{
    RunningScope running;
    const auto key = ActorTestCapture::Device();
    const auto prepare = [&] { actorCommands->Prepare(key, [] { return true; }); };
    actorCommands = std::make_unique<ActorCommands>();
    markerCommandTotals = {};
    auto& totals = markerCommandTotals;
    const auto check = [&](const char* name, TechnoClass& actor, Point2D at, int frame, int n, bool fog = false) {
        prepare();
        scene.Check(name, actor, at, -1, {.shroud = fog, .healthFrame = frame, .healthPips = n,
            .nativeReference = true, .runs = true});
    };
    const bool wasInLimbo = vehicle.IsInLimbo, wasInfantryInLimbo = passenger.IsInLimbo;
    vehicle.IsInLimbo = passenger.IsInLimbo = false;
    vehicle.IsOwnedByPlayer = passenger.IsOwnedByPlayer = true;
    vehicle.IsDown = passenger.IsDown = true;
    Map[vehicle.Get_Cell()].IsMapped = true;
    vehicle.Strength = 100;
    check("warm horizontal RLE hints only", vehicle, {58,46}, 16, 17);
    Require(!totals.horizontal && !totals.recorded, "warm pass cannot accept itself");
    check("full RLE strip with deferred shroud", vehicle, {60,47}, 16, 17, true);
    Require(totals.horizontal == 16 && totals.recorded == 16 && totals.reused == 64,
        "seventeen pips own one set of four encoded rows");
    passenger.Strength = 50;
    check("infantry uses the same geometry but current yellow frame", passenger, {56,42}, 17, 4);
    vehicle.Strength = 25;
    check("new red fill and panned rings", vehicle, {45,39}, 18, 4);
    Require(totals.horizontal == 22 && totals.recorded == 16, "health color is bound live");
    vehicle.Strength = 100;
    check("clipped first stamp falls back", vehicle, {16,45}, -1, 0);
    check("clipped final stamp falls back", vehicle, {112,45}, -1, 0);
    Require(totals.horizontal == 22, "endpoint clipping refused both repeats");
    ObjectTypeClass::PipShapes = &raw.file;
    check("raw art cannot consume the RLE program", vehicle, {61,45}, 16, 17);
    Require(totals.horizontal == 22, "wrong encoding rejected");
    DepthBuffer->Pan(-14, -27, 0);
    AlphaBuffer->Pan(-14, -27, 127);
    check("new raw program after ring wrap", vehicle, {56,44}, 16, 17);
    Require(totals.horizontal == 38 && totals.recorded == 32, "raw program and ring offsets");
    auto& pixels = raw.data[16][0][0];
    const auto original = std::exchange(pixels, static_cast<unsigned char>(91));
    check("same-address art replaced before capture", vehicle, {56,46}, 90, 17);
    pixels = original;
    Require(totals.horizontal == 54, "current source bytes, unchanged relative geometry");
    vehicle.IsInLimbo = wasInLimbo;
    passenger.IsInLimbo = wasInfantryInLimbo;

    ObjectTypeClass::PipShapes = &rle.file;
    buildingType.MaxStrength = 100;
    buildingType.MaxNumberOccupants = 3;
    buildingType.ShowOccupantPips = true;
    buildingType.ZHeight = 1;
    HudBuilding building(&buildingType, &owner);
    building.PositionCoord = vehicle.PositionCoord;
    building.Group = -1;
    building.Strength = 60;
    building.IsMouseHovering = building.IsRepairing = true;
    building.Cloak = UNCLOAKED;
    building.Occupants.Add(&passenger);
    Map[building.Get_Cell()].IsMapped = true;
    BuildingTypeClass::WrenchShapes = &raw.file;
    const bool limbo = building.IsInLimbo;
    building.IsInLimbo = false;
    building.requireProjection = true;
    prepare();
    scene.Check("only late building HP learns the slanted runs", building, {58,52}, 22,
        {.repairPosition = true, .runs = true});
    Require(!totals.diagonal, "underlay cannot teach its own status");
    prepare();
    scene.Check("diagonal filled and empty SHP frames after camera movement", building, {60,50}, 22,
        {.repairPosition = true, .runs = true});
    Require(totals.diagonal == 5 && totals.recorded == 37, "one live frame per filled and empty run");
    building.Strength = 100;
    prepare();
    scene.Check("partly prepared longer run continues at its first missing pip", building, {49,48}, 22,
        {.repairPosition = true, .runs = true});
    Require(totals.diagonal == 8 && totals.partial == 1, "unprepared suffix retained");
    prepare();
    scene.Check("longer run finishes on next handoff", building, {53,54}, 22,
        {.repairPosition = true, .runs = true});
    Require(totals.diagonal == 14 && totals.recorded == 40, "only missing relative commands added");
    building.Occupants.Clear();
    building.IsInLimbo = limbo;
    BuildingTypeClass::WrenchShapes = nullptr;
    actorCommands.reset();
    std::puts("PASS late marker commands, immutable material rows, movement, clipping, partial acceptance");
}

// Feed the production submitter after provider resolution. The ground
// carrier deliberately draws no SHP, isolating the exact 31 status stamps.
void CheckProgressCommands(Scene& scene, HudFoot<UnitClass>& vehicle, Shapes& rle, Shapes& raw)
{
    using Art = YR::ECS::ProgressArt;
    RunningScope running;
    actorCommands = std::make_unique<ActorCommands>();
    markerCommandTotals = {};
    const auto& totals = markerCommandTotals;
    const bool limbo = vehicle.IsInLimbo;
    vehicle.IsInLimbo = false;
    vehicle.IsOwnedByPlayer = vehicle.IsDown = true;
    vehicle.Strength = 100;
    Map[vehicle.Get_Cell()].IsMapped = true;
    ProgressMaterials art;
    art[Art::Empty] = art[Art::Extra1] = reinterpret_cast<const ShapeSet*>(&rle.file);
    art[Art::Extra0] = art[Art::Factory] = reinterpret_cast<const ShapeSet*>(&raw.file);
    vehicle.meterArt = &art;
    const auto draw = [&](const char* name, int x, int n, bool missing, bool fog) {
        YR::ECS::ProgressView meters(CurrentBattleView());
        // An explicitly filled frame zero must not be treated as the empty art.
        meters.Bar(Art::Extra0, false, x, 65, 0, 0, 0, 9, 4, 0);
        meters.Bar(Art::Extra1, false, x, 77, 0, 0, 0, 8, 3, 5);
        meters.Bar(Art::Factory, true, x + 13, 46, 0, 0, 0, 7, n, 7, 0);
        meters.Bar(Art::Factory, true, x + 13, 46, 0, 0, 0, 7, 2, missing ? -1 : 7, 1);
        vehicle.meters = &meters;
        actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; });
        scene.Check(name, vehicle, {x,50}, missing ? 29 : 31,
            {.shroud = fog, .nativeReference = true, .runs = true});
        vehicle.meters = nullptr;
    };
    draw("two factory lanes and independent horizontal meters, first frame", 42, 4, false, false);
    Require(!totals.horizontal && !totals.diagonal, "meter frame accepted its own request");
    draw("live filled frame zero and independent empty material", 47, 4, false, true);
    Require(totals.horizontal == 13 && totals.diagonal == 10 && totals.reused == 92, "both meter directions reused");
    draw("longer first lane, missing second lane art preserves empty offsets", 39, 7, true, false);
    Require(totals.horizontal == 26 && totals.diagonal == 17 && totals.partial == 1, "incomplete factory prefix");
    draw("full first lane and unchanged second lane tail", 44, 7, true, false);
    Require(totals.horizontal == 39 && totals.diagonal == 27 && totals.partial == 1, "completed factory prefix");
    vehicle.meterArt = nullptr;
    vehicle.IsInLimbo = limbo;
    actorCommands.reset();
    std::puts("PASS status strips, both production lanes, mixed art, unequal lengths and missing top art");
}

// Exercise the service registry, native timer resolution, actor visibility
// and revocation. The peer is a fixture, not a dependency of the engine.
void CheckProgressService(Scene& scene, HudFoot<UnitClass>& vehicle, UnitTypeClass& type)
{
    namespace Overlay = GameExtensions::FactoryOverlay;
    wchar_t path[4096]{};
    const auto length = GetEnvironmentVariableW(L"YR_TEST_PROGRESS_DLL", path, DWORD(std::size(path)));
    Require(length && length < std::size(path), "supply this Release build's test peer");
    auto& module = GameExtensions::GameModule();
    YR_SidebarConfigV2 config{};
    // This is a separate fixture process. The SDK peer can truncate either
    // the registered size or the size advertised in the provider header.
    std::optional<RunningScope> running;
    const auto load = [&](const char* prefix) {
        // Module registration belongs to the gap between simulations. Keep
        // the same synthetic tick and prepared strips to expose stale styles.
        running.reset();
        Require(!_putenv_s("YR_B1_TEST_PREFIX", prefix), "select the peer ABI");
        if (auto error = module.Load(path)) Require(false, error);
        Overlay::Configure(&config);
        running.emplace();
    };
    load("");
    Require(Overlay::HasExtras(), "registered optional progress styles");

    actorCommands = std::make_unique<ActorCommands>();
    const bool active = vehicle.IsActive, limbo = vehicle.IsInLimbo;
    vehicle.IsInLimbo = false;
    vehicle.IsActive = vehicle.IsDown = vehicle.IsOwnedByPlayer = true;
    vehicle.Strength = 100;
    CellClass cell;
    cell.CellID = vehicle.Get_Cell();
    cell.Height = 0;
    cell.IsVisible = cell.IsMapped = true;
    cell.IsFogged = false;
    auto& slot = Map.Array[cell.CellID.X + cell.CellID.Y * MAP_CELL_W];
    auto* old = std::exchange(slot, &cell);
    const int tick = Frame;
    const auto draw = [&](const char* name, int count = -1) {
        actorCommands->Prepare(ActorTestCapture::Device(), [] { return true; });
        return scene.Check(name, vehicle, {58,51}, count, {.nativeReference = true, .runs = true});
    };
    // This peer also supplies YR_B_DEFAULT_VISUAL, hiding a normal owned
    // vehicle. The native owner exception for IsInvisible shows it again.
    vehicle.Veterancy.Set_Elite(false);
    Require(vehicle.Visual_Character() == VISUAL_HIDDEN, "peer's local visual override");
    const int hidden = draw("provider may hide this actor");
    type.IsInvisible = true;
    Require(vehicle.Visual_Character() == VISUAL_NORMAL, "owner sees the invisible type");
    const int base = draw("registered provider before iron curtain");
    const auto cold = markerCommandTotals.horizontal;
    draw("warm native health strip before the timer", base);
    const auto health = markerCommandTotals.horizontal - cold;
    vehicle.IronCurtainTimer = 100;
    Frame += 50;
    vehicle.ForceShielded = false;
    Overlay::ExtraBars bars{};
    Require(Overlay::Extra(vehicle, bars) == 1 && bars.rows[0].frame == YR_PROGRESS_UNIT_IRON &&
        bars.rows[0].filled[0] == 9, "nine live iron curtain cells");
    draw("native provider adds nine active and eight empty cells", base + 17);
    vehicle.ForceShielded = true;
    Require(Overlay::Extra(vehicle, bars) == 1 && bars.rows[0].frame == YR_PROGRESS_UNIT_FORCE,
        "current force shield art");
    const auto before = markerCommandTotals.horizontal;
    draw("native shield style changes after preparation", base + 17);
    Require(markerCommandTotals.horizontal == before + health + 15, "both current progress spans");
    {
        TemporalClass beam(&vehicle);
        beam.Target = &vehicle;
        beam.WarpRemaining = 250;
        vehicle.TemporalTargetingMe = &beam;
        Require(Overlay::Extra(vehicle, bars) == 2 && bars.rows[1].frame == YR_PROGRESS_UNIT_TEMPORAL &&
            bars.rows[1].filled[0] == 5, "active temporal source yields exactly five cells");
        const auto last = markerCommandTotals;
        draw("longer temporal tail takes only the prepared prefix", base + 34);
        Require(markerCommandTotals.horizontal == last.horizontal + health + 26 &&
            markerCommandTotals.partial == last.partial + 1, "one short empty strip was resumed live");
        const auto warm = markerCommandTotals.horizontal;
        draw("two independently sampled timers in original order", base + 34);
        Require(markerCommandTotals.horizontal == warm + health + 30, "all four runs used their own first cells");
        beam.Target = nullptr;
        draw("a detached temporal source drops only its own strip", base + 17);
        vehicle.TemporalTargetingMe = nullptr;
    }
    type.IsInvisible = false;
    draw("active extension hides the actor and its status bar", hidden);
    type.IsInvisible = true;
    cell.IsMapped = false;
    draw("unmapped cell cannot consume the ready timer", base);
    cell.IsMapped = true;
    draw("revealed cell resolves the current timer again", base + 17);
    const auto revision = module.ServiceRevision();
    module.Stop();
    Require(module.ServiceRevision() != revision && !Overlay::HasExtras() &&
        !Overlay::Extra(vehicle, bars), "provider withdrawal invalidates all active meter bindings");
    draw("withdrawn service cannot leave a cached status bar", base);
    for (const auto* prefix : {"registered", "advertised"}) {
        load(prefix);
        Require(!Overlay::HasExtras() && !Overlay::Extra(vehicle, bars), "short provider cannot publish new styles");
        draw("short ABI keeps only the native bar", base);
        module.Stop();
    }
    load("");
    draw("reloaded full service samples the current timer", base + 17);
    Frame = tick + 100;
    draw("expired timer contributes no stale commands", base);
    module.Stop();
    Overlay::Configure(nullptr);
    type.IsInvisible = false;
    Frame = tick;
    vehicle.IronCurtainTimer = 0;
    vehicle.ForceShielded = false;
    vehicle.IsActive = active;
    vehicle.IsInLimbo = limbo;
    slot = old;
    actorCommands.reset();
    std::puts("PASS SDK timers, visibility, withdrawal, both old ABI prefixes, reload and expiration");
}
