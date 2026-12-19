// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_DIRECTIONAL_SERVICE "yr.aircraft.heading"
#pragma pack(push,8)
typedef struct YR_HeadingCellV1 { int16_t X,Y; } YR_HeadingCellV1;
typedef struct YR_HeadingRouteV1 { YR_HeadingCellV1 entry, target, exit; } YR_HeadingRouteV1;
typedef int32_t (__cdecl *YR_HeadingInsideV1)(int32_t x,int32_t y);
typedef struct YR_DirectionalV1 {
    uint32_t struct_size;
    // Negative means native input. Nonnegative selects two-click heading
    // and gives parallel spacing in cells. All arguments expire on return.
    int32_t (__cdecl *spacing)(const YR_SidebarConfigV2*,const char* section);
    int32_t (__cdecl *route)(YR_HeadingCellV1 first,YR_HeadingCellV1 second,
        int32_t lane,int32_t count,int32_t spacing,YR_HeadingInsideV1 inside,YR_HeadingRouteV1* out);
} YR_DirectionalV1;
// Optional tail. Old hosts keep the original two-click policy.
typedef struct YR_DirectionalDragV1 {
    YR_DirectionalV1 base;
    int32_t (__cdecl *drag_spacing)(const YR_SidebarConfigV2*,const char* section);
} YR_DirectionalDragV1;
#pragma pack(pop)
