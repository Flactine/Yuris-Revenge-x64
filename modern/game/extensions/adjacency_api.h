// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_ADJACENCY_SERVICE "Phobos.Adjacency"
enum { PH_ADJ_FILTER = 1, PH_ADJ_VETO = 2, PH_ADJ_NO_BUILDUP = 4 };

#pragma pack(push,8)
// Optional companion to yr.construction.providers v1. Type numbers are
// scenario-local. No borrowed configuration or object pointers are retained.
typedef struct PhobosAdjacencyV1 {
    uint32_t struct_size;
    // FILTER requests the provider checks for this target using its own
    // Adjacent. VETO also requires checking remaining cells after a grant.
    // NO_BUILDUP suppresses this type as an extra provider during construction.
    uint32_t (__cdecl *flags)(int32_t target);
} PhobosAdjacencyV1;
#pragma pack(pop)
