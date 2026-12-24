// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "simulation_api.h"
#include "extension.h"
#define YR_MODULES_SERVICE "yr.simulation.modules"
#define YR_DICTIONARY_SERVICE "yr.simulation.dictionary"
#define YR_WORLD_SERVICE "yr.simulation.world"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// V1 is game-thread only. Callbacks and user data live up to disconnect.
// Inputs/outputs are borrowed for one call. Never persist local handles.
enum { YR_MODULE_FRAME=0, YR_MODULE_EVENTS=32, YR_MODULE_BYTES=64,
       YR_MODULE_QUEUE=64, YR_MODULE_STATE=2097152, YR_MODULE_STATE_TOTAL=33554432, YR_MODULE_VARIABLES=4096 };
typedef struct YR_SimNoticeV1 {
    uint32_t struct_size, event;
    int32_t frame;
    uint32_t size;
    const uint8_t* data;
} YR_SimNoticeV1;
typedef struct YR_SavedActorV1 { int32_t id, kind; } YR_SavedActorV1;
typedef int32_t (__cdecl *YR_RebindActorV1)(YR_SavedActorV1,YR_TechnoRefV1*);
enum { YR_MISSION_BEGIN=1,YR_MISSION_OVERRIDE=2,YR_MISSION_RESUME=3,YR_MISSION_CANCEL=4 };
typedef struct YR_MissionNoticeV1 {
    uint32_t struct_size,reason;
    int32_t frame,previous,current,owner_id;
    YR_TechnoRefV1 actor,target,destination;
    int32_t destination_x,destination_y;
} YR_MissionNoticeV1;
typedef struct YR_SimModuleV1 {
    uint32_t struct_size, schema;
    uint64_t key, config; // stable, nonzero provider ID and rules digest
    uint32_t event_mask, state_size; // bit (event-1), fixed private block size
    // Subscription must satisfy both limits. No truncation or renegotiation
    // after registration. All stateful callbacks and state_word are required.
    void* user;
    void (__cdecl *dispatch)(void*,uint64_t,const YR_SimNoticeV1*);
    // State callbacks required as a set for nonzero state_size. validate is pure.
    int32_t (__cdecl *save)(void*,uint8_t*,uint32_t);
    int32_t (__cdecl *validate)(void*,const uint8_t*,uint32_t);
    int32_t (__cdecl *restore)(void*,const uint8_t*,uint32_t,YR_RebindActorV1);
    void (__cdecl *clear)(void*);
    // Optional, read-only configuration stage. Null config resets bindings.
    void (__cdecl *configure)(void*,const YR_SidebarConfigV2*,int32_t kind,int32_t index,const char* name);
    // Read-only, no token. Mission numbers are native diagnostic values.
    void (__cdecl *mission)(void*,const YR_MissionNoticeV1*);
} YR_SimModuleV1;
enum { YR_DYNAMIC_DEFINE=1, YR_DYNAMIC_READ=2, YR_DYNAMIC_WRITE=3 };
// A shared local/global signed dictionary for explicitly defined keys.
// Scope 0 is local, 1 global. Neither scope leaks into another match.
// GET leaves output unchanged for missing keys. PUT explicitly creates or
// replaces, unlike the V1 scenario variable service. Each scope holds 4096.
// GET_OR_ZERO returns YR_SIM_REJECTED and writes zero for a missing key.
enum { YR_DYNAMIC_PUT=4, YR_DYNAMIC_GET_OR_ZERO=5 };
typedef struct YR_DictionaryV1 {
    uint32_t struct_size;
    int32_t (__cdecl *access)(uint64_t token,uint32_t scope,uint32_t operation,int32_t key,int32_t* value);
} YR_DictionaryV1;
typedef struct YR_ModulesV1 {
    uint32_t struct_size;
    // Connect only. One module per DLL. Automatic removal before disconnect.
    int32_t (__cdecl *subscribe)(const YR_SimModuleV1*);
    // Copied FIFO for this module, delivered next simulation tick before frame.
    int32_t (__cdecl *enqueue)(uint64_t,uint32_t event,const uint8_t*,uint32_t size);
    // Module-private integer namespace. Define fails if already present.
    int32_t (__cdecl *variable)(uint64_t,uint32_t operation,int32_t key,int32_t* value);
    int32_t (__cdecl *persist)(const YR_TechnoRefV1*,YR_SavedActorV1*);
    // Local input only. OutList owns accepted commands and records/replays
    // their native event payload. No raw event bytes or private refs on wire.
    int32_t (__cdecl *toggle_power)(const YR_TechnoRefV1*);
} YR_ModulesV1;
typedef struct YR_WorldTypeV1 { uint64_t generation; int32_t kind,index; } YR_WorldTypeV1;
typedef struct YR_WorldHouseV1 { uint64_t generation; int32_t slot,id; } YR_WorldHouseV1;
typedef struct YR_WorldCellV1 { int32_t x,y,layer; } YR_WorldCellV1;
typedef struct YR_ManifestV1 {
    uint32_t count,capacity;
    YR_TechnoRefV1 member;
} YR_ManifestV1;
enum { YR_ORDER_MOVE=1,YR_ORDER_GUARD=2,YR_ORDER_ATTACK=3,YR_ORDER_DEPLOY=4,YR_ORDER_STOP=5 };
typedef struct YR_WorldOrderV1 {
    uint32_t struct_size,action;
    YR_TechnoRefV1 subject,target;
    YR_WorldCellV1 cell;
    int32_t expected_owner,expected_type;
} YR_WorldOrderV1;
typedef struct YR_OccupancyV1 {
    YR_TechnoRefV1 building;
    int32_t terrain_id,terrain_type,bridge,level;
} YR_OccupancyV1;
enum { YR_FOOTPRINT_TERRAIN=4, YR_BRIDGE_NONE=0, YR_BRIDGE_BLOCKED=1, YR_BRIDGE_OPEN=2 };
typedef struct YR_OffsetV1 { int32_t x,y; } YR_OffsetV1;
// World mutations require a live token. 1 = committed, 2 = mission queued,
// 0 = denied, negative YR_SIM_* = failed. No ownership of objects transfers.
// Type and house indices must be from the same session as their generation.
typedef struct YR_WorldV1 {
    uint32_t struct_size;
    // -1 reads totals only. Cargo and building garrisons are distinct.
    int32_t (__cdecl *manifest)(const YR_TechnoRefV1*,int32_t index,YR_ManifestV1*);
    int32_t (__cdecl *board)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*);
    int32_t (__cdecl *unload)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*,YR_WorldCellV1);
    int32_t (__cdecl *convert)(uint64_t,const YR_TechnoRefV1*,YR_WorldTypeV1,YR_TechnoRefV1*);
    int32_t (__cdecl *order)(uint64_t,const YR_WorldOrderV1*);
    int32_t (__cdecl *spawn)(uint64_t,YR_WorldTypeV1,YR_WorldHouseV1,YR_WorldCellV1,uint32_t facing,YR_TechnoRefV1*);
    int32_t (__cdecl *occupancy)(uint64_t generation,YR_WorldCellV1,YR_OccupancyV1*);
    int32_t (__cdecl *garrison)(const YR_TechnoRefV1*,int32_t index,YR_ManifestV1*);
    int32_t (__cdecl *release_boarding)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*);
    // Native anchor-relative offsets in placement order. Returns count or
    // YR_CELL_OVERFLOW. Ignore any copied prefix on overflow.
    int32_t (__cdecl *footprint)(YR_WorldTypeV1,YR_OffsetV1*,uint32_t capacity);
} YR_WorldV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
