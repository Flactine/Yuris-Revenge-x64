// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_MAP_EVENTS_SERVICE "Phobos.MapEvents"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Synchronous only. The host owns the trigger, strings and all game state.
// Strings are borrowed and valid only for the duration of the call.
// Event ids: 601/602 (owns), 604 (type + house), 605 (list index + house),
// 606 (active attached effect type, no house operand).
// 604/605 only: -1 selects any owner, <= -2 selects the trigger owner
// (callback receives -2), >= 0 selects a specific house.
// Callbacks return 1 for a match, 0 for no match, -1 for invalid input.
typedef struct PH_MapEventOps {
    void* context;
    // Returns -1 for an invalid house/type, 0 when absent, 1 when present.
    int32_t (__cdecl *owns)(void*, int32_t house, const char* type);
    // Receives -2 for trigger owner queries; called only for non-wildcard houses.
    int32_t (__cdecl *matches_house)(void*, int32_t house);
    // A techno type for 604 or an attached effect type for 606.
    int32_t (__cdecl *matches_type)(void*, const char* type);
    // index is a strict unsigned decimal in [0, INT32_MAX].
    int32_t (__cdecl *matches_list)(void*, int32_t index);
} PH_MapEventOps;

typedef struct PhobosMapEventsV1 {
    uint32_t struct_size, semantics;
    // Returns 1 only when the selected event and callback succeed; else 0.
    int32_t (__cdecl *evaluate)(const PH_MapEventOps*, int32_t id,
                                int32_t house, const char* text);
} PhobosMapEventsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
