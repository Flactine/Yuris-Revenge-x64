// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "experience_growth.h"
#define YR_OBSERVATION_POLICY_SERVICE "yr.observation.policy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// All methods are offline, synchronous and game-thread only. Returned descriptors,
// arrays and strings are read-only until reset/disconnect. No host pointers are
// retained. Numeric effect indices are local to a particular rule catalog.
enum { YR_OBS_TRAIN=4, YR_OBS_TRAIN_PERCENT=5 };
typedef struct YR_ObservationXPV1 {
    double gain, kill, bonus, damage, repair;
    uint32_t damage_to, repair_to;
} YR_ObservationXPV1;
typedef struct YR_SharedRecipientV1 {
    YR_GrowthInputV1 input;
    YR_ObservationXPV1 effects;
} YR_SharedRecipientV1;
typedef struct YR_ObservationWeaponV1 {
    int32_t slot;
    const char* normal;
    const char* elite;
} YR_ObservationWeaponV1;
enum { YR_CHARGE_PREPARE=1, YR_CHARGE_SHOT=2, YR_CHARGE_TICK=3 };
typedef struct YR_ChargeStateV1 {
    int32_t phase, duration, owner, type, target, assigned, weapon, model;
    uint32_t start, idle;
} YR_ChargeStateV1;
typedef struct YR_ChargeStepV1 {
    uint32_t event, frame;
    int32_t remaining, owner, type, target, assigned, weapon;
} YR_ChargeStepV1;
enum { YR_MOUNT_AUTO=0,YR_MOUNT_TARGET=1,YR_MOUNT_FIRE=2 };
enum { YR_MOUNT_SINGLE=0,YR_MOUNT_ALL=1,YR_MOUNT_LIMITED=2,YR_MOUNT_ROUND=3,YR_MOUNT_SELF=4,YR_MOUNT_POSITION=5 };
// Per-rank mask. Low ten bits are the existing target / relation filter.
enum {
    YR_MOUNT_SPECIAL=1<<10, YR_MOUNT_FEEDBACK=1<<11, YR_MOUNT_VERSUS=1<<12,
    YR_MOUNT_RANGE=1<<13, YR_MOUNT_AA=1<<14, YR_MOUNT_AA_ONLY=1<<15, YR_MOUNT_AG=1<<16
};
typedef struct YR_MountV1 {
    const char *weapon[2];
    int32_t slot, mode, target, interval, limit;
    int32_t flh[2][3], has_flh[2], body[2], rof[2], aboard[2], mask[2];
} YR_MountV1;
typedef struct YR_ObservationRuleV1 {
    uint32_t struct_size;
    const char* name;
    int32_t duration, initial, period, limit, discard;
    int32_t evasion, attempts, cooldown;
    double chance;
    YR_ObservationXPV1 xp;
    double grant;
    int32_t percent, max_rank;
    uint32_t replacement_count;
    const YR_ObservationWeaponV1* replacements;
    int32_t freeze, invulnerable;
    int32_t lock_health, lock_duration, lock_cooldown, threshold_percent;
    double threshold;
    const YR_MountV1* mount;
    const char* evade_success;
    const char* evade_failed;
    int32_t shared_damage, split_damage, shared_target;
    double shared_range;
    const char* evade_ready;
    const char* evade_delay;
    int32_t convert_owner, to_neutral;
    int32_t translucent;
    // Optional immutable mark list, borrowed for this rules session.
    uint32_t mark_count;
    const char* const* marks;
} YR_ObservationRuleV1;
// Optional ABI 1 rule tail. A cumulative cap of one still permits a
// passenger grant alongside the innate effect. Check base.struct_size.
typedef struct YR_ObservationStackRuleV1 {
    YR_ObservationRuleV1 base;
    uint32_t cumulative;
} YR_ObservationStackRuleV1;
// Optional ABI 1 tail. Retain the original percentage for multiply-before-divide.
typedef struct YR_ObservationLockRuleV1 {
    YR_ObservationStackRuleV1 stack;
    double threshold_value;
} YR_ObservationLockRuleV1;
typedef struct YR_ObservationListV1 {
    uint32_t count;
    const uint32_t* ids;
} YR_ObservationListV1;
typedef struct YR_ObservationLiftV1 {
    int32_t duration, height, ramp, rotation, damage, interval;
} YR_ObservationLiftV1;
typedef struct YR_ExtraShotV1 {
    const char* weapon;
    int32_t has_flh, f, l, h, on_body;
    int32_t check_rof, check_range, check_aa, check_aa_only, check_ag, check_versus;
    int32_t feedback, only_aboard;
} YR_ExtraShotV1;
typedef struct YR_ExtraListV1 {
    uint32_t count;
    const YR_ExtraShotV1* shots;
} YR_ExtraListV1;
typedef struct YR_LowHealthV1 {
    const char* effect;
    int32_t threshold,repeat,remove_on_recover;
} YR_LowHealthV1;
typedef struct YR_ObservationSourceV1 {
    uint32_t struct_size;
    int32_t duration, adjust, bypass_evasion;
    YR_ObservationListV1 attach, detach, passenger, cabin;
    YR_ObservationLiftV1 lift;
    const char* flare;
    int32_t flare_count, flare_delay;
    uint32_t low_count;
    const YR_LowHealthV1* low;
} YR_ObservationSourceV1;
// Optional source tail. One exclusive end in low[] per threshold, including
// empty levels. Borrowed with the source. Short sources use one row per level.
typedef struct YR_ObservationLevelsV1 {
    YR_ObservationSourceV1 base;
    uint32_t level_count;
    const uint32_t* ends;
} YR_ObservationLevelsV1;
typedef struct YR_ObservationPolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *index)(const char* id); // -1 if unavailable
    const YR_ObservationRuleV1* (__cdecl *rule)(uint32_t index);
    const YR_ObservationSourceV1* (__cdecl *source)(const char* id, int32_t warhead);
    // Aggregate holds only contributions from currently active effects.
    // XP damage/repair rates already include the caller's relation filter.
    double (__cdecl *advance)(const YR_GrowthInputV1*,const YR_ObservationXPV1*);
    int32_t (__cdecl *has_passengers)(void);
    int32_t (__cdecl *has_flares)(void);
    const YR_ExtraListV1* (__cdecl *extra)(const char* type,int32_t slot,int32_t numbered,int32_t elite);
    // A missing rule returns 1 without changing state. 0 holds this shot.
    int32_t (__cdecl *charge)(const char* id,const YR_ChargeStepV1*,YR_ChargeStateV1*);
    const char* (__cdecl *charge_model)(const char* id,int32_t model);
    // -1 disabled, zero unlimited. Inputs and results borrowed for this call.
    int32_t (__cdecl *share_window)(void);
    int32_t (__cdecl *share)(const YR_SharedRecipientV1*,uint32_t count,double pool,double* progress);
    // A null effect selects the weapon section's legacy extra-shot timing.
    // Return the interval between burst ticks or zero for immediate fire.
    int32_t (__cdecl *burst)(const char* effect,const char* weapon,int32_t* mode);
    // Optional. The target type is null for non-techno targets. A nonzero
    // result permits this shot. Bits 1 and 2 additionally request the facing
    // check and the carrier's FLH. Family/house use YR_MountV1.mask bits.
    int32_t (__cdecl *filter)(const char* effect,const char* weapon,const char* target_type,
        double shooter_hp,double target_hp,int32_t family_and_house);
} YR_ObservationPolicyV1;
// One synchronous decision per successful mount shot. The host owns the
// layer-specific timer and the firing round. Do not retain the borrowed names.
typedef struct YR_MountCycleV1 {
    uint32_t struct_size;
    int32_t shooter_id, slot, frame, fired, delay, check_rof;
    int64_t ready;
    const char *effect, *weapon;
} YR_MountCycleV1;
typedef struct YR_ObservationCycleV1 {
    YR_ObservationPolicyV1 base;
    int32_t (__cdecl *mount_cycle)(const YR_MountCycleV1*,int64_t* next_ready);
} YR_ObservationCycleV1;
// Optional ABI 1 continuation. Pure, offline, synchronous, no retained
// pointers. Null or invalid decisions keep the descriptor's old behavior.
// 'source' is 0 dynamic, -1 innate, -2 occupied cabin or a passenger ID.
// Never dereference IDs. All frames are relative unless noted.
typedef struct YR_ObservationPlansV1 {
    YR_ObservationCycleV1 base;
    // Reject (0), refresh only (1), or add a layer within the limit (2).
    // Only a new or dynamic source is offered. Roster identity stays native.
    int32_t (__cdecl *attach)(const char* effect,const char* recipient,int32_t source,
        int32_t active_layers,int32_t limit,int32_t duration);
    // Lower keys run first, ties by registration index. Used on rebuild only.
    uint32_t (__cdecl *priority)(const char* effect,uint32_t index);
    // Select rank 0/1 or suppress (-1) for one due layer.
    int32_t (__cdecl *mount_rank)(const char* effect,int32_t elite,int32_t aboard,uint32_t layer);
    // Return 0/1 to replace the percentage comparison.
    int32_t (__cdecl *below)(const YR_LowHealthV1*,int32_t health,int32_t maximum,uint32_t status);
    // Return 1 with nonnegative grant and period (0 once). Does not change
    // health-lock cadence. Final progress still goes through advance().
    int32_t (__cdecl *training)(const char*,int32_t layers,double progress,double* grant,int32_t* period);
    // Resolve a conflict between two valid weapons on the same rank/slot.
    int32_t (__cdecl *replace)(const char* effect,int32_t slot,int32_t elite,int32_t current_weapon,
        int32_t offered_weapon,int64_t current_start,int64_t start,uint64_t current_order,uint64_t order);
    // Return 1 with chance 0..1 and cooldown >=0. Only host draws randomness.
    int32_t (__cdecl *evasion)(const char*,int32_t remaining,int32_t health,double* chance,int32_t* cooldown);
    // Active ticks only. Return 1 with height AGL, absolute phase 0..65535
    // and pulse 0/1. Host retains expiry, restoration and one tick per frame.
    int32_t (__cdecl *lift)(const char* warhead,uint32_t age,int32_t base_height,int32_t from_height,
        uint32_t since_pulse,int32_t* height,uint32_t* phase,int32_t* pulse);
} YR_ObservationPlansV1;
// Optional pure synchronous replacement. previous_phase is the saved value,
// never the legacy precomputed next phase. On success write all active
// outputs as for lift. On the last tick (done=1) only pulse is consumed.
// Expired, missing and invalid sources cannot extend a lift or pulse.
// Return 0 to defer to the active-only legacy method or native expiry.
typedef struct YR_ObservationStepV1 {
    YR_ObservationPlansV1 base;
    int32_t (__cdecl *lift_step)(const char* warhead,uint32_t age,int32_t base_height,
        int32_t from_height,uint32_t since_pulse,uint32_t previous_phase,int32_t done,
        int32_t* height,uint32_t* phase,int32_t* pulse);
} YR_ObservationStepV1;
// Optional ABI 1 tail. Fold type modifiers before innate and dynamic layers.
// The caller owns the totals. Callbacks borrow each argument for this call only.
typedef struct YR_ObservationGrowthV1 {
    YR_ObservationStepV1 base;
    void (__cdecl *type_modifiers)(const YR_GrowthInputV1*,YR_ObservationXPV1*);
    double (__cdecl *advance_total)(const YR_GrowthInputV1*,const YR_ObservationXPV1*,int32_t layers);
    int32_t (__cdecl *share_total)(const YR_SharedRecipientV1*,uint32_t,double,double*);
    // Opt in to CollectVictimTypes order on contact. When zero or absent,
    // the existing priority callback still defines all activation ties.
    uint32_t source_order;
} YR_ObservationGrowthV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
