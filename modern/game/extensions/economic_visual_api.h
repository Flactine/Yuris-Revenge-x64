// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"
#include "yrpp_b_api.h"
#pragma pack(push,8)
// Optional transport() tail. Output belongs to caller, valid for this call.
// refund is the committed native refund valuation, zero on rejection. Hosts
// predating this tail ignore it; callers initialize the output themselves.
typedef struct YR_CargoReceiptV1 {YR_CargoSettlementV1 base; int32_t* refund;} YR_CargoReceiptV1;
// Optional harvest_cell() tail. Borrowed animation indices are copied before
// mutation. 1 entry=fixed, 8 entries=rotated facing, otherwise scenario RNG.
// Choices and movement binding must be identical on all simulation peers.
typedef struct YR_HarvestArtV1 {
    YR_BHarvestV1 base;
    uint32_t count,move;
    const int32_t* animations;
} YR_HarvestArtV1;
#pragma pack(pop)
