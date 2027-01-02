// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "unit.h"
#include "unittype.h"
#include "building.h"
#include "builtype.h"
#include "weapon.h"
#include "warhead.h"
#include "astar.h"
#include "game/extensions/counter_runtime.h"
#include "game/engine_scenario.h"
#include "game/engine_lifetime.h"
#include "game/ecs/lifetime.h"
#include "game/ecs/shield_deadlines.h"
#include "game/ecs/shield_clock.h"
#include "game/ecs/effect_inputs.h"
#include "game/ecs/threat_query.h"
#include "game/ecs/threat_batch.h"
#include "game/ecs/railgun_batch.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include "astar_edge_check.inc"

namespace YR::Tests {
struct AStarCapacity {
    static void Regular(void (*check)(bool, const char*)) {
        AStarClass search;
        UnitTypeClass type("E4_WALKER");
        struct Walker final : UnitClass {
            mutable int checks{};
            MoveType admission=MOVE_OK;
            Cell Get_Cell() const override { return Cell(8, 8); }
            MoveType Can_Enter_Cell(const CellClass* tile, FacingType, int, const CellClass*, bool) const override {
                ++checks;
                return tile->CellID.Y == 8 ? admission : MOVE_NO;
            }
            ~Walker() override { Class = nullptr; }
        } walker, blocker;
        walker.Class = blocker.Class = &type;
        walker.PrimaryFacing.Set(DIR_N);
        const int length = Map.Array.Length();
        const auto saved = Map.PlayRect;
        auto* zones = Map.CellSubzones;
        const int count = Map.CellZoneCount;
        Map.PlayRect = Rect(0, 0, 8, 8);
        constexpr int stride = 17;
        CellSubzoneStruct ids[stride * stride]{};
        Map.CellZoneCount = stride * stride;
        Map.CellSubzones = ids;
        Map.Array.Resize(MAP_CELL_TOTAL);
        CellClass tiles[7][7];
        CellClass* previous[7][7]{};
        for (int y = 0; y < 7; ++y) for (int x = 0; x < 7; ++x) {
            auto& tile = tiles[y][x];
            tile.CellID = Cell(5 + x, 5 + y);
            tile.Height = tile.AdjacentObjectCount = 0;
            tile.Flag.Composite = 0;
            const int slot = 5 + x + (5 + y) * MAP_CELL_W;
            if (slot < length) previous[y][x] = Map.Array[slot];
            Map.Array[slot] = &tile;
        }
        auto& route = search.Route;
        route.Capacity[SUBZONE_FINE] = 2;
        route.HierOnPath[SUBZONE_FINE] = std::make_unique<int[]>(2);
        AStarPathResult result;
        const Cell from(8,8), to(10,8);
        const auto run = [&](int width, bool hierarchical, int limit = 5) {
            search.SizeRegularGrid(width);
            search.Clear();
            route.HierOnPath[SUBZONE_FINE][1] = route.UniqueID;
            walker.checks = 0;
            auto* path = search.Find_Path_Regular(from, to, &walker, result, limit, hierarchical);
            return path && path->Length == 3 && path->Command[0] == FACING_E &&
                   path->Command[1] == FACING_E && path->Command[2] == FACING_NONE;
        };
        ids[9 + 8 * stride].SubzoneID[SUBZONE_FINE] = 1;
        ids[10 + 8 * stride].SubzoneID[SUBZONE_FINE] = 1;
        check(run(stride, true) && walker.checks == 2, "regular path filters zones and already visited cells");
        check(run(stride + 2, true), "different search stride retains map zone indexing");
        ids[9 + 8 * stride].SubzoneID[SUBZONE_FINE] = 0;
        check(!run(stride, true) && !walker.checks, "off-route neighbor is rejected");
        tiles[3][4].AdjacentObjectCount = 1;
        check(run(stride, true), "adjacent object retains the fine route exception");
        tiles[3][4].AdjacentObjectCount = 0;
        Map.CellSubzones = nullptr;
        check(run(stride, false), "unrestricted search does not need a zone table");
        walker.IsOnBridge = true;
        for (int i = 3; i <= 5; ++i) tiles[3][i].IsUnderBridge = true;
        check(run(stride, false) && search.RegularBridgeVisited[9 + 8 * stride] == search.UniqueID &&
              search.RegularVisited[9 + 8 * stride] != search.UniqueID, "bridge path uses separate stamps");
        walker.IsOnBridge = false;
        for (int i = 3; i <= 5; ++i) tiles[3][i].IsUnderBridge = false;
        search.Avoidance = AStarClass::AVOIDANCE_HARD;
        tiles[2][3].OccupierPtr = &blocker;
        blocker.LastPathingCell = from;
        // A full path need not have a sentinel. Repeated visits must toggle
        // the same cell in the same order and restore it on both exits.
        const int n = ARRAY_SIZE(blocker.Path);
        for (int i = 0; i < n; ++i) blocker.Path[i] = (i % 2 && i < n - 1) ? FACING_W : FACING_E;
        const auto clean = [&] {
            for (auto& row : tiles) for (auto& tile : row) if (tile.IsPredictedPath) return false;
            return true;
        };
        search.Apply_Path_Collision_Avoidance(&walker);
        check(tiles[3][5].IsPredictedPath, "last command in full blocker path contributes to prediction");
        search.Apply_Path_Collision_Avoidance(&walker);
        check(clean() && !run(stride, false, 1) && clean() && run(stride, false) && clean(),
              "avoidance marks restored after failure and success");
        tiles[2][3].OccupierPtr = nullptr;
        const auto previousAvoidance=search.Avoidance;
        search.Avoidance=AStarClass::AVOIDANCE_NONE;
        walker.admission=MOVE_MOVING_BLOCK;
        check(run(stride,false) && walker.checks>0,
            "E9 unchanged terrain still reads a current moving-block admission");
        walker.admission=MOVE_NO;
        check(!run(stride,false) && walker.checks>0,
            "E9 unchanged terrain cannot reuse earlier admission after a live rejection");
        walker.admission=MOVE_OK;
        check(run(stride,false) && walker.checks>0,
            "E9 a later requester observes reopened admission on the same static cells");
        const bool previousBridgeCost=search.IsAvoidBridges;
        search.IsAvoidBridges=false;
        {
            // Real, opposed movement hints form a cycle until one unit
            // changes its path. No topology edit or version bump is involved.
            Walker opposing;
            opposing.Class=&type;
            blocker.ObjectClass::Set_Coord(Coord(Cell(9,8)));
            opposing.ObjectClass::Set_Coord(Coord(Cell(10,8)));
            blocker.Speed=opposing.Speed=0.0;
            blocker.Path[0]=FACING_E;
            opposing.Path[0]=FACING_W;
            tiles[3][4].OccupierPtr=&blocker;
            tiles[3][5].OccupierPtr=&opposing;
            CellClass* origin=&tiles[3][3];
            CellClass* entry=&tiles[3][4];
            const auto price=[&](bool bridge) {
                return search.Get_Movement_Cost(&origin,&entry,bridge,MOVE_MOVING_BLOCK,&walker);
            };
            check(price(false)==4.0 && price(true)==1.0,
                  "E9 occupancy prediction bounds a live cycle and separates bridge from ground");
            opposing.Path[0]=FACING_NONE;
            check(price(false)==1.0,"E9 changing a blocker hint clears the same edge without a terrain edit");
            tiles[3][4].OccupierPtr=tiles[3][5].OccupierPtr=nullptr;
        }
        AStarEdgeChecks::Run([&](CellClass** from,CellClass** to,bool bridge,MoveType move,int mode,bool avoid) {
            search.Avoidance=static_cast<AStarClass::ObstacleAvoidanceType>(mode);
            search.IsAvoidBridges=avoid;
            return search.Get_Movement_Cost(from,to,bridge,move,&walker);
        },check);
        search.Avoidance=previousAvoidance;
        search.IsAvoidBridges=previousBridgeCost;
        for (int y = 0; y < 7; ++y) for (int x = 0; x < 7; ++x)
            Map.Array[5 + x + (5 + y) * MAP_CELL_W] = previous[y][x];
        Map.Array.Resize(length);
        Map.PlayRect = saved;
        Map.CellZoneCount = count;
        Map.CellSubzones = zones;
        std::puts("PASS E4 regular A*, bridge stamps and collision prediction");
    }
};
} // namespace YR::Tests

namespace {
using namespace YR::Common;
using namespace YR::ECS;

void Check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "ECS failure: %s\n", message);
        std::exit(1);
    }
}

struct TestIndex : Components<int> {
    void Sync(Entity e, const TechnoClass&) { Set(e, e.id); }
} members;
using Membership = Lifetime<members>;

int otherNotices = 0;
void OtherObject(const ObjectNotice&) noexcept { ++otherNotices; }
void OtherSystem(const ScenarioNotice& n) noexcept {
    if (n.event == ScenarioEvent::Ready)
        Check(ObserveSimulationObjects(20, OtherObject), "existing system owns object slot");
}

void Enter(UnitClass& unit) {
    unit.IsActive = true;
    Engine::WorldChange entry(unit, ObjectEvent::EnteredWorld);
    unit.IsInLimbo = false;
    entry.Commit();
}

void Leave(UnitClass& unit) {
    Engine::WorldChange exit(unit, ObjectEvent::LeftWorld);
    unit.IsInLimbo = true;
    exit.Commit();
}

void ThreatBounds() {
    const auto previous = Map.PlayRect;
    const int length = Map.Array.Length();
    Map.Array.Resize(MAP_CELL_TOTAL);
    // Exhaustively compare small rectangular theaters with the native
    // diamond predicate. Only the four extrema are needed for each square.
    for (Rect rect : {Rect(0,0,16,9), Rect(0,0,13,19)}) {
        Map.PlayRect = rect;
        for (int y = -1; y <= 34; ++y) for (int x = -1; x <= 34; ++x) {
            for (int r = 0; r <= 10; ++r) {
                bool inside = true;
                for (int dx : {-r, r}) for (int dy : {-r, r})
                    inside &= Map.In_Radar(Cell(x + dx, y + dy));
                Check(ThreatWindow::Interior(Map, Cell(x,y), r + 1) == inside,
                    "range boundaries match native radar including asymmetric edges");
            }
        }
    }
    const Cell center(10,10);
    Check(!ThreatWindow::Interior(Map, center, 0) && !ThreatWindow::Interior(Map, center, INT_MAX),
        "degenerate and oversized ranges cannot index the grid directly");
    const int slot = center.X + center.Y * MAP_CELL_H;
    auto* saved = slot < length ? Map.Array[slot] : nullptr;
    const Cell invalid = InvalidCell.CellID;
    CellClass tile;
    tile.Land = LAND_WATER;
    Check(WaterOrBeach(tile), "target in water");
    tile.Land = LAND_BEACH;
    Check(WaterOrBeach(tile), "target on beach");
    tile.Land = LAND_CLEAR;
    Check(!WaterOrBeach(tile), "land target does not retain water classification");
    tile.CellID = center;
    const ThreatWindow window(Map, center, 2);
    Map.Array[slot] = &tile;
    Check(window.Lookup(Map, center) == &tile, "interior lookup sees live cell");
    Map.Array[slot] = nullptr;
    Check(window.Lookup(Map, center) == &InvalidCell && InvalidCell.CellID == center,
        "sparse map retains native invalid cell semantics");
    const ThreatWindow edge(Map, Cell(6,7), 2);
    Check(!edge.Lookup(Map, Cell(6,7)), "outside diamond has no target");
    Map.Array[slot] = saved;
    InvalidCell.CellID = invalid;
    Map.Array.Resize(length);
    Map.PlayRect = previous;
    std::puts("PASS E4 targeting bounds and live cell fallback");
}

void GlobalTargets() {
    namespace Batch = YR::ECS::ThreatBatch;
    // Cover every first mismatch, including unequal upper address halves.
    constexpr Batch::Key same = 0xabcd0123fedc7654ull;
    Batch::Key keys[Batch::Width];
    for (unsigned pattern = 0; pattern < (1u << Batch::Width); ++pattern) {
        for (const int shift : {0, 32}) {
            for (int i = 0; i < Batch::Width; ++i)
                keys[i] = same ^ (Batch::Key((pattern >> i) & 1u) << shift);
            const int expected = Batch::Scalar(keys, same);
            Check(Batch::Sse2(keys, same) == expected, "SSE2 preserves first mismatch");
#ifdef YR_ECS_THREAT_DISPATCH
            if (Batch::useAvx2) Check(Batch::Avx2(keys, same) == expected, "AVX2 preserves first mismatch");
#endif
        }
    }
#ifdef YR_ECS_THREAT_DISPATCH
    std::printf("PASS E4 owner prefix dispatch %s\n", Batch::useAvx2 ? "AVX2" : "SSE2");
#endif
    HouseTypeClass country("E4_COUNTRY");
    HouseClass owner(&country), opponent(&country);
    owner.Enemy = opponent.HeapID;
    BuildingTypeClass type("E4_SCANNER");
    WeaponTypeClass weapon("E4_WEAPON");
    type.Weapons[0].Weapon = &weapon;
    struct Scanner final : BuildingClass {
        mutable int candidates{}, reads{}, fireChecks{};
        int selected{};
        mutable AbstractClass* last{};
        UnitClass* capture{};
        int What_Weapon_Should_I_Use(AbstractClass* target) const override {
            ++candidates;
            last = target;
            if (capture) capture->House = target->Owner_HouseClass();
            return selected;
        }
        WeaponDataStruct const* Get_Class_Weapon_Data(int slot) const override {
            ++reads;
            return BuildingClass::Get_Class_Weapon_Data(slot);
        }
        int GetFireErrorWithoutRange(AbstractClass*, int) const override { ++fireChecks; return 5; }
        ~Scanner() override { House = nullptr; Class = nullptr; IsInLimbo = true; }
    } scanner;
    scanner.House = &owner;
    scanner.Class = &type;
    scanner.Layer = LAYER_NONE;
    // SDK target validation requires a live type even for the selection spy.
    UnitTypeClass victim("E4_VICTIM");
    UnitClass first, hostile, last;
    first.Class = hostile.Class = last.Class = &victim;
    first.House = last.House = &owner;
    hostile.House = &opponent;
    first.Layer = hostile.Layer = last.Layer = LAYER_GROUND;
    const auto scan = [&](int expected, AbstractClass* target, bool onlyEnemy = false) {
        scanner.candidates = scanner.reads = 0;
        scanner.last = nullptr;
        scanner.TechnoClass::Greatest_Threat(THREAT_VEHICLES, COORD_NONE, onlyEnemy);
        return scanner.candidates == expected && scanner.last == target;
    };
    weapon.Attack = 20;
    weapon.AmbientDamage = 0;
    Check(scan(1, &hostile), "global offensive search excludes allies");
    const int reads = scanner.reads;
    last.Layer = LAYER_NONE;
    Check(scan(1, &hostile) && reads == scanner.reads, "allies share one damage lookup within this search");
    last.Layer = LAYER_GROUND;
    weapon.Attack = -20;
    Check(scan(3, &last) && scan(1, &hostile, true), "repair and only-enemy policy are live on the next search");
    weapon.Attack = 20;
    type.AttackFriendlies = true;
    Check(scan(3, &last), "friendly fire preserves native candidate order");
    type.AttackFriendlies = false;
    first.House = &opponent;
    Check(scan(2, &hostile), "ownership change needs no index invalidation");
    first.House = &owner;
    victim.Armor = ARMOR_STEEL;
    hostile.EstimatedHealth = 10;
    WarheadTypeClass warhead("E4_WH");
    weapon.WarheadPtr = &warhead;
    warhead.ArmorFlags[ARMOR_STEEL] = AresArmor::Force;
    const auto savedMask = GameExtensions::Counters::mask;
    GameExtensions::Counters::mask = 0;
    const auto fires = [&](int expected) {
        scanner.fireChecks = 0;
        return scan(1, &hostile) && scanner.fireChecks == expected;
    };
    Check(fires(0), "force-fire only armor skips passive fire checks");
    GameExtensions::Counters::mask = 1u << YR_CT_CAN_FIRE;
    Check(fires(1), "active fire counters keep original callback order");
    GameExtensions::Counters::mask = 0;
    WeaponTypeClass secondary("E4_SECONDARY");
    WarheadTypeClass alternative("E4_ALT");
    alternative.ArmorFlags[ARMOR_STEEL] = AresArmor::Passive;
    secondary.WarheadPtr = &alternative;
    type.Weapons[1].Weapon = &secondary;
    scanner.selected = 1;
    Check(fires(1), "selected secondary can acquire independently of primary");
    type.VHPScan = 2;
    hostile.EstimatedHealth = 0;
    Check(fires(0), "strict estimated health rejection skips fire checks");
    type.VHPScan = 1;
    Check(fires(1), "weighted health scan still checks target");
    GameExtensions::Counters::mask = savedMask;
    first.Class = hostile.Class = last.Class = nullptr;
    type.Weapons[1].Weapon = nullptr;
    weapon.WarheadPtr = nullptr;
    std::puts("PASS E4 passive targeting, selected slot, health and counter ordering");
    first.House = hostile.House = last.House = nullptr;
    first.Layer = hostile.Layer = last.Layer = LAYER_NONE;
    scanner.selected = 0;
    UnitClass group[19];
    for (auto& u : group) {
        u.Class = &victim;
        u.House = &owner;
        u.Layer = LAYER_GROUND;
    }
    for (int i = 0; i < 19; ++i) {
        group[i].House = &opponent;
        Check(scan(1, &group[i]), "global search keeps hostile at every lane and tail");
        group[i].House = &owner;
    }
    group[2].House = &opponent;
    scanner.capture = &group[6];
    Check(scan(2, &group[6]), "scoring can change a later owner in the same batch");
    scanner.capture = nullptr;
    group[2].Layer = LAYER_NONE;
    Check(scan(1, &group[6], true), "ground filter and enemy-only scan after capture");
    weapon.Attack = -20;
    Check(scan(18, &group[18]), "repair scan preserves all eligible allies");
    for (auto& u : group) {
        u.Class = nullptr;
        u.House = nullptr;
        u.Layer = LAYER_NONE;
    }
    std::puts("PASS E4 owner prefix lanes, tail and same-search capture");
    std::puts("PASS E4 global target policy, weapon changes, ownership and order");
}

#include "ecs/railgun_check.inc"

void Lifecycle() {
    Check(Membership::Install(20) && !Membership::Install(21), "install exactly once");
    Engine::Transition start(Phase::Initializing);
    Check(start.Begin(GAME_NORMAL), "begin scenario");
    start.Commit();
    Check(Membership::Active(), "attach on ready");
    {
        UnitClass first, other;
        const auto a = Reference(first), b = Reference(other);
        Check(members.Size() == 2 && members.Get(a) && members.Get(b), "creation notifications");
        auto wrong = b;
        wrong.kind = RTTI_INFANTRY;
        Check(!members.Set(wrong, 3) && !members.Erase(wrong) && !members.Get(wrong) &&
              !members.Set({}, 4), "reject wrong class and invalid handle");
        Check(members.Set(b, 42) && members.Size() == 2, "update in place");
        Enter(first);
        Leave(first);
        Check(!members.Get(a) && members.Size() == 1 && members.Get(b) && *members.Get(b) == 42,
              "departure repairs swapped slot");
        Enter(first);
        Check(members.Get(a) && members.Size() == 2, "reentry");
        Check(TargetTracker.Remove_Index(a.id) && TargetTracker.Add_Index(a.id, &first),
              "reuse tracker ID and address");
        const auto replacement = Reference(first);
        Check(!Same(a, replacement) && !members.Get(a) && !members.Set(a, 99) &&
              members.Set(replacement, 23) && !members.Erase(a) && members.Size() == 2,
              "late notification cannot erase replacement");
        { Engine::Transition rejected(Phase::Loading); }
        Check(Membership::Active() && members.Get(replacement) && *members.Get(replacement) == 23,
              "preflight rejection preserves current index");
        Leave(first);
    }
    Check(!members.Size(), "native destruction and duplicate removal");
    {
        UnitClass unit;
        const auto old = Reference(unit);
        Engine::Transition load(Phase::Loading);
        Check(members.Get(old) && load.Begin(GAME_NORMAL) && !members.Size() && !Membership::Active(),
              "retire before load");
        load.Commit();
        Check(Membership::Active() && !members.Set(old, 1), "stale generation after restore");
        const auto restored = Reference(unit);
        members.Sync(restored, unit);
        Check(!members.Erase(old) && members.Get(restored), "rebuild from known restored object");
        { Engine::Transition failed(Phase::Loading); Check(failed.Begin(GAME_NORMAL), "begin failed load"); }
        Check(!Membership::Active() && members.Size() == 0 && Scenario().phase == Phase::Idle,
              "failed restore leaves no components");
    }
    Check(Membership::Uninstall(), "detach scenario observer");
    Check(ObserveScenario(19, OtherSystem) && Membership::Install(20), "install competing observers");
    Engine::Transition clash(Phase::Initializing);
    Check(clash.Begin(GAME_NORMAL), "begin competing scenario");
    clash.Commit();
    Check(!Membership::Active() && Membership::Uninstall(), "occupied object slot disables index");
    { UnitClass unit; }
    Check(otherNotices == 2 && !members.Size(), "failed install preserves existing observer");
    Check(StopObservingScenario(19, OtherSystem), "detach competing observer");
    Engine::Retire();
    std::puts("PASS ECS lifetime and compact component storage");
}
ShieldDeadlines deadlines;
using TimerLifetime = Lifetime<deadlines>;

void TimerChanges() {
    Check(TimerLifetime::Install(20), "attach timer observer");
    Engine::Transition start(Phase::Initializing);
    Check(start.Begin(GAME_NORMAL), "begin timer scenario");
    start.Commit();
    Check(TimerLifetime::Active(), "timer observer active");
    {
        UnitClass unit;
        const auto ref = Reference(unit);
        unit.Strength = 10;
        int due=0, frozenAt=-1;
        const ShieldClock clock{due, frozenAt};
        frozenAt = 3; // already frozen when loaded
        due = INT_MAX - 1;
        clock.Observe(7, true);
        Check(clock.Waiting(INT_MAX) && !clock.Ready(INT_MAX), "frozen clock blocks even a due shield");
        clock.Observe(8, false);
        Check(due == INT_MAX && clock.Waiting(INT_MAX - 1) && clock.Ready(INT_MAX),
              "thaw saturates a restored clock near INT_MAX");
        due = 0;
        clock.Observe(9, true);
        clock.Observe(10, false);
        Check(!due && clock.Waiting(10) && !clock.Ready(10), "thaw never arms an idle clock");
        Check(!EffectInputs::MayDiscard(unit, EffectInputs::Conditional),
              "passive watches without an active condition can sleep");
        unit.TarCom = &unit;
        Check(EffectInputs::MayDiscard(unit, EffectInputs::TargetRange) &&
              !EffectInputs::MayDiscard(unit, YR_AE_DRAIN | YR_AE_SELL), "wake only subscribed conditions");
        unit.TarCom = nullptr;
        unit.ShieldData.Timers.Respawn = {0,100};
        unit.IsInLimbo = true;
        Enter(unit);
        Check(deadlines.Size() == 1, "entry restores timer");
        HouseTypeClass first("ECS_FIRST"), second("ECS_SECOND");
        HouseClass from(&first), to(&second);
        unit.House = &from;
        Engine::OwnerTransfer transfer(unit, &to);
        unit.House = &to;
        transfer.Commit();
        Check(deadlines.Size() == 1 && deadlines.Get(ref) && *deadlines.Get(ref) == 100,
              "owner transfer retains pending time");
        unit.House = nullptr;
        Leave(unit);
        Check(!deadlines.Size(), "suspend while absent");
        Enter(unit);
        int seen = 0;
        const auto note = [&](Entity e) { Check(Same(e, ref), "timer owner"); ++seen; };
        deadlines.VisitDue(99, note);
        Check(!seen, "early timer");
        deadlines.VisitDue(100, note);
        Check(seen == 1, "due on reentry");
        unit.ShieldData.Timers.Respawn = {0,150};
        deadlines.VisitDue(100, note);
        Check(seen == 1, "ignore stale cached deadline");
        for (int i = 0; i < 10000; ++i) {
            unit.ShieldData.Timers.Respawn = {0,i + 1};
            deadlines.Sync(ref, unit);
        }
        Check(deadlines.Size() == 1, "repeated hits have bounded storage");
        unit.ShieldData.Timers.Respawn = {0,0};
        deadlines.Sync(ref, unit);
        Check(!deadlines.Size(), "cancel full shield");
        unit.ShieldData.Timers.Respawn = {0,INT_MAX};
        deadlines.Sync(ref, unit);
        deadlines.VisitDue(INT_MAX, note);
        Check(seen == 2, "saturated deadline");
    }
    Check(!deadlines.Size(), "remove pending timer on destruction");
    {
        Engine::Transition load(Phase::Loading);
        Check(load.Begin(GAME_NORMAL), "load roster without creation callbacks");
        UnitClass live, absent, dead, full;
        for (auto* actor : {&live, &absent, &dead, &full}) {
            actor->ShieldData.Timers.Respawn = {0,90};
            actor->Strength = 10;
            actor->IsInLimbo = false;
        }
        absent.IsInLimbo = true;
        dead.Strength = 0;
        full.ShieldData.Timers.Respawn = {0,0};
        Check(!deadlines.Size(), "do not publish partially restored timers");
        load.Commit();
        const auto active = Reference(live);
        Check(deadlines.Size() == 1 && deadlines.Get(active) && *deadlines.Get(active) == 90,
              "committed roster filters dead, full and absent timers");
        Enter(absent);
        Check(deadlines.Size() == 2, "reenter after restore");
        { Engine::Transition rejected(Phase::Loading); }
        Check(deadlines.Size() == 2 && deadlines.Get(active), "preflight preserves timers");
        { Engine::Transition failure(Phase::Loading); Check(failure.Begin(GAME_NORMAL), "load retry"); }
        Check(!deadlines.Size() && !TimerLifetime::Active(), "discard failed restore");
    }
    Check(TimerLifetime::Uninstall(), "remove live timer observer");
    Engine::Retire();
}

// Replay identical writes in each strategy. There is no second simulation.
// The full pass deliberately isolates the timer check from an existing unit
// tick. Its cost is not the incremental saving available in a live game.
constexpr int population = 2048, frames = 1800;
struct Change { int unit, due; };
using Trace = std::vector<std::vector<Change>>;
using Output = std::vector<std::vector<int>>;

Trace MakeTrace(int active, bool burst) {
    Trace trace(frames);
    for (int i = 0; i < active; ++i) {
        int due = 1 + (burst ? 0 : i % 45);
        trace[0].push_back({i, due});
        // Mix simultaneous expirations, early restarts, cancellations and
        // reinstallations. Changes occur before each frame's candidate read.
        for (int f = due + 1; f < frames; f += 45) {
            trace[f].push_back({i, f + 44});
            if (i % 5 == 0 && f + 9 < frames) trace[f + 9].push_back({i, f + 46});
            if (i % 7 == 0 && f + 17 < frames) trace[f + 17].push_back({i, 0});
        }
    }
    return trace;
}

struct FullPass {};
template<class Strategy>
double Replay(UnitClass* units, const std::vector<Entity>& refs, const Trace& trace, Output& out) {
    constexpr bool full = std::is_same_v<Strategy, FullPass>;
    Strategy timers;
    for (auto& row : out) row.clear();
    const auto start = std::chrono::steady_clock::now();
    for (int f = 0; f < frames; ++f) {
        for (const auto& change : trace[f]) {
            auto& u = units[change.unit];
            u.ShieldData.Timers.Respawn = {0,change.due};
            if constexpr (!full) timers.Sync(refs[change.unit], u);
        }
        if constexpr (full) {
            for (int i = 0; i < population; ++i) {
                const auto& u = units[i];
                if (!u.IsInLimbo && u.Strength > 0 && u.ShieldDeadline() && u.ShieldDeadline() <= f)
                    out[f].push_back(refs[i].id);
            }
        } else {
            timers.VisitDue(f, [&](Entity e) { out[f].push_back(e.id); });
        }
    }
    const auto end = std::chrono::steady_clock::now();
    // Sorting is for exact, order-independent test comparison only.
    for (auto& row : out) std::sort(row.begin(), row.end());
    return std::chrono::duration<double, std::micro>(end - start).count() / frames;
}

void CompareTimers() {
    Engine::Transition start(Phase::Initializing);
    Check(start.Begin(GAME_NORMAL), "begin comparison");
    start.Commit();
    auto units = std::make_unique<UnitClass[]>(population);
    std::vector<Entity> refs(population);
    for (int i = 0; i < population; ++i) {
        auto& unit = units[i];
        refs[i] = Reference(unit);
        Check(refs[i].registration != 0, "benchmark registration");
        unit.IsInLimbo = false;
        unit.Strength = 10;
        unit.ShieldData.Timers.Respawn = {0,0};
    }
    struct Case { int active; bool burst; };
    for (const auto [active, burst] : {Case{0,false}, Case{32,false}, Case{1024,false}, Case{1024,true}}) {
        const auto trace = MakeTrace(active, burst);
        Output expected(frames), actual(frames);
        // Warm all strategies and retain only the output buffers. Each timed
        // run builds its own empty index, including insertion and resize costs.
        Replay<FullPass>(units.get(), refs, trace, expected);
        Replay<ShieldTimers<false>>(units.get(), refs, trace, actual);
        Check(actual == expected, "compact warmup");
        Replay<ShieldDeadlines>(units.get(), refs, trace, actual);
        Check(actual == expected, "heap warmup");
        double full[5], list[5], heap[5];
        for (int run = 0; run < 5; ++run) {
            for (int step = 0; step < 3; ++step) {
                switch ((run + step) % 3) {
                case 0: full[run] = Replay<FullPass>(units.get(), refs, trace, actual); break;
                case 1: list[run] = Replay<ShieldTimers<false>>(units.get(), refs, trace, actual); break;
                case 2: heap[run] = Replay<ShieldDeadlines>(units.get(), refs, trace, actual); break;
                }
                Check(actual == expected, "candidate identities and multiplicity match every frame");
            }
        }
        const auto median = [](double (&samples)[5]) {
            std::sort(samples, samples + 5);
            return samples[2];
        };
        std::printf("PASS ECS %d units, %d timers (%s), %d frames, median us/frame: full %.3f list %.3f heap %.3f\n",
            population, active, burst ? "burst" : "spread", frames, median(full), median(list), median(heap));
    }
    units.reset();
    Engine::Retire();
}
} // namespace

int main() {
    RulesClass rules;
    Rule = &rules;
    ScenarioClass scenario;
    Scen = &scenario;
    ThreatBounds();
    GlobalTargets();
    YR::Tests::AStarCapacity::Regular(Check);
    CompareRailgun();
    Lifecycle();
    TimerChanges();
    CompareTimers();
    return 0;
}
