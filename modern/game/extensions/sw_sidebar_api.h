// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct PhobosSWOptionsV1 {
    int32_t enabled, allow_by_default, threshold;
    int32_t pyramid, interval, offset, height, rows, columns;
    int32_t toggle_key, fire_keys;
} PhobosSWOptionsV1;
typedef struct PhobosSWArtV1 {
    char top[128], center[128], bottom[128], on[128], off[128];
} PhobosSWArtV1;
typedef struct PhobosSWItemV1 {
    int32_t index, priority, recharge;
    const wchar_t* name; // Borrowed for ordering only; the owner retains it.
    int32_t column, row, x, y; // Output in local HUD pixels.
} PhobosSWItemV1;
typedef struct PhobosSWBarV1 {
    void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSWOptionsV1*);
    void (__cdecl *skin)(const YR_SidebarConfigV2*, PhobosSWArtV1*);
    int32_t (__cdecl *eligible)(const YR_SidebarConfigV2*, const PhobosSWOptionsV1*,
        const char* country, const char* type, int32_t* priority);
    // Order in place. Returns the visible prefix fitting in the available space.
    int32_t (__cdecl *layout)(const PhobosSWOptionsV1*, int32_t width, int32_t height,
        PhobosSWItemV1* items, int32_t count);
} PhobosSWBarV1;
#pragma pack(pop)
const void* PhobosSWBarAPI(void);
uint32_t PhobosSWBarAPISize(void);
#ifdef __cplusplus
}
#endif
