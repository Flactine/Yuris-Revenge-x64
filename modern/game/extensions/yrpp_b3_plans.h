// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_policy.h"
#include "weapon_policy.h"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Optional yr.unit.policy ABI 1 tail, semantics 1. Offline game thread only.
// No commands, RNG, writes to the world, or retained arguments. Strings are
// NUL terminated. The host zeroes the requested output and sets struct_size.
// Check both sizes before use. Return exactly 1 for a complete replacement.
// Missing, invalid or declined results preserve the compatibility path.
// Each bind operation names its output below. Distances in leptons unless
// marked cells, delays in frames. index is zero based for BAY and PART.
enum {
    YR_PLAN_DEATH=1, YR_PLAN_HULL, YR_PLAN_DECK, YR_PLAN_BAY, YR_PLAN_SLING,
    YR_PLAN_FLIGHT, YR_PLAN_SENSOR, YR_PLAN_DEPTH_WEAPON, YR_PLAN_PARTS,
    YR_PLAN_PART, YR_PLAN_DRIVE, YR_PLAN_TRANSFER_SEND, YR_PLAN_TRANSFER_RECEIVE,
    YR_PLAN_FORMATION, YR_PLAN_GUIDE, YR_PLAN_MULTI_WEAPON, YR_PLAN_IMAGE_SWAP, YR_PLAN_IMAGE_NAME,
    YR_PLAN_RETURN,
    // Squad type ID + configuration, index=0. Output YR_TransferPlanV1.
    // Empty animation on success disables the leader marker. No sound.
    // Invalid, unresolved or unterminated names retain native fallback.
    YR_PLAN_SQUAD_MARKER=20,
    // Optional independent query, index=0. Old providers can decline.
    YR_PLAN_DRIVE_DYNAMICS=21,
    // Offline unified submarine rules. 21 is reserved for drive dynamics.
    // RULES receives CombatDamage and returns YR_UnitSwitchV1. Only when
    // enabled, WEAPON and IMPACT receive the weapon / warhead ID, index 0.
    YR_PLAN_SEA_RULES=22, YR_PLAN_SEA_WEAPON=23, YR_PLAN_SEA_IMPACT=24,
    // Optional presentation only. Same super ID as GUIDE, index zero.
    // Ask separately so a V1 guide can still supply its scale and SHP.
    YR_PLAN_GUIDE_STYLE=25
};
// -1 inherits the unit's surface_delay. A zero duration never waives the
// weapon's pre-fire requirement and never forces a victim to rise.
typedef struct YR_SeaWeaponV1 {
    uint32_t struct_size, surface_to_fire;
    int32_t target_underwater, surface_time; // -1 inherit naval mode, 0 deny, 1 allow
} YR_SeaWeaponV1;
typedef struct YR_SeaImpactV1 {
    uint32_t struct_size, damage_underwater, surface_on_hit;
    int32_t surface_time;
} YR_SeaImpactV1;
typedef struct YR_UnitBindV1 {
    uint32_t struct_size, operation;
    const YR_SidebarConfigV2* config;
    const char* type; // General for formation, super ID for guide, weapon for depth
    int32_t index;
} YR_UnitBindV1;
// MULTI_WEAPON and IMAGE_SWAP return YR_UnitSwitchV1. index=previous bit.
// These two early reads expose only the current INI as YR_INI_RULES.
// IMAGE_NAME exposes the current art file as YR_INI_ART. Empty = original.
// RETURN receives warhead ID and the current rules layer. index encodes
// prior enabled/exact/target/selected flags in bits 0..3 respectively.
typedef struct YR_ReturnPlanV1 {
    uint32_t struct_size, enabled, exact, keep_target, keep_selected;
} YR_ReturnPlanV1;
typedef struct YR_ImagePlanV1 { uint32_t struct_size; char name[26]; } YR_ImagePlanV1;
// DEATH opts a type into the tick/owner decisions below. Both callbacks
// required when enabled. The host still owns the original timers and removal.
typedef struct YR_DeathPlanV1 {
    uint32_t struct_size, enabled, limbo, money, power;
    char vanish_animation[64];
} YR_DeathPlanV1;
typedef struct YR_HullPlanV1 {
    uint32_t struct_size, enabled, rotates, lattice, assist, crush, per_cell, hit_all;
    int32_t length,width,climb,arc; // 1..64 cells, 0..15 levels, 0..360 degrees
    double forward,lateral; // pivot, +/-64 cells
} YR_HullPlanV1;
// Zero bays disables. Nonzero requires one BAY reply per slot, in order.
// Native art defines geometry. Empty aircraft means an unassigned berth.
typedef struct YR_DeckPlanV1 {
    uint32_t struct_size, count, attached, strict, restore, runway;
    int32_t interval,radius,taxi,wait,approach,descend,turn,accel,initial,brake;
} YR_DeckPlanV1;
typedef struct YR_BayPlanV1 {
    uint32_t struct_size, facing; // 0..255
    char aircraft[64];
} YR_BayPlanV1;
typedef struct YR_SlingPlanV1 {
    uint32_t struct_size, verified, destroy;
    int32_t forward,lateral,height,shield,armed,sync,slot; // flags -1 inherit, slot -1 disarm
    char weapon[64], payload[64]; // nonempty weapon replaces slot
} YR_SlingPlanV1;
typedef struct YR_FlightPlanV1 {
    uint32_t struct_size, extended,smooth,descend,rear,scramble;
    int32_t damage; // -1 disables hover
} YR_FlightPlanV1;
typedef struct YR_SensorPlanV1 {
    uint32_t struct_size, radius; // 0..723 cells
    char up[64],down[64];
} YR_SensorPlanV1;
// DEPTH_WEAPON: 1 targets actual depth. FORMATION: 1 enables line orders.
typedef struct YR_UnitSwitchV1 { uint32_t struct_size, enabled; } YR_UnitSwitchV1;
typedef struct YR_PartsPlanV1 {
    uint32_t struct_size,count; // 0..64, one PART per child
    int32_t top,below; // 1..32767, -32768..0
} YR_PartsPlanV1;
typedef struct YR_PartPlanV1 {
    uint32_t struct_size, turret,initial,target,force,owner,experience,effects,destroy,layer;
    uint32_t occupies,targetable,transparent,low,commands,stop,deploy;
    int32_t forward,left,height,rotation,delay,sort; // delay -1 never, sort -1/0/1
    char type[64],on_child[64],on_parent[64],destroy_mission[64],detach_mission[64];
} YR_PartPlanV1;
typedef struct YR_DrivePlanV1 {
    uint32_t struct_size, enabled,reverse,face,hover,sink,spin,tilt;
    int32_t range,minimum,duration,height;
    double ratio,damp,bob; // ratio 0..4, -1 inherits damp/bob/height
} YR_DrivePlanV1;
// Per-type basis points. Acceleration and braking are fractions of full
// throttle per simulation tick. Turn keeps speed at 45/90/135/180 degrees.
// A zero slope multiplier inherits General. Borrowed only during bind.
typedef struct YR_DriveDynamicsV1 {
    uint32_t struct_size, enabled;
    uint32_t acceleration[4], stages[3], turn[4];
    uint32_t braking, emergency, uphill, downhill;
} YR_DriveDynamicsV1;
typedef struct YR_TransferPlanV1 {
    uint32_t struct_size;
    char animation[64],sound[64];
} YR_TransferPlanV1;
typedef struct YR_GuidePlanV1 {
    uint32_t struct_size;
    double scale; // .25..4
    char arrow[128]; // local SHP basename with extension, empty disables
} YR_GuidePlanV1;
// Returned by YR_PLAN_GUIDE_STYLE. ARGB is unpremultiplied. The arrow
// starts at its alpha byte, peaks half-way into its pulse and rests until
// the next cycle. Distances below are fractions except the two cell sizes.
typedef struct YR_GuideStyleV1 {
    uint32_t struct_size, rail_argb, arrow_argb, peak_alpha, pulse_ms, phases;
    double pitch_cells, half_width_cells, rail_bend, taper;
    double length, wing, shoulder, notch;
} YR_GuideStyleV1;
enum {
    YR_DECIDE_DEATH=1, YR_DECIDE_OWNER, YR_DECIDE_AIM, YR_DECIDE_REVERSE,
    YR_DECIDE_PATROL, YR_DECIDE_PATIENT, YR_DECIDE_GIFT, YR_DECIDE_DRAW,
    YR_DECIDE_HEALTH, YR_DECIDE_PATROL_DUE, YR_DECIDE_GIFT_GATE, YR_DECIDE_GIFT_WAIT,
    YR_DECIDE_PURSUE, YR_DECIDE_STOP_APPROACH, YR_DECIDE_MOVING_EXEMPTIONS,
    YR_DECIDE_FIRING_INDEX, YR_DECIDE_AIRPORT_OFFSET
};
// DEATH returns 0 wait, 1 kill, 2 vanish, 3 sell. OWNER 1 queues a
// trigger for the next tick. present queries one type on this owner only,
// includes limbo if requested, returns -1 unknown. Context expires on return.
// AIM: a=absolute turn (32768 half turn), b=arc degrees, return allow bit.
// REVERSE: a=absolute turn, b=tracked, c=near or recently hurt, return reverse bit.
// PATROL: a=distance to parent, b=radius, c=chase. 0 hold 1 recall
// 2 seek repair target or guard. PATIENT a=HP b=max c=distance d=ID,
// return nonnegative priority (lowest first), -1 excludes.
// PATROL_DUE: a=slot b=parent ID. 1 requests a local patrol evaluation.
// GIFT_GATE: same facts as GIFT, before countdown. 0 leaves timer untouched,
// 1 arms or advances it. Completed/consumed boxes cannot be reactivated.
// GIFT_WAIT: a=earliest b=latest c=default delay d=completed rounds.
// original is the one synchronous draw or fixed delay. Return 0..INT32_MAX.
// GIFT: a=dying b=marked c=completed d=maximum sample=health ratio,
// return trigger bit after countdown. DRAW: a=ordinal b=slots
// c=proposed slot, d=selected catalog (0 unknown on legacy hosts,
// 1 ordinary, 2 elite). Abstain when the required catalog is unknown.
// sample=same synchronized ticket (-1 for sequential).
// Return a slot or -1 skip. HEALTH: a=source HP b=max c=child max,
// return 1..c. No decision can bypass eligibility or placement checks.
// PURSUE: enabled pursuit only. a=in range b=stop rule c=loaded open
// transport d=already following. 1 follows, 0 continues normal approach.
// STOP_APPROACH: eligible in-range moving unit with stop rule. a=loaded
// open transport. 1 stops, 0 leaves the driver's current state intact.
// MOVING_EXEMPTIONS: enabled bypass only. Return mask 1 speed, 2 jumpjet.
// FIRING_INDEX: attached firing animation. a=weapon ID b=list length
// c=direction (low 16 bits). Return a zero-based index in this list.
// AIRPORT_OFFSET: type=product, actor=site, a=available bit mask,
// b=proxy order present. Return an available index: 0 native exit,
// 1 site override, 2 product override, 3 order override.
typedef struct YR_UnitFactsV1 {
    uint32_t struct_size,operation;
    const char* type;
    int32_t actor,frame,original;
    union {
        struct {
            uint32_t elapsed,hidden,pending,full_power,human,next_human,passenger,restoring;
            int32_t ammo,capacity,money;
            void* context;
            int32_t (__cdecl *present)(void*,const char*,uint32_t);
        } death;
        struct { int32_t a,b,c,d; double sample; } choice;
    } data;
} YR_UnitFactsV1;
typedef struct YR_UnitChoiceV1 { uint32_t struct_size; int32_t value; } YR_UnitChoiceV1;
typedef struct YR_UnitPlansV1 {
    YR_UnitPolicyV1 base;
    uint32_t semantics;
    int32_t (__cdecl *bind)(const YR_UnitBindV1*, void* output, uint32_t output_bytes);
    int32_t (__cdecl *decide)(const YR_UnitFactsV1*, YR_UnitChoiceV1*);
} YR_UnitPlansV1;
// Optional offline pairwise choice. Facts are borrowed for the call.
// workers is the number assigned this round, health the current fraction
// in [0,1], distance_squared in horizontal map cells squared. Use unsigned IDs.
typedef struct YR_PatientV1 {
    uint32_t workers,id;
    double health;
    uint64_t distance_squared;
} YR_PatientV1;
typedef struct YR_PatientPlansV1 {
    YR_UnitPlansV1 base;
    // flags from YR_UnitSpawnV1. 1 prefer candidate, 0 keep incumbent,
    // -1 abstain. Both candidates must already satisfy native constraints.
    int32_t (__cdecl *prefer)(const char* parent_type,uint32_t flags,
        const YR_PatientV1* candidate,const YR_PatientV1* incumbent);
} YR_PatientPlansV1;

// Optional independent offline provider. Same payloads and borrowing as
// YR_UnitPlansV1. Bind HULL, DRIVE, DRIVE_DYNAMICS, FLIGHT, DECK, BAY, IMAGE_SWAP or
// IMAGE_NAME, PARTS and PART. Accept a complete set of 0..64 parts from
// a single provider, never mix slot origins. Decide REVERSE or AIM.
// DEATH requires both callbacks. Before each rules bind and on reset use
// bind({size,YR_PLAN_DEATH,null,null,0},null,0) to clear this index.
// A failed reset disables this group. Drop all state on disconnect too.
// Use only that binder for DEATH (0..3) and OWNER (0 keep, 1 queue,
// 2 cancel an existing pending action). No cross-provider fallback after
// successful binding. A declined decision uses native handling.
// No partial field merging. For an unsupported bind return
// 0 to defer to the original unit service. Never retain pointers or draw RNG.
#define YR_UNIT_OVERRIDE_SERVICE "yr.unit.override"
typedef struct YR_UnitOverrideV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *bind)(const YR_UnitBindV1*, void* output, uint32_t output_bytes);
    int32_t (__cdecl *decide)(const YR_UnitFactsV1*, YR_UnitChoiceV1*);
} YR_UnitOverrideV1;

// Independent yr.weapon.policy tail. Same call, size and lifetime rules.
// SCHEDULE returns a bit. SWITCH sees occupancy excluding this shooter.
// SCORE selects a nonnegative candidate score. RADIUS and ANGLE remap
// the existing synchronous sample within [low,high]. ANGLE units are
// fractions of a turn scaled by 2^31. Never request additional draws.
// AREA_ORDER: candidate=count, 0 with replacement, 1 forward, 2 reverse.
// DEBRIS_ORDER: others=slot count, candidate=cap count, bit 0 includes the
// upper budget endpoint, bit 1 visits slots in reverse. Only for opted-in
// B events. No event changes or allocation of a second list.
// SCORE: candidate=unweighted score. SWITCH: candidate=other target load.
enum { YR_AIM_SCHEDULE=1,YR_AIM_SWITCH,YR_AIM_SCORE,YR_AIM_RADIUS,YR_AIM_ANGLE,
       YR_AIM_AREA_ORDER,YR_AIM_DEBRIS_ORDER,YR_AIM_BEAM_RANGE,
       YR_AIM_SINGLE_PADDING,YR_AIM_SPAWN_PORT };
// BEAM_RANGE: group=weapon ID, others=slot, candidate=target ID.
// On range loss only, 1 continues following a valid live pair this tick.
// SINGLE_PADDING: type=warhead, actor=target building ID, group=snap,
// others=width, candidate=height. Additional reach in leptons, 0..65535.
// SPAWN_PORT: group=weapon ID, others=node index, candidate=burst size.
// Return a zero-based alternate port within that burst.
typedef struct YR_AimFactsV1 {
    uint32_t struct_size,operation,group;
    const char* type;
    int32_t actor,frame,original,low,high,others,candidate;
} YR_AimFactsV1;
typedef struct YR_WeaponPlansV1 {
    YR_WeaponPolicyV1 base;
    uint32_t semantics;
    int32_t (__cdecl *choose)(const YR_AimFactsV1*, YR_UnitChoiceV1*);
} YR_WeaponPlansV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
