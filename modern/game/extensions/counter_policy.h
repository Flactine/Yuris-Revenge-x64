// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#include "ini_keys.h"
#include "cargo_display.h"
#include "counter_slots.h"
#define YR_COUNTER_SERVICE "yr.counter.policy"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Offline simulation thread, synchronous, non-reentrant. All arguments and
// borrowed handles expire on return. Slot keys are case sensitive, 1..63
// bytes, scoped to the owner object. No native address crosses this boundary.
enum { YR_CT_HOUSE, YR_CT_UNIT, YR_CT_TARGET, YR_CT_TARGET_HOUSE, YR_CT_SETTLEMENT };
// get/put/cash and notice_at accept PLAYER_BASE + zero-based house index.
// Invalid or unsupported accounts fail a read before any operation commits.
enum { YR_CT_PLAYER_BASE=256 };
enum { YR_CT_TICK, YR_CT_CAN_FIRE, YR_CT_SHOT, YR_CT_KILL, YR_CT_CAPTURE,
       YR_CT_ACTION, YR_CT_HIT, YR_CT_DAMAGE, YR_CT_HEAL, YR_CT_SUPER_CHECK,
       YR_CT_SUPER, YR_CT_PRODUCED, YR_CT_SUPPLY, YR_CT_HARVEST, YR_CT_SPY,
       YR_CT_CHARGE, YR_CT_RECOVER, YR_CT_SEAT, YR_CT_MIND, YR_CT_MONEY, YR_CT_LOSS, YR_CT_REFLECT, YR_CT_PRICE, YR_CT_BUY,
       YR_CT_PANEL, YR_CT_PICK, YR_CT_GATHER, YR_CT_CARGO, YR_CT_RELOAD, YR_CT_QUOTE, YR_CT_BALANCE,
       YR_CT_REBATE }; // id = lethal projectile weapon, amount = prior victim HP
enum { YR_CT_ATTACH=1, YR_CT_DETACH, YR_CT_BUILD, YR_CT_GRANT, YR_CT_ACTIVATE, YR_CT_NOTICE };
// Optional effect kinds. Negative parameter probes support without mutation.
// Mission parameter 1 enters, 0 leaves. Protocol durations use simulation
// frames (zero lasts for the match). Hidden deliveries carry a group ID.
enum { YR_CT_MISSION_ACCESS=7, YR_CT_PERMIT, YR_CT_PROHIBIT, YR_CT_PERMANENT,
       YR_CT_HIDDEN, YR_CT_AVAILABLE, YR_CT_UNUSED, YR_CT_DELIVER_UNIT,
       // CHARGE only. Queue the named weapon at the victim's next update.
       // Uses the event source, never accepts an external pointer or ID.
       YR_CT_EXPIRE_WEAPON };
enum { YR_CT_DENY=1, YR_CT_NO_ROF=2, YR_CT_NO_AMMO=4, YR_CT_HANDLED=8, YR_CT_ACTOR_LOST=16,
       YR_CT_AMMO_EMPTY=32, YR_CT_AMMO_INCOMPLETE=64 };
// Aircraft CAN_FIRE with amount=-1 queries only ammunition. An empty id
// queries the type override. A non-empty id checks one installed weapon.
enum { YR_CT_READ_NONE,
    YR_CT_READ_HEALTH,
    YR_CT_READ_HEALTH_PERCENT,
    YR_CT_READ_AMMO,
    YR_CT_READ_ROF_REMAINING,
    YR_CT_READ_RELOAD_REMAINING,
    YR_CT_READ_IRONCURTAIN_REMAINING,
    YR_CT_READ_CLOAK_REMAINING,
    YR_CT_READ_EMP_REMAINING,
    YR_CT_READ_CHRONO_REMAINING,
    YR_CT_READ_BERSERK_REMAINING,
    YR_CT_READ_EXPERIENCE,
    YR_CT_READ_RANK,
    YR_CT_READ_GATTLING_VALUE,
    YR_CT_READ_GATTLING_STAGE,
    YR_CT_READ_PASSENGERS,
    YR_CT_READ_POSITION_X,
    YR_CT_READ_POSITION_Y,
    YR_CT_READ_POSITION_Z,
    YR_CT_READ_FIREPOWER_MULTIPLIER,
    YR_CT_READ_ARMOR_MULTIPLIER,
    YR_CT_READ_HOUSE_MONEY,
    YR_CT_READ_HOUSE_POWEROUTPUT,
    YR_CT_READ_HOUSE_POWERDRAIN,
    YR_CT_READ_HOUSE_POWERSURPLUS,
    YR_CT_READ_TYPE_STRENGTH,
    YR_CT_READ_TYPE_AMMO,
    YR_CT_READ_TYPE_COST,
    YR_CT_READ_WEAPON_DAMAGE,
    YR_CT_READ_WEAPON_ROF,
    YR_CT_READ_WEAPON_RANGE,
    YR_CT_READ_WEAPON_BURST,
    YR_CT_READ_WEAPON_SPEED,
    YR_CT_READ_COUNTER,
    YR_CT_READ_HEIGHT,
    YR_CT_READ_INAIR,
    YR_CT_READ_DEACTIVATED,
    YR_CT_READ_CLOAK_STATE,
    YR_CT_READ_CLOAK_PROGRESS,
    YR_CT_READ_STORAGE,
    YR_CT_READ_STORAGE_VALUE,
    YR_CT_READ_STORAGE_PERCENT,
    YR_CT_READ_HOUSE_CREDITSSPENT,
    YR_CT_READ_HOUSE_HARVESTEDCREDITS,
    YR_CT_READ_HOUSE_COSTUNITS,
    YR_CT_READ_HOUSE_COSTINFANTRY,
    YR_CT_READ_HOUSE_COSTAIRCRAFT,
    YR_CT_READ_HOUSE_COSTBUILDINGS,
    YR_CT_READ_HOUSE_COSTDEFENSES,
    YR_CT_READ_TYPE_SPEED,
    YR_CT_READ_TYPE_SIGHT,
    YR_CT_READ_TYPE_STORAGE,
    YR_CT_READ_TYPE_PASSENGERS,
    YR_CT_READ_BUILDING_OCCUPANTS,
    YR_CT_READ_SCENARIO_FRAME,
    YR_CT_READ_CAPTURE_COUNT,
    YR_CT_READ_CAPTURE_CAPACITY,
    YR_CT_READ_CAPTURE_OVERLOADREMAINING,
    YR_CT_READ_SUBMARINE_DEPTH,
    YR_CT_READ_SUBMARINE_EXPOSEREMAINING,
    YR_CT_READ_MIND_LOAD, YR_CT_READ_MIND_STRENGTH, YR_CT_READ_MIND_PRESSURE,
    YR_CT_READ_MIND_EXCESS, YR_CT_READ_MIND_CAPACITY, YR_CT_READ_MIND_TOLERANCE,
    YR_CT_READ_COUNTER_CAP, YR_CT_READ_HOUSE_COUNTER, YR_CT_READ_HOUSE_COUNTER_CAP,
};
enum { YR_CT_SELF, YR_CT_AIM, YR_CT_TRANSPORT, YR_CT_PARENT, YR_CT_CONTROLLER };
typedef struct YR_CounterValueV1 {
    double value;
    uint32_t frame;
    int32_t extra;
} YR_CounterValueV1;
// PANEL is a read-only view. Host supplies buffers for visible rows only.
// Strings remain borrowed for the current synchronous UI frame.
typedef struct YR_ChoiceV1 {
    const char *id,*title,*description,*icon;
    int32_t level,levels,points,cash,enabled,confirm;
} YR_ChoiceV1;
typedef struct YR_CounterViewV1 {
    uint32_t struct_size;
    int32_t first,capacity;
    YR_ChoiceV1* rows;
    int32_t count,columns,lines,points,experience,cooldown,button;
    const char* title;
} YR_CounterViewV1;
// Optional view extension. The provider retains only scalar snapshot data.
// A queued open request is consumed only by a matching viewer's draw call.
typedef struct YR_ProtocolViewV1 {
    YR_CounterViewV1 base;
    int32_t draw, open_requested;
} YR_ProtocolViewV1;
/* Optional PANEL output. Bit zero represents rows[0], independent of first.
   UNUSED returns -1 for an owned building, 0 for unknown, 1 if unused. */
typedef struct YR_ProtocolStatusV1 {
    YR_ProtocolViewV1 base;
    uint64_t used;
    int32_t cooldown_total;
} YR_ProtocolStatusV1;
/* Optional visual assets. Borrowed through the current synchronous PANEL call.
   Older providers leave the host's zero-initialized pointers untouched. */
typedef struct YR_ProtocolSkinV1 {
    YR_ProtocolStatusV1 base;
    const char *main_background, *bottom_background, *palette;
} YR_ProtocolSkinV1;
/* Optional vertical tree on PANEL. All buffers use pack(8), fixed-width
   indices into the original offer list, never grid positions. A provider
   writes immutable nodes[count] and edges[edge_count] for synchronous use
   only. Copy before another PANEL call. revision changes on catalog rebuild.
   A zero revision or missing nodes selects the legacy paged view.
   For a matching revision the caller may request <=48 non-contiguous rows:
   indices[capacity] and progress[capacity] are caller owned, valid only for
   this dispatch. The provider must never retain either pointer. */
typedef struct YR_ProtocolEdgeV1 {
    int32_t index,level;
} YR_ProtocolEdgeV1;
typedef struct YR_ProtocolNodeV1 {
    int32_t column,layer; /* both -1: automatic */
    int32_t group,limit; /* zero group: independent */
    int32_t first,count,minimum;
} YR_ProtocolNodeV1;
enum { YR_PROTOCOL_LOCKED=1, YR_PROTOCOL_PENDING=2, YR_PROTOCOL_NO_FACTORY=3 };
typedef struct YR_ProtocolProgressV1 {
    int32_t taken,locked;
} YR_ProtocolProgressV1;
typedef struct YR_ProtocolTreeV1 {
    YR_ProtocolSkinV1 base;
    uint64_t revision;
    const YR_ProtocolNodeV1* nodes;
    const YR_ProtocolEdgeV1* edges;
    int32_t edge_count;
    const int32_t* indices;
    YR_ProtocolProgressV1* progress;
} YR_ProtocolTreeV1;
// QUOTE is read-only. The sink and borrowed strings expire at return.
typedef struct YR_CounterQuoteV1 {
    uint32_t struct_size;
    void* context;
    void (__cdecl *line)(void*,const char* id,const char* label,double cost,double available);
} YR_CounterQuoteV1;
// BALANCE uses an extended, caller-owned quote sink. Before each line the
// provider sets *style. cost is the upper limit (<=0 means unlimited), and
// available is the current balance. Only the line callback may borrow title.
// sidebar 0 is tactical, 1 sidebar left, 2 sidebar centered with x offset.
typedef struct YR_BalanceStyleV1 {
    int32_t x,y,sidebar,bar;
    uint32_t color;
    const wchar_t* title;
} YR_BalanceStyleV1;
typedef struct YR_BalanceViewV1 {
    YR_CounterQuoteV1 base;
    YR_BalanceStyleV1* style;
} YR_BalanceViewV1;
// GATHER and CARGO use bit 1 of source_fields to opt a foot miner into
// its own harvesting policy. Omitted flags keep the vehicle query.
enum { YR_CT_SOURCE_INFANTRY=2 };
typedef struct YR_CounterEventV1 {
    uint32_t struct_size, event, frame;
    int32_t owner, target_owner, burst, aircraft, powered, ai;
    const char *id, *unit, *target;
    double amount, health, target_health;
    void* context;
    // get returns 1 if present, 0 if missing, -1 if the owner is absent.
    int32_t (__cdecl *get)(void*,int32_t,const char*,YR_CounterValueV1*);
    int32_t (__cdecl *put)(void*,int32_t,const char*,const YR_CounterValueV1*);
    // Integer credits. A zero delta reads the current balance. -1 on failure.
    // SETTLEMENT is for signed, due payments on the owner's ledger only.
    // Returns 1 on posting, -1 on overflow. A zero delta reads signed funds.
    int32_t (__cdecl *cash)(void*,int32_t,int32_t);
    double* accepted; // optional output, raw quantity actually converted on unload
    // Optional tail. Effect requests execute synchronously and return 1 on
    // success. All strings are borrowed for this call only. No simulation
    // changes are allowed from eligibility callbacks.
    int32_t (__cdecl *effect)(void*,uint32_t,const char*,int32_t);
    int32_t max_health, target_kind, allied, nested;
    double size, contents;
    void (__cdecl *notice)(void*,const wchar_t*,uint32_t,uint32_t); // RGB, audience mask
    int32_t target_id;
    uint32_t cell;
    int32_t (__cdecl *source_live)(void*,int32_t,uint32_t,int32_t);
    // Appended v1 tail. Simulation draw is unavailable during preflight.
    int32_t (__cdecl *draw)(void*,int32_t lo,int32_t hi);
    int32_t production_cost;
    int32_t incoming, body, turret, weapon, unit_type;
    // RECOVER only. Schedule one reply after return. 1 queued, 0 busy, -1 stale.
    int32_t (__cdecl *reply)(void*,int32_t attacker,int32_t owner,int32_t weapon,int32_t damage,const char* override_id);
    int32_t (__cdecl *attach)(void*,const char*,uint32_t channel,int32_t add);
    // Optional read-only snapshot, 0 for absent/unsupported. No retained references.
    int32_t (__cdecl *sample)(void*,uint32_t object,uint32_t field,const char* id,int32_t slot,double* value);
    const char* country; // optional house type, no parent-country substitution
    YR_CounterViewV1* view;
    // First four native ore amounts. Caller owns all inputs and outputs.
    const double* stored;
    double* capacities;
    int32_t* groups;
    const char* const* ores; // four native names, borrowed for this call
    const YR_CargoStyleV1** styles; // four optional results valid until reset
    double armor; // CHARGE only, warhead multiplier for flat damage
    const YR_CounterQuoteV1* quote;
    // Optional display override. Recipient is HOUSE or TARGET_HOUSE.
    void (__cdecl *notice_at)(void*,const wchar_t*,uint32_t color,uint32_t viewers,
        int32_t recipient,int32_t at_firer,int32_t dx,int32_t dy);
    // Optional. In this mode source_live(context,source,stream,-1) reads
    // the source's latest $Field:<stream> entry {packed_cell,0,radius}.
    uint32_t source_fields;
    /* Optional synchronous callbacks. Inputs borrowed only for this call.
       Eligibility checks never mutate simulation or play local audio. */
    int32_t (__cdecl *award_effect)(void*,const char* effect,int32_t duration,
        uint32_t mode,const char* const* types,uint32_t count);
    int32_t (__cdecl *power_loss)(void*,int32_t amount,int32_t duration);
    void (__cdecl *announce)(void*,const char* voice);
    /* Optional CARGO output in simulation frames. Zero means instant. */
    int32_t* unload_wait;
} YR_CounterEventV1;
enum { YR_AWARD_CHECK, YR_AWARD_EXISTING, YR_AWARD_PRODUCED };
typedef struct YR_CounterPolicyV1 {
    uint32_t struct_size;
    void (__cdecl *begin)(const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_ListEntriesV1);
    void (__cdecl *section)(const YR_SidebarConfigV2*,const char*,YR_EntryExistsV1,YR_ListEntriesV1);
    uint32_t (__cdecl *events)(void); // bit (1u << event)
    uint32_t (__cdecl *apply)(const YR_CounterEventV1*);
    int32_t (__cdecl *instant)(const char*); // optional, replaces generic payload
    const struct YR_CounterSlotsV1* (__cdecl *slots)(void); // optional
} YR_CounterPolicyV1;
// Rules binding only. The host owns the returned data and tracks each source
// separately. An objective expires with its mission; zero duration otherwise
// lasts for the match. A definition is never itself a commit or permission.
enum { YR_PERMISSION_MISSION=1, YR_PERMISSION_ALLOW=2, YR_PERMISSION_BLOCK=3 };
typedef struct YR_BuildPermissionV1 {
    uint32_t struct_size, kind;
    int32_t duration;
    char target[128];
} YR_BuildPermissionV1;
enum { YR_DELIVER_POWER=1, YR_DELIVER_BUILDING=2, YR_DELIVER_LIMBO=3, YR_DELIVER_UNIT=4 };
typedef struct YR_DeliveryRuleV1 {
    uint32_t struct_size, kind;
    int32_t amount, permanent, activate, limbo_id;
    char target[128];
} YR_DeliveryRuleV1;
typedef struct YR_CounterPermissionV1 {
    YR_CounterPolicyV1 base;
    int32_t (__cdecl *build_permission)(const YR_SidebarConfigV2*,YR_EntryExistsV1,
        const char* section,int32_t mission,YR_BuildPermissionV1*);
} YR_CounterPermissionV1;
typedef struct YR_CounterDeliveryV1 {
    YR_CounterPermissionV1 base;
    int32_t (__cdecl *delivery_rule)(const YR_SidebarConfigV2*,YR_EntryExistsV1,
        const char* section,YR_DeliveryRuleV1*);
} YR_CounterDeliveryV1;
// Global-rule binding only. The host copies the result, resolves the native
// ore index, and owns the per-station inventory and active trip.
typedef struct YR_OreSupplyV1 {
    uint32_t struct_size;
    int32_t amount, frames, stock, public_access, play_anim;
    char ore[64];
} YR_OreSupplyV1;
typedef struct YR_CounterMiningV1 {
    YR_CounterDeliveryV1 base;
    int32_t (__cdecl *supply_rule)(const YR_SidebarConfigV2*,YR_EntryExistsV1,
        const char* section,YR_OreSupplyV1*);
} YR_CounterMiningV1;
// Optional read-only HUD tail. Pointers are borrowed for a synchronous
// callback only. The host resolves SHP assets and checks frame bounds.
enum { YR_BAR_FILL=0, YR_BAR_GROUPS=1, YR_BAR_FRAMES=2 };
typedef struct YR_CounterBarV1 {
    const char *image, *box;
    int32_t x,y,box_x,box_y,box_frame,mode,frame,spacing;
    int32_t count,rounds,round_frame;
} YR_CounterBarV1;
typedef void (__cdecl *YR_CounterPaintV1)(void*,const YR_CounterBarV1*);
enum { YR_CT_SOURCE_QUOTED_REBATE=4 };
typedef struct YR_CounterReadV1 {
    YR_CounterMiningV1 base;
    void (__cdecl *bars)(const YR_CounterEventV1*,int32_t infantry,void*,YR_CounterPaintV1);
    // Snapshot before damage. On a confirmed kill, REBATE receives this
    // amount with YR_CT_SOURCE_QUOTED_REBATE and must not sample again.
    double (__cdecl *rebate)(const YR_CounterEventV1*);
} YR_CounterReadV1;
// Optional name resolution across object boundaries. The host tracks
// (object, counter) on a bounded stack for this synchronous read only.
// 1 = resolved, 0 = unknown key, -1 = invalid or recursive binding.
typedef struct YR_CounterResolveV1 {
    YR_CounterReadV1 base;
    int32_t (__cdecl *resolve)(const YR_CounterEventV1*,const char* name,int32_t house,
        double* value,double* capacity);
} YR_CounterResolveV1;
// Mode PIPS guarantees the extended payload; older hosts skip this mode.
enum { YR_BAR_PIPS=3 };
typedef struct YR_CounterPipsV1 {
    YR_CounterBarV1 base;
    int32_t total,empty_frame;
} YR_CounterPipsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
