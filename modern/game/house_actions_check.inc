// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/house_actions.h"
#include "persistence/policy_block.h"

static void CheckNativeHouseActions()
{
    Verify(GameExtensions::HouseActions::Available() && NativeSave::VariableVersion() >= 16,
        "606-610 negotiated with native save policy");
    const auto prior = Scen->HouseIndices[0];
    const auto rng = Scen->RandomNumber;
    HouseTypeClass a("P5A"), b("P5B"), c("P5C");
    // Use isolated nodes. Do not leave temporary rivals in the live player's vectors.
    auto owner = std::make_unique<HouseClass>();
    auto first = std::make_unique<HouseClass>();
    auto second = std::make_unique<HouseClass>();
    owner->Class = &a;
    first->Class = &b;
    second->Class = &c;
    owner->AngerNodes.Add(second.get());
    owner->AngerNodes.Add(first.get());
    Scen->HouseIndices[0] = first->HeapID;
    auto& one = owner->AngerNodes[1].Level;
    auto& two = owner->AngerNodes[0].Level;
    const auto run = [&](int id, int value, int p3, int p4 = 0) {
        char row[128]{}, expected[128]{}, built[128]{};
        sprintf_s(row,"1,%d,0,%d,%d,%d,0,0,A",id,value,p3,p4);
        strcpy_s(expected,row+2);
        strtok(row,",");
        TActionClass action;
        action.Read_INI();
        action.Build_INI_Entry(built);
        Verify(!strcmp(expected,built) && action(owner.get(),nullptr,nullptr,CELL_NONE),
            "house action roundtrip and trigger continuation");
    };
    run(606,4475,0,8);
    run(606,c.House,1,3);
    Verify(one == 8 && two == 3 && owner->Enemy == first->HeapID, "606 MP and country target by identity");
    run(606,-1,4,0);
    run(606,-1,6,32);
    Verify(one == 8 && two == 3, "606 rejects unsafe arithmetic before any edits");
    run(608,0,c.House);
    owner->Add_Anger(10,first.get());
    Verify(owner->Enemy == second->HeapID && one == 18, "608 overrides anger without discarding it");
    run(608,0,-2);
    run(606,-1,3,2);
    Verify(owner->Enemy == HOUSE_NONE && one == 36 && two == 6, "608 suppresses auto enemy during bulk edits");
    run(608,0,-1);
    Verify(owner->Enemy == first->HeapID, "608 restores highest anger");
    run(607,4475,0);
    Verify(!one && owner->Enemy == second->HeapID, "607 clears one node and reselects");
    run(608,0,4475);
    first->IsDefeated = true;
    owner->Reconsider_Enemy();
    Verify(owner->MapForcedEnemy == -1 && owner->Enemy == second->HeapID, "608 releases defeated target");
    first->IsDefeated = false;
    run(608,0,4475);
    ++ScenarioInit;
    owner->Make_Ally(first.get(),false);
    --ScenarioInit;
    run(608,0,4475);
    run(606,-1,1,4);
    Verify(owner->MapForcedEnemy == -1 && !one && two == 10 && owner->Enemy == second->HeapID,
        "606 and 608 exclude allies and release newly allied target");
    one = 99;
    run(607,-1,0);
    Verify(!one && !two && owner->Enemy == HOUSE_NONE, "607 clears all including former enemies");
    run(609,0,2);
    Verify(!owner->MapRadarMode, "609 ignores AI");
    owner->IsHuman = true;
    owner->RadarBlackoutTimer = 20;
    bool on = true;
    run(609,0,1);
    Verify(owner->RecalcRadar && owner->Radar_Override(on) && !on, "609 free radar respects blackout");
    run(609,0,2);
    Verify(owner->Radar_Override(on) && on, "609 forced radar bypasses blackout");
    owner->RadarBlackoutTimer = 0;
    run(609,0,3);
    Verify(owner->Radar_Override(on) && !on, "609 forced off");
    run(609,0,0);
    Verify(!owner->Radar_Override(on), "609 restores scenario radar");
    owner->IsHuman = false;
    const int remaining = owner->Team_Delay_Remaining();
    run(610,0,100);
    Verify(owner->Effective_Team_Delay() == 100 && owner->Team_Delay_Remaining() == remaining,
        "610 leaves shorter pending timer intact");
    run(610,0,0);
    Verify(owner->Effective_Team_Delay() == 0 && owner->Team_Delay_Remaining() == 0,
        "610 shortens active timer immediately");
    run(610,0,-5);
    Verify(owner->MapTeamDelay == -1 && owner->Effective_Team_Delay() == owner->AI_Rule_Value(Rule->TeamDelays),
        "610 restores native difficulty list");
    Scen->HouseIndices[0] = prior;
    Scen->RandomNumber = rng;
}
