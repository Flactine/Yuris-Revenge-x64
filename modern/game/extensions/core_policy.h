// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
// Optional companion to yr.construction.site. Caller owns the result.
// Factory launch after paid fabrication, free the lane on dispatch.
#define YR_CORE_POLICY_SERVICE "yr.construction.core"
#pragma pack(push,8)
typedef struct YR_CorePlanV1 {
    char vehicle[32];
    int32_t max_active; // 0 = unlimited
    int32_t build_frames;
    int32_t deploy_frames; // -1 = native duration with factory bonus
    int32_t land_first;
} YR_CorePlanV1;
typedef struct YR_CorePolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *plan)(int32_t side,int32_t building,YR_CorePlanV1* result);
    int32_t (__cdecl *stage)(int32_t elapsed,int32_t duration);
    int32_t (__cdecl *due)(int32_t balance,int32_t stage,int32_t next);
    int32_t (__cdecl *descend)(int32_t height);
} YR_CorePolicyV1;
#pragma pack(pop)
