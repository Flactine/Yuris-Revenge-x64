// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define PH_AI_CONDITIONS_SERVICE "Phobos.AIConditions"
#pragma pack(push,8)
enum { PH_AI_INVALID, PH_AI_ALL, PH_AI_ANY, PH_AI_NOT, PH_AI_COUNT, PH_AI_PREREQUISITE, PH_AI_MONEY, PH_AI_POWER_SURPLUS, PH_AI_LOW_POWER, PH_AI_SUPER_WEAPON, PH_AI_TECH_ROUTE, PH_AI_CAPTURE_RAIDS };
enum { PH_AI_SELF, PH_AI_ENEMY, PH_AI_NEUTRAL };
enum { PH_AI_LESS, PH_AI_LESS_EQUAL, PH_AI_EQUAL, PH_AI_GREATER_EQUAL, PH_AI_GREATER, PH_AI_NOT_EQUAL };
typedef struct PH_AIConditionNodeV1 {
    double value;
    int32_t object;
    uint32_t first, count;
    uint32_t kind, subject, compare;
} PH_AIConditionNodeV1;
typedef struct PH_AIConditionGraphV1 {
    const PH_AIConditionNodeV1* nodes;
    const uint32_t* edges;
    uint32_t node_count, edge_count;
} PH_AIConditionGraphV1;
typedef struct PH_AIConditionCacheV1 { uint64_t serial; int32_t result; } PH_AIConditionCacheV1;
// Return 1 and write a finite observation; return 0 for missing house/object.
// Boolean observations are 0 or 1. TechRoute observations mean matches.
typedef int32_t (__cdecl *PH_AIConditionReadV1)(void*, uint32_t kind, uint32_t subject, int32_t object, double*);
typedef struct PhobosAIConditionsV1 {
    uint32_t struct_size, semantics;
    // Children precede parents. Composite edge ranges partition edges in
    // node order. One-time validation needs node_count depth entries.
    int32_t (__cdecl *validate)(const PH_AIConditionGraphV1*, uint32_t* depth, uint32_t capacity);
    // Validated immutable graph only. Zero-initialize cache once; use a unique
    // nonzero serial for each evaluation context, clearing cache on wrap.
    // Cache and callback context belong to host; no allocations or global state.
    int32_t (__cdecl *evaluate)(const PH_AIConditionGraphV1*, uint32_t root, PH_AIConditionCacheV1*, uint32_t capacity, uint64_t serial, void* context, PH_AIConditionReadV1);
} PhobosAIConditionsV1;
#pragma pack(pop)
