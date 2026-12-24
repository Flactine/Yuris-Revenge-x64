// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_replay.h"
#include "observation_policy.h"
#include "unit_policy.h"
// Optional declaration by the registered simulation module. Pointers are
// borrowed through disconnect. The host verifies the services, configuration
// and module digest before simulation. No general offline callbacks are enabled.
#define YR_SYNCED_RULES_SERVICE "yr.rules.sync"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
typedef struct YR_SyncedRulesV1 {
    uint32_t struct_size, reserved;
    uint64_t provider, configuration;
    const YR_CounterPolicyV1* counters;
    const YR_ObservationPolicyV1* observation; // extra, filter and burst only
    const YR_UnitPolicyV1* units; // carrier traits and lift decisions only
    // Per type, synchronous. Only the supplied shared INI view may be read.
    void (__cdecl *configure)(const YR_SidebarConfigV2*,const char*,YR_EntryExistsV1,YR_ListEntriesV1);
} YR_SyncedRulesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
