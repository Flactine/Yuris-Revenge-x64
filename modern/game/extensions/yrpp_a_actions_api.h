// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#define YR_ACTIONS_SERVICE "yr.simulation.actions"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
enum { YR_PARAM_MAX_SPEED=1,YR_PARAM_DEPLOY_ALLOWED,YR_PARAM_DEPLOY_TYPE,YR_PARAM_UNDEPLOY_TYPE,
       YR_PARAM_DEPLOY_DELAY,YR_PARAM_HARVEST_RATE,
       // Cell thresholds: straight distance >= limit or walk cost > limit.
       YR_PARAM_TUNNEL_DISTANCE,YR_PARAM_TUNNEL_PATH,
       // Absolute Z (negative), horizontal and vertical leptons per tick,
       // and enter/exit rotation duration in ticks. Speed is post-modifier.
       YR_PARAM_TUNNEL_Z,YR_PARAM_TUNNEL_STEP,YR_PARAM_DIG_DOWN,YR_PARAM_DIG_UP,
       YR_PARAM_DIG_START_TICKS,YR_PARAM_DIG_END_TICKS,
       YR_PARAM_WARP_TRIGGER,YR_PARAM_WARP_FACTOR,YR_PARAM_WARP_MIN_TICKS,
       YR_PARAM_WARP_MIN_DISTANCE,YR_PARAM_WARP_PRE_TICKS,YR_PARAM_WARP_LOCK_TICKS,
       // Unmodified standing speed as input. Supply the final prone speed.
       YR_PARAM_PRONE_CRAWL,YR_PARAM_PRONE_STILL,
       // Boolean attack reposition decision. Temporal ranges are in cells.
       // OPEN uses the carrier type, KEEP the untransported attacker.
       YR_PARAM_CURLEY_SHUFFLE,YR_PARAM_OPEN_WARP_CELLS,YR_PARAM_KEEP_WARP_CELLS,
       // Optional base speeds. Horizontal 0 stops, vertical values must
       // be positive. Host applies live modifiers before final speed keys.
       YR_PARAM_TUNNEL_BASE,YR_PARAM_DIG_DOWN_BASE,YR_PARAM_DIG_UP_BASE,
       // Arrival retry lock and post-chronosphere delay, in ticks.
       YR_PARAM_WARP_CLEAR_TICKS,YR_PARAM_WARP_SPHERE_TICKS,
       // Due native infantry AI reload while seated. Pass through for
       // native handling, set 0 to defer or 1 for checked automatic reload.
       // Explicit YR_CARGO_RELOAD remains independent of this AI decision.
       YR_PARAM_SEATED_RELOAD,
       YR_PARAM_COUNT };
typedef struct YR_ParameterV1 {
    uint32_t struct_size,parameter;
    YR_TechnoRefV1 actor;
    int32_t type,owner,value,frame;
} YR_ParameterV1;
// Pure, may also be called for local queries. Return 1 and a bounded
// replacement or 0 to retain the value. Type results are same-kind indices.
// Read-only results are reduced in provider key order. No token is issued.
typedef int32_t (__cdecl *YR_ParameterQueryV1)(void*,const YR_ParameterV1*,int32_t*);
enum { YR_RATE_DUMP=1,YR_RATE_IDLE=2 };
// IEEE-754 binary64 bit patterns, in simulation ticks. DUMP is a single
// threshold. IDLE is one inclusive ordered range and one native RNG draw.
typedef struct YR_RateV1 { uint64_t lower_bits,upper_bits; } YR_RateV1;
typedef int32_t (__cdecl *YR_RateQueryV1)(void*,const YR_ParameterV1*,YR_RateV1*);
enum { YR_CARGO_RESERVE=1,YR_CARGO_CANCEL,YR_CARGO_LIFT,YR_CARGO_CANCEL_LIFT,
       YR_CARGO_DROP,YR_CARGO_GARRISON,YR_CARGO_EVACUATE,YR_CARGO_RELEASE,
       // ENTER commits a native approach to the specified transport.
       // ABORT_ENTER cancels only an approach still targeting that carrier.
       YR_CARGO_ENTER,YR_CARGO_ABORT_ENTER,
       // Same native eligibility as world.board/unload, but both owners
       // are checked again at commit. A stale owner returns EXPIRED.
       YR_CARGO_BOARD,YR_CARGO_UNLOAD,
       // Advance one due native reload for a named seated passenger.
       // Never bypass manual reload, maximum rounds or an active timer.
       YR_CARGO_RELOAD,
       // Remove exactly one seated member, including its own cargo.
       // CREDIT attributes the loss to the carrier. No automatic refund.
       // A committed removal returns 1 even if a death callback removes
       // the carrier. Discard the member reference after success.
       YR_CARGO_CONSUME,YR_CARGO_CONSUME_CREDIT,
       // Pass the request prefix of a full YR_CargoSettlementV1.
       YR_CARGO_SETTLE };
typedef struct YR_TransportRequestV1 {
    uint32_t struct_size,action;
    YR_TechnoRefV1 carrier,member;
    int32_t carrier_owner,member_owner;
    YR_WorldCellV1 cell;
} YR_TransportRequestV1;
// Set request.struct_size to sizeof(YR_CargoSettlementV1). A finite,
// nonnegative factor scales each native full refund independently before
// truncation. By default all four SEAT_VALUE categories contribute.
// Excluding a category changes only valuation. Zero factor skips valuation.
// Unrepresentable totals fail before removal. The original
// carrier owner receives the settlement, subject to native credit limits.
// A parasitized seat requires positive suppression ticks and SETTLE.
typedef struct YR_CargoSettlementV1 {
    YR_TransportRequestV1 request;
    double factor;
    int32_t suppression_ticks;
    uint32_t credit_kill; // 0 or 1, independent of the refund
} YR_CargoSettlementV1;
enum { YR_SEAT_ALLIED=1, YR_SEAT_SLING=2, YR_SEAT_PARASITE=4,
       YR_SEAT_HOST_EMP=8, YR_SEAT_HOST_DISABLED=16,
       // Passenger owner's passive flag, sampled from the current seat.
       // Ignore PASSIVE unless RELATION_VALID is set. Not an alliance bit.
       YR_SEAT_RELATION_VALID=32, YR_SEAT_PASSIVE=64 };
typedef struct YR_SeatInfoV1 {
    YR_TechnoRefV1 member;
    int32_t carrier_owner,member_owner,type_index,cost;
    double size;
    uint32_t flags,reserved;
} YR_SeatInfoV1;
typedef struct YR_TransportStateV1 {
    uint32_t struct_size,count,capacity;
    int32_t owner;
    YR_TechnoRefV1 reserved,requested,lifted;
} YR_TransportStateV1;
typedef void (__cdecl *YR_AfterLogicV1)(void* user,uint64_t token,int32_t frame);
// Lepton offsets from cell center [-128,127]. Infantry use the closest
// free subcell. Buildings require zero offsets and ground. strength=0 uses
// the native initial value. A failed placement never returns a live handle.
typedef struct YR_PlacementV1 {
    uint32_t struct_size,facing;
    YR_WorldTypeV1 type;
    YR_WorldHouseV1 owner;
    YR_WorldCellV1 cell;
    int32_t offset_x,offset_y,strength;
} YR_PlacementV1;
// One independent AI construction order per house. No base node or
// primary queue is acquired. Only the creating provider may operate it.
// Begin requires expected_id=0. Other mutations require the exact product
// ID. Query also accepts 0 to recover an order after loading. A failed
// placement keeps the finished item for another site or cancellation.
enum { YR_BUILD_QUERY=0, YR_BUILD_BEGIN, YR_BUILD_PAUSE, YR_BUILD_RESUME,
       YR_BUILD_CANCEL, YR_BUILD_PLACE };
enum { YR_BUILD_EMPTY=0, YR_BUILD_ACTIVE, YR_BUILD_PAUSED, YR_BUILD_READY, YR_BUILD_PLACED };
typedef struct YR_BuildOrderV1 {
    uint32_t struct_size,action;
    YR_WorldHouseV1 owner;
    int32_t building,expected_id;
    YR_WorldCellV1 cell;
} YR_BuildOrderV1;
typedef struct YR_BuildResultV1 {
    uint32_t struct_size,state;
    int32_t product_id,progress;
} YR_BuildResultV1;
enum { YR_WARP_OUT=1,YR_WARP_IN,YR_SHIFT_OUT,YR_SHIFT_IN,YR_WARP_AWAY };
enum { YR_WARP_DAMAGE_CELLS=1 };
// Borrowed for this read-only call. Distance and threshold in leptons,
// valid for normal OUT and IN. x/y/z are the current world coordinates.
typedef struct YR_WarpStageV1 {
    uint32_t struct_size,stage;
    YR_TechnoRefV1 actor;
    int32_t type,owner,frame,x,y,z,distance,threshold;
    int32_t choice; // -1 initially, otherwise the selected zero-based list index.
} YR_WarpStageV1;
// Active animation and weapon type indices. -1 retains the default
// animation or disables the weapon. Only normal OUT and IN can detonate.
// DAMAGE_CELLS uses floor(distance/256) on IN. Invalid replies are ignored.
typedef struct YR_WarpEffectV1 {
    uint32_t struct_size,flags;
    int32_t animation,weapon;
    // 0 for a single animation. For a list (2..INT32_MAX) the host draws
    // once and calls this provider again. Set only animation on that pass.
    uint32_t choices;
} YR_WarpEffectV1;
typedef int32_t (__cdecl *YR_WarpQueryV1)(void*,const YR_WarpStageV1*,YR_WarpEffectV1*);
// Borrowed country INI ID, owning player ID and native infantry index
// (-1 for none). Return a current-session infantry index or -1 to abstain.
typedef int32_t (__cdecl *YR_CrewQueryV1)(void*,const char*,int32_t,int32_t);
// Configuration-only catalogs in addition to the YR_TYPE_* native types.
// These extra IDs cannot be persisted with save_type.
enum { YR_CATALOG_OVERLAY=256,YR_CATALOG_TIBERIUM,YR_CATALOG_SOUND,
       YR_CATALOG_COUNTRY=259, // House type INI IDs, not live players
       YR_CATALOG_TEAM=260 }; // Team type INI IDs, not live teams
// Local lepton offsets. Slots are zero based in the current cargo chain.
typedef struct YR_FiringPortV1 { int32_t slot,forward,lateral,height; } YR_FiringPortV1;
enum { YR_PORT_ON_BODY=1, YR_PORT_VEHICLES=2 };
enum {
    YR_SPAWN_PROMOTE=1, YR_SPAWN_RECALL_GREEN=2,
    YR_SPAWN_TURRET_FACING=4, YR_SPAWN_ATTACK_NOW=8,
    YR_SPAWN_BURST_OFFSETS=16, YR_SPAWN_POWER_LOSS=32,
    YR_SPAWN_INTERCEPT_DEATH=64, YR_SPAWN_RECOVER_TURRET=128,
    YR_SPAWN_LIMIT_RANGE=256, YR_SPAWN_LAST_MISSING=0x10000
};
// Optional carrier recovery. Signed 16-bit lepton offsets in int32_t
// fields. Zero vector uses carrier center. -1 range uses native height
// and cell (building: legacy box unless RECOVERY_BOX selects cell).
// Otherwise use inclusive 3D radius. Animation catalog indices
// are copied, in order, with duplicates as weights. No retained pointers.
typedef struct YR_SpawnRecoveryV1 {
    uint32_t struct_size;
    int32_t forward,lateral,height,range;
    uint32_t count;
    const int32_t* animations;
} YR_SpawnRecoveryV1;
typedef struct YR_SpawnSlotsV1 {
    uint32_t struct_size,flags;
    int32_t initial,delay;
    uint32_t count;
    const int32_t* aircraft;
    // Optional tail. POWER_LOSS applies to buildings, INTERCEPT_DEATH
    // to the rocket aircraft itself. Null uses native return settings.
    const YR_SpawnRecoveryV1* recovery;
    // Required with LIMIT_RANGE only. Inclusive distances in leptons,
    // after applying weapon selection and extra range for each rank.
    int32_t normal_range,elite_range;
} YR_SpawnSlotsV1;
enum {
    YR_LOSS_NO_CREW=1, YR_LOSS_NO_PASSENGERS=2,
    YR_LOSS_NO_OCCUPANTS=4, YR_LOSS_RANDOM_SEQUENCE=8,
    YR_LOSS_REPLACE_FLAGS=0x10000 // warhead only, ignore inherited flags
};
// Duration operations for an accepted psychedelic hit. Values saturate at
// [0, INT32_MAX]. A zero divisor retains the current duration.
enum {
    YR_DURATION_NATIVE=0, YR_DURATION_REPLACE, YR_DURATION_IF_ZERO, YR_DURATION_MIN,
    YR_DURATION_MAX, YR_DURATION_ADD, YR_DURATION_SUBTRACT, YR_DURATION_MULTIPLY, YR_DURATION_DIVIDE
};
typedef struct YR_LossRuleV1 {
    int32_t warhead; // YR_TYPE_WARHEAD index
    uint32_t flags;
    int32_t sequence; // nonhuman infantry only: 0 inherits, positive clamps to 1..5
} YR_LossRuleV1;
enum { YR_OMNI_BODY=1, YR_OMNI_REARM=2, YR_OMNI_TURRET=4 };
// Read-only, synchronous type selection. The DLL decides thresholds
// and targets. Ammo normally runs first (HEALTH_FIRST may reverse).
// Each stage runs at most once, with the resulting type, owner and HP.
// Capture observes the completed owner change of a mobile actor.
enum { YR_TRANSITION_AMMO=1, YR_TRANSITION_HEALTH=2, YR_TRANSITION_CAPTURE=4 };
typedef struct YR_TransitionInputV1 {
    uint32_t struct_size,reason;
    YR_TechnoRefV1 actor;
    int32_t type,owner,previous_owner; // house IDs, previous=-1 outside capture
    int32_t ammo,max_ammo,strength,max_strength;
    uint32_t human,previous_human;
} YR_TransitionInputV1;
// Return a same-category type index, or -1 to leave the actor alone.
// Input expires on return. No state changes or retained references.
typedef int32_t (__cdecl *YR_TransitionQueryV1)(void*,const YR_TransitionInputV1*);
// Delivered synchronously after a quick deposit. Borrowed for this call.
// removed holds actual cargo debits by native slot (including conversions).
// cash_delta excludes ore held in storage. completed means back to seeking.
typedef struct YR_QuickUnloadV1 {
    uint32_t struct_size,completed;
    YR_TechnoRefV1 vehicle,dock;
    float removed[4];
    int64_t cash_delta;
} YR_QuickUnloadV1;
typedef void (__cdecl *YR_QuickReceiptV1)(void*,const YR_QuickUnloadV1*);
enum { YR_SLAVE_NATIVE=0, YR_SLAVE_KILLER, YR_SLAVE_MASTER, YR_SLAVE_NEUTRAL, YR_SLAVE_SUICIDE };
enum { YR_DRIVER_KEEP_PASSENGERS=1, YR_DRIVER_KILL_PASSENGERS=2,
       YR_SURVIVOR_TAG_THIEF=4, YR_SURVIVOR_TAG_CREW=8, YR_SURVIVOR_TAG_PASSENGERS=16,
       YR_SURVIVOR_DEFAULT=YR_SURVIVOR_TAG_THIEF|YR_SURVIVOR_TAG_CREW };
// movement() is configure-only for the current type. -1 clears one key.
// Values are 0/1 unless indicated. Jumpjet keys apply to infantry and units.
enum {
    YR_MOVE_FLIGHT_CLIMB=0, YR_MOVE_FLIGHT_DESCENT, // aircraft, 0..65535 leptons/tick
    YR_MOVE_ATTACK_SCATTER,
    // -1 native launch. 0 accepts an airborne target at launch, 1 also
    // tracks live targets. Tracking takes priority over launch scatter.
    YR_MOVE_TRACE_MISSILE,
    YR_MOVE_JET_SPEED_TYPE, // native SpeedType index for destination selection
    YR_MOVE_JET_PREDICT, YR_MOVE_JET_IGNORE_BUILDINGS, YR_MOVE_JET_NO_STOP,
    YR_MOVE_SINKABLE, YR_MOVE_SINK_SPEED, // unit, speed 1..65535 leptons/tick
    YR_MOVE_SQUID_SINK, // unit, 0 uses lethal damage and normal sinking policy
    YR_MOVE_BALLOON_PATH, // jumpjet units/infantry, bypass ground zones in flight
    YR_MOVE_DISGUISE_SPEED, // unit/infantry, use current disguise base speed
    YR_MOVE_AMPHIBIOUS_UNLOAD, // unit carrier, does not waive passenger legality
    YR_MOVE_BUILDING_ENTER, YR_MOVE_BUILDING_EXIT, // building only
    YR_MOVE_COUNT
};
// Effective open-topped settings, bound per type. Flags are opt-outs,
// except IGNORE_RANGE. Carrier and passenger bonuses add in cells, their
// damage factors multiply. Warp distance uses YR_PARAM_OPEN_WARP_CELLS.
enum {
    YR_CABIN_NO_EMP_FIRE=1, YR_CABIN_NO_LOCO_FIRE=2, YR_CABIN_NO_SHARE=4,
    YR_CABIN_NO_DECLOAK=8, YR_CABIN_STOP_CARRIER=16, YR_CABIN_STOP_RIDER=32,
    YR_CABIN_IGNORE_RANGE=64,
    // The carrier chooses the policy. Restore the first owner on exit unless KEEP is set.
    YR_CABIN_SYNC_OWNER=128, YR_CABIN_KEEP_OWNER=256, YR_CABIN_NO_SYNC_OWNER=512,
    YR_CABIN_TRANSPORT_RANGE_MODIFIERS=1024
};
typedef struct YR_CabinV1 {
    uint32_t struct_size,flags;
    int32_t carrier_cells,rider_cells; // -65535..65535
    double carrier_factor,rider_factor; // finite, 0..65535
} YR_CabinV1;
typedef struct YR_JetTiltV1 {
    uint32_t struct_size;
    float acceleration,speed,rotation,turn_speed; // finite factors, default 1
} YR_JetTiltV1;
// Effective per-vehicle settings. Without CUSTOM_STEP use the native
// per-locomotor step. SKIP uses normal acceleration instead of a speed cap.
enum { YR_CRUSH_VEHICLE=1, YR_CRUSH_OVERLAY=2, YR_CRUSH_CUSTOM_STEP=4, YR_CRUSH_SKIP=8 };
typedef struct YR_CrushV1 {
    uint32_t struct_size,flags;
    float step,extra; // finite radians per tick and overlay completion impulse
    double cap; // 0..1
} YR_CrushV1;
// Optional larger record passed through crush(&row.motion). LEVELS requires
// the entire record, NATIVE_MOTION keeps native tilt/speed (required for
// non-units). Older hosts reject the new flags. The provider resolves INI
// layers and rank inheritance. Arrays are rookie, veteran, elite. A -1
// attack selects live OmniCrusher / Crusher ability / zero, in that order.
// All other values are nonnegative. Unbound targets use native eligibility.
enum { YR_CRUSH_LEVELS=16, YR_CRUSH_NATIVE_MOTION=32 };
typedef struct YR_CrushLevelsV1 {
    YR_CrushV1 motion;
    int32_t attack[3],resistance[3],deployed[3];
    int32_t crusher,omni,wall;
} YR_CrushLevelsV1;
// Independent of hit_rule (damage), forced sonar reveal and detector checks.
enum { YR_HIDE_BLOCKED=1, YR_HIDE_LOW_HP=2, YR_HIDE_CRUSH=4, YR_HIDE_EJECT=8 };
typedef struct YR_CloakV1 {
    uint32_t struct_size,flags;
    const int32_t *enter,*exit; // YR_TYPE_ANIM indices copied during configure
    uint32_t enter_count,exit_count; // 0..65536, repeated indices give weight
} YR_CloakV1;
// Effective settings on the parasite source type. The exact warhead row
// replaces its default. Culling deals the victim's remaining strength as
// forced damage. Other victims take a normal weapon hit.
enum { YR_CULL_INFANTRY=1, YR_CULL_UNIT=2, YR_CULL_AIRCRAFT=4,
       YR_PARASITE_DEFAULT=-1, YR_PARASITE_OFF=-2 };
typedef struct YR_ParasiteV1 {
    uint32_t struct_size,cull;
    int32_t warhead; // YR_TYPE_WARHEAD or -1 for all
    int32_t system; // YR_TYPE_SYSTEM, DEFAULT for sparks, OFF to suppress
    int32_t grapple; // YR_TYPE_ANIM, DEFAULT for SQDG, OFF for none
} YR_ParasiteV1;

// Resolve the top-level mobile or stationary parent from the provider's own
// attachment graph. No token, mutation or borrowed pointers. Return zero for
// unrelated children. OCCUPIES also enables ordinary ground scatter admission.
enum { YR_SCATTER_PARENT=1, YR_SCATTER_OCCUPIES=2 };
typedef int32_t (__cdecl *YR_ScatterParentV1)(void*,const YR_TechnoRefV1*,YR_TechnoRefV1*);
// Last iteration of a completed animation, after any native infantry
// reservation is released. A cancelled effect never requests placement.
typedef struct YR_AnimationEndV1 {
    uint32_t struct_size;
    int32_t instance,type,frame,x,y,z;
    YR_WorldHouseV1 owner;
    YR_TechnoRefV1 invoker;
} YR_AnimationEndV1;
// Optional input tail only for animation_placement. Check base.struct_size,
// then flags for each fact. House keys are current, validated identities.
// CAN_RANDOM authorizes facing=YR_ANIM_RANDOM_FACING only on this placement,
// never ordinary place/spawn. A host draw follows successful preflight.
// All facts are borrowed during plan/receipt. No replay of a failed claim.
enum { YR_ANIM_CAN_RANDOM=1, YR_ANIM_VICTIM=2, YR_ANIM_INVOKER=4,
       YR_ANIM_KILLER=8, YR_ANIM_CIVILIAN=16, YR_ANIM_DEATH_DIR=32, YR_ANIM_OWNER_RESOLVED=64,
       YR_ANIM_RANDOM_FACING=256 };
typedef struct YR_AnimationOriginV1 {
    YR_AnimationEndV1 base;
    uint32_t flags;
    int32_t body,turret; // 0..255, valid together with DEATH_DIR
    YR_WorldHouseV1 victim,invoker_house,killer,civilian;
} YR_AnimationOriginV1;
// Return 1 to claim this expiry. The output starts at the animation's
// location and owner. The provider supplies a concrete type and facing.
// The same provider receives one receipt, with an empty reference on failure.
typedef int32_t (__cdecl *YR_AnimationPlanV1)(void*,const YR_AnimationEndV1*,YR_PlacementV1*);
typedef void (__cdecl *YR_AnimationResultV1)(void*,const YR_AnimationEndV1*,int32_t,const YR_TechnoRefV1*);
typedef struct YR_ActionsV1 {
    uint32_t struct_size;
    // Connect only, after this DLL's subscribe. Bit n-1 selects parameter n.
    int32_t (__cdecl *parameters)(uint64_t provider,uint32_t mask,YR_ParameterQueryV1);
    int32_t (__cdecl *transport)(uint64_t token,const YR_TransportRequestV1*);
    int32_t (__cdecl *state)(const YR_TechnoRefV1*,YR_TransportStateV1*);
    // Copies a canonical ID for an active type. No borrowed string.
    int32_t (__cdecl *type_name)(YR_WorldTypeV1,char* text,uint32_t capacity);
    // Uses a previously queued move or the current tile. duration 0 cancels.
    // Does not generate local UI clicks. Supports native infantry/unit plans.
    int32_t (__cdecl *plan_deploy)(uint64_t token,const YR_TechnoRefV1*,int32_t owner,int32_t type,
        YR_WorldCellV1 destination,uint32_t duration);
    int32_t (__cdecl *rates)(uint64_t provider,uint32_t mask,YR_RateQueryV1);
    // Once after native AI, before the batch closes. Copy any required event
    // facts while observing. Revalidate references before using the new token.
    int32_t (__cdecl *after_logic)(uint64_t provider,YR_AfterLogicV1);
    int32_t (__cdecl *place)(uint64_t token,const YR_PlacementV1*,YR_TechnoRefV1*);
    // Check ownership and the previous type before an identity-preserving
    // conversion. Output may alias actor. Failure leaves output unchanged.
    // Incompatible locomotion, incompatible seats and changes to parasite,
    // temporal, spawn, slave or airstrike managers reject before commit.
    // Only mobile units with explicit control-reset permission may change
    // mind-control capacity. Missing permission preserves the rejection.
    int32_t (__cdecl *convert_checked)(uint64_t token,const YR_TechnoRefV1* actor,
        int32_t owner,int32_t previous_type,YR_WorldTypeV1 target,YR_TechnoRefV1* out);
    int32_t (__cdecl *build_order)(uint64_t token,const YR_BuildOrderV1*,YR_BuildResultV1*);
    // Connect after subscribe. One callback per provider in provider key order.
    int32_t (__cdecl *warp)(uint64_t provider,YR_WarpQueryV1);
    // Optional fallback after yr.country_crew. The first valid response in
    // provider-key order wins. Register at connect after subscribe.
    int32_t (__cdecl *crew)(uint64_t provider,YR_CrewQueryV1);
    // Only in a non-null configure callback. index -1 returns slot count.
    // Otherwise copy one INI name with terminator and return 1. Return -1
    // for an invalid query or missing slot, leaving the buffer unchanged.
    // Bind by name on each reset. Lookups enter the coordinated rules hash.
    int32_t (__cdecl *catalog)(int32_t kind,int32_t index,char* out,uint32_t capacity);
    // Only during configure for the current techno type. Sorted sparse array,
    // 0..65535, xyz in [-32768,32767]. Copied now, never retained by pointer.
    // Last valid call in provider order replaces this type's set. Empty
    // with flags=0 restores native behavior. Missing slots use the five
    // native offsets then zero. 1 accepted, 0 rejected without mutation.
    int32_t (__cdecl *firing_ports)(const YR_FiringPortV1* ports,uint32_t count,uint32_t flags);
    // Current infantry/unit type during configure only. kind must match
    // YR_TECHNO_* of the subject. -1 for no fixed disguise. Units may
    // replace the terrain choices for stationary disguise. -1 inherits,
    // zero suppresses (no random draw). Repeated indices retain weights.
    // List copied on success. Invalid input returns 0, prior binding kept.
    int32_t (__cdecl *disguises)(int32_t kind,int32_t fixed_index,const int32_t* terrain,int32_t count);
    // Configure only, current techno type. Resolve rules/map defaults
    // before binding. initial=-1 fills every slot, delay=-1 uses native
    // launch spacing. Both accept zero. Aircraft catalog indices (-1 for
    // native) in initial order, then first unmet quota on replenishment.
    // LAST_MISSING chooses the last deficit before the first native slot.
    // count <= 65536. Copied immediately. 1 replaces, 0 keeps prior set.
    // BURST_OFFSETS selects firing_ports by missile index modulo burst.
    int32_t (__cdecl *spawn_slots)(const YR_SpawnSlotsV1*);
    // Configure only. Complete sparse set for the current victim type.
    // defaults apply to every hit including no warhead. Matching flags
    // are additive unless REPLACE_FLAGS is set. RANDOM_SEQUENCE draws
    // even with an explicit sequence. Omit it on replacement to skip RNG.
    // At most 65536 distinct indices. Copied now, returns 1 on success.
    // Invalid input returns 0 and retains the previous binding.
    int32_t (__cdecl *loss_rules)(uint32_t defaults,const YR_LossRuleV1* rules,uint32_t count);
    // Configure only, current type. Last valid binding wins. Zero mask
    // and null query clear it. User and query live until reset/disconnect.
    int32_t (__cdecl *transitions)(uint32_t mask,YR_TransitionQueryV1 query,void* user);
    // Configure only. Initial hit points (0 uses the native maximum, larger
    // values are capped). Buildings may set ratios for new infantry clones.
    // -1/-1 preserves their initial HP. Equal ratios in [0,1] are exact,
    // otherwise sample inclusive whole percentages using the scenario RNG.
    // Clone HP is truncated with a minimum of one. No rules apply on load.
    int32_t (__cdecl *initial_health)(int32_t initial,double clone_low,double clone_high);
    // Configure only. Set the current victim type's default (-1) or one
    // YR_TYPE_WARHEAD index. A specific pair replaces both default fields.
    // keep_cloak=1 suppresses hit shimmer on a surviving victim, 0 preserves
    // native behavior. Neither overrides sonar or explicit effect reveals.
    int32_t (__cdecl *hit_rule)(int32_t warhead,uint32_t duration,uint32_t keep_cloak);
    // Configure a unit type. -1 sets its default, a YR_TYPE_WEAPON index
    // replaces all flags for that weapon. Zero restores native OmniFire.
    // BODY aims while stationary on fire, REARM also tracks between shots
    // (requires BODY). TURRET enables normal turret aim including locks.
    int32_t (__cdecl *omni_aim)(int32_t weapon,uint32_t flags);
    // Configure a unit or supported building type for fast boarding on
    // MISSION_ENTER. Positive distance is an exclusive X and Y limit in
    // leptons (384 for the legacy rule), at most 131072. Z must differ
    // by less than one level. Zero returns control to native handling.
    // Does not alter explicit BOARD, airborne pickup or reserved seats.
    int32_t (__cdecl *fast_board)(int32_t distance);
    // Configure only, current unit type. The returning harvester may
    // discharge at an adjacent compatible dock of the same owner.
    // Read-only receipt, once per transfer. Null callback + user clears.
    // Last binding wins. Callback and user expire on reset or disconnect.
    int32_t (__cdecl *quick_unload)(YR_QuickReceiptV1 receipt,void* user);
    // Configure an infantry type. MASTER preserves the slave's owner.
    // KILLER falls back to the civilian house, then forced death when
    // no killer exists. NEUTRAL prefers civilian, then killer. NATIVE
    // restores the host's ordinary release including the owner argument.
    int32_t (__cdecl *slave_release)(uint32_t policy);
    // Configure a unit or aircraft. KEEP takes precedence for a passive
    // recipient only. An operator is always removed first on driver loss.
    // Tag bits select survivors of a destroyed carrier, subject to the
    // native trigger's inheritance flag. Zero disables inheritance.
    int32_t (__cdecl *survivors)(uint32_t flags);
    // During transport type configuration only. A living injured passenger
    // defaults to full healing on entry (BOARD_HEAL may limit it).
    // kind is YR_TECHNO_INFANTRY, UNIT or
    // AIRCRAFT. index=-1 sets the category default (initially off).
    // A specific type overrides its default. Last valid 0/1 per key wins.
    int32_t (__cdecl *boarding_heal)(int32_t kind,int32_t index,uint32_t enable);
    // Configure a harvester type. 1 asks an idle refinery for a native
    // berth before travelling to its waiting cell. 0 restores native
    // queueing. Independent of quick_unload, no cargo is exchanged here.
    int32_t (__cdecl *reserve_dock)(uint32_t enable);
    int32_t (__cdecl *movement)(uint32_t key,int32_t value);
    // During configuration. Global YR_TYPE_BULLET index, last valid write
    // wins until configuration reset. -1 native, 0 normal, 1 vertical,
    // 2 vertical if Voxel or Vertical. Arcing always takes precedence.
    int32_t (__cdecl *initial_facing)(int32_t projectile,int32_t mode);
    // Configure only. Values are copied. Null removes this type's override.
    int32_t (__cdecl *cabin)(const YR_CabinV1*);
    int32_t (__cdecl *jet_tilt)(const YR_JetTiltV1*);
    // Configure only. Null removes this type's override.
    int32_t (__cdecl *crush)(const YR_CrushV1*);
    int32_t (__cdecl *cloak)(const YR_CloakV1*);
    // Optional tail. Native hold order, newest first. Null buffer and zero
    // capacity query count only. A short buffer returns BAD_ARGUMENT with
    // required count, no partial write. Discard all rows on other failures.
    // No garrisons or shared tunnel holds. ALLIED is from the carrier view.
    int32_t (__cdecl *read_seats)(const YR_TechnoRefV1* carrier,
        YR_SeatInfoV1* rows,uint32_t capacity,uint32_t* count);
    // Optional tail, configure only. Invalid rows leave prior settings intact.
    int32_t (__cdecl *parasite)(const YR_ParasiteV1*);
    // Connect only, once per subscribed module. First valid parent wins.
    int32_t (__cdecl *scatter_parent)(uint64_t provider,YR_ScatterParentV1);
    // Connect only. Both callbacks run read-only, without a simulation token.
    int32_t (__cdecl *animation_placement)(uint64_t provider,YR_AnimationPlanV1,YR_AnimationResultV1);
} YR_ActionsV1;
// Synchronous, simulation thread, read-only. No token in object AI.
// Use read_seats here and revalidate during after_logic before settlement.
// RETIRED can nest in a settlement. Only actor.id is valid for retirement.
// Forget any in-flight record even if its type changed. Do not retain
// this pointer or treat a temporary absence from the map as retirement.
enum { YR_CARGO_TICK=1, YR_CARGO_RETIRED=2 };
typedef struct YR_CargoNoticeV1 {
    uint32_t struct_size,reason;
    YR_TechnoRefV1 actor;
    int32_t type,frame,passengers,emp,disabled;
} YR_CargoNoticeV1;
typedef void (__cdecl *YR_CargoWatchV1)(void* user,const YR_CargoNoticeV1*);
typedef struct YR_CarrierActionsV1 {
    YR_ActionsV1 base;
    // During this module's non-null type configure only. Register after_logic
    // at connect first. First provider by key wins per type. One callback
    // per module across types. 1 accepted, 0 refused. Resets each match.
    int32_t (__cdecl *watch_cargo)(YR_CargoWatchV1);
} YR_CarrierActionsV1;
// Simulation connection only, after subscribing your module. One callback
// per provider. No carrier binding required. This replaces only that
// provider's CARGO_RETIRED (not TICK). Release all associations for the ID,
// including cargo. IDs alone are not live references. Synchronous, read-only,
// may nest inside a settlement. No commands, RNG or queries. Never retain
// the host context. Temporary removal is not retirement. Reset on clear.
typedef void (__cdecl *YR_RetiredV1)(void* user,int32_t id);
typedef struct YR_RetirementActionsV1 {
    YR_CarrierActionsV1 base;
    // Returns 1 on success. Removed on failed connection or disconnect.
    int32_t (__cdecl *watch_retirement)(uint64_t provider,YR_RetiredV1 callback);
} YR_RetirementActionsV1;
// Per-transfer, read-only, never an authorization to modify the balance.
// Four native ore slots, current owner, purifier count already included
// in multiplier. Not called for Weeder or an active counter exchange.
// Host initializes both sizes. Borrow both buffers only for the call.
// Accept (1) proposes direct cash per slot, zero for empty slots. Reject
// negative amounts, overflow, stale identities and malformed answers
// before the first debit. A declined price keeps the native settlement.
typedef struct YR_QuickQuoteV1 {
    uint32_t struct_size;
    int32_t credits;
    YR_TechnoRefV1 vehicle,dock;
    float amount[4];
    int32_t price[4];
    double multiplier;
} YR_QuickQuoteV1;
typedef struct YR_QuickCashV1 {
    uint32_t struct_size;
    int32_t cash[4];
} YR_QuickCashV1;
typedef int32_t (__cdecl *YR_QuickQuoteFnV1)(void*,const YR_QuickQuoteV1*,YR_QuickCashV1*);
typedef struct YR_QuickActionsV1 {
    YR_RetirementActionsV1 base;
    // Current unit binding, same lifetime as quick_unload. Replace both
    // callbacks atomically. Both callbacks required, all null to clear.
    // Last successful binding wins. Old quick_unload clears the quote.
    int32_t (__cdecl *quick_quote)(YR_QuickReceiptV1 receipt,YR_QuickQuoteFnV1 quote,void* user);
} YR_QuickActionsV1;

// Optional simulation tail. Bind once per accepted projectile definition.
// During INITIAL/PATH/CREATE only, query the current shot by event ID.
// base >= 0 applies the firer's range effects to that many leptons.
// base == -1 returns the signed launch-time detonation distance instead.
// No borrowed object, callback or configuration survives the dispatch.
enum { YR_SHOT_CUSTOM=1, YR_SHOT_PHYSICAL=2, YR_SHOT_THROUGH=4, YR_SHOT_MODIFIERS=8, YR_SHOT_IGNORE_WATER_FLOOR=16, YR_SHOT_MISSILE=32,
    YR_SHOT_SCATTER=64, YR_SHOT_BOMBARD_FAN=128,
    YR_SHOT_TRACING=256, // retarget around the actual projectile
    YR_SHOT_DROP_LEAD=512, // NoLaunch Bombard uses two consecutive target samples
    YR_SHOT_GROUND_FOOT=1024 }; // negative Parabola / Bombard distance locks a mobile target's launch cell
// INITIAL.original bit. The projectile already has a live identity; CREATE
// is not dispatched twice when a deferred launch receives its random draws.
enum { YR_SHOT_DEFERRED_INITIAL=0x20000 };
// shot_metrics with YR_SHOT_BURST returns the zero-based firing slot
// and this projectile's weapon burst count in the two scalar outputs.
// YR_SHOT_GEOMETRY reads two immutable launch scalars. For SCATTER
// they are the world XY random displacement. For BOMBARD_FAN they are
// the unshifted direction XY. The two flags are mutually exclusive.
// APEX returns the original launch-height interpolation (integer Z)
// and the exact 0..200 shift draw. A legacy host returns 0.
// DISPERSE succeeds only for disperse children. Outputs are the
// inherited mirror side and whether the original firing port is used.
// BURST then describes the configured salvo, even with fewer targets.
enum { YR_SHOT_BURST=-2, YR_SHOT_GEOMETRY=-3, YR_SHOT_APEX=-4, YR_SHOT_DISPERSE=-5 };
typedef struct YR_ProjectileActionsV1 {
    YR_QuickActionsV1 base;
    int32_t (__cdecl *bind_trajectory)(int32_t type,uint32_t flags,int32_t distance);
    int32_t (__cdecl *shot_metrics)(int32_t id,int32_t base,int32_t* distance,int32_t* level_match);
} YR_ProjectileActionsV1;

// Optional DLL-published local input policy. No simulation authority.
// Return exactly 1 to prefer the native Enter action of eligible members
// of a mixed selection. Return 0 to preserve the native path (e.g. while
// distributing orders). The target is a friendly passenger vehicle.
// The callback must be pure. The engine rechecks eligibility on click and
// delegates to the ordinary command path. No selection or object is lent.
#define YR_GROUP_ORDER_SERVICE "yr.input.group_order"
enum { YR_GROUP_HOVER=1,YR_GROUP_CLICK=2 };
typedef struct YR_GroupOrderV1 {
    uint32_t struct_size;
    int32_t (__cdecl *enter)(uint32_t stage,uint32_t count,int32_t unit_type,
        int32_t owned,int32_t airborne);
} YR_GroupOrderV1;
// Optional local display provider for a custom experience curve. No
// simulation authority. The type name and output pointers expire on
// return. cost is the same owner-adjusted cost used by growth. Return
// exactly 1 with 0 <= current <= maximum and maximum > 0 to override.
#define YR_EXPERIENCE_DISPLAY_SERVICE "yr.experience.display"
typedef struct YR_ExperienceDisplayV1 {
    uint32_t struct_size;
    int32_t (__cdecl *points)(const char* type,int32_t cost,double ratio,
        double progress,double cap,int32_t* current,int32_t* maximum);
} YR_ExperienceDisplayV1;
// Optional local-only provider. Only offline normal/skirmish sessions,
// never during recording or playback. Inputs are borrowed for this call.
// key receives unbound key-down events after chat and native bindings.
// Return 0 to pass, TOGGLE to hold/release, or 1..60 to advance that many
// ticks while held. INSPECT requests the hovered or last selected actor.
// TOOL is for a separately configured local viewer; its key must be
// enabled by the provider. The other commands require DebugKeysEnabled.
#define YR_DISGUISE_VIEW_SERVICE "yr.local.disguise"
enum { YR_BLINK_OWNER=1, YR_BLINK_ALLY=2, YR_BLINK_ENEMY=4, YR_BLINK_NEUTRAL=8 };
// DLL-published local presentation only. Borrowed country name. Return
// an audience mask (0..15), or -1 to preserve the native presentation.
typedef struct YR_DisguiseViewV1 {
    uint32_t struct_size;
    int32_t (__cdecl *audience)(const char* country);
} YR_DisguiseViewV1;
#define YR_LOCAL_SESSION_SERVICE "yr.local.session"
// SELECTED variants skip hover and pass the corresponding base command
// to inspect. The same offline and debug permissions apply.
enum { YR_LOCAL_TOGGLE=-1, YR_LOCAL_INSPECT=-2, YR_LOCAL_TOOL=-3,
       YR_LOCAL_INSPECT_SELECTED=-4, YR_LOCAL_TOOL_SELECTED=-5 };
typedef struct YR_LocalObjectV1 {
    uint32_t struct_size;
    YR_TechnoRefV1 actor;
    const char* name;
    int32_t owner,type,health,maximum,ammo,mission,x,y,z,frame,hovered;
} YR_LocalObjectV1;
typedef struct YR_LocalSessionV1 {
    uint32_t struct_size;
    int32_t (__cdecl *key)(uint32_t key,uint32_t modifiers,int32_t held);
    // May receive null when nothing is under the cursor or selected.
    int32_t (__cdecl *inspect)(int32_t request,const YR_LocalObjectV1*);
    // Frame timer ticks, 0..6. -1 retains native pacing. Does not change
    // saved preferences. campaign is 1 for the regular single-player game.
    int32_t (__cdecl *delay)(int32_t frame,int32_t native_delay,int32_t campaign);
} YR_LocalSessionV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
