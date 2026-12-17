// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno_ref_api.h"

#define PH_TEAM_LOAD_SERVICE "Phobos.TeamLoad"
#define YR_CARRYALL_BOARDING_SERVICE "Kaleidoscope.CarryallBoarding"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)

enum { YR_BOARD_DECLINED = -1, YR_BOARD_NATIVE = 0, YR_BOARD_PENDING = 1 };
typedef struct YR_CarryallBoardingV1 {
    uint32_t struct_size, semantics;
    // Borrowed references. Only PENDING may start work. Other results must
    // leave both objects and the roster unchanged for native iteration.
    int32_t (__cdecl *request)(const YR_TechnoRefV1* carrier, const YR_TechnoRefV1* rider);
} YR_CarryallBoardingV1;

typedef struct PH_LoadCarrierV1 {
    double size_limit;
    int32_t remaining, airborne;
} PH_LoadCarrierV1;
typedef struct PH_LoadRiderV1 {
    double size;
    int32_t entering, aircraft;
} PH_LoadRiderV1;

// Synchronous game-thread cursor. A new carrier rewinds the rider cursor.
// Only issue an order for the current pair, and stop iteration immediately
// after enter() or a pending boarding request. No callback may be retained.
typedef struct PH_LoadOpsV1 {
    void* context;
    int32_t (__cdecl *next_carrier)(void*, PH_LoadCarrierV1*);
    int32_t (__cdecl *next_rider)(void*, PH_LoadRiderV1*);
    int32_t (__cdecl *boarding)(void*); // optional
    void (__cdecl *enter)(void*);
} PH_LoadOpsV1;
typedef struct PhobosTeamLoadV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *step)(const PH_LoadOpsV1*); // 1 complete, 0 wait
} PhobosTeamLoadV1;

#pragma pack(pop)
#ifdef __cplusplus
}
#endif
