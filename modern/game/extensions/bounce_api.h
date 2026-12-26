// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_a_refs_api.h"
#define YR_BOUNCE_SERVICE "yr.b.bounce"
// Optional, simulation-only service. Masks use Phobos AffectedTarget / House
// bits. Query reads one occupancy chain; no pointer or lease is borrowed.
typedef struct YR_BBounceSurfaceV1 {
    uint32_t struct_size;
    int32_t eligible,height,slope;
    double nx,ny,nz;
} YR_BBounceSurfaceV1;
typedef struct YR_BFacingV1 {
    uint32_t struct_size;
    YR_BPointV1 position;
    double x,y;
} YR_BFacingV1;
typedef struct YR_BBounceV1 {
    uint32_t struct_size;
    int32_t (__cdecl *surface)(const YR_ObjectRefV1*,YR_BPointV1,uint32_t,uint32_t,YR_BBounceSurfaceV1*);
    // Call once after an accepted PATH_RESULT, at its exact native position.
    // The host attenuates native damage, then emits the optional old-damage
    // warhead. No effect when the reference/position has already expired.
    int32_t (__cdecl *impact)(const YR_ObjectRefV1*,YR_BPointV1,double,int32_t);
    // Live body/turret launch axes; turret falls back to body if absent.
    int32_t (__cdecl *facing)(const YR_TechnoRefV1*,int32_t,YR_BFacingV1*);
} YR_BBounceV1;
