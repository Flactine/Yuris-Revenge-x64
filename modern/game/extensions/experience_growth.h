// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define YR_GROWTH_SERVICE "yr.experience.growth"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
enum { YR_XP_KILL, YR_XP_BONUS, YR_XP_DAMAGE, YR_XP_REPAIR };
enum { YR_XP_OWNER=1, YR_XP_ALLIES=2, YR_XP_ENEMIES=4, YR_XP_NEUTRAL=8, YR_XP_SPECIAL=16 };
typedef struct YR_GrowthInputV1 {
    uint32_t struct_size, reason, relation;
    int32_t cost;
    const char* type;
    double progress, amount, ratio, cap;
} YR_GrowthInputV1;
typedef struct YR_GrowthV1 {
    uint32_t struct_size;
    // Offline game thread only. All inputs expire at return. The host
    // retains ownership of the unit, distribution and promotion effects.
    uint32_t (__cdecl *enabled)(const char* type); // bit (1u << reason)
    double (__cdecl *advance)(const YR_GrowthInputV1*); // new progress or -1 for native
} YR_GrowthV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
