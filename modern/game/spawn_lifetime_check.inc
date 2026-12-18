// SPDX-License-Identifier: GPL-3.0-or-later
void SpawnLifetimeChecks(HouseClass& owner)
{
    {
        TriggerTypeClass trigger("S8TRIG"), linked("S8LINK");
        trigger.LinkedTo = &linked;
        trigger.House = nullptr;
        CRCEngine actual, expected;
        trigger.Compute_CRC(actual);
        trigger.AbstractTypeClass::Compute_CRC(expected);
        expected(linked.Fetch_ID());
        Check(actual() == expected(), "spawn lifetime ownerless trigger still hashes linked trigger");
        trigger.House = owner.Class;
        CRCEngine valid, original;
        trigger.Compute_CRC(valid);
        trigger.AbstractTypeClass::Compute_CRC(original);
        original(owner.Class->Fetch_ID());
        original(linked.Fetch_ID());
        Check(valid() == original(), "spawn lifetime valid trigger retains original CRC order");
        trigger.LinkedTo = nullptr;
    }

    struct TestType final : UnitTypeClass {
        TestType() : UnitTypeClass("S8UNIT") {}
        mutable HouseClass* attempted = nullptr;
        mutable int calls = 0;
        ObjectClass* Create_One_Of(HouseClass* house) const override
        {
            attempted = house;
            ++calls;
            return nullptr; // Force group rollback without placing a unit on the map.
        }
    } type;
    {
        HouseClass other(owner.Class);
        UnitClass unit, controller;
        unit.Class = &type;
        unit.House = nullptr;
        unit.IsInLimbo = false;
        unit.IsDown = true;
        Check(unit.ObjectClass::Mark(MARK_UP) && !unit.IsDown, "spawn lifetime remove ownerless unit");
        unit.IsInLimbo = true;

        auto* previous = PlayerPtr;
        PlayerPtr = &owner;
        unit.IsDiscoveredByPlayer = unit.IsDiscoveredByComputer = false;
        Check(!unit.TechnoClass::Revealed(&owner) && !unit.IsDiscoveredByPlayer,
            "spawn lifetime ownerless reveal leaves discovery unset");
        unit.IsDiscoveredByPlayer = true;
        unit.TechnoClass::Hidden();
        unit.IsDiscoveredByPlayer = false;
        unit.IsInPlayfield = true;
        unit.unknown_bool_250 = false;
        unit.LastSightRange = 13;
        unit.TechnoClass::UpdateSight(false, false, false, nullptr, 1);
        Check(!unit.unknown_bool_250 && unit.LastSightRange == 13,
            "spawn lifetime missing owner does not publish sight");
        unit.unknown_bool_250 = true;
        unit.TechnoClass::vt_entry_48C(false, false, false, nullptr);
        Check(unit.unknown_bool_250 && unit.LastSightRange == 13,
            "spawn lifetime missing owner does not consume cached sight");
        unit.unknown_bool_250 = unit.IsInPlayfield = false;
        unit.House = &other;
        Check(!unit.TechnoClass::Revealed(nullptr) && !unit.IsDiscoveredByComputer,
            "spawn lifetime missing viewer does not consume computer discovery");
        unit.IsOwnedByPlayer = true;
        other.RecalcRadar = other.RecalcPower = false;
        Check(unit.TechnoClass::Revealed(&owner) && unit.IsDiscoveredByPlayer &&
            other.RecalcRadar && other.RecalcPower, "spawn lifetime valid discovery still updates owner");
        PlayerPtr = previous;

        unit.MindControlledBy = &controller;
        Check(unit.GetOriginalOwner() == &other, "spawn lifetime missing controller manager uses current house");
        unit.MindControlledByHouse = &other;
        unit.OriginallyOwnedByHouse = &owner;
        Check(unit.GetOriginalOwner() == &owner, "spawn lifetime missing manager respects house control");
        unit.MindControlledByHouse = unit.OriginallyOwnedByHouse = nullptr;
        CaptureManagerClass manager(&controller, 1, false);
        ControlNode node{};
        node.Unit = &unit;
        node.OriginalOwner = &owner;
        manager.ControlNodes.Add(&node);
        controller.CaptureManager = &manager;
        Check(unit.GetOriginalOwner() == &owner, "spawn lifetime live capture manager resolves original house");
        controller.CaptureManager = nullptr;
        manager.ControlNodes.Clear();
        unit.MindControlledBy = nullptr;
        unit.House = nullptr;
        unit.Class = nullptr;
    }

    TaskForceClass force("S8FORCE");
    TeamTypeClass team("S8TEAM");
    team.TaskForce = &force;
    team.House = nullptr;
    team.idxHouse = -1;
    force.ClassCount = 1;
    force.Members[0] = EnlistedMemberClass(1, &type);
    const auto rejected = [&] {
        return !Do_Reinforcements(&team, -1) && !team.Script &&
            !Do_Chrono_Reinforcements(&team, -1) && !team.Script;
    };
    Check(rejected(), "spawn lifetime ownerless reinforcements allocate no default script");
    team.House = &owner;
    force.ClassCount = MAX_TEAM_CLASSCOUNT + 1;
    Check(rejected(), "spawn lifetime reject oversized reinforcement group");
    force.ClassCount = 2;
    force.Members[1].Class = nullptr;
    Check(rejected(), "spawn lifetime reject missing second type before spawning the first");
    force.ClassCount = 1;
    team.TaskForce = nullptr;
    Check(rejected() && !type.calls, "spawn lifetime reject missing reinforcement task force");

    team.TaskForce = &force;
    const auto scripts = Scripts.Count();
    const auto teams = Teams.Count();
    const bool active = GameActive;
    GameActive = true;
    Check(!Do_Reinforcements(&team, -1) && type.calls == 1 && type.attempted == &owner &&
        team.Script && team.Script->MissionCount == 1 && team.Script->MissionList[0].Mission == TMISSION_GUARD,
        "spawn lifetime valid group reaches factory with guard fallback");
    auto* fallback = team.Script;
    Check(!Do_Chrono_Reinforcements(&team, -1) && type.calls == 2 && team.Script == fallback &&
        Scripts.Count() == scripts && Teams.Count() == teams && !team.Number,
        "spawn lifetime failed creation reuses definition and releases runtime script and team");
    GameActive = active;
    team.Script = nullptr;
    delete fallback;
}
