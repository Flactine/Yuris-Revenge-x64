// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void DefenceChecks(RulesClass &rules)
{
    using namespace AresDefence;
    HouseTypeClass nation("FORT_N");
    HouseClass owner(&nation), enemy(&nation);
    VehicleOrder truck("FORT_TRUCK");
    Product vehicle(truck, owner, RTTI_UNIT);
    BuildingTypeClass pad("FORT_PAD"), ruin("FORT_RUIN");
    InfantryTypeClass guard("FORT_GUARD"), wrong("FORT_OTHER");
    BulletTypeClass round("FORT_SHELL");
    CCINIClass ini;
    auto unsellable = rules.UnitsUnsellable;
    rules.UnitsUnsellable = false;
    pad.IsCanUnitRepair = true;
    Check(CanSell(vehicle, pad), "unit sale inherits UnitRepair");
    rules.UnitsUnsellable = true;
    Check(!CanSell(vehicle, pad), "global default blocks a sale on an ordinary depot");
    ini.Put_String(truck.Name(), "Unsellable", "no");
    ini.Put_String(truck.Name(), "HasSpotlight", "yes");
    ini.Put_String(truck.Name(), "Spotlight.AttachedTo", "turret");
    ini.Put_Int(truck.Name(), "Spotlight.StartHeight", 300);
    ini.Put_Int(truck.Name(), "Spotlight.Distance", 700);
    ini.Put_String(truck.Name(), "Spotlight.DisableBlue", "yes");
    truck.Defence.Read(ini, truck.Name());
    Check(CanSell(vehicle, pad) && truck.Defence.HasSpotlight && truck.Defence.Turret &&
        truck.Defence.StartHeight == 300 && truck.Defence.Distance == 700 && truck.Defence.Disable == 8,
        "unit overrides sale default and spotlight settings");
    ini.Put_String(pad.Name(), "UnitSell", "no");
    ini.Put_String(pad.Name(), "EngineerRepairable", "no");
    ini.Put_String(pad.Name(), "Bunker.Raidable", "yes");
    ini.Put_String(pad.Name(), "IsPassable", "yes");
    ini.Put_String(pad.Name(), "CanBeOccupiedBy", guard.Name());
    ini.Put_String(pad.Name(), "IsTrench", "Line");
    ini.Put_String(pad.Name(), "UC.PassThrough", "1%");
    ini.Put_String(pad.Name(), "UC.DamageMultiplier", "150%");
    ini.Put_String(pad.Name(), "Rubble.Destroyed", ruin.Name());
    ini.Put_Int(pad.Name(), "SolidHeight", 2);
    ini.Put_String(ruin.Name(), "Rubble.Intact", pad.Name());
    pad.Fort.Read(ini, pad.Name());
    ruin.Fort.Read(ini, ruin.Name());
    pad.IsRepairable = true;
    Check(!CanSell(vehicle, pad) && !Repairable(pad) && pad.Fort.Passable,
        "depot sale and engineer repairs can be disabled independently");
    pad.Fort.UnitSell = 1;
    pad.IsCanUnitRepair = false;
    Check(CanSell(vehicle, pad), "a nonrepairing dock may allow sales");
    vehicle.BunkerLinkedItem = &vehicle;
    Check(!CanSell(vehicle, pad), "tank bunker link cannot become a dock sale");
    vehicle.BunkerLinkedItem = nullptr;
    rules.UnitsUnsellable = unsellable;
    ruin.IsCaptureable = false;
    ruin.CanBeOccupied = false;
    ruin.MaxPassengers = 0;
    Check(ValidRubble(pad) && pad.Fort.Destroyed.Type == ruin.HeapID && ruin.Fort.Intact.Type == pad.HeapID &&
        ruin.Fort.Intact.Health(50) == 1 && pad.Fort.Destroyed.Health(400) == 400, "rubble pair and minimum restoration health");
    ruin.Fort.Destroyed.Type = pad.HeapID;
    Check(!ValidRubble(pad), "cyclic destruction chains are rejected at rules load");
    ruin.Fort.Destroyed.Remove = true;
    ruin.Fort.Intact.Strength = -75;
    Check(ValidRubble(pad) && ruin.Fort.Intact.Health(120) == 90, "explicit removal breaks chain and percent health scales");
    ruin.IsCaptureable = true;
    Check(!ValidRubble(pad), "capturable rubble rejected");
    {
        const auto previous = pad.Fort.Destroyed;
        auto settings = ruin.Fort;
        ruin.MaxStrength = 1000;
        ruin.Fort.Intact.Type = -1;
        ruin.Fort.Destroyed = {ruin.HeapID,-1,3,-20,false};
        pad.Fort.Destroyed.Owner = 3;
        Check(ValidRubble(ruin) && ValidRubble(pad) && ruin.Fort.Destroyed.Health(1000)==200,
            "neutral tech building resets and oil derrick variant are terminal replacements");
        ruin.Fort.Destroyed.Owner = 1;
        Check(ValidRubble(ruin), "civilian tech building reset");
        ruin.MaxPassengers = 1;
        Check(!ValidRubble(ruin), "occupied tech building reset rejected");
        ruin.MaxPassengers = 0;
        ruin.Fort.Destroyed.Owner = 0;
        Check(!ValidRubble(ruin), "ordinary self cycle remains invalid");
        ruin.Fort = settings;
        pad.Fort.Destroyed = previous;
    }
    ini.Put_String(round.Name(), "SubjectToBuildings", "yes");
    ini.Put_String(round.Name(), "SubjectToTrenches", "no");
    ini.Put_Int(round.Name(), "SolidLevel", 2);
    Check(round.Read_INI(ini) && round.SubjectToBuildings && !round.SubjectToTrenches &&
        round.SolidLevel == 2 && pad.Fort.SolidLevel == 1, "projectile opt-in, trench override and solidity levels");

    // Stub only world-side notifications. Use the actual permission, order and transfer logic.
    struct Site final : BuildingClass {
        int redraws = 0, unloads = 0;
        bool Player_Assign_Mission(MissionType mission, AbstractClass *, AbstractClass *, AbstractClass *) override {
            if (mission == MISSION_UNLOAD) ++unloads;
            return true;
        }
        using BuildingClass::BuildingClass;
        Coord Center_Coord() const override { return PositionCoord; }
        CellClass *Get_Cell_Ptr() const override { return nullptr; }
        bool Mark(MarkType mark) override { if (mark == MARK_CHANGE) ++redraws; return true; }
        bool Captured(HouseClass *next, bool) override { House = next; return true; }
    };
    struct Soldier final : InfantryClass {
        Soldier() : InfantryClass(nullptr, nullptr) {}
        ~Soldier() override { Class = nullptr; House = nullptr; }
        int GetFireErrorWithoutRange(AbstractClass *, int) const override { return 0; }
        int Taken = 0;
        ResultType Take_Damage(int &amount, int, WarheadTypeClass const *, TechnoClass *, bool forced, bool, HouseClass *) override {
            Taken = amount;
            return forced ? RESULT_DESTROYED : RESULT_NONE;
        }
    } man;
    guard.Occupier = wrong.Occupier = true;
    man.Class = &guard;
    man.House = &owner;
    man.Strength = 75;
    pad.MaxStrength = 100;
    pad.CanBeOccupied = true;
    pad.MaxNumberOccupants = 1;
    Site a(&pad, &owner), b(&pad, &enemy);
    {
        const auto mode = Session.Type;
        const bool human = owner.IsHuman;
        Session.Type = GAME_SKIRMISH;
        owner.IsHuman = false;
        Check(!wcscmp(owner.Score_Name(), L"Computer"), "D334 AI record uses the language-independent key");
        owner.IsHuman = true;
        Check(owner.Score_Name() == owner.UIName, "D334 player record retains the original wide name");
        owner.IsHuman = human;
        Session.Type = mode;

        const bool active = GameActive;
        GameActive = true;
        AirstrikeClass own(&a), first(&b), second(&man);
        a.Airstrike = &own;
        b.Airstrike = &first;
        man.Airstrike = &second;
        own.Set_Target_Link(&b);
        first.Set_Target_Link(&a);
        second.Set_Target_Link(&a);
        Check(a.Airstrike == &own && b.Airstrike == &first && a.Targeting_Airstrike() == &second &&
            b.Targeting_Airstrike() == &own, "D213 incoming and outgoing designations can coexist");
        first.ResetTarget(&b);
        Check(a.Targeting_Airstrike() == &second && !second.NextOnTarget &&
            b.Targeting_Airstrike() == &first && first.NextOnTarget == &own,
            "D213 retarget unlinks only the departing strike");
        first.ClearTarget();
        Check(b.Targeting_Airstrike() == &own && !own.PreviousOnTarget && b.AirstrikeTimer() > 0,
            "D213 clearing the head preserves the previous designation");
        second.AirstrikeRechargeTime = second.EliteAirstrikeRechargeTime = 100;
        second.FUN_0041DD10();
        Check(!second.FUN_0041D7E0(&a), "D213 leaving the target does not skip same-target recharge");
        own.InvalidatePointer(&a);
        Check(!a.IncomingAirstrike && !b.IncomingAirstrike && !a.AirstrikeTimer() && !b.AirstrikeTimer() &&
            a.Airstrike == &own && b.Airstrike == &first, "D213 last plane and owner removal retire both marks");
        own.Set_Target_Link(&man);
        Check(man.IncomingAirstrike == &own && man.Airstrike == &second,
            "D213 a marked mobile designator retains its own team");
        own.ClearTarget();
        a.Airstrike = b.Airstrike = man.Airstrike = nullptr;
        GameActive = active;
    }
    {
        struct Gun final : UnitClass {
            Gun(UnitTypeClass &kind, HouseClass &house) { Class = &kind; House = &house; }
            ~Gun() override { Class = nullptr; House = nullptr; }
            bool Mark(MarkType) override { return true; }
        } gun(truck, owner);
        WeaponTypeClass weapon("D56FX");
        truck.Weapons[0].Weapon = &weapon;
        truck.Weapons[0].FireFLH = Coord(80, 32, 10);
        gun.IsActive = true;
        gun.IsInLimbo = false;
        gun.BurstIndex = 1;
        const Coord source = gun.Fire_Coord(0, Coord(0,0,0));
        const WeaponShot shot{source, Coord(512, 600, 32), 1, true};
        gun.BurstIndex = 0;
        auto *laser = gun.CreateLaser(&man, 0, &weapon, COORD_NONE, &shot);
        auto *bolt = gun.FireEBolt(&man, 0, &shot);
        auto *beam = gun.CreateRadBeam(&man, 0, 0, &shot);
        Check(source != gun.Fire_Coord(0, Coord(0,0,0)) && laser->Start == source &&
            bolt->Point1 == source && bolt->GetSourceCoords() == source && beam->SourceLocation == source &&
            !gun.BurstIndex, "D56 effects retain the previous barrel after the burst advances");
        Check(laser->End == shot.Impact && bolt->Point2 == shot.Impact && beam->TargetLocation == shot.Impact,
            "D199 all visual endpoints use the same resolved invisible projectile scatter");
        delete laser;
        EBoltArray.Delete(bolt);
        delete bolt;
        RadBeamArray.Delete(beam);
        delete beam;
        truck.Weapons[0].Weapon = nullptr;
        gun.IsInLimbo = true;

        TemporalClass field(&man);
        SpawnManagerClass manager;
        manager.Owner = &a;
        manager.Target = &gun;
        a.SpawnManager = &manager;
        man.TemporalImUsing = &field;
        gun.BeingWarpedOut = true;
        gun.TemporalTargetingMe = &field;
        field.Target = &gun;
        gun.SuspendedNavCom = gun.SuspendedTarCom = &man;
        man.SuspendedTarCom = &gun;
        gun.BecomeUntargetable();
        Check(!gun.TemporalTargetingMe && !gun.BeingWarpedOut && !field.Target && !manager.Target &&
            !gun.SuspendedNavCom && !gun.SuspendedTarCom && !man.SuspendedTarCom,
            "D270 owner change releases temporal, carrier and suspended orders");
        // Enqueue the order through the real manager so the carrier
        // publishes its new reference even after the previous flush.
        manager.SetTarget(&gun);
        Check(manager.NewTarget == &gun, "E12 carrier queues its next target through SetTarget");
        gun.BecomeUntargetable();
        Check(!manager.NewTarget, "D270 a queued carrier order cannot reacquire a captured target");
        a.SpawnManager = nullptr;
        man.TemporalImUsing = nullptr;
    }
    auto local = Map.LocalRect, play = Map.PlayRect;
    Map.LocalRect = Map.PlayRect = Rect(0, 0, 10, 10);
    const int old = Map.Array.Length();
    if (old < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
    for (int i = old; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
    CellClass left, middle, right;
    auto place = [&](Site &site, CellClass &cell, int x) {
        cell.CellID = Cell(x, 8);
        site.Position = Coord(cell.CellID);
        site.IsInLimbo = false;
        site.IsActive = true;
        site.Strength = 100;
        site.CurrentMission = MISSION_GUARD;
        cell.OccupierPtr = &site;
        auto &slot = Map.Array[x + 8 * MAP_CELL_H];
        auto prior = slot;
        slot = &cell;
        return prior;
    };
    auto savedA = place(a, left, 7);
    auto savedB = place(b, middle, 8);
    {
        const auto previousYellow = rules.ConditionYellow;
        const auto previousHeal = pad.Healing;
        const bool previouslyEnabled = pad.IsSelfHealing;
        rules.ConditionYellow = 0.5;
        pad.IsSelfHealing = true;
        pad.Healing.Interval = 1;
        pad.Healing.Amount[0] = 1;
        pad.Healing.Limit[0] = 1.0;
        a.Strength = 49;
        a.IsDamagedAnims = true;
        const auto before = a.redraws;
        a.Apply_Self_Heal();
        Check(a.Strength == 50 && a.IsDamagedAnims && a.redraws == before,
            "D70 yellow threshold still uses damaged art");
        a.Apply_Self_Heal();
        Check(a.Strength == 51 && !a.IsDamagedAnims && a.redraws == before + 1,
            "D70 crossing out of yellow restores healthy animations");
        a.Apply_Self_Heal();
        Check(a.Strength == 52 && a.redraws == before + 1, "D70 subsequent heal ticks do not replay art");
        a.Strength = 100;
        rules.ConditionYellow = previousYellow;
        pad.Healing = previousHeal;
        pad.IsSelfHealing = previouslyEnabled;
    }
    {
        struct Evacuee final : InfantryClass {
            explicit Evacuee(InfantryTypeClass& kind, HouseClass& house) : InfantryClass(nullptr, nullptr) {
                Class = &kind;
                House = &house;
            }
            ~Evacuee() override { Class = nullptr; House = nullptr; }
            bool blocked = false, failPlacement = false, deleted = false, released = false;
            MoveType Can_Enter_Cell(CellClass const *cell, FacingType, int, CellClass const *, bool) const override {
                return !blocked && cell && cell->CellID == Cell(8,8) ? MOVE_OK : MOVE_NO;
            }
            void Delete_Me() override { deleted = true; }
            bool Unlimbo(const Coord&, Dir256) override { return released = !failPlacement; }
            void Scatter(const Coord&, bool, bool) override {}
        } one(guard, owner), two(guard, owner);
        const auto capacity = pad.MaxNumberOccupants;
        pad.MaxNumberOccupants = 2;
        const auto mission = a.MissionQueue;
        auto unload = [&] {
            a.CurrentMission = MISSION_UNLOAD;
            a.Do_MISSION_UNLOAD();
            a.CurrentMission = MISSION_GUARD;
            a.MissionQueue = mission;
        };
        a.Occupants.Add(&one);
        one.blocked = true;
        unload();
        Check(a.GetOccupantCount() == 1 && !one.deleted && !one.released,
            "D241 a surrounded garrison survives a voluntary unload");
        a.Occupants.Delete_All();
        one.deleted = one.blocked = false;
        one.failPlacement = true;
        a.Occupants.Add(&one);
        a.Occupants.Add(&two);
        const int marks = a.redraws;
        unload();
        Check(a.GetOccupantCount() == 1 && a.Occupants[0] == &one && !one.deleted && two.released,
            "D241 failed placements stay inside while successful occupants leave");
        Check(a.redraws > marks, "D240 a partial evacuation invalidates the building");
        one.failPlacement = false;
        unload();
        Check(!a.GetOccupantCount() && one.released && !one.deleted && a.redraws > marks + 1,
            "D240 the last occupant can retry and redraw the empty building");
        a.Occupants.Delete_All();
        one.released = two.released = false;
        two.House = &enemy;
        a.Occupants.Add(&one);
        a.Occupants.Add(&two);
        a.Evacuate_Garrison(&owner);
        Check(a.GetOccupantCount() == 1 && a.Occupants[0] == &two && !two.released && one.released,
            "D241 scoped evacuation leaves other houses inside");
        a.Evacuate_Garrison(&enemy);
        Check(!a.GetOccupantCount() && two.released && a.House == &owner && a.BeforeRaid == -1,
            "D241 last scoped departure hands a raidable site back to its original owner");
        a.Occupants.Delete_All();
        one.blocked = true;
        a.Occupants.Add(&one);
        a.FUN_00457DE0(false, false);
        Check(!a.GetOccupantCount() && one.deleted, "D241 mandatory evacuation retains destruction semantics");
        a.Occupants.Delete_All();
        pad.MaxNumberOccupants = capacity;
    }
    {
        auto category = pad.ToBuild;
        const bool leader = a.IsLeader;
        pad.ToBuild = RTTI_UNITTYPE;
        a.IsLeader = false;
        a.Occupants.Add(&man);
        OutList.Init();
        a.Active_Click_With(ACTION_SELF, &a, false);
        Check(!a.unloads && OutList.Count == 1 && OutList.First().Type == EventClass::PRIMARY,
            "D328 a factory self click only requests primary status");
        OutList.Init();
        a.IsLeader = true;
        a.Active_Click_With(ACTION_SELF, &a, false);
        Check(!a.unloads && !OutList.Count, "D328 clicking the primary factory cannot send a stray unload");
        OutList.Init();
        a.IsLeader = leader;
        pad.ToBuild = RTTI_NONE;
        a.unloads = 0;
        a.Active_Click_With(ACTION_SELF, &a, false);
        Check(a.unloads == 1, "D328 ordinary garrison still accepts a self-click unload");
        a.Occupants.Delete_All();
        pad.ToBuild = category;
    }
    {
        // PlayAnim changes the damage state before looking up art. Unregistered
        // names let the test observe a replay without allocating a render object.
        AnimClass special;
        special.TimeToDie = special.IsBuildingAnim = true;
        pad.IsAnimDelayedFire = true;
        auto &active = pad.AnimData[BANIM_ACTIVE_ONE];
        strcpy_s(active.AnimDamaged, "B05DAMAGED");
        strcpy_s(active.Anim, "B05NORMAL");
        const auto yellow = rules.ConditionYellow;
        rules.ConditionYellow = 0.5;
        auto finish = [&]() {
            a.Anims[BANIM_SPECIAL_ONE] = &special;
            a.Detach_Anim(&special);
            return !a.Anims[BANIM_SPECIAL_ONE] && a.IsDamagedAnims;
        };
        a.Strength = 20;
        Check(finish(), "special animation completion restores damaged active art");
        a.Strength = 100;
        Check(!finish(), "after repair the active animation uses normal art");
        a.Strength = 20;
        a.CurrentMission = MISSION_DECONSTRUCTION;
        Check(!finish(), "selling suppresses active animation restoration");
        a.CurrentMission = MISSION_GUARD;
        a.BeingWarpedOut = true;
        Check(!finish(), "temporal erasure suppresses active animation restoration");
        a.BeingWarpedOut = false;
        a.Strength = 0;
        Check(!finish() && !a.Anims[BANIM_SPECIAL_ONE], "destruction releases special art without replay");
        a.Strength = 100;
        active.Anim[0] = active.AnimDamaged[0] = 0;
        pad.IsAnimDelayedFire = false;
        rules.ConditionYellow = yellow;
    }
    {
        const auto shake = rules.ShakeScreen;
        rules.ShakeScreen = INT_MAX;
        BuildingTypeClass explosive("B05BOOM");
        explosive.IsExploding = true;
        const auto activeGame = GameActive;
        const int buildings = owner.CurBuildings, keep = owner.KeepAliveCount;
        GameActive = true;
        {
            Site original(&explosive, &owner);
            original.Position = b.Position;
            const Cell end = REFRESH_EOL;
            original.Do_Destruction(nullptr, nullptr, true, &end);
            Check(!original.CountDown.Value(), "ordinary explosions retain the original countdown");
            explosive.Fort.Destroyed.Remove = true;
            original.Do_Destruction(nullptr, nullptr, true, &end);
            const bool removed = original.CountDown.Value() == 1 && Replace(original, false);
            // Drain only this fixture's deferred deletion. Its destructor owns the counts.
            const bool queued = ObjectsToDelete.Delete(&original);
            Check(removed && queued && !original.IsActive && owner.CurBuildings == buildings + 1 &&
                owner.KeepAliveCount == keep + 1, "exploding rubble queues the original building for immediate cleanup");
        }
        Check(owner.CurBuildings == buildings && owner.KeepAliveCount == keep,
            "rubble removal releases both normal and short-game defeat counts");
        GameActive = activeGame;
        rules.ShakeScreen = shake;
    }
    auto running = GameActive;
    GameActive = true;
    auto transparent = rules.AlliedSolidTransparency;
    rules.AlliedSolidTransparency = false;
    Check(Obstacle(&left, &right, &middle, 511, &round, &owner) &&
        !Obstacle(&left, &right, &middle, 512, &round, &owner) &&
        !Obstacle(&left, &middle, &middle, 0, &round, &owner), "solid height and direct target exemption");
    rules.AlliedSolidTransparency = true;
    Check(!Obstacle(&left, &right, &middle, 0, &round, &enemy), "allied projectile can cross friendly solid cell");
    rules.AlliedSolidTransparency = transparent;
    pad.IsGate = true;
    b.CurrentMission = MISSION_OPEN;
    b.Door.End_Count_Up();
    Check(b.Is_Gate_Open() && !Obstacle(&left, &right, &middle, 0, &round, &owner), "open gate never blocks a projectile");
    b.CurrentMission = MISSION_GUARD;
    pad.IsGate = false;
    right.CellID = Cell(9, 8);
    auto savedRight = Map.Array[9 + 8 * MAP_CELL_H];
    Map.Array[9 + 8 * MAP_CELL_H] = &right;
    {
        BulletClass instant;
        instant.Class = &round;
        instant.Assign_Target(&right);
        round.IsInvisible = true;
        Check(instant.Unlimbo(left.Center_Coord(), TVelocity3D<double>(0., 0., 0.)) &&
            instant.TarCom == &b && instant.PositionCell == middle.CellID,
            "instant projectile stops at the solid obstacle instead of snapping back to the original target");
        instant.Limbo();
        CheckEntryObstacles(left,middle,right,round);
        CheckContactBuilding(left,middle,right,round,vehicle);
        CheckEntryTerrain(left,middle,right,owner);
        round.IsInvisible = false;
    }
    Map.Array[9 + 8 * MAP_CELL_H] = savedRight;
    {
        ++ScenarioInit;
        BuildingLightClass spotlight(&b);
        Check(!spotlight.Class_Of() && spotlight.IsDown && !spotlight.IsInLimbo &&
            spotlight.IsSubmittedToLayer && !spotlight.LineTrailer,
            "building spotlight enters during scenario load without type data or a line trail");
        Check(spotlight.Limbo() && !spotlight.IsSubmittedToLayer,
            "building spotlight leaves the logic layer on removal");
        --ScenarioInit;
    }
    GameActive = running;
    {
        BuildingLightClass light;
        vehicle.IsActive = true;
        vehicle.Position = Coord(middle.CellID);
        truck.Defence.Distance = 0;
        light.Owner = &vehicle;
        light.Init_Rotation_Arc(&vehicle);
        light.AI();
        light.Detach(&vehicle, false);
        Check(light.Owner == &vehicle && light.PositionCell == middle.CellID && !light.Sweep_Stage(),
            "mobile light stays attached through a temporary cloak detach");
        light.Detach(&vehicle, true);
        Check(!light.Owner, "mobile light releases a destroyed owner");
    }
    {
        // D294. Keep the actual target scoring, occupancy and mission checks.
        HouseTypeClass neutral("A03CIV");
        neutral.IsMultiplayPassive = true;
        HouseClass passive(&neutral);
        const auto mode = Session.Type;
        Session.Type = GAME_SKIRMISH;
        b.House = &passive;
        b.IsInPlayfield = true;
        man.Position = a.PositionCoord;
        man.MegaMission = MISSION_NONE;
        const auto scan = [&](ThreatType radius) {
            int score = 0;
            return man.CanAutoTargetObject(ThreatType(THREAT_BUILDINGS | radius),
                1 << RTTI_BUILDING, 4096, &b, score);
        };
        Check(b.CanBeOccupiedBy(&man) && scan(THREAT_NORMAL), "A03 hunt may choose a passive garrison");
        Check(!scan(THREAT_RANGE) && !scan(THREAT_AREA), "A03 routine scans ignore an empty passive garrison");
        man.MegaMission = MISSION_ATTACK_MOVE;
        Check(scan(THREAT_AREA), "A03 attack move may choose a passive garrison");
        man.MegaMission = MISSION_NONE;
        pad.CivilianEnemy = true;
        Check(scan(THREAT_RANGE), "A03 explicit civilian hostility still permits local acquisition");
        pad.CivilianEnemy = false;
        guard.IsEngineer = true;
        pad.NeedsEngineer = true;
        Check(scan(THREAT_AREA), "A03 engineer orders remain independent of garrison eligibility");
        guard.IsEngineer = false;
        pad.NeedsEngineer = false;
        b.House = &enemy;
        {
            // YR's Boris against an armed enemy building. Use the startup rounding mode.
            WarheadTypeClass rifle("TEST_AKMWH"), marker("TEST_FLAREWH");
            WeaponTypeClass akm("TEST_AKM"), flare("TEST_FLARE");
            ini.Put_String(rifle.Name(), "Verses", "200%,200%,100%,50%,50%,50%,1%,1%,1%,100%,100%");
            ini.Put_String(marker.Name(), "Verses", "0%,0%,0%,0%,0%,0%,1%,1%,1%,0%,0%");
            ini.Put_String(marker.Name(), "Airstrike", "yes");
            unsigned saved, current;
            _controlfp_s(&saved, 0, 0);
            _controlfp_s(&current, _RC_CHOP, _MCW_RC);
            const bool loaded = rifle.Read_INI(ini) && marker.Read_INI(ini);
            _controlfp_s(&current, saved, _MCW_RC);
            akm.WarheadPtr = &rifle;
            flare.WarheadPtr = &marker;
            akm.Bullet = flare.Bullet = &round;
            guard.Weapons[0].Weapon = pad.Weapons[0].Weapon = &akm;
            guard.Weapons[1].Weapon = &flare;
            const auto armor = pad.Armor;
            const auto risk = pad.Risk;
            const bool c4 = pad.CanC4, human = owner.IsHuman;
            pad.Armor = ARMOR_STEEL;
            pad.Risk = 100;
            pad.CanC4 = owner.IsHuman = true;
            Check(loaded && marker.Airstrike && man.What_Weapon_Should_I_Use(&b) == 1 &&
                marker.Can_Force_Fire(pad.Armor), "Boris keeps the flare for explicit building attacks");
            Check(!scan(THREAT_RANGE) && !scan(THREAT_AREA), "Boris cannot auto-select an enemy defence on guard or area guard");
            Check(!marker.Can_Retaliate(pad.Armor) &&
                !rifle.Can_Passive_Acquire(ARMOR_WOOD) && !marker.Can_Passive_Acquire(ARMOR_CONCRETE) &&
                rifle.Can_Passive_Acquire(ARMOR_FLAK), "Boris cannot retaliate with his marker but retains rifle targets");
            ini.Put_String(marker.Name(), "Versus.steel.PassiveAcquire", "yes");
            Check(marker.Read_INI(ini) && scan(THREAT_RANGE), "explicit passive acquisition enables the same flare target");
            pad.Armor = armor;
            pad.Risk = risk;
            pad.CanC4 = c4;
            owner.IsHuman = human;
            guard.Weapons[0].Weapon = guard.Weapons[1].Weapon = pad.Weapons[0].Weapon = nullptr;
        }
        Session.Type = mode;
    }
    man.Class = &wrong;
    Check(!b.CanBeOccupiedBy(&man), "occupant whitelist still applies to an empty enemy bunker");
    man.Class = &guard;
    a.Occupants.Add(&man);
    Check(Transfer(a, b, false) && a.Occupants.Count() == 1 && b.House == &enemy,
        "adjacent trench cursor never mutates ownership");
    Check(Transfer(a, b, true) && !a.Occupants.Count() && b.Occupants.Count() == 1 &&
        b.House == &owner && !b.Can_Demolish() && !b.CanBeOccupiedBy(&man), "raid changes owner and blocks sale and overfill");
    wrong.Occupier = false;
    wrong.Assaulter = true;
    wrong.Defence.AssaulterLevel = 1;
    man.Class = &wrong;
    man.House = &enemy;
    pad.Defence.AssaulterLevel = 2;
    Check(!b.CanBeOccupiedBy(&man), "insufficient assault level");
    pad.Defence.AssaulterLevel = 1;
    Check(b.CanBeOccupiedBy(&man), "equal assault level succeeds");
    pad.Defence.AssaulterLevel = -1;
    Check(!b.CanBeOccupiedBy(&man), "negative level forbids assault");
    man.Class = &guard;
    man.House = &owner;
    BulletClass bullet;
    bullet.Class = &round;
    Check(HitOccupant(bullet, b, 20, nullptr, &enemy) && man.Taken == 30,
        "SubjectToTrenches=no overrides positive pass chance and uses multiplier");
    const auto savedRandom = Scen->RandomNumber;
    Scen->RandomNumber = Random2Class(151021967);
    round.SubjectToTrenches = true;
    pad.Fort.PassThrough = 0.5f;
    unsigned pattern = 0;
    for (int tick = 0; tick < 32; ++tick) {
        if (HitOccupant(bullet, b, 20, nullptr, &enemy)) pattern |= 1u << tick;
    }
    std::printf("TRENCH hits=%08x rng=%016llx\n", pattern, Scen->RandomNumber.Diagnostic_State_Hash());
    Check(pattern == 0x737d41eau && Scen->RandomNumber.Diagnostic_State_Hash() == 0x202a12a27fbf6a97ull,
        "fixed-seed trench results and random consumption match on each tick");
    Scen->RandomNumber = savedRandom;
    round.SubjectToTrenches = false;
    pad.Fort.FatalRate = 1;
    Check(HitOccupant(bullet, b, 1, nullptr, &enemy) && man.Taken == 75 &&
        !b.Occupants.Count() && b.House == &enemy && b.BeforeRaid == -1,
        "last occupant death returns bunker and removes sale lock");
    Check(!HitOccupant(bullet, b, 1, nullptr, &enemy), "empty building receives normal damage");
    Soldier second;
    second.Class = &guard;
    second.House = &owner;
    second.Strength = 100;
    pad.MaxNumberOccupants = 2;
    a.Occupants.Add(&man);
    a.Occupants.Add(&second);
    Check(Transfer(a, b, true) && b.Occupants.Count() == 2 && !a.Occupants.Count() &&
        b.Occupants[0] == &man && b.Occupants[1] == &second, "one order transfers an entire garrison to an empty enemy trench");
    Check(Transfer(b, a, true) && b.House == &enemy && b.BeforeRaid == -1 && a.Occupants.Count() == 2,
        "evacuating a raided trench returns the original owner immediately");
    a.Occupants.Delete_All();
    b.Occupants.Delete_All();
    a.IsInLimbo = b.IsInLimbo = true;
    left.OccupierPtr = middle.OccupierPtr = nullptr;
    Map.Array[7 + 8 * MAP_CELL_H] = savedA;
    Map.Array[8 + 8 * MAP_CELL_H] = savedB;
    Map.LocalRect = local;
    Map.PlayRect = play;
    if (old < MAP_CELL_TOTAL) Map.Array.Resize(old);
}
