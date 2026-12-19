// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_policy.h"
#define YR_MISSION_DISPLAY_SERVICE "yr.mission.display"
#pragma pack(push,8)
typedef struct YR_MissionPageV1 {
    int32_t x,y,rows,count,remaining,done,required;
    uint16_t text[32][96];
} YR_MissionPageV1;
typedef struct YR_MissionDisplayV1 {
    uint32_t struct_size;
    // All pointers expire on return. Only the local owner's read-only
    // counter accessor, frame and available credits are populated.
    int32_t (__cdecl *page)(const YR_CounterEventV1*,YR_MissionPageV1*);
} YR_MissionDisplayV1;
#pragma pack(pop)
