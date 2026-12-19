// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Borrowed type IDs and input records expire on return.
// Type names use the engine's INI spelling. Ranks are rookie=0, veteran=1,
// elite=2. Return -1 for native behavior. No RNG, score or placement authority.
// Publish YR_SETTLEMENT_PROVIDER_PREFIX followed by a stable provider ID at
// ABI 1. The host alone resolves YR_SETTLEMENT_SERVICE. Both slots optional.
// Multiple owners of one slot disable that slot for the group. No priority
// by load order. The table is immutable through disconnect. Offline only.
// Synchronous, read-only and non-reentrant. Never keep inputs, call other
// services, throw, issue commands or draw random numbers in these callbacks.
// Escape runs once per eligible removed passenger before any survival roll.
// -1 preserves native placement as well as chance. Percent overrides still
// require a legal destination. Experience runs only on a credited enemy kill
// before native distribution. The original weighted score is never replaced.
#define YR_SETTLEMENT_SERVICE "yr.settlement"
#define YR_SETTLEMENT_PROVIDER_PREFIX "yr.settlement."
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
typedef struct YR_EscapeInputV1 {
    uint32_t struct_size;
    int32_t carrier_rank, passenger_rank, native_percent;
    const char* carrier_type;
    const char* passenger_type;
} YR_EscapeInputV1;
typedef struct YR_ExperienceInputV1 {
    uint32_t struct_size;
    int32_t victim_rank, killer_rank, weighted_points;
    const char* victim_type;
    const char* killer_type;
} YR_ExperienceInputV1;
typedef struct YR_SettlementEventsV1 {
    uint32_t struct_size;
    int32_t (__cdecl *try_escape)(const YR_EscapeInputV1*);          // 0..100
    int32_t (__cdecl *price_experience)(const YR_ExperienceInputV1*); // >=0, already weighted
} YR_SettlementEventsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
