// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "simulation_api.h"

#define YR_EFFECT_COMMANDS_SERVICE "yr.effect.commands"
#define YR_SCENARIO_VARIABLES_SERVICE "yr.scenario.variables"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Synchronous, simulation observer only. All inputs borrowed for this call.
// Negative status is a YR_SIM_* error, 0 denies access, 1 means success.
// On failure the output is untouched. A count of zero is a successful no-op.
enum { YR_EFFECT_TYPE = 0, YR_EFFECT_GROUP = 1, YR_EFFECT_MAX_ITEMS = 1024 };
typedef struct YR_EffectItemV1 {
    const char* id; // nonempty, at most 63 bytes
    int32_t duration; // 0 uses rule, negative is indefinite
    int32_t initial, delay, recreate; // frames, -1 disables repeat or recreation
    int32_t self_owned; // 1 binds to the recipient, 0 allows transfer
} YR_EffectItemV1;
typedef struct YR_EffectCommandsV1 {
    uint32_t struct_size;
    // Source is optional. Lists contain 1..YR_EFFECT_MAX_ITEMS elements.
    int32_t (__cdecl *attach)(uint64_t token, const YR_TechnoRefV1* target,
        const YR_TechnoRefV1* source, const YR_EffectItemV1* items, uint32_t count, int32_t* applied);
    // Overlapping filters affect each matching non-passenger layer once.
    int32_t (__cdecl *detach)(uint64_t token, const YR_TechnoRefV1* target,
        int32_t filter, const char* const* ids, uint32_t count, int32_t* affected);
    // Move transferable live layers or reject the entire transfer. Preserves timers.
    int32_t (__cdecl *transfer)(uint64_t token, const YR_TechnoRefV1* from,
        const YR_TechnoRefV1* to, int32_t* moved);
} YR_EffectCommandsV1;

enum { YR_VARIABLE_LOCAL = 0, YR_VARIABLE_GLOBAL = 1 };
typedef struct YR_ScenarioVariablesV1 {
    uint32_t struct_size;
    // Index must refer to a defined variable. No implicit creation.
    int32_t (__cdecl *read)(uint64_t token, int32_t scope, int32_t index, int32_t* out);
    int32_t (__cdecl *write)(uint64_t token, int32_t scope, int32_t index, int32_t value);
} YR_ScenarioVariablesV1;
// Optional host suffix. ABI 1, game thread, current simulation token only.
// The same scenario variables as read/write, never the module dictionary.
// Scope LOCAL or GLOBAL, index 0..INT32_MAX. Outputs borrowed for this call.
// Hit returns 1. A missing key returns MISSING and writes zero without
// creating a record. Inactive scenario: REJECTED. Unauthorized: DENIED.
// Negative index, bad scope or null output: BAD_ARGUMENT. Errors do not
// change any output. put returns 1 on create (even zero) or update. The
// host mirrors the value and notifies once on creation or actual change.
// Policy stream budget (64 MiB including other segments and global copy):
// QUEUE_FULL on insert only. Existing keys stay writable.
// No implied write through the legacy prefix. Check each slot separately.
enum { YR_VARIABLE_MISSING=2 };
typedef struct YR_ScenarioUpsertV1 {
    YR_ScenarioVariablesV1 base;
    int32_t (__cdecl *get_or_zero)(uint64_t token,int32_t scope,int32_t index,int32_t* out);
    int32_t (__cdecl *put)(uint64_t token,int32_t scope,int32_t index,int32_t value);
} YR_ScenarioUpsertV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
