// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_TACTICAL_ZOOM_SERVICE "yr.tactical.zoom"
#define YR_CAMERA_ACTION_SERVICE "yr.camera.action"
#define YR_FIXED_VIEW_SERVICE "yr.camera.fixed"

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
// Optional local presentation for unhandled scenario actions. Never changes
// the simulation result. The host applies a queued cut at a safe frame.
typedef struct YR_CameraActionV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *cut)(void*, int32_t action, int32_t param3, const YR_ZoomInputV1*, YR_ZoomDecisionV1*);
} YR_CameraActionV1;
// Pure validation. Positive requests a pinned view, negative restores 100%.
// The host calls accept only after validating waypoint and surface limits.
typedef struct YR_FixedViewV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *plan)(void*, int32_t action, int32_t width, int32_t height, int32_t waypoint);
    void (__cdecl *accept)(void*);
} YR_FixedViewV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#if defined(YR_X64_DX11)
namespace YR::Display {
void Battlefield_Camera_Action(int action, int param3, int param4 = 0, int param5 = 0) noexcept;
}
#endif
#endif
