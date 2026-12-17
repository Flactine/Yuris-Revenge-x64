// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_HOUSE_ACTIONS_SERVICE "Phobos.HouseActions"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Pure deterministic policy for map actions 606..610. No game state or allocation.
// plan: 1 on success, 0 for invalid id/arguments or null out (out unchanged).
// edit: applies 606 operations to current; 1 on success, 0 for invalid op,
// invalid shift, zero divisor or null result (result unchanged).
// selector: 606/607 country or MP slot (-1 all), 608 target (-1 auto,
// -2 no enemy), 609 radar mode 0..3, 610 delay in frames (-1 rules).
typedef struct PH_HouseOrder {
    int32_t selector, operation, operand;
} PH_HouseOrder;

typedef struct PhobosHouseActionsV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *plan)(int32_t id, int32_t value, int32_t p3, int32_t p4,
                            PH_HouseOrder* out);
    int32_t (__cdecl *edit)(int32_t current, int32_t operation, int32_t operand,
                            int32_t* result);
} PhobosHouseActionsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
