// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "ini_keys.h"
#define YR_SHIELD_POLICY_SERVICE "yr.shield.policy"
#pragma pack(push,8)
typedef struct YR_ShieldRuleV1 {
    char name[128];
    int32_t maximum,initial,heal,interval,respawn,delay;
    int32_t absorb,pass,discard,restart,offset; // absorb and pass in thousandths
} YR_ShieldRuleV1;
typedef struct YR_ShieldPolicyV1 {
    uint32_t struct_size;
    // All buffers are caller-owned for the call. begin(null,null) resets.
    // The enumerator visits registered values in section order, not keys.
    int32_t (__cdecl *begin)(const YR_SidebarConfigV2*,YR_ListEntriesV1);
    int32_t (__cdecl *bind)(const YR_SidebarConfigV2*,const char* type,YR_ShieldRuleV1*);
} YR_ShieldPolicyV1;
#pragma pack(pop)
