// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "aircraft.h"
#include "airstrike.h"
#include "spawnmgr.h"
#include "team.h"
#include "temporal.h"

namespace YR::ECS {
// Losing an attack target is narrower than Detach. A cell can still be a
// navigation goal, a controller can have a different queued target, and a
// live airstrike can legitimately keep its designator.
struct TargetRelease final {
    static void Run(AbstractClass& target);

    template<class Current>
    static void Restore(TechnoClass& actor, const AbstractClass* target, Current current) {
        actor.Restore_Mission();
        if (!current()) return;
        if (actor.Fetch_RTTI() == RTTI_AIRCRAFT && actor.CurrentMission == MISSION_PATROL) {
            actor.Status = 0;
            static_cast<AircraftClass&>(actor).IsLockedStraight = false;
        }
        if (actor.TarCom == target) actor.Assign_Target(nullptr);
    }

    // Return true if we entered native code that could change the index.
    // Pointer setters alone only enqueue their owner and do not erase edges.
    template<class Current>
    static bool Release(TechnoClass& actor, AbstractClass* target, TechnoClass* self, Current current) {
        const bool keep = self && actor.Airstrike && actor.Airstrike->Target == target &&
            self->Strength > 0 && self->IsActive;
        if (!keep && actor.SuspendedTarCom == target) actor.SuspendedTarCom = nullptr;
        bool called = false;
        if (self && actor.TemporalImUsing && actor.TemporalImUsing->Target == self) {
            actor.TemporalImUsing->LetGo();
            if (!current()) return true;
            called = true;
        }
        if (auto* manager = actor.SpawnManager) {
            if (manager->Target == target) {
                manager->ResetTarget();
                if (!current()) return true;
                called = true;
            } else if (manager->NewTarget == target) {
                manager->NewTarget = nullptr;
                YR_LINKS_CHANGED(&actor);
            }
        }
        if (keep || actor.TarCom != target) return called;
        Restore(actor, target, current);
        return true;
    }

    static void Forget(TeamClass& team, const AbstractClass* target) {
        if (team.MissionTarget == target) team.MissionTarget = nullptr;
        if (team.Target == target) team.Target = nullptr;
    }
};
}
