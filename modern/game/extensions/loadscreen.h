// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_LOADSCREEN_SERVICE "yr.loadscreen"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// All inputs are borrowed only for the duration of configure(). key() returns
// the rules key by ordinal, or checks a non-null name for membership instead.
typedef struct YR_LoadScreenInputV1 {
    YR_SidebarConfigV2 config;
    int32_t side_index;
    const char* (__cdecl *key)(void* context, const char* section, int32_t ordinal, const char* name);
} YR_LoadScreenInputV1;

typedef struct YR_LoadLayerV1 {
    char image[128], palette[128];
    int32_t dx, dy;
} YR_LoadLayerV1;

typedef struct YR_LoadArtV1 {
    YR_LoadLayerV1 title, frame, bar;
} YR_LoadArtV1;

typedef struct YR_LoadScreenV1 {
    uint32_t struct_size;
    void* state;
    // Return nonzero to override one or more campaign layers. Empty fields
    // leave stock art intact. Offsets are relative to the native anchors.
    int32_t (__cdecl *configure)(void*, const YR_LoadScreenInputV1*, YR_LoadArtV1*);
} YR_LoadScreenV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
