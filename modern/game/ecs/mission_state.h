// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/common_orders.h"
#include "game/factory_defense.h"
#include "game/ecs/callback_registration.h"
#include <type_traits>

namespace YR::ECS {
// Mission IDs are native array indices. NONE is meaningful for an empty
// queue or a direct reset, but can never be used as a control table index.
struct MissionPolicy {
    static constexpr bool Valid(MissionType id) {
        return unsigned(id)<unsigned(MISSION_COUNT);
    }
    static constexpr bool Request(MissionType id) {
        return id==MISSION_NONE || Valid(id);
    }
    static constexpr bool Flight(MissionType id) {
        return id==MISSION_RETREAT || id==MISSION_PARADROP_APPROACH || id==MISSION_PARADROP_OVERFLY ||
            id==MISSION_SPYPLANE_APPROACH || id==MISSION_SPYPLANE_OVERFLY;
    }
    static constexpr bool Aircraft(MissionType current,MissionType request,bool airstrike) {
        return airstrike || !Flight(current) || Flight(request);
    }
    static bool Accepts(const MissionClass& actor,MissionType request) {
        return Request(request) && Common::Orders::Accepts(actor,request);
    }
    static bool Cancelled(const MissionClass& actor) {
        // A new object can legitimately start its placement mission in limbo.
        return Common::Orders::Settled(actor) ||
            (actor.Is_Techno() && !actor.IsInLimbo && (!actor.IsActive || actor.Strength<=0));
    }
};

// Borrow the existing state. Save/load, CRCs, plugins and the simulation read
// these exact fields. There is no shadow queue or additional object lifetime.
struct MissionState {
    enum class Event { Begin, Cancel, Override, Resume };
    using Clock=CDTimerClass<FrameTimerClass>;
    MissionClass& actor;
    Clock& timer;

    static void Notice(const MissionClass& unit,MissionType previous,Event event);
    static void EndDeploy(const MissionClass& unit);

    void Begin(MissionType next,int frame,bool queued) const {
        const auto previous=actor.CurrentMission;
        if (previous==MISSION_UNLOAD && actor.RTTI==RTTI_UNIT) EndDeploy(actor);
        actor.CurrentMission=next;
        actor.MissionQueue=MISSION_NONE;
        actor.IsMissionUnloadStandby=false;
        actor.Status=0;
        actor.CurrentMissionStartTime=frame;
        actor.MissionAccumulateTime=0;
        timer=0;
        if (queued || next!=previous) Notice(actor,previous,Event::Begin);
    }
    void Set(MissionType next,int frame) const {
        if (!MissionPolicy::Request(next) ||
            (actor.CurrentMission==MISSION_WAIT && next==MISSION_GUARD)) return;
        Begin(next,frame,false);
    }
    bool Commence(int frame) const {
        const auto next=actor.MissionQueue;
        if (next==MISSION_NONE) return false;
        if (!MissionPolicy::Valid(next) || MissionPolicy::Cancelled(actor)) {
            actor.MissionQueue=MISSION_NONE;
            Notice(actor,next,Event::Cancel);
            return false;
        }
        Begin(next,frame,true);
        return true;
    }
    static void Queue(MissionClass& unit,MissionType request,bool start) {
        if (!MissionPolicy::Accepts(unit,request)) return;
        if (request==MISSION_ATTACK &&
            (unit.MissionQueue==MISSION_UNLOAD || unit.CurrentMission==MISSION_UNLOAD) &&
            FactoryDefense::Armed(unit)) return;
        if (request!=MISSION_NONE && (request!=unit.CurrentMission ||
            (unit.MissionQueue!=request && unit.MissionQueue!=MISSION_NONE))) {
            unit.MissionQueue=request;
            unit.IsMissionUnloadStandby=false;
        }
        // Even an empty request can start an earlier order. Use the virtual
        // callbacks so aircraft locks and unit-specific readiness still apply.
        if (start && unit.Ready_To_Next_Mission()) unit.Commence();
    }

    static void AssignLinks(FootClass& unit,AbstractClass* target,AbstractClass* destination) {
        const auto expected=unit.CurrentMission;
        const bool active=unit.IsActive;
        const bool placed=!unit.IsInLimbo;
        const CallbackRegistration change(unit,TargetTracker);
        // Cell destinations have no Techno registration. Only take the ID
        // of dynamic destinations before the virtual target assignment.
        const int key=destination && destination->Is_Techno() ? destination->ID : 0;
        unit.Assign_Target(target);
        if (!change.Current(TargetTracker) || unit.CurrentMission!=expected ||
            (active && !unit.IsActive) || (placed && unit.IsInLimbo) || Common::Orders::Settled(unit) ||
            !change.Current(TargetTracker,destination,key)) return;
        unit.Assign_Destination(destination);
    }
    // Admit once, before changing either the pending mission or its links.
    // Keep the native notice between mission assignment and target writes.
    template<class Actor>
    static void Override(Actor& unit,MissionType request,AbstractClass* target,AbstractClass* destination) {
        if (!MissionPolicy::Accepts(unit,request)) return;
        if constexpr (std::is_base_of_v<FootClass,Actor>) unit.SuspendedNavCom=unit.NavCom;
        if constexpr (std::is_base_of_v<TechnoClass,Actor>) unit.SuspendedTarCom=unit.TarCom;
        const auto previous=unit.CurrentMission;
        unit.SuspendedMission=unit.MissionQueue!=MISSION_NONE ? unit.MissionQueue : previous;
        unit.CurrentMission=request;
        unit.IsMissionUnloadStandby=false;
        Notice(unit,previous,Event::Override);
        if constexpr (std::is_base_of_v<FootClass,Actor>) {
            AssignLinks(unit,target,destination);
        } else if constexpr (std::is_base_of_v<TechnoClass,Actor>) unit.Assign_Target(target);
    }
    template<class Actor>
    static bool Resume(Actor& unit) {
        if (!MissionPolicy::Valid(unit.SuspendedMission) || Common::Orders::Settled(unit)) return false;
        const auto previous=unit.CurrentMission;
        unit.CurrentMission=unit.SuspendedMission;
        unit.SuspendedMission=MISSION_NONE;
        Notice(unit,previous,Event::Resume);
        unit.IsMissionUnloadStandby=false;
        if constexpr (std::is_base_of_v<FootClass,Actor>) {
            AssignLinks(unit,unit.SuspendedTarCom,unit.SuspendedNavCom);
        } else if constexpr (std::is_base_of_v<TechnoClass,Actor>) unit.Assign_Target(unit.SuspendedTarCom);
        return true;
    }
};
}
