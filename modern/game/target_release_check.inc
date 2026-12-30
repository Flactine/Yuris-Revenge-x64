// SPDX-License-Identifier: GPL-3.0-or-later
#include "airstrike.h"
#include <functional>

static void CheckTargetRelease(HouseClass& owner)
{
    std::vector<int> calls;
    struct Actor final : UnitClass {
        std::vector<int>& trace;
        int key, clears{};
        std::function<void()> onRestore;
        Actor(std::vector<int>& log, int id) : trace(log), key(id) {}
        bool Mark(MarkType) override { return true; }
        bool Restore_Mission() override {
            trace.push_back(key);
            if (onRestore) onRestore();
            return true;
        }
        void Assign_Target(AbstractClass* value) override { ++clears; TarCom = value; }
    };
    Actor target(calls, 0), alternate(calls, 9);
    CellClass cell;
    {
        Actor first(calls, 1);
        TeamClass team(nullptr, &owner);
        Actor second(calls, 2), idle(calls, 3);
        TeamClass late(nullptr, &owner);
        team.Target = team.MissionTarget = &target;
        team.Zone = &target;
        late.Target = &target;
        late.MissionTarget = &alternate;
        first.TarCom = first.SuspendedTarCom = &target;
        second.TarCom = &target;
        second.SuspendedTarCom = &alternate;
        idle.NavCom = &target;
        idle.SuspendedTarCom = &target;
        target.SuspendedNavCom = &cell;
        target.SuspendedTarCom = &alternate;
        first.onRestore = [&] {
            Check(!first.SuspendedTarCom && team.Target == &target && late.Target == &target &&
                !target.SuspendedNavCom && !target.SuspendedTarCom,
                "E12 both team orders survive until all actor restores finish");
        };
        second.onRestore = [&] { second.TarCom = second.SuspendedTarCom; };
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{2, 1} && first.clears == 1 && !first.TarCom &&
            !second.clears && second.TarCom == &alternate && !idle.SuspendedTarCom && idle.NavCom == &target,
            "E12 merged target links dispatch once in reverse order and keep a restored alternative");
        Check(!team.Target && !team.MissionTarget && team.Zone == &target &&
            !late.Target && late.MissionTarget == &alternate,
            "E12 team cleanup touches only matching attack and mission targets");
        target.BecomeUntargetable();
        Check(calls.size() == 2 && !idle.clears, "E12 navigation-only subscribers do not restart old orders");
        first.onRestore = {};
        first.TarCom = first.NavCom = first.SuspendedTarCom = &cell;
        team.Target = &cell;
        cell.BecomeUntargetable();
        Check(first.clears == 2 && !first.TarCom && !first.SuspendedTarCom &&
            first.NavCom == &cell && !team.Target && team.Zone == &target,
            "E12 ground target loss preserves navigation to the same cell");
    }
    {
        calls.clear();
        Actor early(calls, 1), removed(calls, 2), change(calls, 3);
        Actor* spawned{};
        TeamClass* newTeam{};
        early.TarCom = &alternate;
        removed.TarCom = change.TarCom = &target;
        change.onRestore = [&] {
            removed.TarCom = &alternate;
            early.TarCom = &target;
            spawned = new Actor(calls, 4);
            spawned->TarCom = &target;
            newTeam = new TeamClass(nullptr, &owner);
            newTeam->Target = &target;
        };
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{3, 1} && !early.TarCom && removed.TarCom == &alternate &&
            spawned && spawned->TarCom == &target && newTeam && !newTeam->Target,
            "E12 re-read pending orders after a callback, start newly created teams only in their own phase");
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{3, 1, 4} && spawned && !spawned->TarCom,
            "E12 a newly registered attacker first participates in the next target release");
        delete newTeam;
        delete spawned;
    }
    {
        calls.clear();
        Actor early(calls, 1), change(calls, 2);
        auto replace = [](Actor& u) {
            ObjectLinks::Unregister(&u);
            ObjectLinks::Register(&u);
            ObjectLinks::Changed(&u);
        };
        early.TarCom = change.TarCom = &target;
        change.onRestore = [&] { replace(change); };
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{2, 1} && !change.clears && change.TarCom == &target && !early.TarCom,
            "E12 same-address receiver replacement stops the old order without skipping an earlier actor");
        early.TarCom = &target;
        TeamClass team(nullptr, &owner);
        team.Target = &target;
        change.onRestore = [&] { replace(target); };
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{2, 1, 2} && !change.clears && change.TarCom == &target &&
            early.TarCom == &target && team.Target == &target,
            "E12 target replacement interrupts both the current order and the pending team phase");
    }
    {
        calls.clear();
        Actor spotter(calls, 1);
        AirstrikeClass strike;
        strike.Owner = &spotter;
        spotter.Airstrike = &strike;
        strike.Set_Target_Link(&target);
        target.Strength = 1;
        target.IsActive = true;
        spotter.TarCom = spotter.SuspendedTarCom = &target;
        target.BecomeUntargetable();
        Check(calls.empty() && spotter.TarCom == &target && spotter.SuspendedTarCom == &target,
            "E12 active airstrike preserves its live designator and suspended target");
        target.Strength = 0;
        target.BecomeUntargetable();
        Check(calls == std::vector<int>{1} && !spotter.TarCom && !spotter.SuspendedTarCom,
            "E12 destruction removes the airstrike exception without retiring the target object");
        strike.Set_Target_Link(nullptr);
        spotter.Airstrike = nullptr;
        strike.Owner = nullptr;
    }
    {
        struct Patrol final : AircraftClass {
            bool Restore_Mission() override { CurrentMission = MISSION_PATROL; return true; }
            void Assign_Target(AbstractClass* value) override { TarCom = value; }
        } plane;
        plane.TarCom = &target;
        plane.IsLockedStraight = true;
        plane.Status = 5;
        target.BecomeUntargetable();
        Check(!plane.TarCom && !plane.Status && !plane.IsLockedStraight && plane.CurrentMission == MISSION_PATROL,
            "E12 patrol aircraft leave a released attack run unlocked");
    }
}
