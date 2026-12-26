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
    // Optional tail. Both registry bytes and struct_size must cover it.
    // pixels points to the clipped tooltip's top left, pitch is in pixels.
    float (__cdecl *blur_size)(const YR_SidebarConfigV2*);
    void (__cdecl *blur_rgb565)(uint16_t* pixels, int32_t width, int32_t height, int32_t pitch, float size);
} PhobosTooltipV1;
// Optional ABI 1 prefix extension. Synchronous, local presentation only.
// With type==NULL return the player switch, otherwise the per-type mask.
// No pointers or configuration views are retained after this call.
enum { PH_TIP_CARGO_ON=1, PH_TIP_HIDE_TRANSPORT=2, PH_TIP_HIDE_PASSENGER=4 };
typedef struct PhobosCargoTipsV1 {
    PhobosTooltipV1 base;
    uint32_t (__cdecl *cargo)(const YR_SidebarConfigV2*, const char* type);
} PhobosCargoTipsV1;
// Optional ABI 1 tail. Counts are supplied by the host; configuration and
// text pointers are borrowed for this synchronous presentation call only.
typedef struct PhobosShotsTipsV1 {
    PhobosCargoTipsV1 base;
    void (__cdecl *format_shots)(const YR_SidebarConfigV2*, const PhobosTipOptions*,
        const PhobosTipValues*, int32_t remaining, int32_t total, wchar_t*, uint32_t);
} PhobosShotsTipsV1;
#define PHOBOS_TOOLTIP_V1_BASE_SIZE offsetof(PhobosTooltipV1, blur_size)
#pragma pack(pop)
