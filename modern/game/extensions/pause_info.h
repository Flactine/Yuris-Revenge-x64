// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>

// Optional, local-only pause dialog text. One publisher, ABI 1. All fields
// are NUL-terminated UTF-16 (Windows). No pointers or callbacks to retain.
#define YR_PAUSE_INFO_SERVICE "YR.PauseInfo"
#pragma pack(push, 8)
typedef struct YR_PauseInfoV1 {
    uint32_t struct_size;
    wchar_t title[64];
    wchar_t about[24];
    wchar_t message[320];
    wchar_t back[24];
} YR_PauseInfoV1;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(YR_PauseInfoV1) == 868);
#endif
