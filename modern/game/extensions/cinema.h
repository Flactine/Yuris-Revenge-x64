// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_CINEMA_SERVICE "yr.cinema"
#define YR_TEXT_ACTION_SERVICE "yr.text_action"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Frame-local output, times in milliseconds. Strings are borrowed until the
// next frame, text action, scenario change or service disconnect.
typedef struct YR_CinemaFrameV1 {
    int32_t hide_hud, bar_height, full_bar_height;
    int32_t sidebar_reveal, subtitle_opacity; // 0..1000
    uint32_t sidebar_rgb;
    const wchar_t *title, *location, *subtitle;
    uint64_t revision; // Changes with the text, not the fade.
} YR_CinemaFrameV1;

typedef struct YR_CinemaV1 {
    uint32_t struct_size;
    void* state;
    void (__cdecl *frame)(void*, uint32_t now, int32_t locked, int32_t height, YR_CinemaFrameV1*);
    int32_t (__cdecl *hide_hud)(void*);
    int32_t (__cdecl *show_subtitle)(void*, uint32_t now, int32_t locked, const wchar_t* text);
    // RGB565 crop of the revealed panel, valid only during this call.
    void (__cdecl *decorate)(void*, uint32_t now, uint16_t* pixels, int32_t stride_pixels,
        int32_t width, int32_t height);
} YR_CinemaV1;

// A consumer routes the original text action to an optional subtitle service.
// Return 1 only when the message has actually been accepted.
typedef struct YR_TextActionV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *show)(void*, uint32_t now, int32_t locked, const wchar_t* text);
} YR_TextActionV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#if defined(YR_MODERN_BUILD)
namespace GameExtensions {
inline YR_CinemaFrameV1 CinemaFrame{};
}
#endif
#endif
