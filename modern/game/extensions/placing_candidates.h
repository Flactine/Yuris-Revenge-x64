// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phobos_rule_views.h"
#include "techno_ref_api.h"

// Optional tail of Phobos.ExtendedBuildingPlacing ABI 1. All arrays and
// outputs are caller-owned for one synchronous call on the simulation thread.
#pragma pack(push,8)
enum { PH_SITE_BATCH = 32 };
typedef struct PH_SiteOccupantV1 {
    int32_t kind;       // YR_TECHNO_*; only infantry and vehicles are candidates.
    uint32_t motion;    // YR_FOOT_HAS_DESTINATION and YR_FOOT_MOVING only.
    uint32_t excluded;  // 1 = ignore this occurrence (e.g. the deployer), else 0.
} PH_SiteOccupantV1;

typedef struct PhobosSiteSelectionV1 {
    PhobosSiteRulesV1 base;
    // Return 1 and set bit i for each stationary candidate. Preserve input
    // order and duplicates. No orders, retained state or engine callbacks.
    // Reject null buffers, count outside 1..32 or malformed rows with 0;
    // leave mask unchanged on failure. Unused output bits must be zero.
    int32_t (__cdecl *select)(uint32_t count, const PH_SiteOccupantV1* rows, uint32_t* mask);
} PhobosSiteSelectionV1;
#pragma pack(pop)
