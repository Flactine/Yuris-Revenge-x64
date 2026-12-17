// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PH_TEAM_ORDERS_SERVICE "Phobos.TeamOrders"
#pragma pack(push, 8)

enum { PH_ORDER_AREA, PH_ORDER_RETURN, PH_ORDER_SELECT, PH_ORDER_HOLD, PH_ORDER_FOLLOW };
typedef struct PH_OrderMemberV1 {
    int32_t ammo, capacity, self_reload, aircraft, airport_bound;
    int32_t leadership, initiated, leader, nearby, attacking;
} PH_OrderMemberV1;

// Synchronous, borrowed cursor. SELECT marks the current member as the
// reference for the next pass. No object or cursor survives this step.
typedef struct PH_OrderOpsV1 {
    void* context;
    int32_t (__cdecl *next)(void*, int32_t rewind, PH_OrderMemberV1*);
    void (__cdecl *issue)(void*, int32_t order);
} PH_OrderOpsV1;
typedef struct PhobosTeamOrdersV1 {
    uint32_t struct_size, semantics;
    // A nonnegative delay arms the native team timer on entry only.
    int32_t (__cdecl *step)(const PH_OrderOpsV1*, int32_t id, int32_t argument,
        int32_t first, int32_t remaining, int32_t* delay);
} PhobosTeamOrdersV1;
#pragma pack(pop)
