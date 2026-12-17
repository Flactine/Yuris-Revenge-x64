// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_PRODUCER_PROGRESS_SERVICE "yr.production.progress"
#define YR_FACTORY_BARS_SERVICE "yr.display.factory_bars"
#pragma pack(push,8)
// Borrowed, per-producer snapshot. The engine supplies physical slot indices
// in configured order and completion in native steps. -1 means idle.
typedef struct YR_ProgressInputV1 {
    int32_t independent, order[2], slots[3];
} YR_ProgressInputV1;
typedef struct YR_ProducerProgressV1 {
    uint32_t struct_size;
    // A handled idle producer must not inherit another factory's job.
    int32_t (__cdecl *read)(const YR_ProgressInputV1*, int32_t* first, int32_t* second);
} YR_ProducerProgressV1;
typedef struct YR_FactoryStyleV1 {
    int32_t enabled, visibility, x, y, frame;
    char shape[128];
} YR_FactoryStyleV1;
typedef struct YR_FactoryBarsV1 {
    uint32_t struct_size;
    void (__cdecl *configure)(const YR_SidebarConfigV2*, YR_FactoryStyleV1*);
} YR_FactoryBarsV1;
#pragma pack(pop)
