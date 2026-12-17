// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_TEAM_CHRONO_SERVICE "Phobos.TeamChrono"
#pragma pack(push, 8)
enum { PH_CHRONO_SKIP, PH_CHRONO_WAIT, PH_CHRONO_LAUNCH };
typedef struct PH_ChronoRequestV1 {
    int32_t ready, remaining, duration;
    float minimum_charge;
    int32_t safe_distance, extra_distance; // cells
    int32_t home_x, home_y, enemy_x, enemy_y; // leptons
} PH_ChronoRequestV1;
typedef struct PhobosTeamChronoV1 {
    uint32_t struct_size, semantics;
    // Only LAUNCH writes out the proposed tile. Native placement, target
    // validation and activation stay in the engine.
    int32_t (__cdecl *plan)(const PH_ChronoRequestV1*, int32_t* x, int32_t* y);
} PhobosTeamChronoV1;
#pragma pack(pop)
