// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#include "ini_keys.h"
#define YR_UPGRADE_POLICY_SERVICE "yr.construction.upgrades"
#pragma pack(push,8)
// Offline rules binding. Inputs are borrowed synchronously. Each output
// belongs to the caller. A missing AI list inherits enabled user candidates,
// an explicit empty list disables automation.
typedef struct YR_UpgradeRulesV1 {
    int32_t enabled,x,y,delay,explicit_ai,ignore_level,hide;
    char manual[2048],automatic[2048],chances[2048],eva[96];
} YR_UpgradeRulesV1;
typedef struct YR_UpgradePolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *read)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_UpgradeRulesV1*);
} YR_UpgradePolicyV1;
// Optional offline layout for automatic defense hubs. Offsets are measured
// from the parent foundation origin. Other slots use the circular layout.
typedef struct YR_HubLayoutV1 {
    uint64_t offsets;
    uint8_t radius[64];
    int16_t x[64],y[64];
} YR_HubLayoutV1;
typedef struct YR_UpgradeHubV1 {
    YR_UpgradePolicyV1 base;
    int32_t (__cdecl *layout)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_HubLayoutV1*);
} YR_UpgradeHubV1;
// Optional AI planner. Synchronous, borrowed. The host owns the saved
// cursor, lane reservation and bill. Select at most one eligible candidate.
typedef struct YR_UpgradeSelectionV1 {
    int32_t count,explicit_list,initial_delay,delay,cursor;
    uint64_t approved;
    void* context;
    int32_t (__cdecl *chance)(void*,int32_t index);
    int32_t (__cdecl *draw)(void*);
    int32_t (__cdecl *eligible)(void*,int32_t index); // -1 busy defense lane, 0 no, 1 yes
} YR_UpgradeSelectionV1;
typedef struct YR_UpgradeDecisionV1 {
    YR_UpgradeHubV1 base;
    void (__cdecl *decode)(const char*,const char*,void*,void (__cdecl *)(void*,const char*,int32_t));
    int32_t (__cdecl *select)(YR_UpgradeSelectionV1*);
    int32_t (__cdecl *page)(int32_t count,int32_t capacity,int32_t* current,int32_t* pages,int32_t* offset);
} YR_UpgradeDecisionV1;
// Offline only. Borrowed synchronous query using selection->context.
// Invalid means structurally impossible, never temporary unavailability.
// READY binds the quote for this index. Any other fact invalidates it.
enum YR_UpgradeFact {
    YR_UPGRADE_INVALID = -3,
    YR_UPGRADE_INSTALLED = -2,
    YR_UPGRADE_BUSY = -1,
    YR_UPGRADE_WAIT = 0,
    YR_UPGRADE_READY = 1
};
typedef int32_t (__cdecl *YR_UpgradeFactV1)(void* context, int32_t index);
typedef struct YR_UpgradeQueueV1 {
    YR_UpgradeDecisionV1 base;
    // Return -2 to decline before any draw or state change, -1 to wait,
    // or the last READY index. Use only the supplied draw for randomness.
    // Explicit lists retain the 64-entry cursor/approved window. Waiting
    // may commit its delay and sampled window. Catalog cursor is zero or
    // last successful index + 1. Commit a selection only after Start succeeds.
    // Inputs immutable except delay, cursor and approved. Never retain facts.
    int32_t (__cdecl *select_v2)(YR_UpgradeSelectionV1* selection, YR_UpgradeFactV1 facts);
} YR_UpgradeQueueV1;
// Offline optional batch selection. Both callbacks required. All arguments
// (including names, probabilities, bit sets and context) are borrowed only
// for the synchronous call. The host owns orders, state, RNG and payments.
enum { YR_UPGRADE_BATCH_LIMIT=4096 };
typedef struct YR_UpgradeCandidateV1 {
    const char* type; // resolved product, in actual catalog order
    int32_t chance; // aligned explicit chance in 0..10000
} YR_UpgradeCandidateV1;
typedef struct YR_UpgradeBatchV1 {
    YR_UpgradeQueueV1 base;
    // Bind once after catalog resolution. count=1..4096. Fill every weight
    // in 0..10000 and return 1 to opt in. Use aligned item chances for
    // explicit lists. Otherwise chances is the raw catalog probability text.
    // Invalid or declined bindings use the legacy planner without a draw.
    int32_t (__cdecl *bind)(const char* host_type,int32_t explicit_list,const char* chances,
        const YR_UpgradeCandidateV1* items,uint32_t count,int32_t* weights);
    // Due ticks only. approved is zero. Explicit lists have cursor zero;
    // catalogs use zero or the last successful index plus one (1..count).
    // Query facts and chance through input->context. Do not use eligible.
    // words=ceil(count/64).
    // On first due tick sampled=0, pending is zero. Sample in catalog order
    // using only input->draw (at most once per candidate). Never draw again
    // or add bits when sampled=1, even for a previously empty result.
    // Bit i is pending[i/64] & (1ull << (i%64)). Padding bits must be zero.
    // Drop invalid entries. Installed entries may be dropped on explicit
    // lists only. Leave the selected bit set. On successful Start the host
    // clears it for explicit lists, or retains it and advances the catalog
    // cursor. Failed Start does neither. Set a nonnegative next delay. Return
    // the last READY index, -1 to wait, or -2 to defer before first sampling
    // and any mutation. Never replay the legacy planner after a draw.
    int32_t (__cdecl *select_v3)(const YR_UpgradeSelectionV1* input,YR_UpgradeFactV1 facts,
        uint64_t* pending,uint32_t words,int32_t sampled,int32_t* next_delay);
} YR_UpgradeBatchV1;
#pragma pack(pop)
