// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "ini_keys.h"
#define YR_ATTACH_EFFECT_SERVICE "phobos.attach_effect"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Game-thread service. Network and recordings require the verified sync tail. All config pointers expire at callback return.
// Results belong to the provider until begin, disconnect or unload. No native
// object pointers cross the boundary. Type names are canonical registry IDs.
typedef int32_t (__cdecl *YR_AttachHasV1)(void*,uint32_t,const char*,const char*);
enum { YR_AE_UNIT=0,YR_AE_WARHEAD=1,YR_AE_WEAPON=2,
       // House-type grants published only when AttachOnOwnerChange is on.
       YR_AE_HOUSE=3 };
enum { YR_AE_ENTRY=1,YR_AE_MOVING=2,YR_AE_STILL=4,YR_AE_DRAIN=8,YR_AE_FIRE=16,YR_AE_DAMAGE=32,
       YR_AE_INVOKER_DIE=64,YR_AE_SELL=128,YR_AE_AMMO=256,YR_AE_HEALTH=512 };
typedef struct YR_AttachRuleV1 {
    uint32_t struct_size;
    const char* name;
    int32_t duration,limit,powered,cloak,disable_weapons,apply_timer;
    double firepower,armor,speed,rof,experience;
    uint32_t discard;
    int32_t fire_count,damage_count,ammo_min,ammo_max;
    double health_min,health_max;
    int32_t cumulative;
} YR_AttachRuleV1;
// Optional rule tail. Names and their array are borrowed for this call only.
typedef struct YR_AttachGroupedRuleV1 {
    YR_AttachRuleV1 base;
    const char* const* groups;
    uint32_t group_count;
} YR_AttachGroupedRuleV1;
typedef struct YR_AttachTransferRuleV1 {
    YR_AttachGroupedRuleV1 prefix;
    int32_t transfer; // -1 inherits the channel default, 0 never, 1 allow
    uint32_t allow_count, deny_count;
    const char* const* allow;
    const char* const* deny;
} YR_AttachTransferRuleV1;
// Optional offline ABI 1 rule tail, valid for this synchronous query only.
// Zero keeps an ordinary effect. Animation IDs are borrowed, never retained.
enum { YR_AE_DEATH_KILL=1, YR_AE_DEATH_VANISH=2, YR_AE_DEATH_SELL=3 };
typedef struct YR_AttachDeathRuleV1 {
    YR_AttachTransferRuleV1 prefix;
    uint32_t behavior, animation_count;
    const char* const* animations;
} YR_AttachDeathRuleV1;
// Only definitions explicitly registered in [AETypes] carry this ABI 1
// tail. A coincident legacy ID is not a request to combine providers.
// Initial delay is applied once, before the shared duration starts.
typedef struct YR_AttachUnifiedRuleV1 {
    YR_AttachDeathRuleV1 prefix;
    uint32_t unified;
    int32_t initial;
} YR_AttachUnifiedRuleV1;
// Optional ABI 1 animation tail. Animation names follow the rule lifetime.
// temporal_action: 0 none, 1 hides, 2 temporal, 3 paused, 4 pausedtemporal.
typedef struct YR_AttachAnimationRuleV1 {
    YR_AttachUnifiedRuleV1 base;
    const char* animation;
    int32_t reset_on_reapply,temporal_action;
} YR_AttachAnimationRuleV1;
// Optional appearance tail. RGB is 0xRRGGBB, intensity is in thousandths.
// Visibility bits: owner 1, allies 2, enemies 4, neutral 8. All = 15.
typedef struct YR_AttachTintRuleV1 {
    YR_AttachAnimationRuleV1 base;
    uint32_t rgb,visible;
    int32_t intensity,cumulative;
    // Warhead-applied effects only. Bit 0 iron curtain, bit 1 force shield.
    uint32_t penetrates;
} YR_AttachTintRuleV1;
// Optional ABI 1 damage tail. Received-damage discard counting compares the
// damaging house against the recipient's owner with this visibility bitmask:
// owner 1, allies 2, enemies 4, neutral 8, all 15 (default). Explicit
// none is zero. Legacy providers can still pass zero to disable counting.
typedef struct YR_AttachDamageRuleV1 {
    YR_AttachTintRuleV1 base;
    uint32_t damage_house;
} YR_AttachDamageRuleV1;
// Optional ABI 1 conversion tail. transfer_convert: -1 inherits the
// AllowTransfer chain, 0 never, 1 allow on type conversion.
typedef struct YR_AttachConvertRuleV1 {
    YR_AttachDamageRuleV1 base;
    int32_t transfer_convert;
} YR_AttachConvertRuleV1;
// Optional ABI 1 expire-weapon tail. trigger_on reuses the host layer
// bits: expire 4, discard 8, remove 16, death 32. Zero disables every
// trigger, a missing tail keeps the original expire-only default. The
// weapon name is borrowed for this synchronous query only.
typedef struct YR_AttachExpireWeaponRuleV1 {
    YR_AttachConvertRuleV1 base;
    const char* expire_weapon;
    uint32_t trigger_on;
    int32_t cumulative_only_once,use_invoker_as_owner;
} YR_AttachExpireWeaponRuleV1;
// Optional ABI 1 combat tail, appended after ExpireWeapon. All names and
// lists are borrowed for this query. A missing tail disables these features.
// House masks: owner 1, allies 2, enemies 4, neutral 8; all 15.
// Reflect/vampire multipliers are finite signed values, matching Mix.
// Target masks match Mix: land 1, water 2, empty 4, infantry 8, units 16,
// buildings 32, aircraft 64; all 255. Override presence is separate from zero.
typedef struct YR_AttachCombatRuleV1 {
    YR_AttachExpireWeaponRuleV1 base;
    const char* revenge_weapon;
    uint32_t revenge_houses;
    int32_t revenge_use_invoker;
    int32_t reflect_enabled,reflect_detonate,reflect_delay,reflect_override,reflect_has_override,reflect_use_invoker;
    const char* reflect_warhead;
    double reflect_multiplier,reflect_chance;
    uint32_t reflect_houses;
    int32_t vampire_enabled,vampire_detonate,vampire_delay,vampire_override,vampire_has_override,vampire_use_invoker;
    const char* vampire_warhead;
    double vampire_multiplier,vampire_chance;
    uint32_t vampire_houses,vampire_targets;
    double crit_multiplier,crit_extra_chance;
    uint32_t crit_allow_count,crit_deny_count;
    const char* const* crit_allow;
    const char* const* crit_deny;
    int32_t unkillable;
} YR_AttachCombatRuleV1;
// Optional ABI 1 conditional armor, application and actual weapon-range tail.
// Extra range is in cells. Chance is clamped to [0,1], multipliers are finite
// nonnegative for crit/range; extra crit chance and additive range may be signed.
typedef struct YR_AttachModifiersRuleV1 {
    YR_AttachCombatRuleV1 base;
    uint32_t armor_allow_count,armor_deny_count;
    const char* const* armor_allow;
    const char* const* armor_deny;
    double armor_chance;
    int32_t armor_delay;
    uint32_t armor_houses;
    uint32_t armor_hit_anim_count;
    const char* const* armor_hit_anims;
    uint32_t affects_targets;
    int32_t force_decloak,duration_firepower,duration_target_armor;
    double range_multiplier,range_extra;
    uint32_t range_allow_count,range_deny_count;
    const char* const* range_allow;
    const char* const* range_deny;
} YR_AttachModifiersRuleV1;

// Optional ABI 1 lifecycle/visual tail. New discard bits are independent
// from YR_AttachRuleV1.discard, whose historical values never change.
enum { YR_AE_IN_RANGE=1, YR_AE_OUT_OF_RANGE=2, YR_AE_UNDEPLOYING=4,
       YR_AE_HARVESTING=8, YR_AE_MISSION=16, YR_AE_LAND=32,
       YR_AE_SEQUENCE=64, YR_AE_OWNER_CHANGE=128 };
typedef struct YR_AttachDrawOffsetV1 {
    int32_t dx,dy;
    uint32_t required_count;
    const char* const* required;
} YR_AttachDrawOffsetV1;
typedef struct YR_AttachLifecycleRuleV1 {
    YR_AttachModifiersRuleV1 base;
    uint32_t discard_extra;
    // Public mission IDs 0..31 match the ordered names Sleep, Attack, Move,
    // QMove, Retreat, Guard, Sticky, Enter, Capture, Eaten, Harvest, Area Guard,
    // Return, Stop, Ambush, Hunt, Unload, Sabotage, Construction, Selling,
    // Repair, Rescue, Missile, Harmless, Open, Patrol, Paradrop Approach,
    // Paradrop Overfly, Wait, Attack Move, Spyplane Approach, Spyplane Overfly.
    uint32_t mission_count,ai_mission_count,sequence_count;
    const int32_t* missions;
    const int32_t* ai_missions;
    const int32_t* sequences;
    // Sequence IDs are the documented RA2 infantry sequence order 0..41.
    // Land bits 0..11: Clear,Road,Water,Rock,Wall,Tiberium,Beach,Rough,Ice,
    // Railroad,Tunnel,Weeds. No host enum or object layout crosses the ABI.
    uint32_t land_types;
    int32_t ai_missions_set,sequence_immediate,move_by_destination,harvesting_stationary;
    int32_t has_range_override;
    double range_override_cells;
    int32_t owner_human_to_computer,owner_computer_to_human,owner_ignore_revert;
    // Same action IDs as temporal_action: none0 hides1 temporal2 paused3 pausedtemporal4.
    int32_t animation_offline_action,animation_use_invoker;
    uint32_t cumulative_animation_count;
    const char* const* cumulative_animations;
    int32_t cumulative_restart,cumulative_increment;
    uint32_t animation_hide_count;
    const char* const* animation_hide;
    uint32_t draw_offset_count;
    const YR_AttachDrawOffsetV1* draw_offsets;
    // Canonical registered art [LaserTrailTypes] name; null disables the trail.
    const char* laser_trail_name;
    double shp_scale_multiplier;
    int32_t shp_scale_transition;
} YR_AttachLifecycleRuleV1;

// Optional ABI 1 animation visibility tail. Older lifecycle packages keep
// their exact size; missing policy defaults to DetachOnCloak=yes (Mix).
// The cumulative policy array follows cumulative_animations without expansion.
typedef struct YR_AttachAnimationVisibilityRuleV1 {
    YR_AttachLifecycleRuleV1 base;
    int32_t animation_detach_on_cloak;
    uint32_t cumulative_detach_count;
    const int32_t* cumulative_detach_on_cloak;
} YR_AttachAnimationVisibilityRuleV1;

typedef struct YR_AttachItemV1 {
    const char* name;
    int32_t duration,initial,delay,recreate;
} YR_AttachItemV1;
typedef struct YR_AttachListV1 {
    const YR_AttachItemV1* items;
    uint32_t count;
} YR_AttachListV1;
typedef struct YR_AttachBindingV1 {
    uint32_t struct_size;
    YR_AttachListV1 add,remove,passenger,required,blocked;
    int32_t self,refresh_all,refresh_on_attach,same_source;
} YR_AttachBindingV1;
// Optional weapon-condition tail, published as the larger struct_size.
// Count arrays follow the original indexing: entry i of a pass reads
// element min(i, count-1). required_types and blocked_types split each
// list into the plain names before group expansions, and each pass
// indexes counts from its own start. Houses reuse the tint visibility
// bitmask: owner 1, allies 2, enemies 4, neutral 8, all 15. Same-source
// comparison needs both the firing invoker and the fired warhead.
typedef struct YR_AttachWeaponFilterV1 {
    YR_AttachBindingV1 base;
    uint32_t required_min_count,required_max_count;
    uint32_t blocked_min_count,blocked_max_count;
    uint32_t required_types,blocked_types;
    const int32_t* required_min;
    const int32_t* required_max;
    const int32_t* blocked_min;
    const int32_t* blocked_max;
    int32_t required_any,blocked_any;
    int32_t required_houses,blocked_houses;
    int32_t ignore_same_source,same_source_only;
} YR_AttachWeaponFilterV1;
// Optional filter tail. A configured group can resolve to zero types.
// The original checks this pass even when the expansion is empty.
typedef struct YR_AttachWeaponGroupsV1 {
    YR_AttachWeaponFilterV1 base;
    int32_t required_groups,blocked_groups;
} YR_AttachWeaponGroupsV1;
// Optional cumulative-removal tail, published as the larger struct_size.
// Entry i of the remove list reads element min(i, count-1) of each array.
// A minimum only gates a cumulative definition against its active stack,
// a maximum caps the instances removed or reset in one pass, and zero
// removes everything as before. Providers publish nonnegative counts.
typedef struct YR_AttachCumulativeRemoveV1 {
    YR_AttachBindingV1 base;
    uint32_t remove_min_count,remove_max_count;
    const int32_t* remove_min;
    const int32_t* remove_max;
} YR_AttachCumulativeRemoveV1;
// Optional ABI 1 warhead response binding, after the cumulative-removal
// prefix. response_set records actual INI presence, including empty/none and
// explicit false. A missing tail/key retains the host's preexisting branch.
// Empty and omitted filter lists both mean suppress all when enabled (Mix);
// Groups preserves literal none/<none> names, as Mix ParseStringList does.
// presence bits distinguish an explicit clear from an unconfigured filter.
enum { YR_AE_RESPONSE_REVENGE=1,YR_AE_RESPONSE_REFLECT=2,
       YR_AE_RESPONSE_REVENGE_TYPES=4,YR_AE_RESPONSE_REFLECT_TYPES=8,
       YR_AE_RESPONSE_REFLECT_GROUPS=16 };
typedef struct YR_AttachResponseBindingV1 {
    YR_AttachCumulativeRemoveV1 base;
    uint32_t response_set;
    int32_t suppress_revenge,suppress_reflect;
    uint32_t revenge_type_count,reflect_type_count,reflect_group_count;
    const char* const* revenge_types; // Weapon IDs
    const char* const* reflect_types; // AE IDs
    const char* const* reflect_groups; // any matching AE group
} YR_AttachResponseBindingV1;

typedef struct YR_AttachEffectV1 {
    uint32_t struct_size;
    void (__cdecl *reset)(void);
    void (__cdecl *begin)(const YR_SidebarConfigV2*,YR_AttachHasV1,YR_ListEntriesV1);
    void (__cdecl *bind)(const YR_SidebarConfigV2*,YR_AttachHasV1,const char*,uint32_t kind);
    const YR_AttachRuleV1* (__cdecl *rule)(const char* id);
    const YR_AttachBindingV1* (__cdecl *binding)(const char* id,uint32_t kind);
    uint32_t (__cdecl *enabled)(void);
} YR_AttachEffectV1;
// Optional companion catalog. Same contracts and lifetime as
// YR_AttachEffectV1. Supplies neutral factors for a standalone observation
// provider. Only shared IDs are returned. Never bind the two DLLs directly.
#define YR_OBSERVATION_LAYERS_SERVICE "yr.ae.observation"
typedef struct YR_ObservationLayersV1 {
    YR_AttachEffectV1 base;
} YR_ObservationLayersV1;
// Optional ABI 1 tail. Pure, synchronous, borrowed for one call. The host
// still enforces capacity and protects leases belonging to other passengers.
typedef struct YR_AttachPlansV1 {
    YR_AttachEffectV1 base;
    // 0 decline, 1 use normal insertion, 2 refresh the shortest eligible
    // existing lease only. Other values retain descriptor policy.
    int32_t (__cdecl *insert)(const char* effect,int32_t count,int32_t limit,
        int32_t duration,int32_t has_candidate,int32_t same_source);
    // Same pure fold for projected and committed factors. Return a finite
    // nonnegative multiplier or a negative value for normal multiplication.
    double (__cdecl *experience)(const char* effect,double accumulated,double factor);
} YR_AttachPlansV1;
// Optional offline ABI 1. One immutable snapshot per insertion attempt,
// borrowed only during decide. No reentry, retained references or writes.
// binding and item are the provider's own descriptors when available,
// otherwise null. Neither is an engine address. Check struct_size first.
// count includes all unexpired leases of this type. source_count counts
// those with matching invoker, origin, channel, initial house and kind,
// before eligibility filtering. eligible_count excludes passenger leases
// and disallowed sources, and is zero for an incoming passenger lease.
// same_source and remaining refer to the shortest eligible lease. Remaining
// ticks include pending delay, -1 is permanent, 0 means no eligible lease.
typedef struct YR_AttachCandidateV1 {
    uint32_t struct_size;
    const char* effect;
    const YR_AttachBindingV1* binding;
    const YR_AttachItemV1* item;
    int32_t count,limit,duration,source_count,eligible_count,same_source;
    int64_t remaining;
} YR_AttachCandidateV1;
// Optional input tail for decide. Pass &view.base and set base.struct_size
// to sizeof(view). pending is zero for an active or absent lease. For a
// finite candidate, 0 <= pending < remaining; subtract it only when the
// policy compares active time. Permanent remaining stays -1. Shorter
// inputs have no separate delay observation, retain the old comparison.
typedef struct YR_AttachTimingV1 {
    YR_AttachCandidateV1 base;
    int64_t pending;
} YR_AttachTimingV1;
typedef struct YR_AttachDecisionsV1 {
    YR_AttachPlansV1 base;
    // 0 reject, 1 descriptor policy, 2 refresh shortest only, 3 refresh
    // all eligible only, even below capacity. 2 and 3 without an eligible
    // lease reject. Other results, missing or short tail use legacy insert.
    // Never call both on an accepted decision. Host enforces capacity.
    int32_t (__cdecl *decide)(const YR_AttachCandidateV1*);
} YR_AttachDecisionsV1;
// Optional ABI 1 tails. The original struct_size covers the whole table.
// Borrowed until disconnect. The host matches both numbers to a registered
// simulation module before binding AETypes via the shared rule reader.
// No local configuration, input, or fallback to unverified providers.
typedef struct YR_AttachSyncV1 {
    YR_AttachDecisionsV1 base;
    uint64_t provider, configuration;
} YR_AttachSyncV1;
typedef struct YR_ObservationLayerSyncV1 {
    YR_ObservationLayersV1 base;
    uint64_t provider, configuration;
} YR_ObservationLayerSyncV1;

// A warhead can remove literal names and matching groups. The two lists
// start their count indices at zero. The older count arrays stay intact.
typedef struct YR_AttachRemovalOrderV1 {
    YR_AttachResponseBindingV1 base;
    uint32_t named_count;
} YR_AttachRemovalOrderV1;

// Never reinterpret the two synchronization identifiers as callbacks.
// Only the provider that owns the synchronous edit can lend its policy.
// The returned add list corresponds one-to-one to edit->add.
// This complete tail opts into the original source identity for decide:
// invoker + origin + kind. Ownership and channel can change without
// creating a second grant. Shorter providers keep the five-field key.
struct YR_BLayerEditV1;
typedef struct YR_AttachEditsV1 {
    YR_AttachSyncV1 base;
    const YR_AttachBindingV1* (__cdecl *edit_binding)(const char* id,uint32_t kind,
        const struct YR_BLayerEditV1* edit);
} YR_AttachEditsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
