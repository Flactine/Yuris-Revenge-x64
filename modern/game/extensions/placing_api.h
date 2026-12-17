// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_PLACING_SERVICE "Phobos.ExtendedBuildingPlacing"
enum { PH_PLACE_CHECK = 1, PH_PLACE_MOVE = 2, PH_PLACE_LAST = 4 };

#pragma pack(push,8)
// Pure operations. Input arrays and output are borrowed for one call only.
// Run on the host simulation thread. No engine object crosses this ABI.
typedef struct PhobosPlacingV1 {
    uint32_t struct_size;
    // Frame offset from the original order. CHECK every 8 frames, MOVE every
    // 40. At 240 give a clear site one final chance, never issue another move.
    uint32_t (__cdecl *schedule)(uint32_t elapsed);
    // Find distinct evacuation cells for all stationary units. offsets has
    // units+1 entries starting at 0 and ending at edges. choices are cell
    // indices in [0,cells), in preference order. Write units results only on
    // complete success. Return 1 on success, otherwise 0.
    int32_t (__cdecl *assign)(uint32_t units, uint32_t cells, uint32_t edges,
        const uint32_t* offsets, const uint32_t* choices, uint32_t* results);
} PhobosPlacingV1;

// Optional tail for native DeploysInto and AI placement. Legacy clients can
// still request only PhobosPlacingV1. All calls are pure, with no retained data.
enum { PH_AUTO_DEPLOY = 1, PH_AUTO_AI = 2 };
enum { PH_AUTO_CLEAR = 0, PH_AUTO_MOBILE = 1, PH_AUTO_BLOCKED = 2 };
enum { PH_AUTO_ABORT = 0, PH_AUTO_PLACE = 1, PH_AUTO_WAIT = 2, PH_AUTO_MOVE = 3 };
typedef struct PhobosPlacingAutoV1 {
    PhobosPlacingV1 base;
    // Elapsed since first blocked attempt, elapsed since last evacuation order
    // (UINT32_MAX on first attempt). Delay is in game frames, nonzero for WAIT and MOVE.
    uint32_t (__cdecl *decide)(uint32_t kind, uint32_t state, uint32_t elapsed,
        uint32_t since_move, uint32_t* delay);
} PhobosPlacingAutoV1;
#pragma pack(pop)
