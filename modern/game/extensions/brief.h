// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_BRIEF_SERVICE "yr.brief"
#define YR_BRIEF_VARIABLES_SERVICE "yr.brief.variables"
// Native fallbacks, not aliases for IHCore state. Scenario names take priority.
// Exact keys: scenario logic frame and current player's Available_Money total.
#define YR_BRIEF_NATIVE_FRAME L"native:frame"
#define YR_BRIEF_NATIVE_CREDITS L"native:credits"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// All views are borrowed until the next configuration or disconnect.
// Use text for bitmap rendering, markup for native CSF styled text.
typedef struct YR_BriefLineV1 {
    const wchar_t* text;
    const wchar_t* markup;
} YR_BriefLineV1;
typedef struct YR_BriefTextV1 {
    uint64_t revision;
    const YR_BriefLineV1* lines;
    uint32_t count;
    int32_t max_line_width;
} YR_BriefTextV1;
typedef struct YR_BriefBoxV1 {
    int32_t x, y, width, height; // Relative to the unobstructed tactical view.
    int32_t padding, advance;
    uint32_t backdrop_percent;
} YR_BriefBoxV1;
typedef struct YR_BriefV1 {
    uint32_t struct_size;
    void* state;
    const YR_BriefTextV1* (__cdecl *text)(void*);
    // Measure the longest and tallest lines in display pixels before placement.
    int32_t (__cdecl *place)(void*, int32_t view_width, int32_t view_height,
        int32_t line_width, int32_t line_height, YR_BriefBoxV1*);
} YR_BriefV1;
// Optional external integer variables for an unqualified, unresolved
// briefing key. Borrowed UTF-16 string valid only during this call.
// A return of 1 publishes the signed value. Otherwise preserve the token.
// Called from presentation only. Never mutate the simulation here.
typedef struct YR_BriefVariablesV1 {
    uint32_t struct_size;
    int32_t (__cdecl *read)(const uint16_t* key,int32_t* value);
} YR_BriefVariablesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
