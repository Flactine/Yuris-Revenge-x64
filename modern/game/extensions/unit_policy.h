// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_UNIT_POLICY_SERVICE "yr.unit.policy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
typedef int32_t (__cdecl *YR_UnitCanStandV1)(void* context,int32_t x,int32_t y);
// Per tactical click, after the native selection and deployment checks.
// No engine references cross the boundary. A site is a marker, not a move.
enum {
    YR_PLAN_INFANTRY=1, YR_PLAN_SIMPLE=2, YR_PLAN_BUILDING=3, YR_PLAN_UNLOAD=4,
    YR_PLAN_REJECT=0, YR_PLAN_MOVE=1, YR_PLAN_MARK=2
};
enum {
    YR_SPAWN_SQUAD=1, YR_SPAWN_PATROL=2, YR_SPAWN_HUB=3, YR_SPAWN_GIFT=4,
    YR_SPAWN_REMOVE=1, YR_SPAWN_POWERED=2, YR_SPAWN_CONTROL=4,
    YR_SPAWN_KEEP=8, YR_SPAWN_DETACH=16, YR_SPAWN_DESTROY=32,
    YR_GIFT_DEATH=64, YR_GIFT_EXPERIENCE=128, YR_GIFT_AMMO=256, YR_GIFT_REARM=512,
    YR_GIFT_HP=1024, YR_GIFT_TARGET=2048, YR_PATROL_LOWEST=4096,
    YR_GIFT_EXPLODE=8192, YR_GIFT_GUARD=16384, YR_GIFT_AREA=32768, YR_GIFT_HUNT=65536, YR_GIFT_SLEEP=131072,
    YR_SQUAD_SELECT=262144, YR_SQUAD_SUCCESSOR=524288,
    YR_GIFT_TRANSFORM=1048576, YR_GIFT_REAL=2097152, YR_GIFT_PASSENGERS=4194304,
    YR_HUB_MANUAL=16777216,
    YR_GIFT_MARKED=8388608,
    YR_SQUAD_INHERIT_REFILL=33554432
};
// Copied by the host when registering the source type. Each slot is a
// zero-terminated rules ID. A count of zero leaves native behavior intact.
typedef struct YR_UnitSpawnV1 {
    uint32_t kind, flags, count;
    int32_t delay, retry, respawn, radius, chase, maximum;
    double health;
    char names[64][25];
} YR_UnitSpawnV1;
// Optional spawn view; request its full size, otherwise use the old prefix.
typedef struct YR_UnitSpawnDisplayV1 {
    YR_UnitSpawnV1 base;
    int32_t ghost, offset_x, offset_y, thickness, height, peak, line_base, pulse;
} YR_UnitSpawnDisplayV1;
// Independent of a parent's squad or hub. A positive draws count selects
// with replacement, otherwise every entry runs once. Cumulative weights
// are normalized by the publisher. Probabilities are in [0,1].
typedef struct YR_UnitGiftV1 {
    YR_UnitSpawnV1 plan;
    int32_t earliest, latest, draws, empty_only;
    double chance[64], cumulative[64];
    int32_t health_number;
    double health_fraction;
} YR_UnitGiftV1;
// Optional larger view returned by gift when requested. Data is immutable
// during the rules session. Resolve the old prefix when this view is absent.
typedef struct YR_UnitGiftEffectsV1 {
    YR_UnitGiftV1 base;
    uint32_t inherit, remove_count, add_count;
    char remove[64][64], add[64][64];
    double chance[64];
} YR_UnitGiftEffectsV1;
typedef struct YR_UnitGiftGateV1 {
    YR_UnitGiftEffectsV1 effects;
    uint32_t mark_count;
    char marks[64][64];
} YR_UnitGiftGateV1;
enum {
    YR_GARRISON_ALLIES = 1, YR_GARRISON_CONTEST = 2, YR_GARRISON_ATTACK_FIRST = 4,
    YR_CONTROL_BOARD = 8, YR_CONTROL_SEND = 16, YR_CONTROL_RECEIVE = 32, YR_CONTROL_ALL = 64,
    YR_ORBIT_HOLD = 128, YR_ORBIT_REVERSE = 256, YR_ORBIT_RETURN_EMPTY = 512,
    YR_LIFT_ENABLE = 1024, YR_DIVE_ENABLE = 2048, YR_DIVE_DEPLOY = 4096,
    YR_SQUAD_LOCAL_TARGET = 8192, YR_SQUAD_LOCAL_MISSION = 16384, YR_SQUAD_LOCAL_GOAL = 32768,
    YR_SQUAD_CIRCLE = 65536, YR_ORBIT_ATTACK = 131072,
    YR_DEPLOY_PREVIEW = 262144, // traits(NULL) only, local display preference
    YR_LIFT_VEHICLES=524288, YR_LIFT_PARADROP=1048576, YR_DIVE_NO_BRIDGE=2097152, YR_HUB_NO_RESPAWN=4194304,
    YR_SQUAD_SELECTABLE=8388608, YR_ORBIT_INTERCEPT=16777216
};
// Game-thread borrowed view. Read only during the current rules session.
// Distances are in leptons, delays in simulation frames. A caller passes
// the prefix size it needs and receives null for an unsupported view.
typedef struct YR_UnitTraitsV1 {
    uint32_t flags;
    int32_t contest_interval;
    double contest_weight;
    int32_t control_range, control_cooldown, control_count;
    int32_t orbit_radius;
    int32_t lift_limit, dive_depth, dive_speed, surface_delay, expose_delay;
    int32_t follow_cells, replace_delay, sale_delay, search_cells;
    int32_t garrison_independent, garrison_scan, garrison_member;
    int32_t orbit_speed; // native leptons/frame. Zero inherits the type.
    int32_t lift_fire; // -1 inherits the carrier's value
    double lift_speed; // negative inherits the carrier's value
    char drop_mission[32];
} YR_UnitTraitsV1;
// Optional larger traits view, immutable for the same rules session.
// Distances in cells. Ask for the full view only with YR_ORBIT_INTERCEPT.
typedef struct YR_UnitFlightV1 {
    YR_UnitTraitsV1 base;
    double guard_radius, chase_extra, pass_distance;
    int32_t pass_frames;
} YR_UnitFlightV1;
enum {
    YR_SALE_SELL = 1, YR_SALE_QUERY_HOSTILE = 2, YR_SALE_QUERY_ENGINEER = 4,
    YR_SALE_DIRECT = 8, YR_SALE_RETREAT = 16,
    YR_SALE_QUERIED = 4, YR_SALE_HOSTILE = 8, YR_SALE_ENGINEER = 16,
    YR_SALE_CAN_RETREAT = 32
};
// One map-scoped configuration. Strings, configuration views and output
// pointers are borrowed for this synchronous game-thread call only.
// control is 0/1/2 for easy/normal/hard, 3 for player. Bits 0 and 1 of
// flags mark construction and queued/active deconstruction respectively.
// Optional roster policy. Borrow only for this synchronous call. The engine
// validates the returned seat and executes at most one removal or shot.
// Contest returns a seat or -1. No target means no second random draw.
typedef struct YR_RosterMemberV1 {
    int32_t seat, id, owner;
    uint32_t allies;
    const char* type;
} YR_RosterMemberV1;
typedef struct YR_RosterV1 {
    void* context;
    int32_t count;
    int32_t (__cdecl *read)(void*,int32_t,YR_RosterMemberV1*);
    int32_t (__cdecl *allied)(void*,int32_t,int32_t);
    double (__cdecl *draw)(void*);
    int32_t (__cdecl *pick)(void*,int32_t);
} YR_RosterV1;
typedef struct YR_RosterPolicyV1 {
    uint32_t struct_size;
    int32_t (__cdecl *contest)(const char*,const YR_RosterV1*,int32_t* delay,int32_t* contested);
    int32_t (__cdecl *independent)(const char*,const char* member,int32_t mixed);
    int32_t (__cdecl *command)(int32_t owner,int32_t issuer,int32_t allied,int32_t occupant);
    int32_t (__cdecl *admit)(const char*,int32_t allied,int32_t attack);
    int32_t (__cdecl *prefer)(int32_t passive,int32_t taken,int32_t distance,int32_t id,
                              int32_t shared,int32_t bestDistance,int32_t bestId);
    int32_t (__cdecl *scan)(const char*);
} YR_RosterPolicyV1;
typedef struct YR_UnitPolicyV1 {
    uint32_t struct_size;
    void (__cdecl *weapon)(const YR_SidebarConfigV2*,const char*,int32_t range);
    // countdown belongs to the host building (-1 armed, 0 idle, >0 running).
    // A negative visit count denotes a pending sale. 1 requests native sell.
    int32_t (__cdecl *sale)(const char*,int32_t control,uint32_t flags,int32_t health,
        int32_t strength,int32_t* countdown,int32_t* visits);
    void (__cdecl *infiltrated)(const char*,int32_t control,int32_t* visits);
    // 0 retains native drain. On 1 the host reconciles both grid endpoints.
    int32_t (__cdecl *drain)(const char* unit,const char* weapon,int32_t generation,
        int32_t* cut,int32_t* extra,int32_t* transfer);
    // Nonzero rejects a shot due to inadequate power.
    int32_t (__cdecl *unpowered)(const char* weapon,int32_t output,int32_t load);
    // A created projectile commits one signed adjustment on its firing house.
    // Duration 0 persists. Gradual restores the amount proportionally.
    int32_t (__cdecl *shot)(const char* weapon,int32_t* duration,int32_t* gradual);
    // Called for a manual attack on another techno during an active drain.
    // Range and planar coordinates are native leptons. Nonzero rejects it.
    int32_t (__cdecl *block_distant)(const char* weapon,int32_t x,int32_t y,int32_t target_x,int32_t target_y);
    // QUERY bits request one synchronous retry of sale with QUERIED and the
    // matching observation flags. The initial request does not advance time.
    int32_t (__cdecl *engineer_range)(const char* type);
    const YR_UnitTraitsV1* (__cdecl *traits)(const char* type, uint32_t size);
    // Step 0..15, offsets relative to the move destination in native leptons.
    int32_t (__cdecl *orbit)(const YR_UnitTraitsV1*,int32_t step,int32_t* x,int32_t* y);
    // A null validator cancels the actor's reservation. No callback or
    // context survives this call. Goal coordinates are map cells.
    int32_t (__cdecl *move)(int32_t frame,int32_t owner,uint32_t actor,int32_t* x,int32_t* y,
        void* context,YR_UnitCanStandV1 valid);
    const YR_UnitSpawnV1* (__cdecl *spawn)(const char* type,uint32_t size);
    const YR_UnitGiftV1* (__cdecl *gift)(const char* type,int32_t elite,uint32_t size);
    // Native upgrade target match (0), allow another host (+1), deny (-1).
    // Ownership, limits and slot validation remain with the engine.
    int32_t (__cdecl *upgrade)(const char* plugin,const char* host);
    // Deployment waypoint lifetime in simulation frames. Zero disables.
    int32_t (__cdecl *deployment)();
    // Distances and speed are in leptons and leptons/frame respectively.
    int32_t (__cdecl *depth)(const YR_UnitTraitsV1*,int32_t current,int32_t wait,int32_t surfacing);
    int32_t (__cdecl *lift)(const YR_UnitTraitsV1*,double size,int32_t allowed,int32_t ally,
        int32_t occupied,int32_t unavailable,int32_t airborne);
    void (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*);
    // 1 transfers a controlled target to the firer. 2 hands the firer's
    // controlled units to the target. Zero leaves native behavior intact.
    int32_t (__cdecl *handoff)(const char* weapon,const char* warhead);
    // Null weapon processes damage with a warhead. Otherwise returns
    // nonzero for surface-to-fire, using fresh nonnegative delays.
    int32_t (__cdecl *dive)(const YR_UnitTraitsV1*,const char* weapon,const char* warhead,
        int32_t damage,int32_t* visibility,int32_t* surface);
    // Naval weapon gate for an actually submerged target.
    int32_t (__cdecl *naval)(const char* weapon,int32_t mode);
    // Nonzero identifies a plugin with no required native host type.
    int32_t (__cdecl *universal)(const char* type);
    // Optional v1 tail. Game thread, offline only. No side effects.
    // The host owns order submission, recipient checks and cancellation.
    int32_t (__cdecl *plan)(int32_t kind);
    const YR_RosterPolicyV1* roster;
} YR_UnitPolicyV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
