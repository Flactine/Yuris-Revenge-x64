// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "rules.h"
#include "infatype.h"
#include "house.h"
#include "crc.h"
#include <climits>

namespace YR::Common::Config {
inline int InitialTeamDelay(HouseClass const &owner, RulesClass const &rules)
{
    if (!YR::Common::Detail::OnThread()) return 0;
    const auto frames = 175LL * owner.HeapID + owner.AI_Rule_Value(rules.TeamDelays);
    return frames > INT_MAX ? INT_MAX : frames < INT_MIN ? INT_MIN : int(frames);
}

// Called once before the base rules. Mode and map reads inherit omitted
// fields. Art-only keys are read from ArtINI in TechnoTypeClass::Read_INI.
inline void ResetLayeredRules(RulesClass &rules)
{
    if (!Detail::CanWriteDirectly()) return;
    rules.Engineer = nullptr;
    rules.TeamDelays.Reset_Active();
    rules.DeployDir = 0;
    rules.CameraRange = 2304;
    rules.DegradePercentage = -1.0;
    rules.EMPAIRecoverMission = MISSION_HUNT;
    rules.TogglePowerAllowed = false;
    rules.TogglePowerDelay = 45;
    rules.PlayerAutoRepair = false;
}

// Hash effective simulation values, never INI storage, addresses or art.
// Only three positional values can affect AI_Rule_Value.
inline void AddSimulationRules(CRCEngine &crc, RulesClass const &rules)
{
    if (!OnSimulationThread()) return;
    crc(rules.Engineer ? int(rules.Engineer->HeapID) : -1);
    crc(rules.DeployDir);
    crc(int(rules.CameraRange));
    crc(rules.DegradePercentage);
    crc(int(rules.EMPAIRecoverMission));
    crc(rules.TogglePowerAllowed);
    crc(rules.TogglePowerDelay);
    crc(rules.IQTogglePower);
    crc(rules.PlayerAutoRepair);
    const auto &list = rules.TeamDelays;
    const int easy = list.Count() ? list[0] : 0;
    const int normal = list.Count() > 1 ? list[1] : easy;
    crc(easy);
    crc(normal);
    crc(list.Count() > 2 ? list[2] : normal);
}
}
