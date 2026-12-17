// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

#define PH_TEAM_REPAIR_SERVICE "Phobos.TeamRepair"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)

// One immutable snapshot per waypoint evaluation. No engine object crosses
// the DLL boundary. The alliance can differ between surviving engineers.
typedef struct PH_RepairSiteV1 {
    int32_t repairable, warping, selling;
    int32_t bridge_hut, broken_bridge;
    int32_t damaged, restorable_rubble, civilian_garrison;
} PH_RepairSiteV1;

typedef struct PhobosTeamRepairV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *should_repair)(const PH_RepairSiteV1*, int32_t allied);
} PhobosTeamRepairV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
