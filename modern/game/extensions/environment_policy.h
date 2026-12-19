// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#include "ini_keys.h"
#define YR_ENVIRONMENT_SERVICE "yr.environment.effects"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Offline only. All buffers, samples and INI views are synchronous borrows.
// RGB and ambient use 1000 as unity. Distances are in leptons.
typedef struct YR_EnvLightV1 { int32_t color[4],duration,delay; char group[64]; } YR_EnvLightV1;
typedef struct YR_EnvBindingV1 {
    YR_EnvLightV1 light;
    int32_t radius,duration,strength,damage,restore;
    int32_t cone,distance,height,turret,color[3];
} YR_EnvBindingV1;
typedef int32_t (__cdecl *YR_EnvSampleV1)(int32_t,int32_t,int32_t*,int32_t*);
typedef struct YR_EnvironmentV1 {
    uint32_t struct_size;
    int32_t (__cdecl *begin)(const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_ListEntriesV1);
    int32_t (__cdecl *bind)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,YR_EnvBindingV1*);
    int32_t (__cdecl *mix)(const YR_EnvLightV1*,uint32_t,const int32_t*,int32_t*);
    int32_t (__cdecl *trace)(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,YR_EnvSampleV1,int32_t*);
} YR_EnvironmentV1;
// Optional tail. The host owns the output buffer. Empty name means no
// placement. A break removes only the top layer, restore removes them all.
typedef struct YR_EnvironmentLayersV1 {
    YR_EnvironmentV1 base;
    int32_t (__cdecl *profile)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,
        char* name,uint32_t capacity,int32_t* break_top);
} YR_EnvironmentLayersV1;
typedef struct YR_EnvironmentTileV1 {
    YR_EnvironmentLayersV1 base;
    // Optional surface choice per platform profile. Zero uses clear ground.
    int32_t (__cdecl *tile)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char* profile);
} YR_EnvironmentTileV1;
enum { YR_SURFACE_LAND=1,YR_SURFACE_PLATFORM,YR_SURFACE_ICE,
    YR_SURFACE_RAISE,YR_SURFACE_LOWER,YR_SURFACE_FILL };
typedef struct YR_SurfaceLimitsV1 {
    uint32_t struct_size, mode;
    int32_t height, restore_interval, affect_all_land;
    int32_t tile, cracked_tile, crack_delay;
    double crack_weight, break_weight;
} YR_SurfaceLimitsV1;
typedef struct YR_EnvironmentSurfaceV1 {
    YR_EnvironmentTileV1 base;
    // Registered profiles only, borrowed inputs, caller-owned output.
    int32_t (__cdecl *surface_limits)(const YR_SidebarConfigV2*,YR_EntryExistsV1,
        const char* profile,YR_SurfaceLimitsV1*);
} YR_EnvironmentSurfaceV1;
// Optional offline, game-thread interface. The host attaches its callback
// pair after begin and detaches on reset. Callers borrow names for one call.
// A nonzero handle remains valid across save/load of the same scenario.
typedef uint64_t (__cdecl *YR_StartLightV1)(const YR_EnvLightV1*);
typedef int32_t (__cdecl *YR_StopLightV1)(uint64_t);
typedef struct YR_EnvironmentLightingV1 {
    YR_EnvironmentSurfaceV1 base;
    void (__cdecl *attach)(YR_StartLightV1,YR_StopLightV1);
    uint64_t (__cdecl *begin_light)(const char* profile);
    int32_t (__cdecl *end_light)(uint64_t handle);
} YR_EnvironmentLightingV1;
// Offline, synchronous plan only. The host retains all snapshots, validates
// every touched cell again and commits the batch. No engine objects escape.
typedef struct YR_ReliefCellV1 {
    int32_t tile,land;
    uint8_t sub,level,slope,elevation;
} YR_ReliefCellV1;
typedef struct YR_ReliefEditV1 {
    int32_t x,y;
    YR_ReliefCellV1 before,after;
} YR_ReliefEditV1;
enum { YR_RELIEF_READ=1,YR_RELIEF_BUSY=2,YR_RELIEF_DEFORMABLE=4 };
enum { YR_RELIEF_STEP=7,YR_RELIEF_VALIDATE=8 };
enum { YR_RELIEF_BLOCKED=0,YR_RELIEF_READY=1,YR_RELIEF_EMPTY=2,YR_RELIEF_CONFLICT=3 };
typedef struct YR_ReliefRequestV1 {
    uint32_t struct_size,mode;
    int32_t x,y,radius,height;
    const YR_ReliefEditV1* region;
    uint32_t count;
    void* context;
    uint32_t (__cdecl *read)(void*,int32_t,int32_t,YR_ReliefCellV1*);
    int32_t (__cdecl *art)(void*,int32_t slope,int32_t level,YR_ReliefCellV1*);
    int32_t (__cdecl *emit)(void*,const YR_ReliefEditV1*);
} YR_ReliefRequestV1;
typedef struct YR_EnvironmentReliefV1 {
    YR_EnvironmentLightingV1 base;
    int32_t (__cdecl *plan_relief)(const YR_ReliefRequestV1*);
} YR_EnvironmentReliefV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
