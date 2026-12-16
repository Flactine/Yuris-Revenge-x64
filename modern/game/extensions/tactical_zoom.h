// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_TACTICAL_ZOOM_SERVICE "yr.tactical.zoom"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_ZoomInputV1 {
    int32_t width, height;                // unzoomed world, excluding the sidebar
    int32_t minimum, maximum, target;     // safe limits and queued percent
    int32_t wheel_delta, control, reset;  // 120 per notch, Ctrl held, middle-double-click
} YR_ZoomInputV1;
typedef struct YR_ZoomDecisionV1 {
    int32_t percent, duration_ms, smooth_downscale;
} YR_ZoomDecisionV1;
typedef struct YR_TacticalZoomV1 {
    uint32_t struct_size;
    void* state;
    // Called after HUD routing. Zero consumes the gesture without changing
    // the camera. Host validates bounds and retains allocation and picking.
    int32_t (__cdecl *request)(void*, const YR_ZoomInputV1*, YR_ZoomDecisionV1*);
    // Called only after a successful change. Returns nonzero for plain text.
    int32_t (__cdecl *message)(void*, int32_t percent, wchar_t* output, uint32_t capacity);
} YR_TacticalZoomV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
