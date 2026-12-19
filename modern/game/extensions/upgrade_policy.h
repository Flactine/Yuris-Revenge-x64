// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#include "ini_keys.h"
#define YR_UPGRADE_POLICY_SERVICE "yr.construction.upgrades"
#pragma pack(push,8)
// Offline rules binding. Inputs are borrowed synchronously. Each output
// belongs to the caller. A missing AI list inherits enabled user candidates,
// an explicit empty list disables automation.
typedef struct YR_UpgradeRulesV1 {
    int32_t enabled,x,y,delay,explicit_ai,ignore_level,hide;
    char manual[2048],automatic[2048],chances[2048],eva[96];
} YR_UpgradeRulesV1;
typedef struct YR_UpgradePolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *read)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_UpgradeRulesV1*);
} YR_UpgradePolicyV1;
// Optional offline layout for automatic defense hubs. Offsets are measured
// from the parent foundation origin. Other slots use the circular layout.
typedef struct YR_HubLayoutV1 {
    uint64_t offsets;
    uint8_t radius[64];
    int16_t x[64],y[64];
} YR_HubLayoutV1;
typedef struct YR_UpgradeHubV1 {
    YR_UpgradePolicyV1 base;
    int32_t (__cdecl *layout)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_HubLayoutV1*);
} YR_UpgradeHubV1;
#pragma pack(pop)
