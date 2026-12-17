// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PH_TEAM_RAID_SERVICE "Phobos.TeamRaid"
#pragma pack(push,8)
typedef struct PH_RaidPlanV1 {
    int32_t radius, budget;
    uint32_t next_review;
} PH_RaidPlanV1;
enum { PH_RAID_DONE, PH_RAID_SLEEP, PH_RAID_REVIEW };
typedef struct PhobosTeamRaidV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *review)(int32_t capture,uint32_t elapsed,uint32_t next_review,PH_RaidPlanV1*);
    // Squared distances in cells. Negative result rejects the candidate.
    int32_t (__cdecl *rank)(int32_t to_base,int32_t to_leader);
} PhobosTeamRaidV1;
#pragma pack(pop)
