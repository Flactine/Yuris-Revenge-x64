// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#define YR_REFERENCES_SERVICE "yr.simulation.references"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
enum { YR_REF_BULLET=1, YR_REF_ANIM, YR_REF_PARTICLE, YR_REF_SYSTEM, YR_REF_TERRAIN,
       YR_REF_ALL=31 };
typedef struct YR_ObjectRefV1 {
    uint64_t generation,registration;
    int32_t id;
    uint32_t kind;
} YR_ObjectRefV1;
// Private to the native graph of this save. Never use as a live reference.
typedef struct YR_SavedObjectV1 { uint32_t kind,ordinal; int32_t identity; } YR_SavedObjectV1;
enum { YR_TYPE_INFANTRY=0,YR_TYPE_UNIT,YR_TYPE_AIRCRAFT,YR_TYPE_BUILDING,
       YR_TYPE_TERRAIN,YR_TYPE_ANIM,YR_TYPE_BULLET,YR_TYPE_PARTICLE,
       YR_TYPE_SYSTEM,YR_TYPE_WEAPON,YR_TYPE_WARHEAD,YR_TYPE_SUPER };
typedef struct YR_SavedTypeV1 { int32_t kind,index; char name[32]; } YR_SavedTypeV1;
typedef struct YR_SavedHouseV1 { int32_t slot,id; } YR_SavedHouseV1;
// All results are 1 or 0. Outputs unchanged on failure. Simulation thread only.
typedef struct YR_ReferencesV1 {
    uint32_t struct_size;
    // During connect only. Mask bit kind-1 opts into instance tracking.
    int32_t (__cdecl *track)(uint32_t mask);
    int32_t (__cdecl *find)(uint32_t kind,int32_t id,YR_ObjectRefV1*);
    int32_t (__cdecl *valid)(const YR_ObjectRefV1*);
    // Save callbacks only. Ordinal in the matching native vector is authoritative.
    int32_t (__cdecl *persist)(const YR_ObjectRefV1*,YR_SavedObjectV1*);
    // Restore callbacks only, after native swizzling. Never keep a failed binding.
    int32_t (__cdecl *bind)(const YR_SavedObjectV1*,YR_ObjectRefV1*);
    int32_t (__cdecl *save_type)(YR_WorldTypeV1,YR_SavedTypeV1*);
    int32_t (__cdecl *bind_type)(const YR_SavedTypeV1*,YR_WorldTypeV1*);
    int32_t (__cdecl *save_house)(YR_WorldHouseV1,YR_SavedHouseV1*);
    int32_t (__cdecl *bind_house)(const YR_SavedHouseV1*,YR_WorldHouseV1*);
} YR_ReferencesV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
