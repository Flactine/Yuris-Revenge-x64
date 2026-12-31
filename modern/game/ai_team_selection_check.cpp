// SPDX-License-Identifier: GPL-3.0-or-later
// Run with check_ai_team_selection.ps1 after building the x64 game.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rules.h"
#include "aitrig.h"
#include "building.h"
#include "builtype.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "production_admission.h"
#include "rules.h"
#include "scenario.h"
#include "script.h"
#include "_script.h"
#include "session.h"
#include "taskforc.h"
#include "team.h"
#include "teamtype.h"
#include "unittype.h"

#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {

void Require(bool condition, const char* label)
{
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", label);
    std::exit(EXIT_FAILURE);
}

void Add_Trigger(CCINIClass& ini, const char* name, TeamTypeClass const& team, int weight, const char* levels = "1,1,1", int side = 0)
{
    char entry[200]{};
    const int length = std::snprintf(entry, sizeof(entry),
        "%s,%s,<all>,0,-1,<none>,00,%d,%d,%d,1,0,%d,1,<none>,%s",
        name, static_cast<const char*>(team.IniName), weight, weight, weight, side, levels);
    Require(length >= 0 && static_cast<std::size_t>(length) < sizeof(entry), "format a valid trigger entry");
    ini.Put_String("AITriggerTypes", name, entry);
}

void Set_Triggers(TeamTypeClass const* first, int firstWeight, TeamTypeClass const* second = nullptr, int secondWeight = 0)
{
    while (AITriggerTypes.Count()) delete AITriggerTypes[0];
    CCINIClass ini;
    if (first) Add_Trigger(ini, "first_trigger", *first, firstWeight);
    if (second) Add_Trigger(ini, "second_trigger", *second, secondWeight);
    AITriggerTypeClass::Read_All(ini, SCOPE_GLOBAL);
    Require(AITriggerTypes.Count() == (first ? 1 : 0) + (second ? 1 : 0), "load expected trigger definitions");
}

TeamTypeClass const* Pick(HouseClass& house)
{
    const auto candidates = house.Suggested_New_Team(false);
    Require(candidates.Count() <= 1, "at most one squad from the fixture's single-team triggers");
    return candidates.Count() == 0 ? nullptr : candidates[0];
}

void Check_Limited_Trigger(HouseClass& house, RulesClass& rules, UnitTypeClass& type, TeamTypeClass& team)
{
    Set_Triggers(nullptr, 0);
    CCINIClass easy;
    Add_Trigger(easy, "easy_only", team, 5000, "1,0,0");
    AITriggerTypeClass::Read_All(easy, SCOPE_GLOBAL);
    rules.TotalAITeamCap[0] = 0;
    house.Difficulty = DIFF_HARD;
    Require(Pick(house) == nullptr, "first TeamCap value limits easy opponents");
    rules.TotalAITeamCap[0] = 6;
    rules.TotalAITeamCap[2] = 0;
    Require(Pick(house) == &team, "last TeamCap value does not limit easy opponents");
    rules.TotalAITeamCap[2] = 6;
    type.BuildLimit = 1;
    house.UQuantity.Increment(type.HeapID);
    house.Difficulty = DIFF_HARD; // Easy opponent, hard handicap.
    Require(Pick(house) == nullptr, "an override cannot force an over-limit team");
    rules.AllowBypassBuildLimit[DIFF_EASY] = 1;
    Require(Pick(house) == &team, "the easy switch admits an easy-only trigger");
    house.Difficulty = DIFF_EASY;
    rules.AllowBypassBuildLimit[DIFF_HARD] = 1;
    Require(Pick(house) == nullptr, "the bypass does not override trigger difficulty");
    Set_Triggers(nullptr, 0);
    CCINIClass hard;
    Add_Trigger(hard, "hard_only", team, 5000, "0,0,1");
    AITriggerTypeClass::Read_All(hard, SCOPE_GLOBAL);
    Require(Pick(house) == &team, "hard trigger and hard bypass use the same index");
    rules.AllowBypassBuildLimit[DIFF_EASY] = rules.AllowBypassBuildLimit[DIFF_HARD] = 0;
    house.UQuantity.Decrement(type.HeapID);
    Require(Pick(house) == &team, "loss of a limited unit immediately reopens the team");
    house.Difficulty = DIFF_NORMAL;
    type.BuildLimit = INT_MAX;
}

void Check_Weights(HouseClass& house, ScenarioClass& scenario, TeamTypeClass& first, TeamTypeClass& second)
{
    Set_Triggers(&first, 25, &second, 75);
    scenario.RandomNumber = Random2Class(151021967);
    auto expected = scenario.RandomNumber;
    char sequence[41]{};
    bool sawFirst = false;
    bool sawSecond = false;
    for (int draw = 0; draw < 40; ++draw) {
        expected(1, 100); // Gate for attempting an AI trigger this round.
        const bool preferFirst = expected(1, 100) <= 25;
        const auto* selected = Pick(house);
        Require(selected == (preferFirst ? &first : &second), "weighted sampling uses the expected game RNG draw");
        sawFirst |= preferFirst;
        sawSecond |= !preferFirst;
        sequence[draw] = preferFirst ? 'A' : 'B';
    }
    const auto hash = scenario.RandomNumber.Diagnostic_State_Hash();
    Require(sawFirst && sawSecond && hash == expected.Diagnostic_State_Hash(),
        "both weighted choices occurred and the final RNG matches");
    std::printf("weighted=%s rng=%016llx\n", sequence, hash);
}

void Check_Pending_And_Limits(HouseClass& house, RulesClass& rules,
                              TeamTypeClass& preferred, TeamTypeClass& fallback, TeamTypeClass& unrelated)
{
    Set_Triggers(&fallback, 75, &preferred, 5000);
    Require(Pick(house) == &preferred, "the legal override wins against a normal weight");

    const int initialScripts = Scripts.Count();
    auto pending = std::unique_ptr<TeamClass>(preferred.Create_One_Of(&house));
    Require(pending && !pending->IsMoving, "the normal creator registers an unstarted squad");
    Require(pending->Script && Scripts.Count() == initialScripts + 1, "register the pending squad script");
    Set_Triggers(&preferred, 5000);
    Require(Pick(house) == nullptr, "an unstarted squad suppresses another instance of its type");
    Set_Triggers(&fallback, 75, &preferred, 5000);
    Require(Pick(house) == &fallback, "an ineligible override leaves the legal fallback selectable");
    pending->IsMoving = true;
    Require(Pick(house) == &preferred, "a started squad does not block an otherwise eligible type");
    pending->IsReforming = true;
    Require(Pick(house) == &fallback, "a regrouping squad is still waiting for its type");
    pending->IsReforming = false;
    preferred.MaxAllowed = 1;
    Require(Pick(house) == &fallback, "a per-type cap excludes the override before sampling");
    pending.reset();
    Require(Scripts.Count() == initialScripts, "release the pending squad script on disband");

    auto other = std::unique_ptr<TeamClass>(unrelated.Create_One_Of(&house));
    Require(other != nullptr, "register an unrelated squad");
    Require(other->Script && Scripts.Count() == initialScripts + 1, "register the unrelated squad script");
    rules.TotalAITeamCap[house.AI_Difficulty()] = 1;
    Require(Pick(house) == nullptr && Teams.Count() == 1, "a full house cap suppresses creation");
    other.reset();
    Require(Scripts.Count() == initialScripts, "release the unrelated squad script on disband");
}

void Check_Expansion_Options(HouseClass& house, HouseTypeClass& country)
{
    // In WoD both pairs have the Soviet entry first. The normal AI build
    // bypass is intentional for scripted orders, not for selecting a type.
    const auto side = country.Side;
    country.Side = static_cast<SideType>(0);
    const unsigned own = 1u << country.House;
    HouseTypeClass parent("AIPARENT");
    const unsigned other = 1u << parent.House;
    BuildingTypeClass foreign("NAHAND"), local("GAPILE"), yard("GACNST");
    DynamicVectorClass<const BuildingTypeClass*> list;
    list.Add(&foreign);
    list.Add(&local);
    foreign.Level = local.Level = 1;
    foreign.BuildLimit = local.BuildLimit = 20;
    foreign.Ownable = other;
    local.Ownable = own;
    foreign.AIBasePlanningSide = 1;
    local.AIBasePlanningSide = 0;
    ProductionAdmission::ExpansionOptions options(house);
    for (int cost : {600, 2000}) {
        foreign.Cost = local.Cost = cost;
        Require(house.Can_Build(&foreign,false,false)>0 && options.Cheapest(list)==&local,
            "forward base rejects the first foreign entry at equal barracks or refinery cost");
    }
    foreign.Cost = 1;
    foreign.Ownable = own | other;
    Require(options.Cheapest(list)==&local,"shared owner mask still checks planning side");
    foreign.AIBasePlanningSide = -1;
    foreign.Ownable = other;
    Require(options.Cheapest(list)==&local,"unrestricted planning side still checks owner");
    local.Prerequisite.Add(yard.HeapID);
    Require(house.Can_Build(&local,false,false)>0 && !options.Cheapest(list),
        "no fallback to another faction when the local prerequisite is missing");
    house.ABQuantity.Increment(yard.HeapID);
    Require(options.Cheapest(list)==&local,"a completed prerequisite unlocks the local option");
    house.ABQuantity.Decrement(yard.HeapID);
    country.ParentCountry = parent.Name();
    foreign.RequiredHouses = own;
    ProductionAdmission::ExpansionOptions child(house);
    Require(child.Cheapest(list)==&foreign,"parent owner mask and actual country restriction");
    foreign.ForbiddenHouses = own;
    Require(!child.Cheapest(list),"forbidden country cannot inherit the candidate");
    country.ParentCountry = "";
    country.Side = side;
    std::puts("PASS: forward base ownership, planning side, prerequisites and price ties");
}

} // namespace

int main()
{
    RulesClass rules;
    Rule = &rules;
    rules.UseMinDefenseRule = false;
    for (int i = 0; i < 3; ++i) {
        rules.TotalAITeamCap.Add(6);
        rules.MaximumAIDefensiveTeams.Add(4);
    }
    ScenarioClass scenario;
    Scen = &scenario;
    scenario.IsIgnoreGlobalAITriggers = false;
    Session.Type = GAME_SKIRMISH;

    HouseTypeClass country("CHECKHOUSE");
    UnitTypeClass unit("CHECKUNIT");
    unit.Ownable = 1;
    unit.Level = 1;
    unit.MZone = MZONE_NORMAL;
    BuildingTypeClass factoryType("CHECKFACTORY");
    factoryType.Ownable = 1;
    factoryType.ToBuild = RTTI_UNITTYPE;
    TaskForceClass force("CHECKFORCE");
    force.ClassCount = 1;
    force.Members[0] = EnlistedMemberClass(1, &unit);
    ScriptTypeClass script("CHECKSCRIPT");
    TeamTypeClass preferred("PREFERRED"), fallback("FALLBACK"), unrelated("UNRELATED");
    for (auto* team : {&preferred, &fallback, &unrelated}) {
        team->TaskForce = &force;
        team->Script = &script;
        team->IsBaseDefense = team != &unrelated;
        team->Process_Task_Force();
    }

    HouseClass house(&country);
    house.RatioAITriggerTeam = 100;
    house.IsAITriggersOn = true;
    house.Difficulty = DIFF_NORMAL;
    house.Control.TechLevel = 10;
    Check_Expansion_Options(house,country);
    BuildingClass factory(&factoryType, &house);
    factory.IsInLimbo = false;
    house.Buildings.Add(&factory);
    GameActive = true;

    Set_Triggers(nullptr, 0);
    Require(Pick(house) == nullptr, "no trigger produces no candidate");
    Set_Triggers(&fallback, 75);
    Require(Pick(house) == &fallback, "a sole eligible trigger is selected before an enemy is assigned");
    // Model an <all> rebuild trigger. Its faction is the one-based side column.
    const auto savedSide = country.Side;
    for (int required : {4, 1, 2, 3, 5, 0}) {
        Set_Triggers(nullptr, 0);
        CCINIClass ini;
        Add_Trigger(ini, "rebuild", preferred, 500, "1,1,1", required);
        AITriggerTypeClass::Read_All(ini, SCOPE_GLOBAL);
        for (int index = 0; index < 5; ++index) {
            country.Side = static_cast<SideType>(index);
            auto* chosen = Pick(house);
            Require(chosen == (!required || required == index + 1 ? &preferred : nullptr),
                    "an all-country trigger must still match its side, including fourth and later sides");
        }
    }
    country.Side = savedSide;
    Check_Limited_Trigger(house, rules, unit, preferred);
    Check_Weights(house, scenario, preferred, fallback);
    Check_Pending_And_Limits(house, rules, preferred, fallback, unrelated);
    std::printf("final rng=%016llx\n", scenario.RandomNumber.Diagnostic_State_Hash());

    Set_Triggers(nullptr, 0);
    GameActive = false;
    factory.IsInLimbo = true;
    std::puts("PASS: first-round candidates, priority/fallback, pending teams and caps");
}
