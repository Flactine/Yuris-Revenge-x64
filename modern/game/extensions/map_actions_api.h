// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_MAP_ACTIONS_SERVICE "Phobos.MapActions"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Synchronous only. The host owns the trigger, strings and all changed state.
typedef struct PH_MapActionOps {
    void* context;
    void (__cdecl *redeploy)(void*, int32_t enabled);
    // A null type selects all convertible buildings of this house.
    void (__cdecl *undeploy)(void*, const char* type, int32_t house, int32_t waypoint);
    int32_t (__cdecl *attach)(void*, int32_t follower_index);
    void (__cdecl *next)(void*, const char* filename);
} PH_MapActionOps;

typedef struct PhobosMapActionsV1 {
    uint32_t struct_size, semantics;
    // Returns the native action result. Invalid follower indices fail the action.
    int32_t (__cdecl *action)(const PH_MapActionOps*, int32_t id, int32_t p3,
                             int32_t waypoint, const char* text, int32_t campaign);
    int32_t (__cdecl *can_pack)(int32_t yard, int32_t redeploy, int32_t controlled);
} PhobosMapActionsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
