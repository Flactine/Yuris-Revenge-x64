// SPDX-License-Identifier: GPL-3.0-or-later
#include "_keyboar.h"
#include "mainloop.h"
#include "queue.h"
#include "drive.h"
#include "warhead.h"
#include "walk.h"
#include "game/ecs/mission_targeting.h"

extern bool UserInputLocked;
int __fastcall Audio_File_Init(int, int);
int __fastcall Audio_File_Record(const char*);
void __fastcall Audio_File_Shutdown();
void FUN_00730D60();

namespace YR::Tests::SpawnerInput {
static void RepairGuard(void (*check)(bool, const char*), KeyboardClass& keys, HouseClass& seed)
{
    // Native recording keeps the keyboard state independent of the desktop.
    const bool initialized = Audio_File_Init(2, 0) != 0;
    const bool recording = initialized && Audio_File_Record("NUL");
    check(recording, "repair guard uses the engine keyboard state");
    if (!recording) {
        if (initialized) Audio_File_Shutdown();
        return;
    }
    Common::Engine::Transition start(Common::Phase::Initializing);
    start.Begin(GAME_SKIRMISH);
    start.Commit();
    HouseClass owner(seed.Class);
    PlayerPtr = &owner;
    const bool voice = AllowVoice;
    const int iqGuard = Rule->IQGuardArea;
    const auto stray = Rule->GuardModeStray;
    AllowVoice = false;
    owner.IsHuman = true;
    owner.IQ = 0;
    Rule->IQGuardArea = 1;
    Rule->GuardModeStray = 4 * CELL_LEPTON;

    // A single row in one movement zone exercises the real cell search.
    const auto play = Map.PlayRect;
    auto* zones = Map.CellZones;
    auto* labels = Map.Zones[MZONE_NORMAL];
    const int count = Map.CellZoneCount, length = Map.Array.Length();
    CellZoneStruct zone{};
    unsigned short component = 1;
    Map.PlayRect = Rect(0, 0, 12, 12);
    Map.CellZones = &zone;
    Map.CellZoneCount = 1;
    Map.Zones[MZONE_NORMAL] = &component;
    CellClass cells[8];
    CellClass* saved[8]{};
    constexpr int first = 10 + 10 * MAP_CELL_H;
    if (length < first + 8) {
        Map.Array.Resize(first + 8);
        for (int i = length; i < first + 8; ++i) Map.Array[i] = nullptr;
    }
    for (int i = 0; i < 8; ++i) {
        saved[i] = Map.Array[first + i];
        Map.Array[first + i] = &cells[i];
        cells[i].CellID = Cell(10 + i, 10);
        cells[i].Land = LAND_CLEAR;
        cells[i].IsMapped = true;
    }

    {
        HouseClass ally(owner.Class);
        UnitTypeClass type("ESCORTCAR");
        BulletTypeClass bullet("ESCORTSHOT");
        WeaponTypeClass gun("ESCORTFIX");
        WarheadTypeClass warhead("ESCORTWH");
        type.MaxStrength = 100;
        type.MaxSpeed = MPHType(5);
        type.MovementRestrictedTo = LAND_NONE;
        type.MZone = MZONE_NORMAL;
        type.MobileFire = type.OpportunityFire = type.CanPassiveAquire = type.IsLegalTarget = true;
        type.Armor = ARMOR_HEAVY;
        type.ThreatRange = type.AirRangeBonus = 0;
        type.Weapons[0].Weapon = &gun;
        gun.Attack = -45;
        gun.Range = 4 * CELL_LEPTON + CELL_LEPTON / 2;
        gun.MinimumRange = 0;
        gun.UseSparkParticles = true;
        gun.Bullet = &bullet;
        gun.WarheadPtr = &warhead;
        bullet.IsAntiGround = true;
        bullet.IsAntiAircraft = bullet.SubjectToElevation = false;
        warhead.Modifier[type.Armor] = 1;
        warhead.ArmorFlags[type.Armor] = AresArmor::Passive | AresArmor::Force;

        auto prepare = [&](auto& actor, auto& spec, ILocomotion* motion) {
            actor.Class = &spec;
            actor.Set_Owner(&owner);
            actor.Locomotion = motion;
            motion->Link_To_Object(&actor);
            actor.IsDown = actor.IsActive = actor.IsInPlayfield = actor.IsDiscoveredByPlayer = true;
            actor.IsInLimbo = false;
            actor.EstimatedHealth = actor.Strength = spec.MaxStrength;
            actor.Arm = 0;
            actor.Ammo = -1;
            actor.Set_Mission(MISSION_GUARD);
        };
        struct Vehicle final : UnitClass {
            ~Vehicle() override { IsDown = false; IsInLimbo = true; Class = nullptr; House = nullptr; }
        } truck, tank;
        prepare(truck, type, new DriveLocomotionClass);
        prepare(tank, type, new DriveLocomotionClass);
        truck.Position = Coord(cells[0].CellID);
        CellClass* occupied = nullptr;
        auto place = [&](int distance, int health) {
            if (occupied) occupied->OccupierPtr = nullptr;
            tank.Position = truck.Position;
            tank.Position.X += distance;
            tank.Strength = tank.EstimatedHealth = health;
            occupied = &Map[tank.Position];
            occupied->OccupierPtr = &tank;
        };
        auto scan = [&] {
            truck.TargetingTimer = 0;
            ECS::MissionTargeting::Scan(truck);
            return truck.TarCom;
        };
    {
        BuildingTypeClass pad("FIXDEPOT");
        pad.Size = BSIZE_33;
        pad.MaxStrength = 1200;
        pad.IsCanUnitRepair = true;
        pad.IsHasStupidGuardMode = false;
        pad.CanPassiveAquire = pad.AttackCursorOnFriendlies = pad.NoManualFire = true;
        pad.ThreatRange = pad.AirRangeBonus = 0;
        WeaponTypeClass pulse("FIXPULSE");
        pulse.Attack = -35;
        pulse.Range = 5 * CELL_LEPTON;
        pulse.MinimumRange = 0;
        pulse.AreaFire = pulse.OmniFire = true;
        pulse.Bullet = &bullet;
        pulse.WarheadPtr = &warhead;
        pad.Weapons[0].Weapon = &pulse;
        BuildingClass depot(&pad, &owner);
        depot.IsOn = depot.IsActive = depot.IsDown = depot.IsInPlayfield = depot.IsDiscoveredByPlayer = true;
        depot.IsInLimbo = false;
        depot.Strength = depot.EstimatedHealth = pad.MaxStrength;
        depot.Position = Coord(Cell(9, 9));
        depot.Arm = 0;
        depot.Ammo = 1;
        depot.Set_Mission(MISSION_GUARD);
        auto acquire = [&] {
            depot.Assign_Target(nullptr);
            depot.TargetingTimer = 0;
            ECS::MissionTargeting::Scan(depot);
            return depot.TarCom;
        };
        place(4 * CELL_LEPTON, 50);
        check(depot.Center_Coord() == truck.Position && depot.Can_Fire(&tank, 0, true) == FIRE_OK,
              "depot guard can fire a repair pulse from the center of a 3x3 foundation");
        check(acquire() == &tank, "depot guard acquires a damaged friendly outside the foundation");
        bullet.IsAntiAircraft = true;
        place(pulse.Range, 50);
        check(acquire() == &tank, "depot guard includes the five-cell repair boundary");
        place(pulse.Range, 100);
        check(depot.Can_Fire(&tank, 0, true) == FIRE_ILLEGAL, "depot guard stops firing after healing");
        check(!acquire(), "depot guard ignores healthy vehicles");
        place(6 * CELL_LEPTON, 50);
        check(!acquire(), "depot guard ignores vehicles beyond range");
        place(3 * CELL_LEPTON, 50);
        tank.Set_Owner(&ally);
        check(!acquire(), "depot guard ignores damaged enemies");
        tank.Set_Owner(&owner);
        const auto flags = warhead.ArmorFlags[type.Armor];
        warhead.ArmorFlags[type.Armor] = 0;
        warhead.Modifier[type.Armor] = 0;
        check(!acquire(), "depot guard honors the repair warhead armor filter");
        warhead.Modifier[type.Armor] = 1;
        warhead.ArmorFlags[type.Armor] = flags;
        bullet.IsAntiAircraft = false;
        depot.Assign_Target(nullptr);
        depot.IsDown = false;
        depot.IsInLimbo = true;
    }
        place(6 * CELL_LEPTON, 50);
        check(!scan() && !truck.NavCom, "repair guard stays put until a friendly comes within range");
        place(4 * CELL_LEPTON, 50);
        check(scan() == &tank && !truck.NavCom, "repair guard picks up a friendly entering the weapon range");
        place(6 * CELL_LEPTON, 50);
        check(!scan() && !truck.NavCom, "repair guard drops a target leaving range without pursuing it");
        place(3 * CELL_LEPTON, 50);
        truck.Set_Mission(MISSION_MOVE);
        truck.Do_MISSION_MOVE();
        truck.Commence();
        check(truck.CurrentMission == MISSION_GUARD && !truck.ArchiveTarget,
            "repair vehicle returns to ordinary guard after arrival");
        check(scan() == &tank && !truck.NavCom, "repair guard acquires a damaged friendly three cells away without G");
        truck.Assign_Target(nullptr);
        place(gun.Range, 50);
        check(truck.In_Range(&tank, 0) && scan() == &tank && !truck.NavCom,
            "repair guard includes the exact fractional range boundary");
        truck.Assign_Target(nullptr);
        // Native integer distance can round a one-lepton excess back down.
        place(gun.Range + 2, 50);
        check(!truck.In_Range(&tank, 0) && !scan() && !truck.NavCom,
            "repair guard does not pursue a target beyond the weapon range");
        place(CELL_LEPTON, 100);
        check(!scan(), "repair guard ignores a healthy neighbor");
        // Repair drones allow friendly orders. An out-of-range healthy
        // ally must not turn that permission into an attack cursor.
        type.AttackFriendlies = type.AttackCursorOnFriendlies = true;
        place(6 * CELL_LEPTON, 100);
        check(truck.What_Action(&tank, false) == ACTION_SELECT,
            "repair cursor ignores a healthy friendly beyond weapon range");
        place(CELL_LEPTON, 100);
        check(truck.What_Action(&tank, false) == ACTION_SELECT,
            "repair cursor ignores a healthy friendly in weapon range");
        place(6 * CELL_LEPTON, 50);
        check(truck.What_Action(&tank, false) == ACTION_GREPAIR,
            "repair cursor still orders a repair at range");
        type.AttackFriendlies = type.AttackCursorOnFriendlies = false;
        place(CELL_LEPTON, 50);
        check(scan() == &tank && !truck.NavCom, "repair guard retains adjacent repairs");
        tank.Strength = 100;
        truck.Firing_AI();
        check(!truck.TarCom, "repair guard releases a fully repaired target");

        auto order = [&](MissionType mission, AbstractClass* target) {
            if (!OutList.Count) return false;
            const auto& event = OutList.First();
            const bool ok = OutList.Count == 1 && event.Type == EventClass::MEGAMISSION &&
                event.Data.MegaMission.Mission == mission && event.Data.MegaMission.Target.As_Abstract() == target &&
                event.Data.MegaMission.Whom.As_Abstract() == &truck && !event.Data.MegaMission.Destination.Is_Valid();
            if (ok) OutList.First().Execute();
            OutList.Init();
            if (ok) truck.Commence();
            return ok && truck.CurrentMission == mission;
        };
        CurrentObject.Add(&truck);
        truck.IsSelected = true;
        place(6 * CELL_LEPTON, 50);
        FUN_00730D60(); // Guard hotkey
        check(order(MISSION_GUARD_AREA, &cells[0]) && truck.ArchiveTarget == &cells[0],
            "G still guards a fixed position");
        truck.Assign_Destination(nullptr);
        truck.TargetingTimer = 0;
        truck.Do_MISSION_GUARD_AREA();
        check(truck.TarCom == &tank, "G still finds repair targets beyond ordinary weapon range");
        truck.Assign_Target(nullptr);
        auto modifiers = [&](bool down) {
            keys.Message_Handler(nullptr, down ? WM_KEYDOWN : WM_KEYUP, VK_CONTROL, 0);
            keys.Message_Handler(nullptr, down ? WM_SYSKEYDOWN : WM_SYSKEYUP, VK_MENU, 0);
        };
        modifiers(true);
        check(truck.What_Action(&tank, true) == ACTION_GREPAIR,
            "disallowing modifiers retains direct repair");
        place(3 * CELL_LEPTON, 100);
        auto action = Map.What_Action(tank.Position.As_Cell(), &tank, false);
        check(action == ACTION_GUARD_AREA && truck.Active_Click_With(action, &tank, false) &&
            order(MISSION_GUARD_AREA, &tank) && truck.ArchiveTarget == &tank && truck.NavCom == &tank,
            "Ctrl+Alt escorts a healthy vehicle by identity");
        truck.Assign_Destination(nullptr);
        place(3 * CELL_LEPTON, 50);
        tank.House = &ally;
        check(truck.What_Action(&tank, false) != ACTION_GUARD_AREA, "Ctrl+Alt cannot escort a hostile vehicle");
        owner.Add_Starting_Allies(1u << ally.HeapID);
        ally.Add_Starting_Allies(1u << owner.HeapID);
        action = Map.What_Action(tank.Position.As_Cell(), &tank, false);
        check(action == ACTION_GUARD_AREA && truck.Active_Click_With(action, &tank, false) &&
            order(MISSION_GUARD_AREA, &tank) && truck.ArchiveTarget == &tank && truck.NavCom == &tank && !truck.TarCom,
            "Ctrl+Alt queues an escort on a damaged allied vehicle");
        modifiers(false);
        truck.Assign_Destination(nullptr);
        truck.TargetingTimer = 0;
        truck.Do_MISSION_GUARD_AREA();
        check(truck.TarCom == &tank && truck.ArchiveTarget == &tank, "escort repairs a nearby damaged ally");
        tank.Strength = 100;
        truck.Firing_AI();
        check(!truck.TarCom && truck.ArchiveTarget == &tank && truck.CurrentMission == MISSION_GUARD_AREA,
            "repair completion retains the original escort");
        place(6 * CELL_LEPTON, 100);
        truck.Do_MISSION_GUARD_AREA();
        check(truck.NavCom == &tank && truck.ArchiveTarget == &tank,
            "escort follows the moving ally after repair");
        tank.Strength = 50;
        action = truck.What_Action(&tank, false);
        check(action == ACTION_GREPAIR && truck.Active_Click_With(action, &tank, false) &&
            order(MISSION_ATTACK, &tank) && !truck.ArchiveTarget && truck.TarCom == &tank,
            "plain click replaces escort with a single repair");
        truck.Assign_Target(nullptr);
        truck.IsSelected = false;
        CurrentObject.Delete(&truck);
        occupied->OccupierPtr = nullptr;
        tank.House = &owner;

        InfantryTypeClass infantry("ESCORTINF");
        infantry.MaxStrength = 100;
        infantry.MaxSpeed = MPHType(5);
        infantry.MZone = MZONE_NORMAL;
        infantry.Armor = type.Armor;
        infantry.IsLegalTarget = true;
        infantry.Weapons[0].Weapon = &gun;
        struct Soldier final : InfantryClass {
            ~Soldier() override { IsDown = false; IsInLimbo = true; Class = nullptr; House = nullptr; }
        } medic, patient;
        prepare(medic, infantry, new WalkLocomotionClass);
        prepare(patient, infantry, new WalkLocomotionClass);
        patient.Strength = patient.EstimatedHealth = 50;
        medic.Position = truck.Position;
        patient.Position = Coord(cells[3].CellID);
        cells[3].OccupierPtr = &patient;
        check(!medic.Greatest_Threat(THREAT_RANGE, medic.Position, false),
            "infantry medic keeps the native short guard search");
        modifiers(true);
        check(truck.What_Action(&patient, false) == ACTION_GUARD_AREA,
            "Ctrl+Alt can escort infantry without issuing a repair");
        modifiers(false);
        cells[3].OccupierPtr = nullptr;
        patient.Position = Coord(cells[1].CellID);
        cells[1].OccupierPtr = &patient;
        check(medic.Greatest_Threat(THREAT_RANGE, medic.Position, false) == &patient,
            "infantry medic retains adjacent healing");
        cells[1].OccupierPtr = nullptr;
        infantry.Weapons[0].Weapon = nullptr;
        type.Weapons[0].Weapon = nullptr;
    }
    for (int i = 0; i < 8; ++i) Map.Array[first + i] = saved[i];
    if (length < first + 8) Map.Array.Resize(length);
    Map.CellZones = zones;
    Map.CellZoneCount = count;
    Map.Zones[MZONE_NORMAL] = labels;
    Map.PlayRect = play;
    Rule->GuardModeStray = stray;
    Rule->IQGuardArea = iqGuard;
    PlayerPtr = &seed;
    AllowVoice = voice;
    Common::Engine::Retire();
    Audio_File_Shutdown();
}

inline void Run(void (*check)(bool, const char*), HouseClass& owner)
{
    const auto previousDialog = SpecialDialog;
    const auto previousGame = Session.Type;
    auto* previousPlayer = PlayerPtr;
    auto* previousKeyboard = Keyboard;
    const bool previousLock = UserInputLocked;
    KeyboardClass keys;
    Keyboard = &keys;
    PlayerPtr = &owner;
    Session.Type = GAME_NORMAL;
    SpecialDialog = SDLG_NONE;
    UserInputLocked = true;
    auto pop = [&] { return keys.Has_Queued_Input() ? keys.Get() : KN_NONE; };
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_LEFT, 0);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_LEFT, 0);
    check(!keys.Has_Queued_Input(), "locked game still rejects movement keys");
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_TAB, 0);
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_TAB, 1L << 30);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_TAB, 0);
    auto tab = pop();
    check((tab & 0xff) == VK_TAB && !(tab & KN_RLSE_BIT) && !keys.Has_Queued_Input(),
        "locked Tab queues a single press without repeat or release");
    Keyboard_Process(tab);
    check(SpecialDialog == 9, "locked campaign Tab opens the briefing");

    SpecialDialog = SDLG_NONE;
    keys.Message_Handler(nullptr, WM_KEYDOWN, VK_ESCAPE, 0);
    keys.Message_Handler(nullptr, WM_KEYUP, VK_ESCAPE, 0);
    auto down = pop(), up = pop();
    check((down & 0xff) == VK_ESCAPE && !(down & KN_RLSE_BIT) &&
        (up & (0xff | KN_RLSE_BIT)) == (VK_ESCAPE | KN_RLSE_BIT),
        "locked movies retain both Escape events");
    const int before = OutList.Count;
    Keyboard_Process(up);
    check(OutList.Count == before && SpecialDialog == SDLG_NONE,
        "locked Escape release does not queue game options");
    Keyboard_Process(down);
    check(OutList.Count == before + 1 && OutList.First().Type == EventClass::OPTIONS,
        "locked Escape press still queues game options");
    OutList.Init();

    UserInputLocked = false;
    tab = KN_TAB;
    Keyboard_Process(tab);
    check(SpecialDialog == 9, "campaign Tab also opens the briefing when unlocked");
    Session.Type = GAME_SKIRMISH;
    SpecialDialog = SDLG_NONE;
    tab = KN_TAB;
    Keyboard_Process(tab);
    check(SpecialDialog == SDLG_SPECIAL, "skirmish Tab retains the player panel");
    SpecialDialog = SDLG_NONE;
    auto release = KeyNumType(KN_TAB | KN_RLSE_BIT);
    Keyboard_Process(release);
    check(SpecialDialog == SDLG_NONE, "Tab release does not reopen a closed panel");
    RepairGuard(check, keys, owner);
    UserInputLocked = previousLock;
    Keyboard = previousKeyboard;
    PlayerPtr = previousPlayer;
    SpecialDialog = previousDialog;
    Session.Type = previousGame;
}
}
