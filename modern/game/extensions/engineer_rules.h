// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_ENGINEER_RULES_SERVICE "yr.engineer.rules"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_EngineerRulesV1 {
    uint32_t struct_size;
    void* state;
    // Only registered building types. The configuration and ID are borrowed.
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    // In/out fractions initially hold the current global defaults. Override
    // independently in [0,1]. Eligibility and actual entry remain native.
    void (__cdecl *resolve)(void*, const char* type, float* threshold, float* damage);
} YR_EngineerRulesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
