// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_STRIKE_SERVICE "Phobos.MapStrike"
#define PH_STRIKE_VALID 1
#define PH_STRIKE_NEUTRAL 2
#define PH_STRIKE_HUMAN 4
#define PH_STRIKE_DEFEATED 8
#define PH_STRIKE_OBSERVER 16

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct PH_StrikePlan {
    int32_t slot, x, y;
} PH_StrikePlan;

typedef struct PH_StrikeOps {
    void* context;
    int32_t house_count, weapon_count, sum_min, sum_max, diff_min, diff_max;
    // Returns a slot, or -1 for an unknown nonnegative country/MP code.
    int32_t (__cdecl *resolve)(void*, int32_t house);
    // Returns a mask of PH_STRIKE_* flags; VALID marks a valid slot.
    int32_t (__cdecl *traits)(void*, int32_t slot);
    // Returns 1 and writes valid coordinates on success.
    int32_t (__cdecl *waypoint)(void*, int32_t index, int32_t* x, int32_t* y);
    // Inclusive uniform draw; returns 1 and writes the value on success.
    int32_t (__cdecl *random)(void*, int32_t low, int32_t high, int32_t* out);
} PH_StrikeOps;

typedef struct PhobosMapStrikeV1 {
    uint32_t struct_size, semantics;
    // Returns 1 only on a valid selection; result is unchanged on failure.
    int32_t (__cdecl *plan)(const PH_StrikeOps*, int32_t id, int32_t weapon,
                            int32_t house, int32_t x, int32_t y,
                            PH_StrikePlan* result);
} PhobosMapStrikeV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
