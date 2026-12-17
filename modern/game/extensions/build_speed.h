// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_BUILD_SPEED_SERVICE "yr.build_speed"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_BuildSpeedV1 {
    uint32_t struct_size;
    void* state;
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    // Final native duration, including power, factory and wall modifiers.
    // ai_difficulty is easy=0, normal=1, hard=2 and ignored for human owners.
    int32_t (__cdecl *scale)(void*, const char* type, int32_t human, uint32_t ai_difficulty, int32_t ticks);
} YR_BuildSpeedV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
