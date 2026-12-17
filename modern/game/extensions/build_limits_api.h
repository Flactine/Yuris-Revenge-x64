// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 8)

#define PH_BUILD_LIMITS_SERVICE "Phobos.BuildLimits"

// Stable packed type slots. For group members weight is Factor and limit
// is Nums. For bonus providers weight is the increment and limit is the
// optional MaxCount. Borrow all inputs only for this call.
typedef struct PH_LimitTermV1 {
    int32_t slot;
    int32_t weight;
    int32_t limit;
} PH_LimitTermV1;

typedef int32_t (__cdecl *PH_LimitCountV1)(void* context, int32_t slot, int32_t queued, int32_t extra);

// count returns a non-negative amount or a negative value on failure.
// blocked is read-only, returns 1 to deny a new order. In shared mode the
// first limit is the group cap. Otherwise any selects any/all matching.
typedef struct PhobosBuildLimitsV1 {
    uint32_t struct_size;
    uint32_t semantics;
    int32_t (__cdecl *blocked)(void* context, PH_LimitCountV1 count, const PH_LimitTermV1* members,
        uint32_t size, const PH_LimitTermV1* extras, uint32_t extra_size, int32_t product,
        int32_t factor, int32_t shared, int32_t any, int32_t queue, int32_t ceiling);
} PhobosBuildLimitsV1;

#pragma pack(pop)

#ifdef __cplusplus
}
#endif
