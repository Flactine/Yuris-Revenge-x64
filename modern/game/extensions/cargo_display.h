// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_CARGO_DISPLAY_SERVICE "yr.cargo.display"
#pragma pack(push, 8)
typedef struct YR_CargoStyleV1 {
    char image[128], box[128]; // empty image uses the native pip art
    int32_t count, spacing, x, y; // zero count/spacing select unit/art defaults
    int32_t frame, partial_frame, empty_frame, box_frame, box_x, box_y;
} YR_CargoStyleV1;
typedef struct YR_CargoRunsV1 { int32_t full, partial, empty; } YR_CargoRunsV1;
typedef struct YR_CargoDisplayV1 {
    uint32_t struct_size;
    // Game thread only. Type is borrowed for the call. Style is immutable
    // until the next configuration/reset or disconnect; never retain it.
    const YR_CargoStyleV1* (__cdecl *style)(const char* type, int32_t native_capacity);
    // Native storage is read-only. A zero result skips the extra bar.
    int32_t (__cdecl *runs)(double amount, int32_t capacity, int32_t count, YR_CargoRunsV1*);
} YR_CargoDisplayV1;
#pragma pack(pop)
