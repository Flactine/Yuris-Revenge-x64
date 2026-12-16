// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_CURSOR_ART_SERVICE "yr.cursor_art"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_CursorArtV1 {
    uint32_t struct_size;
    void* state;
    // Return nonzero with a replacement sheet name. The host owns the image,
    // checks the cursor table and retains native frame and hotspot handling.
    int32_t (__cdecl *select_image)(void*, const YR_SidebarConfigV2*, char* name, uint32_t capacity);
} YR_CursorArtV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
