// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "ini_keys.h"
#define YR_ATTACH_EFFECT_SERVICE "phobos.attach_effect"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Offline game-thread service. All config pointers expire at callback return.
// Results belong to the provider until begin, disconnect or unload. No native
// object pointers cross the boundary. Type names are canonical registry IDs.
typedef int32_t (__cdecl *YR_AttachHasV1)(void*,uint32_t,const char*,const char*);
enum { YR_AE_UNIT=0,YR_AE_WARHEAD=1,YR_AE_WEAPON=2 };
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
typedef struct YR_AttachEffectV1 {
    uint32_t struct_size;
    void (__cdecl *reset)(void);
    void (__cdecl *begin)(const YR_SidebarConfigV2*,YR_AttachHasV1,YR_ListEntriesV1);
    void (__cdecl *bind)(const YR_SidebarConfigV2*,YR_AttachHasV1,const char*,uint32_t kind);
    const YR_AttachRuleV1* (__cdecl *rule)(const char* id);
    const YR_AttachBindingV1* (__cdecl *binding)(const char* id,uint32_t kind);
    uint32_t (__cdecl *enabled)(void);
} YR_AttachEffectV1;
// Optional offline companion catalog. Same contracts and lifetime as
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
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
