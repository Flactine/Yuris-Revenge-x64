// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PH_TEAM_FLOW_SERVICE "Phobos.TeamFlow"
#pragma pack(push, 8)
enum { PH_FLOW_PASS, PH_FLOW_TIMER, PH_FLOW_SKIP, PH_FLOW_CALL, PH_FLOW_RETURN,
       PH_FLOW_WEIGHT, PH_FLOW_CLEAR_SUCCESS };
typedef struct PH_FlowInputV1 {
    int32_t id, argument, choices;
    double success_delta, failure_delta;
    void* context;
    int32_t (__cdecl *draw)(void*, int32_t low, int32_t high);
} PH_FlowInputV1;
typedef struct PH_FlowActionV1 {
    int32_t parameter; // signed timer period or chosen list slot
    double delta;
} PH_FlowActionV1;
typedef struct PhobosTeamFlowV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *decide)(const PH_FlowInputV1*, PH_FlowActionV1*);
} PhobosTeamFlowV1;
#pragma pack(pop)
