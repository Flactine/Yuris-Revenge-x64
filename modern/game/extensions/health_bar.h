// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_HEALTH_BAR_SERVICE "yr.health_bar"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_HealthBarStyleV1 {
    int32_t length;      // Horizontal pip count.
    int32_t rows;        // Number of two-pixel sprites to stack one pixel apart.
    char board[128];     // NUL-terminated SHP filename. Missing art retains the native bar.
} YR_HealthBarStyleV1;
typedef struct YR_HealthBarV1 {
    uint32_t struct_size;
    void* state;
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    // Borrowed for the current draw only. Null keeps the native style.
    const YR_HealthBarStyleV1* (__cdecl *style)(void*, const char* type);
} YR_HealthBarV1;
// Optional presentation only. The host owns output and all arguments
// expire on return. Zero selects the standard 17-pip shield.
typedef struct YR_ShieldStylesV1 {
    YR_HealthBarV1 base;
    int32_t (__cdecl *shield)(const YR_SidebarConfigV2*,const char* unit,const char* shield,
        YR_HealthBarStyleV1* out);
} YR_ShieldStylesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
