// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#pragma pack(push, 8)
typedef struct PhobosSelectedOptions {
    int32_t enabled, expand, maxCameos, ingameTimer;
    char panel[128], emblem[128], bottom[128], main[128], toggle[128], palette[128];
    char protocol[128], protocolPalette[128];
} PhobosSelectedOptions;
enum { PH_VALUE_NONE, PH_VALUE_HP, PH_VALUE_AMMO, PH_VALUE_PASSENGERS, PH_VALUE_STORAGE };
typedef struct PhobosSelectedLine {
    int32_t value, divisor;
    uint32_t color;
} PhobosSelectedLine;
typedef struct PhobosSelectedType {
    char group[64];
    PhobosSelectedLine upper, below;
} PhobosSelectedType;
typedef struct PhobosSelectedView {
    int32_t width, height, selected, groups, start, observer;
    int32_t panelWidth, hasMain, hasEmblem, hasToggle;
    int32_t protocolWidth, protocolHeight;
} PhobosSelectedView;
typedef struct PhobosSelectedLayout {
    int32_t bottom, width, height, footer, toggleX, extra, panel, multi;
    int32_t grouped, first, visible, lastStart, protocolX, protocolY;
} PhobosSelectedLayout;
enum { PH_OUTSIDE, PH_BACKGROUND, PH_TOGGLE, PH_EXPAND, PH_LEFT, PH_RIGHT,
    PH_PROTOCOL, PH_CAMEO = 16 };
typedef struct PhobosSelectedV1 {
    void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSelectedOptions*);
    void (__cdecl *type)(const YR_SidebarConfigV2*, const char*, PhobosSelectedType*);
    void (__cdecl *layout)(const PhobosSelectedOptions*, const PhobosSelectedView*, PhobosSelectedLayout*);
    int32_t (__cdecl *hit)(const PhobosSelectedView*, const PhobosSelectedLayout*, int32_t x, int32_t y);
    // Index in a group to affect, or -1 to affect all matching units.
    int32_t (__cdecl *pick)(int32_t count, uint32_t frame, int32_t shift);
} PhobosSelectedV1;
#pragma pack(pop)
