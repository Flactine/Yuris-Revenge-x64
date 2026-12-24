// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Optional offline tails of the named ABI 1 services (semantics 1). Advertise
// the complete wrapper size in both the registration and the root header.
// Pure synchronous calls. All pointers are borrowed for this call only.
// Return 1 with valid outputs to replace policy, otherwise keep the previous
// behavior. No retained references, random draws, commands or file access.
// Fields named struct_size are initialized by the host to the buffer extent.

typedef struct YR_WeedPlanV1 {
    uint32_t struct_size;
    int32_t amount, storage_timer, near_frames, far_frames;
    double threshold; // 0..1
} YR_WeedPlanV1;
typedef struct YR_SuperPlansV1 {
    YR_SuperRulesV1 base; // YR_SUPER_RULES_SERVICE
    int32_t (__cdecl *tab)(const YR_RuleSourceV1*,int32_t*); // 0..3, independent of delivery
    // Called during binding only for enabled UseWeeds. Positive amount and
    // delays, boolean storage_timer. Does not grant a charge or waive its cost.
    int32_t (__cdecl *weeds)(const YR_RuleSourceV1*,const YR_SuperDeliveryDataV1*,int32_t capacity,YR_WeedPlanV1*);
} YR_SuperPlansV1;

enum { YR_B2_SUPER, YR_B2_WEAPONS, YR_B2_HELIPAD, YR_B2_BARRACKS, YR_B2_NAVAL };
enum { YR_B2_SKIP, YR_B2_KEEP, YR_B2_COMMIT };
typedef struct YR_ExpansionPlanV1 {
    uint32_t struct_size;
    int32_t stall, retry, compact; // 150..18000, 30..3600, 0/1
    int32_t order[5]; // unique group IDs in priority order, -1 skips an entry
} YR_ExpansionPlanV1;
// Separate ABI 1 registration. The embedded planning header keeps its
// binary layout, but this service is NOT a placement provider: weight and
// overlap have incompatible signatures at the same byte offset. Never
// register a route table under YR_AI_PLANNING_SERVICE, even as a fallback.
#define YR_AI_ROUTES_SERVICE "yr.ai.routes"
typedef struct YR_AIPlansV1 {
    YR_AIPlanningV1 base; // YR_AI_ROUTES_SERVICE
    // Folded names. Millionths of a percent, total exactly 100000000.
    int32_t (__cdecl *weight)(const char* country,const char* route,const char* text,int32_t*);
    // One synchronized roll in [0,total). Return a zero-based nonempty slot.
    int32_t (__cdecl *route)(const char* country,const int32_t* ends,uint32_t count,int32_t roll,int32_t*);
    // Final whitelist after expanding placement forms, once at scenario start.
    int32_t (__cdecl *allow)(const char* route,const char* building,int32_t listed,int32_t*);
    // Lower nonnegative ranks win. Only affects planning, never production.
    int32_t (__cdecl *root_rank)(int32_t owner,int32_t building,int32_t build_const_index,int32_t*);
    int32_t (__cdecl *expansion)(const YR_SidebarConfigV2*,YR_ExpansionPlanV1*);
    int32_t (__cdecl *demand)(int32_t owner,int32_t building,int32_t roster,int32_t*); // boolean
    // First nonzero ore sample, or zero. KEEP replaces the current choice
    // and continues. COMMIT still requires placement revalidation.
    int32_t (__cdecl *site)(int32_t owner,int32_t x,int32_t y,int32_t ore,int32_t has_choice,int32_t*);
} YR_AIPlansV1;

// Target predicates describe host observations, independent of script IDs.
// neutral: 0 exclude passive, 1 include, 2 passive only. Threat multipliers
// scale the leader's threat range and the candidate's weapon range (0..64).
enum {
    YR_B2_ANY=1, YR_B2_STRUCTURE, YR_B2_GATHERER, YR_B2_INFANTRY, YR_B2_VEHICLE,
    YR_B2_FACTORY, YR_B2_DEFENSE, YR_B2_THREAT, YR_B2_POWER, YR_B2_OCCUPIED,
    YR_B2_ENGINEER, YR_B2_REFINERY, YR_B2_MIND_CONTROL, YR_B2_AIR, YR_B2_WATER,
    YR_B2_DISRUPTOR, YR_B2_GROUND_VEHICLE, YR_B2_ECONOMY, YR_B2_INFANTRY_FACTORY,
    YR_B2_LAND_FACTORY, YR_B2_AIR_FACTORY, YR_B2_RADAR, YR_B2_TECH, YR_B2_SHIPYARD,
    YR_B2_SUPER_SITE, YR_B2_BASE, YR_B2_PASSIVE, YR_B2_GAP, YR_B2_JAMMER,
    YR_B2_INHIBITOR, YR_B2_WATER_FOOT, YR_B2_MOBILE_OR_RESOURCE, YR_B2_CAPTURE,
    YR_B2_IN_RANGE, YR_B2_UNIT_FACTORY, YR_B2_NON_DEFENSE, YR_B2_BRIDGE_REPAIR,
    YR_B2_DEPLOY_FACTORY, YR_B2_DEPLOY_LAND, YR_B2_LAND
};
typedef struct YR_TargetPlanV1 {
    uint32_t struct_size;
    int32_t predicate,neutral,threat_scale,weapon_scale;
} YR_TargetPlanV1;
enum { YR_B2_SCORE_ALL, YR_B2_SAMPLE_TYPE, YR_B2_SAMPLE_OBJECT };
// Super type lookup returns 1 for a sphere, 2 for a warp, 0 otherwise.
// On success the name is borrowed and successor is -1 if none.
typedef int32_t (__cdecl *YR_ChronoTypeV1)(int32_t index,const char** name,int32_t* successor);
typedef struct YR_TeamPlansV1 {
    YR_AIPlansV1 base; // YR_AI_ROUTES_SERVICE, includes the whole route tail
    int32_t (__cdecl *target)(int32_t script_mask,YR_TargetPlanV1*);
    // SAMPLE_TYPE draws one eligible object then scores its type only.
    int32_t (__cdecl *sample)(int32_t action,int32_t argument,int32_t random,int32_t*);
    int32_t (__cdecl *retry_frames)(int32_t action,int32_t remaining,int32_t*); // positive
    int32_t (__cdecl *arrived)(int32_t mode,int32_t leader,int32_t nearby,int32_t eligible,int32_t*);
    int32_t (__cdecl *reward)(int32_t pending,int32_t* award,int32_t* retain); // nonnegative, once per kill
    int32_t (__cdecl *enemy)(int32_t mode,int32_t*); // -1 default, 0 unrestricted, 1 enemy, 2 one fair draw
    int32_t (__cdecl *timeout)(int32_t period,int32_t* repeat,int32_t* guard); // two booleans
    int32_t (__cdecl *raid)(const YR_SidebarConfigV2*,uint32_t*); // bit 0 assisted, bit 1 capture
    int32_t (__cdecl *chrono)(const YR_SidebarConfigV2*,int32_t count,YR_ChronoTypeV1,int32_t* sphere,int32_t* warp);
    // Folded tokens. Return PH_AI_* kind (1..11), subject (0..2), comparison (0..5)
    // from ai_conditions_api.h. Graph shape, references and depth are host checked.
    int32_t (__cdecl *condition)(const char* type,const char* house,const char* op,
        uint32_t* kind,uint32_t* subject,uint32_t* comparison);
    // Null strings denote absent keys. Minimum >=0, maximum -1 or >=minimum.
    int32_t (__cdecl *levels)(int32_t raw,int32_t global_respect,const char* respect,
        const char* low,const char* high,int32_t* minimum,int32_t* maximum);
} YR_TeamPlansV1;

typedef int32_t (__cdecl *YR_PlanBoolV1)(void* context,const char* section,const char* key,int32_t fallback);
typedef struct YR_ExportPlanV1 {
    uint32_t struct_size;
    int32_t enabled;
    // Empty keeps the original filename. Custom basenames must match
    // yrvars-[A-Za-z0-9_-]+.ini and be distinct ignoring case.
    char local_name[64],global_name[64];
} YR_ExportPlanV1;
typedef struct YR_BannerStyleV1 {
    uint32_t struct_size;
    char pcx[128],shp[128],palette[128],csf[128];
    int32_t duration,delay,format,rgb,background,refresh,clamp,horizontal,vertical;
} YR_BannerStyleV1;
enum { YR_B2_ANGER_EDIT, YR_B2_ANGER_CLEAR, YR_B2_ANGER_SKIP };
enum { YR_B2_BANNER_SKIP, YR_B2_BANNER_LOCAL, YR_B2_BANNER_GLOBAL, YR_B2_BANNER_DELETE };
typedef struct YR_MapPlansV1 {
    YR_WorldRulesV1 base; // YR_WORLD_RULES_SERVICE
    // id=0 initial campaign save (settings reader), 500 script save (label only).
    int32_t (__cdecl *save)(int32_t id,const char* label,void* context,YR_PlanBoolV1 read,int32_t* enabled);
    int32_t (__cdecl *variables)(int32_t ending,void* context,YR_PlanBoolV1 read,YR_ExportPlanV1*);
    // 606/607 after plan. EDIT uses the validated plan's operation and operand.
    int32_t (__cdecl *anger)(int32_t action,int32_t* op,int32_t* include_allies);
    int32_t (__cdecl *radar)(int32_t human,int32_t mode,int32_t* apply);
    // File fields are local asset names, format 0..3, RGB -1 or 0..ffffff,
    // background/refresh/clamp booleans, each alignment 0..2.
    int32_t (__cdecl *style)(const YR_SidebarConfigV2*,const char* section,YR_BannerStyleV1*);
    // DELETE only for 802, LOCAL/GLOBAL only for 800/801. restart is boolean.
    int32_t (__cdecl *banner)(int32_t action,int32_t* op,int32_t* restart);
} YR_MapPlansV1;

enum { YR_B2_DEPLOY_SEARCH, YR_B2_DEPLOY_WAIT, YR_B2_DEPLOY_NATIVE };
typedef struct YR_DeployStyleV1 {
    uint32_t struct_size;
    char animation[128],shape[128],palette[128];
    int32_t x,y,z; // -8192..8192
} YR_DeployStyleV1;
typedef struct YR_LimitPlanV1 {
    uint32_t struct_size,flags; // bits 0 shared, 1 any, 2 queue
    int32_t factor,ceiling; // >=1 and >=0
} YR_LimitPlanV1;
// Emit explicit members before extras. Names are borrowed type IDs (1..24
// bytes), weight positive, limit nonnegative. Zero rejects the entire group.
// The host resolves names and adds implicit shared deployment counterparts.
typedef int32_t (__cdecl *YR_LimitEmitV1)(void*,const char* name,int32_t weight,int32_t limit,int32_t extra);
typedef struct YR_BuildPlansV1 {
    YR_MapPlansV1 base; // YR_WORLD_RULES_SERVICE, includes the whole map tail
    int32_t (__cdecl *deploy)(int32_t unit_type,int32_t building_type,int32_t* blocked_action);
    int32_t (__cdecl *preview)(const YR_SidebarConfigV2*,const char* type,YR_DeployStyleV1*);
    int32_t (__cdecl *crate)(const YR_SidebarConfigV2*,const char* type,int32_t* powerup); // -1 disabled or 0..18
    // Supply both callbacks. has_limit returns a boolean via out during the
    // existing type pass. limit compiles selected products at finalization.
    int32_t (__cdecl *has_limit)(const YR_SidebarConfigV2*,const char* type,int32_t* out);
    int32_t (__cdecl *limit)(const YR_SidebarConfigV2*,const char* type,void*,YR_LimitEmitV1,YR_LimitPlanV1*);
} YR_BuildPlansV1;

// Optional WORLD_RULES v1 suffix. Unknown operations MUST return 0.
// Each line describes (a,b,c,d) -> out. IDs are observations, never handles.
#define YR_B2_WORLD_CHOICES 1
enum {
    YR_B2_INHERIT_AMOUNT=1, // loser slot, successor slot, balance, 0 -> 0..balance
    YR_B2_MANUAL_SAVE=2, // super type, ready, one shot, owner -> bits 1 waive ready, 2 preserve charge/cost/shots (reusable only)
    YR_B2_SHIELD_EVENT=3, // raised event, object ID, remaining shield, 0 -> boolean
    YR_B2_SPEECH=4, // speech index, team ID, 0, 0 -> -1 mute or valid EVA index
    YR_B2_LIFT_MEMBER=5, // team ID, candidate ID, unit type, waypoint (-1 drop) -> boolean
    YR_B2_EXIT_ANIM=6, // building type, product type, through roof, 0 -> boolean
    // product type, owner slot, building count, 0 -> four unique 2-bit
    // sides (low first: bottom,top,right,left); bit 8 forward building order.
    // 0xe4 retains the original interleaved row/column walk.
    YR_B2_SITE_ORDER=7,
    YR_B2_LINE_RETRY=8, // owner, manager, designated, 0 -> 1..3600 ticks
    YR_B2_COUNT_GATE=9, // owner, RTTI, type, bits 1 permission 2 waived -> enforce count prerequisite
    YR_B2_PREFER_NODE=10, // owner, building type, cell x,y -> try legal node before distance
    YR_B2_REPAIR_LEVEL=11, // HP, max HP, engineer result, building result -> HP..max HP
    YR_B2_PASSIVE_TARGET=12, // mask, owner, passive target, allied -> boolean
    YR_B2_RADAR_TIME=13, // owner, building type, remaining, configured -> new total frames (>=0)
    YR_B2_SPY_FIRST=14, // owner, infiltrator, victim weapon, spy weapon -> infiltrator first
    YR_B2_FOLLOW_RADIUS=15, // team ID, leader ID, default leptons, 0 -> 0..INT_MAX
    YR_B2_REPAIR_MEMBER=16, // team ID, engineer ID, target ID, already dispatched -> boolean
    YR_B2_WEIGHT_TRIGGER=17, // team ID, team type, count, delta sign -> matching trigger index
    YR_B2_ATTACH_LEADER=18, // follower ID, candidate ID, previous ID (-1 none), 0 -> accept candidate
    YR_B2_NEXT_BRANCH=19, // action 611, 0, 0, 0 -> mask 1 primary, 2 alternate (1..3)
    YR_B2_DELAY_CURRENT=20, // owner, remaining, new default, paused -> current frames (>=0)
    YR_B2_MOVE_DISTANCE=21, // team ID, script cells, default leptons, mode -> leptons (>=0)
    YR_B2_PATROL_PERIOD=22, // team ID, negative waypoint, first tick, default ticks -> positive ticks
    YR_B2_ALLY_ANGER=23, // owner, ally, signed level, 0 -> allow before positive economy veto
    YR_B2_STRAY_RANGE=24, // team ID, distance, tolerance, moving -> forward to economy listener
    YR_B2_DEFENSE_FUNDS=25, // owner, building type, balance, 0 -> try defense queue
    YR_B2_HEAL_SHARE=26, // receiver, controlled ally, infantry, 0 -> use ally sharing instead of controlled
    YR_B2_DEFENSE_BAR=27, // owner, yard ID, native progress, plugin progress -> prefer plugin
    YR_B2_BUNKER_ORIGIN=28, // site ID, unit ID, forced, 0 -> direction 0..7 from site
    YR_B2_FORM_RANGE=29, // owner, main type, center x,y -> require both forms (0 selected only)
    YR_B2_SATELLITE=30, // host ID, source type, battery, grid available -> supply signal while online
    YR_B2_VIRTUAL_GRID=31, // owner, enhancer type, power sufficient, blackout -> count global virtual sources
    // Independent override only. After an actual failed application of a
    // queued effect: target ID, duration, stage (1), native retry ticks.
    // 0 cancels this retry; positive ticks reschedule it. No effect on
    // first application, owner checks or unrelated pending jobs.
    YR_B2_EFFECT_RETRY=32,
};
typedef struct YR_WorldChoicesV1 {
    YR_BuildPlansV1 base;
    int32_t (__cdecl *choose)(int32_t op,int32_t a,int32_t b,int32_t c,int32_t d,int32_t* out);
} YR_WorldChoicesV1;

// Independent, offline-only provider. No requirement to publish world rules.
// Borrow values synchronously. First valid answer wins. Return 0 to defer
// to the matching world tail (then native behavior). Do not mutate simulation.
// preview uses the same caller-owned output and limits as YR_BuildPlansV1.
// choose accepts only MANUAL_SAVE, LIFT_MEMBER, LINE_RETRY, COUNT_GATE, PREFER_NODE
// and EFFECT_RETRY. The latter falls directly back to native cadence.
#define YR_WORLD_OVERRIDE_SERVICE "yr.world.override"
typedef struct YR_WorldOverrideV1 {
    uint32_t struct_size, semantics;
    int32_t (__cdecl *preview)(const YR_SidebarConfigV2*,const char* type,YR_DeployStyleV1*);
    int32_t (__cdecl *choose)(int32_t op,int32_t a,int32_t b,int32_t c,int32_t d,int32_t* out);
} YR_WorldOverrideV1;

#pragma pack(pop)
#ifdef __cplusplus
}
#endif
