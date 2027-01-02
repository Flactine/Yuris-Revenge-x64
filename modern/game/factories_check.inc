// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void FactoriesChecks(RulesClass &rules)
{
    struct Site final : BuildingClass {
        using BuildingClass::BuildingClass;
        int Calls = 0;
        TechnoTypeClass const *Last = nullptr;
        int Exit_Object(TechnoClass *obj, Cell) override
        {
            ++Calls;
            Last = obj->Techno_Type_Class();
            return 0; // blocked: caller must discard the unpaid copy
        }
    };
    {
        HouseTypeClass side("P9SIDE");
        HouseClass cpu(&side);
        BuildingTypeClass yardType("P9YARD"), productType("P9POWER");
        UnitTypeClass tankType("P9TANK");
        struct Yard final : BuildingClass {
            using BuildingClass::BuildingClass;
            int exitResult = 1, signals = 0, handshakes = 0;
            int Exit_Object(TechnoClass *, Cell) override { return exitResult; }
            RadioMessageType Transmit_Message(RadioMessageType msg, RadioClass *to) override {
                if (msg == RADIO_COMPLETE && to == this) ++signals;
                if (msg == RADIO_HELLO || msg == RADIO_UNLOAD) ++handshakes;
                return RADIO_ROGER;
            }
            Coord Exit_Coord(int) const override { return Coord(512,512,0); }
            Cell Find_Exit_Cell(TechnoClass *, Cell) const override { return Cell(2,2); }
        };
        struct Blocked final : UnitClass {
            int attempts = 0;
            bool Unlimbo(Coord const &, Dir256) override { ++attempts; return false; }
            ~Blocked() override { Class = nullptr; House = nullptr; }
        };
        const auto mode = Session.Type;
        Session.Type = GAME_SKIRMISH;
        cpu.IsHuman = cpu.IsPlayerControl = cpu.IsStarted = false;
        yardType.ToBuild = RTTI_BUILDINGTYPE;
        yardType.IsConstructionYard = true;
        Yard factory(&yardType, &cpu);
        factory.CurrentMission = MISSION_GUARD;
        factory.IsPoweredOn = true;
        factory.IsInLimbo = false;
        BuildingClass product(&productType, &cpu);
        factory.Factory = new FactoryClass;
        factory.Factory->Set(product);
        factory.PlacementDelay = 0;
        factory.Factory_AI();
        Check(!factory.signals && factory.Factory && factory.Factory->Has_Completed(),
            "D331 a blocked AI building does not signal completion");
        factory.PlacementDelay = 0;
        factory.exitResult = 2;
        factory.Factory_AI();
        Check(factory.signals == 1 && !factory.Factory,
            "D331 successful AI placement signals production on the originating yard once");
        if (factory.Factory) {
            factory.Factory->Completed();
            delete factory.Factory;
            factory.Factory = nullptr;
        }
        yardType.ToBuild = RTTI_UNITTYPE;
        yardType.IsWeaponsFactory = true;
        yardType.IsConstructionYard = false;
        Blocked tank;
        tank.Class = &tankType;
        tank.House = &cpu;
        tank.IsInPlayfield = false;
        cpu.BuildUnit = static_cast<UnitType>(1);
        const auto init = ScenarioInit;
        const auto release = [&] { return factory.BuildingClass::Exit_Object(&tank, CELL_NONE); };
        factory.CurrentMission = MISSION_CONSTRUCTION;
        Check(release() == 1 && !tank.attempts && !tank.IsInPlayfield,
            "D188 construction cannot release a unit or mark it as in play");
        factory.CurrentMission = MISSION_GUARD;
        factory.MissionQueue = MISSION_CONSTRUCTION;
        Check(release() == 1 && !tank.attempts, "D188 queued construction also blocks the exit");
        factory.MissionQueue = MISSION_NONE;
        Check(release() == 1 && tank.attempts == 1 && ScenarioInit == init && !tank.IsInPlayfield &&
            cpu.BuildUnit == static_cast<UnitType>(1),
            "D188 blocked door defers delivery and balances the scenario scope");
        struct Recruit final : InfantryClass {
            Recruit() : InfantryClass(nullptr, nullptr) {}
            bool attempted = false;
            Cell spawn = CELL_NONE;
            AbstractClass *ordered = nullptr;
            bool Unlimbo(Coord const &, Dir256) override {
                attempted = true;
                if (spawn == CELL_NONE) return false;
                Set_Coord(Coord(spawn, 0));
                return true;
            }
            void Assign_Destination(AbstractClass *target, bool) override { ordered = target; }
            ~Recruit() override { Class = nullptr; House = nullptr; }
        };
        InfantryTypeClass recruitType("P9GI");
        Recruit recruit;
        recruit.Class = &recruitType;
        recruit.House = &cpu;
        recruit.IsInPlayfield = false;
        factory.IndependentInfantry = new FactoryClass;
        factory.IndependentInfantry->Set(recruit);
        const int result = factory.BuildingClass::Exit_Object(&recruit, CELL_NONE);
        Check(result == 1 && recruit.attempted && ScenarioInit == init && !recruit.IsInPlayfield &&
            factory.IndependentInfantry->Get_Object() == &recruit && factory.IndependentInfantry->Has_Completed(),
            "independent infantry blocked during placement keeps its order and balances the scenario scope");
        // Keep a failed balance assertion local to this case.
        ScenarioInit = init;
        factory.IndependentInfantry->Completed();
        delete factory.IndependentInfantry;
        factory.IndependentInfantry = nullptr;

        yardType.ToBuild = RTTI_INFANTRYTYPE;
        yardType.IsWeaponsFactory = false;
        yardType.IsGDIBarracks = true;
        factory.SetLinkCount(1);
        cpu.IsHuman = true;
        factory.handshakes = 0;
        recruitType.JumpJet = recruitType.HoverAttack = recruitType.BalloonHover = true;
        auto *jet = new JumpjetLocomotionClass;
        recruit.Locomotion = static_cast<ILocomotion *>(jet);
        jet->Link_To_Object(&recruit);
        CellClass door, rally;
        door.CellID = Cell(2,2);
        rally.CellID = Cell(4,2);
        const int length = Map.Array.Length(), slot = 2 * MAP_CELL_H + 2;
        if (length <= slot) Map.Array.Resize(slot + 1);
        auto *previous = length > slot ? Map.Array[slot] : nullptr;
        Map.Array[slot] = &door;
        const auto dispatch = [&](Cell origin, AbstractClass *point) {
            factory.Assign_Archive_Target(point);
            recruit.spawn = origin;
            recruit.ordered = nullptr;
            recruit.MissionQueue = MISSION_NONE;
            return factory.BuildingClass::Exit_Object(&recruit, CELL_NONE) == 2 && ScenarioInit == init;
        };
        Check(dispatch(Cell(1,2), nullptr) && recruit.MissionQueue == MISSION_MOVE &&
            recruit.ordered == &door, "Jumpjet infantry without a rally point receives an exit order");
        Check(dispatch(Cell(1,2), &rally) && recruit.MissionQueue == MISSION_MOVE &&
            recruit.ordered == &rally && !recruit.Fetch_Archive_Target(),
            "Jumpjet infantry flies directly to the rally point without queuing it twice");
        Check(!jet->Is_Moving() && dispatch(door.CellID, nullptr) && !recruit.ordered &&
            recruit.MissionQueue == MISSION_GUARD && jet->Is_Moving(),
            "Jumpjet infantry already on the exit cell starts its climb in place");
        Check(!factory.handshakes, "Jumpjet exit avoids the tether that triggers scatter during ascent");
        Map.Array[slot] = previous;
        if (length <= slot) Map.Array.Resize(length);
        recruit.Locomotion = nullptr;
        recruit.IsInPlayfield = false;
        factory.IsInLimbo = true;
        Session.Type = mode;
    }
    HouseTypeClass country("FCOUNTRY");
    HouseClass owner(&country), rival(&country);
    VehicleOrder car("FCAR"), replacement("FREPLACE");
    InfantryOrder soldier("FSOLDIER");
    AircraftOrder plane("FPLANE");
    BuildingTypeClass yard("FYARD"), garage("FGARAGE"), vat("FVAT"), college("FCOLLEGE");
    garage.ToBuild = yard.ToBuild = RTTI_UNITTYPE;
    garage.IsWeaponsFactory = yard.IsWeaponsFactory = true;
    CCINIClass ini;
    ini.Put_String(garage.Name(), "Factory.ExplicitOnly", "yes");
    ini.Put_String(car.Name(), "BuiltAt", garage.Name());
    ini.Put_String(car.Name(), "FactoryPlant.Multiplier", "0.5");
    ini.Put_String(car.Name(), "ClonedAt", vat.Name());
    ini.Put_String(car.Name(), "ClonedAs", replacement.Name());
    ini.Put_String(college.Name(), "Academy.VehicleVeterancy", "1.5");
    ini.Put_String(college.Name(), "Academy.InfantryVeterancy", "0.75");
    ini.Put_String(college.Name(), "Academy.AircraftVeterancy", "2");
    ini.Put_String(college.Name(), "Academy.BuildingVeterancy", "1");
    ini.Put_String(college.Name(), "Academy.Types", "FCAR,FSOLDIER,FPLANE,FYARD");
    ini.Put_String(college.Name(), "Academy.Ignore", "FSOLDIER");
    ini.Put_String(vat.Name(), "Academy.VehicleVeterancy", "0.5");
    ini.Put_String(vat.Name(), "CloningFacility", "yes");
    Check(garage.FactoryRules.ExtendsBase(true) && !garage.FactoryRules.ExtendsBase(false) &&
        garage.FactoryRules.PrefersCenter(true) && !garage.FactoryRules.PrefersCenter(false) &&
        garage.FactoryRules.FrameDelay(10, true, 1.0f) == TICKS_PER_MINUTE / 10,
        "base expansion, center preference and sell animation inherit legacy defaults");
    ini.Put_String(garage.Name(), "BuildupTime", "0.5");
    ini.Put_String(garage.Name(), "AIBaseNormal", "no");
    ini.Put_String(garage.Name(), "AIInnerBase", "yes");
    garage.FactoryRules.Read(ini, garage.Name());
    Check(!garage.FactoryRules.ExtendsBase(true) && garage.FactoryRules.PrefersCenter(false) &&
        garage.FactoryRules.FrameDelay(10, true, 1.0f) == TICKS_PER_MINUTE / 20,
        "explicit AI placement and sell-time fallback use the building rules");
    ini.Put_String(garage.Name(), "SellTime", "0");
    garage.FactoryRules.Read(ini, garage.Name());
    Check(garage.FactoryRules.FrameDelay(10, false, 1) == TICKS_PER_MINUTE / 20 &&
        garage.FactoryRules.FrameDelay(10, true, 1) == 1 && garage.FactoryRules.FrameDelay(0, false, 1) == 1,
        "buildup and sale durations differ and preserve every animation frame");
    college.FactoryRules.Read(ini, college.Name());
    vat.FactoryRules.Read(ini, vat.Name());
    Check(car.TechnoTypeClass::Read_INI(ini) && AresFactories::Allows(garage, car) &&
        !AresFactories::Allows(yard, car) && !AresFactories::Allows(garage, replacement) &&
        AresFactories::Allows(yard, replacement), "explicit factories and per-product factory masks intersect");
    car.Cost = 1000;
    owner.CostUnitsMult = 0.6f;
    country.CostUnitsMult = 1;
    Check(car.Cost_Of(&owner) == 800 && car.GetRefund(&owner, true) == 800,
        "per-type industrial multiplier scales the bonus in prices and refunds");
    car.ProductionRules.PlantMultiplier = -1;
    Check(AresFactories::CostFactor(car, 0.5f) == 1.5f, "negative industrial multiplier reverses the bonus");
    car.ProductionRules.PlantMultiplier = 0;
    Check(AresFactories::CostFactor(car, 0.5f) == 1, "zero industrial multiplier cancels the bonus");
    Check(college.FactoryRules.Bonus(soldier) == 0 && college.FactoryRules.Bonus(plane) == 2 &&
        college.FactoryRules.Bonus(yard) == 1 && college.FactoryRules.Bonus(replacement) == 0,
        "academy type and ignore filters respect independent registry IDs");
    car.Organic = true;
    Check(college.FactoryRules.Bonus(car) == 0.75f, "organic vehicles receive the infantry bonus");
    car.Organic = false;
    car.ConsideredAircraft = true;
    Check(college.FactoryRules.Bonus(car) == 2, "considered-aircraft vehicles receive the aircraft bonus");
    car.ConsideredAircraft = false;
    car.IsTrainable = true;
    Site source(&vat, &owner), academy(&college, &owner);
    auto activate = [](Site &building) {
        building.IsOn = building.IsActive = true;
        building.IsInLimbo = false;
        building.Strength = 100;
        building.CurrentMission = MISSION_GUARD;
        building.MissionQueue = MISSION_NONE;
        BuildingIndex::Synchronize(&building);
    };
    {
        Site busy(&garage, &owner), ready(&garage, &owner), primary(&yard, &owner);
        activate(busy); activate(ready); activate(primary);
        owner.IsHuman = true;
        owner.Buildings.Add(&primary); owner.Buildings.Add(&busy); owner.Buildings.Add(&ready);
        primary.IsLeader = true;
        busy.CurrentMission = MISSION_UNLOAD;
        Check(car.Who_Can_Build_Me(false, true, false, &owner) == &ready &&
            replacement.Who_Can_Build_Me(false, true, false, &owner) == &primary,
            "built-at production skips busy and incompatible primary factories");
        owner.Buildings.Clear();
        owner.IsHuman = false;
        busy.IsInLimbo = ready.IsInLimbo = primary.IsInLimbo = true;
    }
    {
        const auto parallel = rules.AllowParallelAIQueues;
        rules.AllowParallelAIQueues = false;
        BuildingTypeClass pad("FAIRPAD");
        pad.ToBuild = RTTI_AIRCRAFTTYPE;
        pad.NumberOfDocks = 1;
        plane.IsAirportBound = true;
        BuildingTypeClass otherPad("FOTHERPAD");
        otherPad.ToBuild = RTTI_AIRCRAFTTYPE;
        otherPad.NumberOfDocks = 1;
        plane.Dock.Add(&pad);
        Site full(&pad, &owner), incompatible(&otherPad, &owner), availablePad(&pad, &owner);
        activate(full); activate(incompatible); activate(availablePad);
        full.RadioLinks[0] = &source;
        owner.Credits = 1000;
        owner.IsStarted = true;
        owner.BuildAircraft = plane.HeapID;
        auto cancel = [](Site& b) {
            if (!b.Factory) return;
            b.Factory->Abandon();
            delete b.Factory;
            b.Factory = nullptr;
        };
        auto** slot = owner.AI_Production_Slot(RTTI_AIRCRAFTTYPE, false);
        full.Factory_AI();
        incompatible.Factory_AI();
        Check(!incompatible.Factory, "a shared AI order respects the aircraft dock list");
        availablePad.Factory_AI();
        Check(!full.Factory && availablePad.Factory && *slot == availablePad.Factory,
            "shared AI aircraft order skips a full airport");
        cancel(full); cancel(incompatible); cancel(availablePad);
        owner.IsStarted = false;
        auto* completed = new FactoryClass;
        completed->Set(*new Product(plane, owner, RTTI_AIRCRAFT));
        full.Factory = *slot = completed;
        availablePad.EMPLockRemaining = 1;
        full.Factory_AI();
        Check(full.Factory == completed && *slot == completed && !full.Calls && !availablePad.Calls,
            "completed aircraft waits when the only free pad is disabled");
        availablePad.EMPLockRemaining = 0;
        availablePad.CurrentMission = MISSION_CONSTRUCTION;
        full.PlacementDelay = 0;
        full.Factory_AI();
        Check(full.Factory == completed && !availablePad.Factory && *slot == completed && full.PlacementDelay > 0,
            "completed aircraft waits for the new airport to finish construction");
        availablePad.CurrentMission = MISSION_GUARD;
        availablePad.MissionQueue = MISSION_DECONSTRUCTION;
        full.PlacementDelay = 0;
        full.Factory_AI();
        Check(full.Factory == completed && !availablePad.Factory && *slot == completed,
            "shared aircraft orders avoid a pad queued for sale");
        availablePad.MissionQueue = MISSION_NONE;
        full.PlacementDelay = 0;
        full.Factory_AI();
        Check(!full.Factory && availablePad.Factory == completed && *slot == completed && !full.Calls && !availablePad.Calls,
            "completed aircraft and shared queue move together to the free pad");
        cancel(full); cancel(availablePad);
        full.RadioLinks[0] = nullptr;
        full.IsInLimbo = incompatible.IsInLimbo = availablePad.IsInLimbo = true;
        plane.Dock.Delete(&pad);
        rules.AllowParallelAIQueues = parallel;
    }
    activate(source);
    activate(academy);
    Product product(car, owner, RTTI_UNIT);
    AresFactories::Promote(product, car);
    Check(product.Veterancy.Experience == 1.5f, "academies select the highest fractional bonus without stacking");
    product.Veterancy.Experience = 2;
    AresFactories::Promote(product, car);
    Check(product.Veterancy.Experience == 2, "existing elite training is never reduced");
    academy.House = &rival;
    BuildingIndex::Synchronize(&academy);
    product.Veterancy.Experience = 0;
    AresFactories::Promote(product, car);
    Check(product.Veterancy.Experience == 0.5f, "captured academy stops training for its old owner");
    academy.House = &owner;
    academy.IsInLimbo = true;
    BuildingIndex::Synchronize(&academy);
    car.IsTrainable = false;
    product.Veterancy.Experience = 0;
    AresFactories::Promote(product, car);
    Check(product.Veterancy.Experience == 0, "nontrainable units ignore all academies");
    const int credits = owner.Credits;
    const int before = owner.UQuantity.Peek(replacement.HeapID);
    source.IsOn = false;
    AresFactories::Clone(owner, car);
    Check(source.Calls == 0, "unpowered cloning facility rejects clones by default");
    source.IsOn = true;
    AresFactories::Clone(owner, car);
    Check(source.Calls == 1 && source.Last == &replacement && owner.Credits == credits &&
        owner.UQuantity.Peek(replacement.HeapID) == before, "blocked substitution clone is discarded without a refund");
    vat.IsWeaponsFactory = true;
    source.MissionQueue = MISSION_UNLOAD;
    AresFactories::Clone(owner, car);
    source.MissionQueue = MISSION_NONE;
    source.CurrentMission = MISSION_UNLOAD;
    AresFactories::Clone(owner, car);
    Check(source.Calls == 1, "vehicle cloning facility rejects queued and active unloads");
    source.CurrentMission = MISSION_GUARD;
    vat.IsWeaponsFactory = false;
    car.ProductionRules.Cloneable = false;
    AresFactories::Clone(owner, car);
    Check(source.Calls == 1, "cloneable=no blocks custom and default clones");
    replacement.Naval = true;
    Check(!AresFactories::CanClone(vat, replacement), "default vehicle cloners distinguish naval factories");
    replacement.Naval = false;
    Check(AresFactories::CanClone(vat, replacement), "default vehicle cloner accepts the matching production line");
    garage.FactoryRules.VehicleCloning = true;
    Check(!AresFactories::CanClone(garage, replacement), "production factories never supply clones");
    {
        IStream *stream = nullptr;
        LARGE_INTEGER zero{};
        AresFactories::Product saved;
        AresFactories::Facility savedAcademy;
        // The scalar reference lives in the type image, the masks in the trailing stream.
        saved.ClonedAs = car.ProductionRules.ClonedAs;
        bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
            SUCCEEDED(car.ProductionRules.Save(stream)) && SUCCEEDED(college.FactoryRules.Save(stream)) &&
            SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(saved.Load(stream)) && SUCCEEDED(savedAcademy.Load(stream)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&replacement), &replacement)) &&
            SUCCEEDED(Swizzler.Reset());
        Check(ok && saved.BuiltAt.Contains(garage.HeapID) && saved.ClonedAt.Contains(vat.HeapID) &&
            saved.ClonedAs == &replacement && savedAcademy.Types.Contains(4 * car.HeapID + 1) &&
            savedAcademy.Ignore.Contains(4 * soldier.HeapID), "factory masks and clone identity survive stream round trip");
        Swizzler.Discard();
        if (stream) stream->Release();
    }
    CCINIClass overrideIni;
    overrideIni.Put_String(car.Name(), "ClonedAs", soldier.Name());
    overrideIni.Put_String(car.Name(), "BuiltAt", "<none>");
    car.ProductionRules.Read(overrideIni, car);
    Check(!car.ProductionRules.ClonedAs && AresFactories::Allows(yard, car) &&
        !AresFactories::Allows(garage, car), "map layer rejects cross-category cloning and clears factory restrictions");
    source.IsInLimbo = true;
    BuildingIndex::Synchronize(&source);
    Check(!BuildingIndex::NextProvider(&owner, true, 0) && !BuildingIndex::NextProvider(&owner, false, 0),
        "temporary removal clears both provider indexes");
}
