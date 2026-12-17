// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_YARD_SKIN_SERVICE "yr.sidebar.yard_skin"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum { YR_YARD_SELECT, YR_YARD_PRIMARY, YR_YARD_MAP };
enum { YR_YARD_MAP_ACTION = 18040 };
typedef struct YR_YardFrameV1 {
    int32_t from, to, progress, duration_ms; // engine side indices, 0..1000. Idle: from == to, 1000.
    uint32_t rgb; // destination color, 0xRRGGBB
} YR_YardFrameV1;
// Local presentation only. All callbacks return nonzero on success.
// Use a common wrapping millisecond clock for requests and frames.
typedef struct YR_YardSkinV1 {
    uint32_t struct_size;
    void* state;
    // After scenario display configuration. Inputs are borrowed for this call.
    // A null config clears the session. Skip observers.
    int32_t (__cdecl *configure)(void*, const YR_SidebarConfigV2*, int32_t home,
        const char* const* sides, uint32_t count);
    // Caller filters ownership. For YR_YARD_MAP use Param3
    // as side (-1 restores home) and ignore yard. Other causes ignore side.
    int32_t (__cdecl *request)(void*, uint32_t now_ms, int32_t cause, const char* yard, int32_t side);
    int32_t (__cdecl *frame)(void*, uint32_t now_ms, YR_YardFrameV1*);
    // RGB565 rectangle, 0xf81f transparent. Edge is local Y, may lie outside.
    void (__cdecl *decorate)(void*, uint32_t now_ms, uint16_t* pixels, int32_t stride_pixels,
        int32_t width, int32_t height, int32_t edge);
} YR_YardSkinV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
