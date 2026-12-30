// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void FirestormChecks(RulesClass& rules)
{
    SuperWeaponTypeClass type("FSDEF");
    BuildingTypeClass piece("FSWALL"), post("FSPOST"), beam("FSBEAM");
    CCINIClass ini;
    ini.Put_String(type.Name(), "Type", "Firestorm");
    ini.Put_String(type.Name(), "UseChargeDrain", "no");
    ini.Put_String(type.Name(), "SW.ChargeToDrainRatio", "2.5");
    ini.Put_String(type.Name(), "SW.Unstoppable", "yes");
    ini.Put_String(piece.Name(), "Firestorm.Wall", "yes");
    Check(type.Read_INI(ini) && type.Type == SUPER_FIRESTORM && type.UseChargeDrain &&
        type.Action == ACTION_NONE && type.SWUnstoppable && type.SWChargeToDrainRatio == 2.5,
        "Firestorm overrides targeting and charge mode, accepts per-type drain settings");
    Check(piece.Read_INI(ini) && piece.IsFirestormWall, "Firestorm.Wall registers a wall section");
    type.RechargeTime = 100;
    HouseTypeClass country("FSCOUNTRY");
    HouseClass owner(&country), enemy(&country);
    owner.IsHuman = true;
    auto& sw = *owner.SuperWeapon[type.HeapID];
    sw.IsPresent = true;
    sw.Forced_Charge(false);
    BuildingClass wall(&piece, &owner), neighbour(&piece, &owner);
    const auto count = AresFirestorm::ActiveCount;
    const int oldSize = Map.Array.Length();
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
    for (int i = oldSize; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
    CellClass cells[3];
    CellClass* previous[3];
    for (int i = 0; i < 3; ++i) {
        cells[i].CellID = Cell(8, 7 + i);
        auto& slot = Map.Array[8 + MAP_CELL_H * (7 + i)];
        previous[i] = slot;
        slot = &cells[i];
    }
    auto place = [&](BuildingClass& site, int i) {
        site.Position = Coord(cells[i].CellID);
        site.IsActive = site.IsDown = site.IsPoweredOn = site.IsOn = true;
        site.IsInLimbo = false;
        site.Strength = 100;
        site.CurrentMission = MISSION_GUARD;
        cells[i].OccupierPtr = &site;
    };
    place(wall, 1);
    place(neighbour, 0);
    const bool wasActive = GameActive;
    GameActive = true; // Cell_Find_Object only exposes live occupiers during play.
    const auto oldCost = Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
    cells[1].Land = LAND_CLEAR;
    cells[1].Flag.Occupy.Building = true;
    auto canCross = [&] { return cells[1].Is_Clear_To_Move(SPEED_TRACK, false, false); };
    AresFirestorm::Links(wall.Get_Cell(), &wall);
    AresFirestorm::Links(neighbour.Get_Cell(), &neighbour);
    Check(wall.FirestormWallFrame == 1 && neighbour.FirestormWallFrame == 4 &&
        wall.Can_Demolish() && canCross(), "inactive Firestorm follows cardinal links, allows transit and sale");
    const Coord left(Cell(5, 8)), right(Cell(11, 8));
    owner.Place_Special_Blast(type.HeapID, CELL_NONE);
    Check(owner.FirestormDefenseActivated && AresFirestorm::ActiveCount == count + 1 &&
        !sw.CanFire() && sw.Control.Value() == 250 && wall.FirestormWallFrame == 33 &&
        !wall.Can_Demolish() && !canCross(), "player activation energizes only indexed walls and locks unstoppable cameo");
    Check(Map.Firestorm_On_Path(left, right, &enemy).As_Cell() == wall.Get_Cell() &&
        Map.Firestorm_On_Path(right, left, &owner) == COORD_NONE &&
        Map.Firestorm_On_Path(Coord(Cell(11, 11)), Coord(Cell(5, 5)), &enemy).As_Cell() == wall.Get_Cell() &&
        Map.Firestorm_On_Path(wall.Position, wall.Position, &enemy) != COORD_NONE,
        "Firestorm catches hostile swept, diagonal and stationary shots but admits friendly fire");
    CheckEntryInterception(cells[2],cells[1],cells[0],enemy);
    const auto coefficient = rules.DamageToFirestormDamageCoefficient;
    rules.DamageToFirestormDamageCoefficient = 0.5;
    int damage = 100;
    Check(wall.Take_Damage(damage, 0, nullptr) == RESULT_NONE && !damage &&
        wall.Strength == 100 && sw.Control.Value() == 200, "wall damage drains time without changing health");
    type.SWUnstoppable = false;
    owner.Place_Special_Blast(type.HeapID, CELL_NONE);
    Check(!owner.FirestormDefenseActivated && sw.Control.Value() == 20 && !sw.CanFire() &&
        wall.FirestormWallFrame == 1, "early manual stop recharges only consumed energy");
    sw.Control = 0;
    Check(sw.AI(false) && sw.CanFire() && !sw.AI(false), "ready notification occurs only on charge completion");
    owner.Place_Special_Blast(type.HeapID, CELL_NONE);
    sw.Control = 0;
    Check(sw.AI(false) && !owner.FirestormDefenseActivated && sw.Control.Value() == 100 &&
        !sw.IsReady, "natural expiry restarts a full charge");
    sw.Forced_Charge(false);
    owner.Place_Special_Blast(type.HeapID, CELL_NONE);
    sw.Control = 125;
    Check(sw.SetOnHold(true) && !owner.FirestormDefenseActivated && !sw.Control.Is_Active() &&
        sw.Control.Value() == 50 && sw.SetOnHold(false) && sw.Control.Is_Active(),
        "power loss discharges the field, suspends remaining recharge and resumes on recovery");
    sw.Reset();
    TActionClass action;
    action.Action = TActionType(92);
    action(&owner, nullptr, nullptr, CELL_NONE);
    Check(!owner.FirestormDefenseActivated, "script activation excludes human houses");
    owner.IsHuman = false;
    action(&owner, nullptr, nullptr, CELL_NONE);
    AresFirestorm::Drain(owner, INT_MAX);
    Check(owner.FirestormDefenseActivated && owner.ActiveFirestormIndex == -1 &&
        sw.Control.Value() == 100, "scripted Firestorm has no charge drain");
    neighbour.House = &enemy;
    AresFirestorm::Links(neighbour.Get_Cell(), &neighbour);
    Check(wall.FirestormWallFrame == 32 && neighbour.FirestormWallFrame == 0 &&
        BuildingIndex::NextWall(&enemy, 0).Building == &neighbour,
        "ownership transfer splits the field and changes its wall index");
    neighbour.House = &owner;
    AresFirestorm::Links(neighbour.Get_Cell(), &neighbour);
    Check(wall.FirestormWallFrame == 33 && neighbour.FirestormWallFrame == 36 &&
        !BuildingIndex::NextWall(&enemy, 0), "recapture relinks and removes the previous owner's wall");
    action.Action = TActionType(93);
    action(&owner, nullptr, nullptr, CELL_NONE);
    Check(!owner.FirestormDefenseActivated && AresFirestorm::ActiveCount == count,
        "action 93 releases the scripted field");
    rules.DamageToFirestormDamageCoefficient = coefficient;
    GameActive = wasActive;

    WarheadTypeClass wh("FSWH");
    const auto oldWarhead = rules.FirestormWarhead;
    rules.FirestormWarhead = &wh;
    struct Victim final : UnitClass {
        ~Victim() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        int Get_Height_AGL() const override { return 0; }
        bool In_Air() const override { return false; }
        WarheadTypeClass const* Hit = nullptr;
        ResultType Take_Damage(int& amount, int, WarheadTypeClass const* warhead, TechnoClass*,
                               bool forced, bool noCrew, HouseClass*) override {
            if (forced && noCrew && amount == Strength) Hit = warhead;
            return RESULT_DESTROYED;
        }
    };
    VehicleOrder car("FSCAR");
    Victim victim;
    victim.House = &owner;
    victim.Class = &car;
    victim.IsInLimbo = false;
    victim.IsActive = true;
    victim.Strength = 40;
    victim.Position = wall.Position;
    car.IsIgnoresFirestorm = true;
    wall.Next = &victim;
    GameActive = true;
    owner.Activate_Firestorm();
    Check(!victim.Hit && !AresFirestorm::Contact(victim), "IgnoresFirestorm bypasses activation and contact");
    car.IsIgnoresFirestorm = false;
    Check(AresFirestorm::Contact(victim) && victim.Hit == &wh, "non-immune friend receives forced no-crew FirestormWarhead");
    wall.Next = nullptr;
    rules.FirestormWarhead = oldWarhead;
    post.IsLaserFencePost = beam.IsLaserFence = true;
    post.ThreatRange = 4 * CELL_LEPTON_W;
    post.SuperWeapon = type.HeapID;
    GameActive = wasActive;
    BuildingClass north(&post, &owner), south(&post, &owner), segment(&beam, &owner);
    GameActive = true;
    AresFirestorm::Offline(north);
    Check(!owner.FirestormDefenseActivated, "offline generator cancels even a scripted Firestorm");
    BuildingIndex::Remove(&wall);
    BuildingIndex::Remove(&neighbour);
    wall.IsInLimbo = neighbour.IsInLimbo = true;
    place(north, 0);
    place(segment, 1);
    place(south, 2);
    segment.PrimaryFacing.Set(DirType(DIR_N));
    segment.LaserFenceFrame = 12;
    north.Toggle_Laser_Fence_Post(false);
    Check(segment.LaserFenceFrame == 7 && !canCross(), "laser posts energize a single north-south segment");
    north.IsPoweredOn = false;
    north.Toggle_Laser_Fence_Post(false);
    Check(segment.LaserFenceFrame == 12 && canCross(), "power loss restores a passable laser segment");
    const auto oldC4 = rules.C4Warhead;
    rules.C4Warhead = &wh;
    victim.Hit = nullptr;
    segment.Next = &victim;
    north.IsPoweredOn = true;
    north.Toggle_Laser_Fence_Post(false);
    Check(segment.LaserFenceFrame == 7 && victim.Hit == &wh, "laser power restoration burns crossing ground units");
    segment.Next = nullptr;
    rules.C4Warhead = oldC4;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = oldCost;
    north.IsInLimbo = south.IsInLimbo = segment.IsInLimbo = true;
    GameActive = wasActive;
    for (int i = 0; i < 3; ++i) {
        cells[i].OccupierPtr = nullptr;
        Map.Array[8 + MAP_CELL_H * (7 + i)] = previous[i];
    }
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
}
