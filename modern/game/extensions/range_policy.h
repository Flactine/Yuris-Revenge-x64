// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_RANGE_POLICY_SERVICE "yr.construction.range"
#define YR_RANGE_FILTER_SERVICE "yr.construction.providers"
enum { YR_PROVIDER_RADIUS=1, YR_UNLIMITED_PLACEMENT=2 };
typedef int32_t (__cdecl *YR_RangeHas)(void*,uint32_t,const char*,const char*);
typedef int32_t (__cdecl *YR_RangeFind)(const char*);
#pragma pack(push,8)
typedef struct YR_RangePolicyV1 {
    uint32_t struct_size;
    void (__cdecl *reset)();
    int32_t (__cdecl *keep_empty)(const char*);
    void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,int32_t is_side,int32_t index,const char* name);
    uint32_t (__cdecl *policy)(int32_t side,int32_t building);
} YR_RangePolicyV1;
typedef struct YR_RangeFilterV1 {
    uint32_t struct_size;
    void (__cdecl *reset)();
    int32_t (__cdecl *keep_empty)(const char*);
    void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t index,const char* name);
    // -1 vetoes the site, 0 skips this provider, 1 allows the ownership check.
    int32_t (__cdecl *test)(int32_t target,int32_t provider,int32_t own,int32_t constructing);
} YR_RangeFilterV1;
#pragma pack(pop)
