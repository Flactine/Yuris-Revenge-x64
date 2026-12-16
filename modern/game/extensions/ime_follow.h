// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_IME_FOLLOW_SERVICE "yr.ime_follow"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Only metrics cross the DLL boundary. Both the text and the input context
// belong to the host. The callback is synchronous and must not be retained.
typedef struct YR_ImeCaretV1 {
    int32_t edit_x, edit_y, prefix_width, line_height;
    int32_t logical_width, logical_height;
    int32_t viewport_x, viewport_y, viewport_width, viewport_height;
} YR_ImeCaretV1;
typedef int32_t (__cdecl *YR_ApplyImeAnchorV1)(void*, int32_t client_x, int32_t client_y);
typedef struct YR_ImeFollowV1 {
    uint32_t struct_size;
    void* state;
    // Begin a new input session. A fresh context may have the same coordinates.
    void (__cdecl *begin)(void*, const YR_SidebarConfigV2*);
    int32_t (__cdecl *enabled)(void*);
    void (__cdecl *update)(void*, const YR_ImeCaretV1*, YR_ApplyImeAnchorV1, void*);
} YR_ImeFollowV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
