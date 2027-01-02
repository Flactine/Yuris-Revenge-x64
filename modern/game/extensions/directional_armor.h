// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_DIRECTIONAL_ARMOR_SERVICE "yr.directional.armor"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// All views are borrowed synchronously on the game thread. begin(nullptr)
// clears all rules. Per-vehicle keys override CombatDamage defaults.
typedef struct YR_DirectionalArmorV1 {
    uint32_t struct_size;
    void (__cdecl *begin)(const YR_SidebarConfigV2*);
    void (__cdecl *vehicle)(const YR_SidebarConfigV2*,const char*);
    void (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*);
    // Directional warheads supply bearings even on vehicles with no armor.
    int32_t (__cdecl *directional)(const char* warhead);
    // Both bearings are clockwise, north=0, one turn=65536. Incoming is
    // the direction *toward* the source. Unavailable bearings retain damage.
    int32_t (__cdecl *damage)(const char* vehicle,const char* warhead,
        int32_t facing,int32_t incoming,int32_t damage);
} YR_DirectionalArmorV1;
// Optional tail for combining recipient and directional multipliers before
// the single signed integer conversion. Returns one for an unbound pair.
typedef struct YR_DirectionalFactorV1 {
    YR_DirectionalArmorV1 base;
    double (__cdecl *factor)(const char* vehicle,const char* warhead,
        int32_t facing,int32_t incoming);
} YR_DirectionalFactorV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
