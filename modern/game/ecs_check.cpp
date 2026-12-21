// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "unit.h"
#include "unittype.h"
#include "game/engine_scenario.h"
#include "game/engine_lifetime.h"
#include "game/ecs/lifetime.h"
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
    std::puts("PASS ECS lifetime and compact component storage");
}
} // namespace

int main() {
    RulesClass rules;
    Rule = &rules;
    ScenarioClass scenario;
    Scen = &scenario;
    Lifecycle();
    return 0;
}
