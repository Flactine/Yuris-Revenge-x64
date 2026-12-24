// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#define YR_SPACE_SERVICE "yr.simulation.space"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
enum { YR_SPACE_CELLS=128, YR_SPACE_RADIUS=16, YR_SPACE_RESERVATIONS=1024 };
typedef struct YR_FootprintRectV1 {
    uint32_t struct_size;
    uint32_t spacing; // 0..16 cells, Chebyshev distance
    YR_WorldTypeV1 type;
    int32_t anchor_x,anchor_y;
    int32_t x,y,width,height; // half-open ground rectangle, positive extent
    uint32_t include_bib; // 0 or 1, buildings only
} YR_FootprintRectV1;
typedef struct YR_SpatialHitV1 {
    YR_TechnoRefV1 object;
    YR_WorldCellV1 cell;
    int32_t owner;
} YR_SpatialHitV1;
typedef struct YR_SweepV1 {
    uint32_t struct_size,count;
    YR_TechnoRefV1 actor;
    int32_t expected_owner,expected_type;
    const YR_WorldCellV1* cells;
} YR_SweepV1;
typedef struct YR_TrackOrderV1 {
    uint32_t struct_size;
    int32_t track,expected_owner,expected_type;
    YR_TechnoRefV1 actor;
    YR_WorldCellV1 destination;
    int32_t offset_x,offset_y;
} YR_TrackOrderV1;
// Queries borrow no objects. Range returns unique live ground/deck occupiers
// in native cell-list order, x then y, clipped to a disk. Ignore overflow prefix.
// Sweep cells are absolute and unique. reserve replaces one reservation for
// this actor and provider atomically. These are exclusive advisory claims,
// not changes to terrain or pathfinding. A failed replacement retains the old set.
// Exclusive actor-relative resources, independent of the world-cell layer.
// One claim per client. A successful transfer replaces the previous claim.
// Use stable slot numbers for deck positions and runway exclusion groups.
// The DLL owns waiting order, relative transforms and landing policy.
typedef struct YR_DockV1 {
    uint32_t struct_size,slot;
    YR_TechnoRefV1 host,client;
    int32_t host_owner,client_owner;
} YR_DockV1;
typedef struct YR_PoseV1 {
    uint32_t struct_size;
    int32_t owner,type,x,y,z,body,turret,layer;
} YR_PoseV1;
typedef struct YR_BridgeV1 {
    uint32_t struct_size;
    int32_t index,from_x,from_y,to_x,to_y,passable;
} YR_BridgeV1;
enum {
    YR_MOBILE_TRANSPORTED=1, YR_MOBILE_BUNKER=2, YR_MOBILE_SLAVE=4,
    YR_MOBILE_ENTER_ABSORBER=8, YR_MOBILE_ENTER_OCCUPIABLE=16, YR_MOBILE_GARRISON=32,
    YR_MOBILE_DEACTIVATED=64, YR_MOBILE_WARPING_OUT=128, YR_MOBILE_SPAWN_OWNER=256,
    YR_MOBILE_GATHERER=512, YR_MOBILE_SPAWNED=1024, YR_MOBILE_MISSILE=2048,
    YR_MOBILE_HARVESTER=4096, YR_MOBILE_WEEDER=8192, YR_MOBILE_NAVAL=16384,
    YR_MOBILE_INITIATED=32768, YR_MOBILE_RECRUITABLE=65536, YR_MOBILE_HAS_TARGET=131072,
    YR_MOBILE_HAS_DESTINATION=262144, YR_MOBILE_TEAM=524288
};
typedef struct YR_MobileSlotV1 {
    uint32_t struct_size,flags;
    int32_t total,type,team,mission,queued,x,y,z;
    YR_WorldHouseV1 owner;
    YR_TechnoRefV1 object,target;
} YR_MobileSlotV1;
typedef struct YR_SpaceV1 {
    uint32_t struct_size;
    int32_t (__cdecl *range)(uint64_t generation,YR_WorldCellV1 center,uint32_t radius,
        YR_SpatialHitV1* hits,uint32_t capacity);
    int32_t (__cdecl *check)(const YR_SweepV1*,uint32_t* blocked_index);
    int32_t (__cdecl *reserve)(uint64_t token,const YR_SweepV1*,uint32_t* blocked_index);
    int32_t (__cdecl *release)(uint64_t token,const YR_TechnoRefV1*);
    int32_t (__cdecl *claimant)(uint64_t generation,YR_WorldCellV1,YR_TechnoRefV1*);
    int32_t (__cdecl *waypoint)(uint64_t generation,int32_t index,int32_t layer,YR_WorldCellV1*);
    // Center-relative lepton offsets. Drive and ship only. -1 resets a stopped track.
    int32_t (__cdecl *force_track)(uint64_t token,const YR_TrackOrderV1*);
    int32_t (__cdecl *dock)(uint64_t token,const YR_DockV1*,int32_t release);
    int32_t (__cdecl *holder)(const YR_TechnoRefV1* host,uint32_t slot,YR_TechnoRefV1* out);
    int32_t (__cdecl *pose)(const YR_TechnoRefV1*,YR_PoseV1*);
    // Tracker only. Ground-projected cell (layer 0). Stable X, Y, ID order.
    // At most 512 hits. Discard the entire output on a negative result.
    int32_t (__cdecl *air_range)(uint64_t generation,YR_WorldCellV1 center,uint32_t radius,
        YR_SpatialHitV1* hits,uint32_t capacity);
    // Ground projection. First native bridge at/after start (inclusive).
    // A broken connection remains discoverable with passable=0. No match
    // returns 1 with index=-1. Cursor is valid only until geometry changes.
    int32_t (__cdecl *bridge)(uint64_t generation,YR_WorldCellV1 center,uint32_t distance,
        int32_t start,YR_BridgeV1* out);
    // Optional tail. One native mobile slot per call, in saved mixed order.
    // -1 reads total only. A nonnegative slot >= total or an inactive slot
    // succeeds with object.registration=0. Count that slot against the caller's
    // budget. Deletion shifts ordinals. Revalidate object before issuing orders.
    // x/y/z are location leptons. team is a scenario ID or -1. target is
    // populated only for Techno targets. Failed calls leave output untouched.
    int32_t (__cdecl *mobile)(uint64_t generation,int32_t slot,YR_MobileSlotV1* out);
    // Optional tail. Pure geometry, no terrain or ownership admission.
    // All positions are in the 512x512 storage grid. On success return 1
    // and write 0 or 1. On failure leave the caller's output untouched.
    int32_t (__cdecl *overlaps_rect)(const YR_FootprintRectV1*,int32_t* out);
} YR_SpaceV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
