// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PH_TEAM_COMBAT_SERVICE "Phobos.TeamCombat"
#pragma pack(push,8)
enum { PH_COMBAT_NONE, PH_COMBAT_ATTACK, PH_COMBAT_MOVE, PH_COMBAT_WAIT, PH_COMBAT_DISTANCE,
       PH_COMBAT_END_MODE, PH_COMBAT_REWARD, PH_COMBAT_ENEMY };
typedef struct PH_CombatPlanV1 {
    int32_t kind, value, friendly, list, random, single, farther, threat;
} PH_CombatPlanV1;
typedef struct PH_CombatTargetV1 {
    int32_t distance, risk, health, maximum, estimated, vhp;
    double special, enemy_bonus;
} PH_CombatTargetV1;
typedef struct PhobosTeamCombatV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *plan)(int32_t id, int32_t argument, PH_CombatPlanV1*);
    // Higher scores win. Ties preserve scenario order.
    double (__cdecl *score)(const PH_CombatPlanV1*,const PH_CombatTargetV1*);
} PhobosTeamCombatV1;
#pragma pack(pop)
