// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define YR_SUPER_ACTION_SERVICE "yr.super.action"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum { YR_SUPER_NATIVE = 0, YR_SUPER_SAVE = 1 };
typedef struct YR_SuperActionV1 {
    uint32_t struct_size;
    // Once per registered superweapon at offline rules load. All arguments
    // are borrowed for this call. Unknown actions retain native behaviour.
    int32_t (__cdecl *action)(const YR_SidebarConfigV2*, const char*, YR_EntryExistsV1);
} YR_SuperActionV1;
enum { YR_AIR_HEADING=1,YR_AIR_LINE=2 };
typedef struct YR_AirRouteV1 {
    uint32_t struct_size, mode;
    int32_t cross, spacing, cross_distance, drag;
} YR_AirRouteV1;
typedef struct YR_SuperRouteV1 {
    YR_SuperActionV1 base;
    // Read at rules binding. No pointer survives this call.
    int32_t (__cdecl *air_route)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_AirRouteV1*);
} YR_SuperRouteV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
