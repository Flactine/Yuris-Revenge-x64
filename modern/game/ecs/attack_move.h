// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/ecs/mission_state.h"

namespace YR::ECS {
// The durable attack-move order and an incidental weapon target are separate.
// A ground destination and an explicit primary target are mutually exclusive.
struct AttackMove {
    template<class Order>
    static int Receive(FootClass& unit,const Order& order) {
        if (order.Mission!=MISSION_ATTACK_MOVE) {
            unit.ClearMegaMissionData();
            return order.Mission;
        }
        const bool move=order.Destination.Is_Valid();
        const bool attack=order.Target.Is_Valid();
        if (!unit.CanAttackOnTheMove()) {
            unit.ClearMegaMissionData();
            return attack ? MISSION_ATTACK : MISSION_MOVE;
        }
        auto* goal=move ? order.Destination.As_Abstract() : attack ? order.Target.As_Abstract() : nullptr;
        if (goal) {
            unit.HasAttackMoveTarget=false;
            unit.MegaMission=MISSION_ATTACK_MOVE;
            unit.MegaDestination=move ? goal : nullptr;
            unit.MegaTarget=move ? nullptr : goal;
        } else unit.ClearMegaMissionData();
        if (move) return MISSION_MOVE;
        return attack ? MISSION_ATTACK : MISSION_ATTACK_MOVE;
    }

    // The order is only borrowed across a synchronous callback. A replacement
    // command or a reused goal cannot receive the old command's follow-up.
    struct Order {
        CallbackRegistration subject;
        AbstractClass* destination;
        AbstractClass* target;
        int key;
        bool placed;
        explicit Order(const FootClass& unit) : subject(unit,TargetTracker),
            destination(unit.MegaDestination),target(unit.MegaTarget),
            key(Goal() && Goal()->Is_Techno() ? Goal()->ID : 0),placed(!unit.IsInLimbo) {}
        AbstractClass* Goal() const noexcept { return destination ? destination : target; }
        bool Current(const FootClass& unit) const {
            return subject.Current(TargetTracker) && unit.IsActive && unit.Strength>0 &&
                (!placed || !unit.IsInLimbo) && !unit.DestructionSettled && unit.MegaMission==MISSION_ATTACK_MOVE &&
                unit.MegaDestination==destination && unit.MegaTarget==target &&
                subject.Current(TargetTracker,Goal(),key);
        }
    };

    static bool Resume(FootClass& unit) {
        unit.HasAttackMoveTarget=false;
        const Order order(unit);
        if (!order.Goal()) {
            unit.ClearMegaMissionData();
            return false;
        }
        const auto mission=order.destination ? MISSION_MOVE : MISSION_ATTACK;
        if (!MissionPolicy::Accepts(unit,mission) || !order.Current(unit) || unit.IsInLimbo) return false;
        unit.QueueMission(mission,true);
        if (!order.Current(unit) || unit.IsInLimbo ||
            (unit.MissionQueue!=mission && unit.CurrentMission!=mission)) return false;
        if (order.destination) unit.Assign_Destination(order.destination,true);
        else unit.Assign_Target(order.target);
        return order.Current(unit);
    }
    static bool Refresh(FootClass& unit) {
        if (unit.MegaMission!=MISSION_ATTACK_MOVE) return false;
        if (unit.HasAttackMoveTarget || unit.Get_Mission()==MISSION_GUARD) {
            unit.HasAttackMoveTarget=false;
            return unit.ContinueMegaMission();
        }
        unit.ClearMegaMissionData();
        return false;
    }
    static void Update(FootClass& unit);
};
}
