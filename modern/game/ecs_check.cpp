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
#include "game/extensions/counter_runtime.h"
#include "game/engine_scenario.h"
#include "game/engine_lifetime.h"
#include "game/ecs/lifetime.h"
#include "game/ecs/shield_deadlines.h"
#include "game/ecs/threat_query.h"
#include <algorithm>
#include <chrono>
#include <memory>
#include <cstdio>
#include <cstdlib>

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
        int What_Weapon_Should_I_Use(AbstractClass* target) const override {
            ++candidates;
            last = target;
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
    UnitClass first, hostile, last;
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
    UnitTypeClass victim("E4_VICTIM");
    victim.Armor = ARMOR_STEEL;
    hostile.Class = &victim;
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
    hostile.Class = nullptr;
    type.Weapons[1].Weapon = nullptr;
    weapon.WarheadPtr = nullptr;
    std::puts("PASS E4 passive targeting, selected slot, health and counter ordering");
    first.House = hostile.House = last.House = nullptr;
    first.Layer = hostile.Layer = last.Layer = LAYER_NONE;
    std::puts("PASS E4 global target policy, weapon changes, ownership and order");
}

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
        unit.ShieldDue = 100;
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
        unit.ShieldDue = 150;
        deadlines.VisitDue(100, note);
        Check(seen == 1, "ignore stale cached deadline");
        for (int i = 0; i < 10000; ++i) {
            unit.ShieldDue = i + 1;
            deadlines.Sync(ref, unit);
        }
        Check(deadlines.Size() == 1, "repeated hits have bounded storage");
        unit.ShieldDue = 0;
        deadlines.Sync(ref, unit);
        Check(!deadlines.Size(), "cancel full shield");
        unit.ShieldDue = INT_MAX;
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
            actor->ShieldDue = 90;
            actor->Strength = 10;
            actor->IsInLimbo = false;
        }
        absent.IsInLimbo = true;
        dead.Strength = 0;
        full.ShieldDue = 0;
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
            u.ShieldDue = change.due;
            if constexpr (!full) timers.Sync(refs[change.unit], u);
        }
        if constexpr (full) {
            for (int i = 0; i < population; ++i) {
                const auto& u = units[i];
                if (!u.IsInLimbo && u.Strength > 0 && u.ShieldDue && u.ShieldDue <= f)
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
        unit.ShieldDue = 0;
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
    Lifecycle();
    TimerChanges();
    CompareTimers();
    return 0;
}
