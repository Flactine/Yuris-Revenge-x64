// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "range_policy.h"
#define YR_SITE_POLICY_SERVICE "yr.construction.site"
#pragma pack(push,8)
typedef struct YR_SitePolicyV1 {
    uint32_t struct_size;
    void (__cdecl *reset)();
    int32_t (__cdecl *keep_empty)(const char*);
    void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t is_side,int32_t index,const char* name);
    int32_t (__cdecl *enabled)(int32_t side,int32_t building);
} YR_SitePolicyV1;
// Optional display service, same scenario lifetime as site policy.
// Query with a building type index, never an object address.
#define YR_SITE_DISPLAY_SERVICE "yr.construction.display"
enum { YR_SITE_SIDEBAR=1, YR_SITE_BUILDING=2 };
typedef struct YR_SiteDisplayV1 {
    uint32_t struct_size;
    uint32_t (__cdecl *flags)(int32_t building);
} YR_SiteDisplayV1;
// Optional AI opt-in. Queried once when a yard creates a native order.
// Entries share the lifetime and type indices of YR_SitePolicyV1.
#define YR_SITE_AI_SERVICE "yr.construction.ai"
typedef struct YR_SiteAIV1 {
    uint32_t struct_size;
    int32_t (__cdecl *enabled)(int32_t side,int32_t building);
} YR_SiteAIV1;
// Optional rules for a placed, unfinished site. Flags are independent of
// the progress display and are indexed by the actual building type.
#define YR_SITE_EFFECTS_SERVICE "yr.construction.effects"
enum { YR_SITE_DEATH_WEAPON=1, YR_SITE_CONTINUOUS_PARTICLES=2 };
typedef struct YR_SiteEffectsV1 {
    uint32_t struct_size;
    uint32_t (__cdecl *flags)(int32_t building);
} YR_SiteEffectsV1;
#pragma pack(pop)
