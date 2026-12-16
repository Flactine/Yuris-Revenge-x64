// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_config.h"
#include "game/common_rule_config.h"

static void CheckCommonConfig(HouseClass& owner)
{
    using namespace YR::Common::Config;
    RulesClass rules;
    CCINIClass base, map, invalid;
    base.Put_String("General", "TeamDelays", "11,22,33");
    base.Put_String("General", "DeployDir", "6");
    base.Put_String("General", "CameraRange", "1.5");
    base.Put_String("General", "TogglePowerAllowed", "yes");
    base.Put_String("General", "TogglePowerDelay", "-1");
    base.Put_String("General", "Degrade.Percentage", "25%");
    rules.General(base);
    Check(rules.DeployDir == 192 && rules.CameraRange == 384 && rules.TogglePowerAllowed &&
        rules.TogglePowerDelay == -1 && rules.DegradePercentage == 0.25, "config units and disable sentinel");
    const auto checksum = [&] {
        CRCEngine crc;
        AddSimulationRules(crc, rules);
        return crc();
    };
    bool denied = false;
    bool blockedRules = false;
    std::thread worker([&] {
        CRCEngine empty;
        blockedRules = checksum() == empty();
        denied = Key{base, "General", "DeployDir"}.Integer(-1) == -1 &&
            !Key{base, "General", "TogglePowerAllowed"}.Boolean(false);
    });
    worker.join();
    Check(blockedRules, "worker cannot sample live rules for checksums");
    Check(denied, "worker receives config fallbacks without borrowing INI entries");
    const auto original = checksum();
    {
        namespace RT = YR::Common::Detail;
        CCINIClass attempt;
        attempt.Put_String("General", "Engineer", "CFG_DENIED");
        attempt.Put_String("General", "TeamDelays", "44,55,66");
        const int count = InfantryTypes.Count();
        struct WriteProbe {
            const CCINIClass& ini;
            RulesClass& rules;
            bool Denied() const {
                const auto* created = Key{ini, "General", "Engineer"}.Register<InfantryTypeClass>(nullptr);
                const bool changed = Key{ini, "General", "TeamDelays"}.Difficulties(rules.TeamDelays);
                ResetLayeredRules(rules);
                return !created && !changed;
            }
        } probe{attempt, rules};
        {
            RT::PresentationScope rendering;
            Check(probe.Denied() && checksum() == original && InfantryTypes.Count() == count,
                "presentation cannot register types, change difficulty or reset rules");
        }
        {
            RT::InputScope input;
            Check(probe.Denied() && checksum() == original && InfantryTypes.Count() == count,
                "local input cannot write layered rules");
        }
        std::thread writer([&] { denied = probe.Denied(); });
        writer.join();
        Check(denied && checksum() == original && InfantryTypes.Count() == count,
            "worker cannot change simulation configuration");
        RT::Observers<WriteProbe> callbacks;
        callbacks.Add(0, +[](const WriteProbe& request) noexcept {
            Check(request.Denied(), "notification rejects configuration writes");
        });
        callbacks.Publish(probe);
        Check(checksum() == original && InfantryTypes.Count() == count,
            "notification preserves configured types and rule values");
    }
    rules.IQTogglePower ^= 1;
    Check(checksum() != original, "AI toggle threshold contributes to effective rules");
    rules.IQTogglePower ^= 1;
    invalid.Put_String("General", "TeamDelays", "90,no,10");
    invalid.Put_String("General", "DeployDir", "8");
    invalid.Put_String("General", "CameraRange", "1e30");
    invalid.Put_String("General", "TogglePowerAllowed", "?");
    invalid.Put_String("General", "TogglePowerDelay", "999999999999");
    invalid.Put_String("General", "Degrade.Percentage", "nan");
    rules.General(invalid);
    Check(checksum() == original, "invalid map entries retain effective simulation values");
    const auto mode = Session.Type;
    const auto difficulty = owner.Difficulty;
    Session.Type = GAME_SKIRMISH;
    owner.Difficulty = DIFF_HARD;
    Check(owner.AI_Difficulty() == DIFF_EASY && owner.AI_Rule_Value(rules.TeamDelays) == 11, "easy delay");
    owner.Difficulty = DIFF_NORMAL;
    Check(owner.AI_Rule_Value(rules.TeamDelays) == 22, "normal delay");
    owner.Difficulty = DIFF_EASY;
    Check(owner.AI_Rule_Value(rules.TeamDelays) == 33, "hard delay");
    {
        HouseClass ai(owner.Class);
        auto *previous = Rule;
        Rule = &rules;
        ai.Assign_Handicap(DIFF_HARD);
        Check(InitialTeamDelay(ai, rules) == 175 * ai.HeapID + 11, "initial team timer uses opponent difficulty");
        CCINIClass maximum;
        maximum.Put_String("General", "TeamDelays", "2147483647");
        rules.General(maximum);
        Check(ai.HeapID > 0 && InitialTeamDelay(ai, rules) == INT_MAX,
            "initial team delay saturates after adding stagger to INT_MAX");
        rules.General(base);
        Rule = previous;
    }
    map.Put_String("General", "TeamDelays", "44,,66");
    map.Put_String("General", "TogglePowerDelay", " ");
    rules.General(map);
    Check(checksum() != original && rules.TeamDelays.Count() == 3 && rules.TeamDelays[1] == 22 &&
        owner.AI_Rule_Value(rules.TeamDelays) == 66 && rules.TogglePowerDelay == -1 &&
        rules.CameraRange == 384, "map overrides preserve middle position, blank and missing settings");
    map.Put_String("General", "TeamDelays", "7,9");
    rules.General(map);
    Check(owner.AI_Rule_Value(rules.TeamDelays) == 9, "short AI list repeats last");
    map.Put_String("General", "TeamDelays", "5,6,7,8");
    rules.General(map);
    Check(owner.AI_Rule_Value(rules.TeamDelays) == 9, "extra AI slot rejects entire override");
    map.Put_String("General", "TeamDelays", "7");
    rules.General(map);
    map.Put_String("General", "TeamDelays", "44, ,66");
    rules.General(map);
    const auto inherited = checksum();
    owner.Difficulty = DIFF_NORMAL;
    Check(rules.TeamDelays.Count() == 3 && rules.TeamDelays[0] == 44 &&
        owner.AI_Rule_Value(rules.TeamDelays) == 7 && rules.TeamDelays[2] == 66,
        "single-value base supplies the effective middle difficulty");
    map.Put_String("General", "TeamDelays", "44,7,66");
    rules.General(map);
    Check(checksum() == inherited, "explicit and inherited difficulty slots share a checksum");
    map.Put_String("General", "TeamDelays", "90,,invalid");
    rules.General(map);
    Check(checksum() == inherited, "malformed final slot rolls back the entire override");
    TypeList<int> empty;
    map.Put_String("General", "TeamDelays", "44,,66");
    Check(!Key{map, "General", "TeamDelays"}.Difficulties(empty) && !empty.Count(),
        "blank slot without any base value leaves the list empty");
    owner.Difficulty = difficulty;
    Session.Type = mode;
    map.Put_String("CombatDamage", "EMPAIRecoverMission", "Guard");
    Key mission{map, "CombatDamage", "EMPAIRecoverMission"};
    Check(mission.Enumeration(MISSION_HUNT, MISSION_NONE, MissionClass::Mission_From_Name) == MISSION_GUARD,
        "mission parser resolves engine enum");
    map.Put_String("CombatDamage", mission.name, "UnknownMission");
    Check(mission.Enumeration(MISSION_HUNT, MISSION_NONE, MissionClass::Mission_From_Name) == MISSION_HUNT,
        "invalid mission keeps fallback");

    UnitTypeClass vehicle("CFGFORWARD");
    map.Put_String("General", "Engineer", vehicle.Name());
    Key pending{map, "General", "Engineer"};
    InfantryTypeClass *resolved = nullptr;
    const int before = InfantryTypes.Count();
    Check(pending.Existing(InfantryTypes, resolved) && !resolved && InfantryTypes.Count() == before,
        "lookup excludes same-name vehicle without registering infantry");
    rules.General(map);
    Check(pending.Existing(InfantryTypes, resolved) && resolved && rules.Engineer == resolved &&
        InfantryTypes.Count() == before + 1, "deferred lookup sees explicitly registered infantry");
    if (resolved && InfantryTypes.Count() == before + 1) {
        rules.Detach(resolved);
        Check(!rules.Engineer, "type invalidation clears configured reference");
        delete resolved;
        Check(pending.Existing(InfantryTypes, resolved) && !resolved, "lookup does not retain unloaded type");
    }
    ArtINI.Put_String(vehicle.Name(), "CanBeHidden", "no");
    map.Put_String(vehicle.Name(), "CanBeHidden", "yes");
    Check(vehicle.TechnoTypeClass::Read_INI(map) && !vehicle.CanBeHidden,
        "map cannot override art-only CanBeHidden");
    ArtINI.Clear(vehicle.Name());
    ResetLayeredRules(rules);
    Check(!rules.Engineer && rules.TeamDelays.Count() == 0 && rules.TogglePowerDelay == 45 &&
        rules.CameraRange == 2304 && !rules.TogglePowerAllowed, "new scenario resets layered fields");
    rules.General(base);
    Check(checksum() == original, "reloading base rules restores simulation checksum");
}
