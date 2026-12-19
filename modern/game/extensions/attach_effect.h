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
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
