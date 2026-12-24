// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
// Optional V1 declaration, borrowed until disconnect. The module reserves
// this wire event for host delivery. Payload is LE uint16 index, int32
// displayed level and 1..58 exact ID bytes without terminator.
#define YR_CHOICE_ROUTE_SERVICE "yr.counter.choice.route"
typedef struct YR_ChoiceRouteV1 {
    uint32_t struct_size, event;
    uint64_t provider;
} YR_ChoiceRouteV1;
