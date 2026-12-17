// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>

#define PH_BANNER_SERVICE "Phobos.Banner"

#pragma pack(push, 8)

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PH_BannerClockV1 {
    int32_t duration, delay, frame;
} PH_BannerClockV1;

typedef int32_t (__cdecl *PhobosBannerFormatKindFn)(const char* text);
typedef int32_t (__cdecl *PhobosBannerComposeFn)(
    int32_t kind, const wchar_t* text, int32_t has_variable, int32_t value,
    wchar_t* out, uint32_t capacity);
typedef int32_t (__cdecl *PhobosBannerAnchorFn)(
    int32_t percent, int32_t viewport, int32_t extent, int32_t alignment, int32_t clamp);
typedef int32_t (__cdecl *PhobosBannerTickFn)(
    PH_BannerClockV1* state, int32_t duration, int32_t delay, int32_t refresh, int32_t frames);

// No host pointers are retained. compose writes a complete terminated result
// or leaves the destination unchanged (input/output may not overlap).
// anchor uses a percentage and a near/center/far alignment (0/1/2).
// tick advances one presentation, returning -1 if hidden or the SHP frame.
// Initialize the clock to {duration,delay,0}. Non-SHP banners pass frames=0.
typedef struct PhobosBannerV1 {
    uint32_t struct_size, semantics;
    PhobosBannerFormatKindFn format_kind;
    PhobosBannerComposeFn compose;
    PhobosBannerAnchorFn anchor;
    PhobosBannerTickFn tick;
} PhobosBannerV1;

#ifdef __cplusplus
}
#endif

#pragma pack(pop)
