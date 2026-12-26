// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#pragma pack(push,8)
// Optional VISIBLE_ART prefix extension. Borrowed only for this callback.
// Ground coordinates are tactical pixels. No object pointers cross the ABI.
typedef struct YR_BSelectionArtV1 {
    YR_BVisibleArtV1 base;
    int32_t ground_valid,ground_x,ground_y,airborne;
    int32_t (__cdecl *line)(int32_t x,int32_t y,int32_t end_x,int32_t end_y,uint32_t rgb,int32_t dashed);
} YR_BSelectionArtV1;
#pragma pack(pop)
