// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "production_gate.h"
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
// Optional route extension. Borrowed type IDs last until rule reset.
// Zero entries uses eligible factories. Map edge supersedes that list.
typedef struct YR_CoreRouteV1 {
    int32_t edge;
    uint32_t count;
    const int32_t* buildings;
} YR_CoreRouteV1;
typedef struct YR_CorePolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *plan)(int32_t side,int32_t building,YR_CorePlanV1* result);
    int32_t (__cdecl *stage)(int32_t elapsed,int32_t duration);
    int32_t (__cdecl *due)(int32_t balance,int32_t stage,int32_t next);
    int32_t (__cdecl *descend)(int32_t height);
    int32_t (__cdecl *routed_plan)(int32_t side,int32_t building,YR_CorePlanV1* result,YR_CoreRouteV1* route);
    int32_t (__cdecl *is_exit)(int32_t building);
} YR_CorePolicyV1;
// Optional timing rules for both stages. The old entry points retain
// the old subset. In the timed plan, -1 means native time for that stage.
typedef struct YR_CoreTimingV1 {
    int32_t build_bonus,deploy_bonus;
} YR_CoreTimingV1;
typedef struct YR_CoreTimedPolicyV1 {
    YR_CorePolicyV1 base;
    int32_t (__cdecl *timed_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*);
} YR_CoreTimedPolicyV1;
// Optional source-aware timing query. The returned source ID names the
// inherited INI owner of launch effects. No retained native pointers.
typedef struct YR_CoreSourcePolicyV1 {
    YR_CoreTimedPolicyV1 base;
    int32_t (__cdecl *source_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source);
} YR_CoreSourcePolicyV1;
typedef struct YR_CoreOptionsV1 {
    int32_t wait, paradrop;
    char transport[32];
} YR_CoreOptionsV1;
typedef struct YR_CoreOptionsPolicyV1 {
    YR_CoreSourcePolicyV1 base;
    int32_t (__cdecl *options_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source,YR_CoreOptionsV1*);
} YR_CoreOptionsPolicyV1;
typedef struct YR_CorePlacementPolicyV1 {
    YR_CoreOptionsPolicyV1 base;
    int32_t (__cdecl *placement_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source,YR_CoreOptionsV1*,int32_t* build_first);
} YR_CorePlacementPolicyV1;
// Pure placement decisions. Coordinates are in cells. A nonpositive
// retry duration expires the order. Mode 0 is a blocked site, 1 a blocked exit.
typedef struct YR_CoreDispatchV1 {
    YR_CorePlacementPolicyV1 base;
    int32_t (__cdecl *inset)(int32_t width,int32_t height);
    int32_t (__cdecl *retry)(int32_t mode,int64_t remaining);
    // Binding only. Synchronously emit each configured ID once in list order.
    // ID is borrowed during emit. Kind 0 = observation, 1 = attachment.
    void (__cdecl *launch_effects)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char* section,
        void* context,void (__cdecl *emit)(void*,const char* id,int32_t kind));
} YR_CoreDispatchV1;
#pragma pack(pop)
