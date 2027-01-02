// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
// Opt in to a second VISIBLE_ART call before the selected body. Older
// hosts return zero so callers can retry plain VISIBLE_ART. Only the early
// call sets this bit in event.kind. Bounds are available after drawing.
enum { YR_B_VISIBLE_ART_LAYERED=0x10000|YR_B_VISIBLE_ART, YR_B_SELECTION_BEFORE=0x40000000 };
#pragma pack(push,8)
// Optional VISIBLE_ART prefix extension. Borrowed only for this callback.
// Ground coordinates are tactical pixels. No object pointers cross the ABI.
typedef struct YR_BSelectionArtV1 {
    YR_BVisibleArtV1 base;
    int32_t ground_valid,ground_x,ground_y,airborne;
    int32_t (__cdecl *line)(int32_t x,int32_t y,int32_t end_x,int32_t end_y,uint32_t rgb,int32_t dashed);
} YR_BSelectionArtV1;
#pragma pack(pop)
