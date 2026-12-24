// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_load.h"
#include "game/extensions/team_load_api.h"
#include "script.h"
#include "team.h"
#include "teamtype.h"

static void CheckTeamLoad(HouseClass& player)
{
    namespace Load = GameExtensions::TeamLoad;
    Verify(Load::Available(), "10103 native transport service");
    {
        CCINIClass map;
        ScriptTypeClass type("P5LOAD");
        map.Put_String(type.Name(), "Name", "Load passengers");
        map.Put_String(type.Name(), "0", "10103,0");
        Verify(type.Read_INI(map) && type.MissionCount == 1, "10103 native script parser");
        ScriptClass script(&type);
        TeamTypeClass group("P5LGRP");
        TeamClass empty(nullptr, &player);
        empty.Class = &group;
        empty.Script = &script;
        empty.IsAltered = empty.IsUnderStrength = false;
        empty.IsMoving = empty.IsFullStrength = true;
        empty.AI();
        Verify(empty.IsNextMission, "10103 empty team advances through native dispatch");
        empty.Script = nullptr;
        empty.Class = nullptr;
    }
    struct Actor final : UnitClass {
        bool airborne{};
        int orders{};
        bool In_Air() const override { return airborne; }
        void Assign_Target(AbstractClass* target) override { TarCom = target; }
        void Assign_Destination(AbstractClass* target, bool) override { NavCom = target; ++orders; }
        void Init(UnitTypeClass& type, HouseClass& owner) {
            Class = &type;
            House = &owner;
            IsActive = true;
            IsInLimbo = IsInTransport = IsSinking = false;
            Strength = 100;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
        }
        ~Actor() override {
            Member = nullptr;
            NavCom = nullptr;
            TarCom = nullptr;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    UnitTypeClass transport("P5TRUCK"), passenger("P5RIDER");
    transport.MaxPassengers = passenger.MaxPassengers = 0;
    transport.SizeLimit = 2;
    passenger.Size = 2;
    passenger.ConsideredAircraft = false;
    Actor carrier, rider, cargo;
    carrier.Init(transport, player);
    rider.Init(passenger, player);
    cargo.Init(passenger, player);
    TeamClass team(nullptr, &player);
    team.Member = &carrier;
    carrier.Member = &rider;
    Verify(Load::Step(team) && !rider.orders, "10103 no transports completes");
    transport.MaxPassengers = 3;
    cargo.IsInLimbo = true;
    carrier.Cargo.Attach(&cargo);
    Verify(Load::Step(team) && !rider.orders, "10103 size budget includes existing cargo");
    carrier.Cargo.Detach_Object();
    transport.SizeLimit = 1;
    Verify(Load::Step(team) && !rider.orders, "10103 passenger size limit");
    transport.SizeLimit = 2;
    passenger.ConsideredAircraft = true;
    Verify(Load::Step(team) && !rider.orders, "10103 considered aircraft excluded");
    passenger.ConsideredAircraft = false;
    CCINIClass options;
    options.Put_String(transport.Name(), "Passengers.Disallowed", passenger.Name());
    transport.Passengers.Read(options, transport.Name());
    Verify(Load::Step(team) && !rider.orders, "10103 respects native passenger exclusions");
    transport.Passengers.Disallowed.Words.Clear();
    rider.Strength = 0;
    Verify(Load::Step(team) && !rider.orders, "10103 skips dead members");
    rider.Strength = 100;
    carrier.BoardingRider = rider.Fetch_ID();
    Verify(!Load::Step(team) && !rider.orders, "10103 existing reservation waits without another order");
    carrier.BoardingRider = cargo.Fetch_ID();
    Verify(Load::Step(team) && !rider.orders, "10103 foreign reservation cannot be displaced");
    carrier.BoardingRider = -1;
    carrier.LiftRequest = cargo.Fetch_ID();
    Verify(Load::Step(team) && !rider.orders, "10103 pending lift blocks team boarding");
    carrier.LiftRequest = -1;
    carrier.airborne = true;
    Verify(!Load::Step(team) && !rider.orders, "10103 ordinary aircraft must land first");
    carrier.airborne = false;
    rider.TarCom = &carrier;
    Verify(!Load::Step(team) && rider.MissionQueue == MISSION_ENTER && !rider.TarCom &&
        rider.NavCom == &carrier && rider.orders == 1, "10103 orders enter and assigns carrier");
    Verify(!Load::Step(team) && rider.orders == 1, "10103 pending order is not repeated");
    rider.CurrentMission = MISSION_ENTER;
    rider.MissionQueue = MISSION_NONE;
    Verify(!Load::Step(team) && rider.orders == 1, "10103 waits during entry");
    rider.IsInTransport = true;
    Verify(Load::Step(team) && rider.orders == 1, "10103 boarded rider no longer blocks completion");
    team.Member = nullptr;

    // Exercise the optional scheduler contract without installing a provider.
    struct Probe {
        bool airborne, visited{}, offered{};
        int answer, requests{}, orders{};
    } probe{};
    const PH_LoadOpsV1 ops{
        &probe,
        [](void* data, PH_LoadCarrierV1* out) -> int32_t {
            auto& p = *static_cast<Probe*>(data);
            if (p.visited) return 0;
            p.visited = true;
            *out = {1, 1, p.airborne ? 1 : 0};
            return 1;
        },
        [](void* data, PH_LoadRiderV1* out) -> int32_t {
            auto& p = *static_cast<Probe*>(data);
            if (p.offered) return 0;
            p.offered = true;
            *out = {1, 0, 0};
            return 1;
        },
        [](void* data) -> int32_t {
            auto& p = *static_cast<Probe*>(data);
            ++p.requests;
            return p.answer;
        },
        [](void* data) { ++static_cast<Probe*>(data)->orders; }
    };
    const auto* api = GameExtensions::Lookup<PhobosTeamLoadV1>(PH_TEAM_LOAD_SERVICE, 1);
    probe.airborne = true;
    probe.answer = YR_BOARD_PENDING;
    Verify(!api->step(&ops) && probe.requests == 1 && !probe.orders,
        "10103 Carryall scheduler runs before airborne wait");
    probe = {};
    probe.answer = YR_BOARD_DECLINED;
    Verify(api->step(&ops) && !probe.orders, "10103 declined pair cannot fall through to Enter");
    probe = {};
    probe.answer = YR_BOARD_NATIVE;
    Verify(!api->step(&ops) && probe.orders == 1, "10103 unhandled pair uses native Enter");
}
