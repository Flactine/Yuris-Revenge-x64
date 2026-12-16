// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#pragma pack(push, 8)
typedef struct PhobosTipOptions {
    int32_t enabled, descriptions, anchored, max_width, realtime, adaptive, opacity;
    uint32_t rgb;
    wchar_t cost[64], time[64], power[64];
} PhobosTipOptions;
typedef struct PhobosTipKeys {
    char normal[128], unbuildable[128];
} PhobosTipKeys;
typedef struct PhobosTipValues {
    const wchar_t *name, *description, *disabled;
    int32_t special, price, ticks, power, speed, fps, locked;
} PhobosTipValues;
typedef struct PhobosTooltipV1 {
    uint32_t struct_size;
    void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosTipOptions*);
    void (__cdecl *keys)(const YR_SidebarConfigV2*, uint32_t, const char*, PhobosTipKeys*);
    void (__cdecl *format)(const PhobosTipOptions*, const PhobosTipValues*, wchar_t*, uint32_t);
} PhobosTooltipV1;
#pragma pack(pop)
