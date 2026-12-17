// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_ref_api.h"

#define YR_SIMULATION_SERVICE "yr.simulation.v1"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum {
    YR_SIM_DENIED = 0, YR_SIM_SAMPLED = 1, YR_SIM_QUEUED = 2,
    YR_SIM_BAD_ARGUMENT = -1, YR_SIM_EXPIRED = -2,
    YR_SIM_REJECTED = -3, YR_SIM_QUEUE_FULL = -4
};

// Service discovery alone does not authorize simulation. Only a synchronous
// callback from an engine-approved simulation observer receives a live token.
// It is process-local, never a save, replay, random seed or ordering key.
// The callback must not throw, re-enter the engine or call a UI provider.
typedef struct YR_SimulationV1 {
    uint32_t struct_size;
    // Native scenario stream, inclusive [low, high], high-low < INT32_MAX.
    // Invalid, denied and constant ranges consume nothing. On failure the
    // caller's output is untouched.
    int32_t (__cdecl *random_range)(uint64_t token, int32_t low, int32_t high, int32_t* out);
    // Deferred until the native batch drains. Queued does not imply success.
    // Destination slot and object ID must identify the same registered house.
    // Local references never go onto the wire.
    int32_t (__cdecl *defer_capture)(uint64_t token, const YR_TechnoRefV1* subject,
        int32_t destination_slot, int32_t destination_id, int32_t announce);
} YR_SimulationV1;

typedef void (__cdecl *YR_SimulationCallbackV1)(void* context, uint64_t token);
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
