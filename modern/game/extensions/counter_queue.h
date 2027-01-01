// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_COUNTER_QUEUE_SERVICE "yr.counter.queue"
#pragma pack(push,8)
// Optional rules-local translation for queued work and tier channels.
// save_slot and load_slot are used only during serialization and restore.
// Borrowed, case-sensitive meter name. Calls are synchronous on the simulation
// thread. Slots are one-based within this meter. Zero means no such binding.
typedef struct YR_CounterQueueV1 {
    uint32_t struct_size;
    int32_t (__cdecl *save_slot)(const char* meter,int32_t impact);
    int32_t (__cdecl *load_slot)(const char* meter,int32_t slot,uint32_t* order);
    // Optional tail. Resolve a one-based dispatch ordinal for a stored layer.
    // Returns zero if the meter is not registered.
    uint32_t (__cdecl *meter_id)(uint32_t ordinal);
} YR_CounterQueueV1;
#pragma pack(pop)
