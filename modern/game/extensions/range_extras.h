// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "range_policy.h"
#define YR_RANGE_EXTRAS_SERVICE "yr.construction.extra_providers"
#pragma pack(push,8)
// Optional companion to yr.construction.providers. Keys are opaque and valid
// for this scenario only. No pointers to objects cross the service boundary.
typedef struct YR_RangeExtrasV1 {
    uint32_t struct_size;
    int32_t (__cdecl *begin)(const YR_SidebarConfigV2*);
    int32_t (__cdecl *unit)(const YR_SidebarConfigV2*,int32_t key,const char* name);
    void (__cdecl *target)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t index,const char* name);
    int32_t (__cdecl *accept)(int32_t target,int32_t key,int32_t own);
    int32_t (__cdecl *distance)(int32_t target);
} YR_RangeExtrasV1;
#pragma pack(pop)
