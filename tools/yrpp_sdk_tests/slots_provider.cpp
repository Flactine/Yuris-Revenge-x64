// SPDX-License-Identifier: GPL-3.0-or-later
#include <counter_policy.h>
#include <phase3_rules_api.h>
#include <cstddef>
#include <cstring>

static uint32_t __cdecl Count(const char*, uint32_t mode) {
    return mode == YR_SLOT_SOURCE ? 2 : mode == YR_SLOT_SEAT;
}
static int32_t __cdecl Describe(const char*, uint32_t mode, uint32_t index, const char*,
    uint32_t, double, YR_CounterSlotV1* out) {
    if (!out || out->struct_size < sizeof(*out) || index >= Count(nullptr,mode)) return 0;
    out->maximum = 4;
    out->strength = 3;
    return 1;
}
static int32_t __cdecl Allows(const char*, const char*) { return 1; }
static int32_t __cdecl Select(const char*, const char*, uint32_t, double, int32_t, int32_t,
    int32_t, int32_t fallback, void* ctx, int32_t (__cdecl *fits)(void*,uint32_t,const YR_CounterSlotV1*)) {
    YR_CounterSlotV1 slot{};
    slot.maximum = 4;
    return fits(ctx,0,&slot) ? 0 : fallback;
}
static YR_SeatPolicyV1 seats{};
static const YR_CounterSlotsV1* __cdecl Slots() {
    return seats.base.struct_size ? &seats.base : nullptr;
}
YR_CounterPolicyV1 Provider(uint32_t size, bool valid) {
    seats = {{size, Count, valid ? Describe : nullptr, Allows},Select};
    YR_CounterPolicyV1 table{};
    table.struct_size = sizeof(table);
    table.slots = Slots;
    return table;
}

// The original, KeepAlive and current writers must each fit all four
// bytes before publishing any optional field and its presence bit.
template<unsigned capacity>
static int32_t __cdecl Scenario(const YR_RuleSourceV1*, YR_ScenarioRulesDataV1* out, uint32_t bytes) {
    if (!out || bytes < 128) return 0;
    std::memset(out,0,128);
    if constexpr (capacity>=144) {
        if (bytes >= 132) { out->keep_defenses=1; out->present |= YR_SCENARIO_KEEP_DEFENSES; }
        if (bytes >= 136) { out->keep_infantry=0; out->present |= YR_SCENARIO_KEEP_INFANTRY; }
        if (bytes >= 140) { out->keep_units=1; out->present |= YR_SCENARIO_KEEP_UNITS; }
        if (bytes >= 144) { out->keep_aircraft=0; out->present |= YR_SCENARIO_KEEP_AIRCRAFT; }
    }
    if constexpr (capacity>=152) {
        if (bytes >= 148) { out->fire_sale_delay=87; out->present |= YR_SCENARIO_FIRE_SALE_DELAY; }
        if (bytes >= 152) { out->gather_mcv=1; out->present |= YR_SCENARIO_GATHER_MCV; }
    }
    return 1;
}
YR_WorldRulesV1 World(unsigned bytes) {
    return {sizeof(YR_WorldRulesV1),1,bytes==128 ? Scenario<128> : bytes==144 ? Scenario<144> : Scenario<152>};
}
