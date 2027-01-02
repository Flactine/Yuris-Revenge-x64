// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b.h"
#include "selection_art.h"
#include "yrpp_b_commands.h"
#include "yrpp_a_guard.h"
#include <cmath>
#include <cstring>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace GameExtensions::Battle {
namespace {
constexpr unsigned Capacity=16;
unsigned criticalListener=Capacity;
uint64_t criticalListenerHandle{};
struct Listener {
    uint64_t key,handle;
    YR_BCallbackV1 function;
    void* context;
    int32_t priority;
    uint32_t keyCode,modifiers;
    bool markerDetails,directPulse,layeredArt;
};
struct Channel {
    Listener listeners[Capacity];
    unsigned count;
};
// Opaque connection handles: 48-bit monotonic serial and 16-bit channel.
// Marker/pulse request flags never enter the channel index.
constexpr unsigned StageBits=16;
static_assert(YR_B_LIMIT<=(1u<<StageBits));
Channel channels[YR_B_LIMIT]{};
struct HeldKey { uint64_t provider; uint32_t key,modifiers; };
HeldKey held{};
bool cancelHeld=false;
constexpr bool Local(unsigned stage) noexcept {
    if (stage==YR_B_LOCAL_LOSS || stage==YR_B_LOCAL_CUE) return true;
    if (stage==YR_B_FIELD_LIGHT || stage==YR_B_TOOLTIP || stage==YR_B_ART_LOCAL || stage==YR_B_MOUNT_DRAW || stage==YR_B_CAMEO || stage==YR_B_UNDERLAY || stage==YR_B_WIDGET_PICK || stage==YR_B_OVERLOAD_SOUND || stage==YR_B_AIR_DRAW) return true;
    return stage==YR_B_BAR_LOCAL || stage==YR_B_VISIBLE_ART || stage==YR_B_PROJECTILE_PALETTE || stage==YR_B_GRIND_AUDIO || stage==YR_B_CLICK || stage==YR_B_MARKER || stage==YR_B_UI_OPTION || stage==YR_B_VISUAL_ENDPOINT || stage==YR_B_EXTRA_SHADOW || stage==YR_B_LIGHT_STYLE || stage==YR_B_RING || stage==YR_B_BOMB_MARKER || stage==YR_B_ORE_COLOR || stage==YR_B_NOTICE || stage==YR_B_FLASH || stage==YR_B_KEY_RELEASE || stage==YR_B_BEACON_KEY || stage==YR_B_BEACON_SLOT || stage==YR_B_SIDEBAR_WHEEL ||
        stage==YR_B_TURRET_FRAME || stage==YR_B_TURRET_IMAGE || stage==YR_B_BADGE_POSITION || stage==YR_B_DEFAULT_VISUAL ||
        stage==YR_B_BOLT_STYLE || stage==YR_B_COLORIZE || stage==YR_B_BADGE || stage==YR_B_UNIT_ART || stage==YR_B_RADAR_ORIGIN || stage==YR_B_KEY_RESULT || stage==YR_B_MOTION || stage==YR_B_EXTEND_FRAME || stage==YR_B_ANIM_DRAW || stage==YR_B_SIGHT_SHARE || stage==YR_B_REMEMBER_RADAR || stage==YR_B_TINT || stage==YR_B_ALPHA || stage==YR_B_LOAD_SETTINGS || stage==YR_B_ALERT_PREVIEW || stage==YR_B_ALERT || stage==YR_B_PART_SHADOW || stage==YR_B_POINTER || stage==YR_B_READY_VOICE || stage==YR_B_SHADOW_LAYERS || stage==YR_B_DISK_RADIUS || stage==YR_B_TRACK_BEAM || stage==YR_B_BOLT_PLOTS || stage==YR_B_VOICE || stage==YR_B_MINIMAP || stage==YR_B_BREAK_SOUND ||
        (stage>=YR_B_DRAW && stage<=YR_B_WEATHER) || (stage>=YR_B_VOXEL && stage<=YR_B_LASER_COLOR);
}
uint64_t serial,firstProvider,connectionStart;
// Parallel to RULE_LAYER only. Do not enlarge every event listener.
struct LayerValues { uint32_t mask; int32_t values[4]; };
LayerValues layerValues[Capacity]{};
// Only TRIGGER_PLAN uses these derived rule declarations. Per-provider
// vectors permit O(1) aggregate queries without scanning listeners on damage.
std::vector<uint8_t> criticalRules[Capacity];
struct CriticalCount {uint16_t detonate{},receive{},firepower{};};
std::vector<CriticalCount> criticalCounts;
unsigned criticalDetonateRules{},criticalReceiveRules{},criticalFirepowerRules{};
void ClearCriticalRules(unsigned slot) {
    const auto& rules=criticalRules[slot];
    // Configuration/disconnect only. Every nonzero prior declaration must
    // be withdrawn once; no per-frame or damage-time maintenance walk.
    for (size_t i=0;i<rules.size();++i) {
        if (rules[i]&1) {--criticalCounts[i].detonate;--criticalDetonateRules;}
        if (rules[i]&2) {--criticalCounts[i].receive;--criticalReceiveRules;}
        if (rules[i]&4) {--criticalCounts[i].firepower;--criticalFirepowerRules;}
    }
    criticalRules[slot].clear();
}
bool mixedProviders;
bool connecting,simulation,viewInput;
unsigned busy; // stage during dispatch, zero outside a callback
uint64_t localProvider;
void (*cleanup)();
void (*musicCleanup)();
void (*assetCleanup)();
// Native BombClass does not call Create_ID. Only observed live attachments
// need a local lease. Pointer is never exported, queried by order or saved.
std::unordered_map<const void*,int32_t> bombs;
int32_t nextBomb;
static_assert(offsetof(YR_BMarkerV1,measure)==24 && offsetof(YR_BMarkerV1,portrait)==32);
static_assert(sizeof(YR_BEventsV1)==48 && offsetof(YR_BOperationsV1,actor)==48);
static_assert(offsetof(YR_BEventV1,data)==112 && sizeof(YR_BEventV1)==192 && sizeof(YR_BReplyV1)==96);

uint64_t AddListener(uint32_t stage,int32_t priority,uint64_t key,YR_BCallbackV1 fn,void* ctx,uint32_t code,uint32_t modifiers) noexcept {
    const bool layered=stage==YR_B_VISIBLE_ART_LAYERED;
    if (layered) stage=YR_B_VISIBLE_ART;
    const bool details=stage==YR_B_MARKER_WITH_DETAILS;
    const bool direct=stage==YR_B_CELL_PULSE_DIRECT;
    if (details) stage=YR_B_MARKER;
    else if (direct) stage=YR_B_CELL_PULSE;
    if (!connecting || busy || !stage || stage>=YR_B_LIMIT || !fn || !key || serial==(UINT64_MAX>>StageBits)) return 0;
    auto& list=channels[stage];
    if (list.count==Capacity) return 0;
    unsigned pos=0;
    // Connect only. One bounded pass checks uniqueness and finds the total
    // order. Maintaining two maps would charge every channel for sparse use.
    for (unsigned i=0;i<list.count;++i) {
        const auto& item=list.listeners[i];
        if (item.key==key && (!code || !item.keyCode || (code==item.keyCode && modifiers==item.modifiers))) return 0;
        pos+=item.priority<priority || (item.priority==priority && item.key<key);
    }
    for (unsigned i=list.count;i>pos;--i) {
        list.listeners[i]=list.listeners[i-1];
        if (stage==YR_B_RULE_LAYER) layerValues[i]=layerValues[i-1];
        if (stage==YR_B_TRIGGER_PLAN) criticalRules[i]=std::move(criticalRules[i-1]);
    }
    if (stage==YR_B_RULE_LAYER) layerValues[pos]={};
    if (stage==YR_B_TRIGGER_PLAN) criticalRules[pos].clear();
    const uint64_t handle=(++serial<<StageBits)|stage;
    list.listeners[pos]={key,handle,fn,ctx,priority,code,modifiers,details,direct,layered};
    ++list.count;
    if (!Local(stage)) {
        if (!firstProvider) firstProvider=key;
        else if (key!=firstProvider) mixedProviders=true;
    }
    return handle;
}
uint64_t __cdecl Subscribe(uint32_t stage,int32_t priority,uint64_t key,YR_BCallbackV1 fn,void* ctx) noexcept {
    return AddListener(stage,priority,key,fn,ctx,0,0);
}
int32_t __cdecl Unsubscribe(uint64_t handle) noexcept {
    unsigned stage=unsigned(handle&UINT16_MAX);
    if (busy || simulation || !stage || stage>=YR_B_LIMIT) return 0;
    auto& list=channels[stage];
    // Disconnect only. Erase and compact this channel, releasing both borrows.
    for (unsigned i=0;i<list.count;++i) if (list.listeners[i].handle==handle) {
        if (stage==YR_B_TRIGGER_PLAN) ClearCriticalRules(i);
        for (++i;i<list.count;++i) {
            list.listeners[i-1]=list.listeners[i];
            if (stage==YR_B_RULE_LAYER) layerValues[i-1]=layerValues[i];
            if (stage==YR_B_TRIGGER_PLAN) criticalRules[i-1]=std::move(criticalRules[i]);
        }
        if (stage==YR_B_RULE_LAYER) layerValues[list.count-1]={};
        if (stage==YR_B_TRIGGER_PLAN) criticalRules[list.count-1].clear();
        list.listeners[--list.count]={};
        return 1;
    }
    return 0;
}
int32_t __cdecl Decode(int32_t format,int32_t packed,int32_t w,int32_t h,YR_BPointV1* out) noexcept {
    if (!out || format<0 || packed<0 || w<=0 || h<=0) return 0;
    const int radix=format<4 ? 128 : 1000;
    const int x=packed%radix,y=packed/radix;
    if (x>=w || y>=h || y>INT16_MAX) return 0;
    *out={x,y,0};
    return 1;
}
int32_t __cdecl Seat(int32_t encoded,int32_t* out) noexcept {
    if (!out || encoded<0x117b || encoded>0x1182) return 0;
    *out=encoded-0x117b;
    return 1;
}
int32_t __cdecl Waypoint(const char* name,uint32_t length,int32_t* out) noexcept {
    if (!out || !name || !length || length>7) return 0;
    uint64_t n=0;
    // Read each input character once on INI import. Bijective base 26, A=0.
    for (unsigned i=0;i<length;++i) {
        unsigned c=static_cast<unsigned char>(name[i])|32u;
        if (c<'a' || c>'z') return 0;
        n=n*26+c-'a'+1;
    }
    if (n-1>INT32_MAX) return 0;
    *out=int32_t(n-1);
    return 1;
}
bool ValidTip(const uint16_t* text,uint32_t n) noexcept {
    if (!text || !n || n>512) return false;
    // One bounded pass per submitted line. Every unit must be checked
    // before exposing a borrowed buffer; no allocation or second copy.
    for (uint32_t i=0;i<n;++i) {
        const auto c=text[i];
        if (!c) return false;
        if (c<0xd800 || c>0xdfff) continue;
        if (c>0xdbff || ++i==n || text[i]<0xdc00 || text[i]>0xdfff) return false;
    }
    return true;
}
bool ValidVelocity(double value) noexcept {
    return std::isfinite(value) && value>=-32767 && value<=32767;
}
template<bool exclusive>
YR_BReplyV1 Dispatch(const YR_BEventV1& input,int32_t low,int32_t high,double (*sample)()=nullptr,YR_BMapChangeV1* change=nullptr,BlastDraws* blast=nullptr,uint64_t* cueProvider=nullptr,int (*ranged)(int,int)=nullptr) noexcept {
    // A harvest event's original is a level cap, never a reply opcode.
    YR_BReplyV1 result{sizeof(result),input.stage==YR_B_HARVEST_QUOTE ? 0 : input.original};
    if (input.struct_size<sizeof(input) || !Enabled(input.stage) || low>high) return result;
    // Notifications must reach every subscriber even if an earlier provider
    // returns STOP. In particular no provider may suppress teardown receipts.
    bool observe=(input.stage==YR_B_ECONOMY && input.kind==YR_B_ECON_JAM_STEP && input.instance==-1) ||
        (input.stage==YR_B_WEAPON_TIME && (input.kind==YR_B_CHARGED || input.kind==YR_B_SEQUENCE_SHOT)) ||
        (input.stage==YR_B_MARKER && input.kind!=YR_B_MARKER_BEFORE);
    switch (input.stage) {
    case YR_B_SCHEDULE:
        observe=input.kind!=YR_B_SCHED_PRIORITY && input.kind!=YR_B_SCHED_UPDATE;
        break;
    case YR_B_AIR_RUN_RESULT:
    case YR_B_FOLLOW_RESULT:
    case YR_B_LOCAL_LOSS:
    case YR_B_DISPLACE_RESULT:
    case YR_B_SHIELD_COMMITTED:
    case YR_B_DESCENT:
    case YR_B_LAYER_MOVED:
    case YR_B_LAYER_PUBLISHED:
    case YR_B_VISIBLE_ART:
    case YR_B_LAYER_INDEX:
    case YR_B_TARGET_REPEAT:
    case YR_B_PATH_RESULT:
    case YR_B_TARGET_WRITE:
    case YR_B_HIT_POSTED: case YR_B_TARGET_TIMING: case YR_B_UNDERLAY: case YR_B_SETTLED:
    case YR_B_LAYER_COMMIT: case YR_B_LAYER_RESULT: case YR_B_INVOKER: case YR_B_OFFER_RESULT: case YR_B_PULSE_RESULT: case YR_B_SW_PLAN_RESULT: case YR_B_SUCCESSOR_RESULT: case YR_B_LINE_CHANGE: case YR_B_KILL: case YR_B_CONTROL_CHANGE: case YR_B_TRIGGER_RESULT: case YR_B_RECEIPT: case YR_B_CREATE: case YR_B_LOST: case YR_B_DETONATE: case YR_B_RETIRE:
    case YR_B_DAMAGED: case YR_B_HIT: case YR_B_SPAWN: case YR_B_UPDATE:
    case YR_B_DESTROY: case YR_B_LAUNCH: case YR_B_DELIVERED: case YR_B_BUDGET:
    case YR_B_SUPPORT: case YR_B_ORDER_RESULT: case YR_B_JOIN: case YR_B_LEAVE:
    case YR_B_KEY_RELEASE: case YR_B_KEY_RESULT: case YR_B_TRAIL_RESULT: case YR_B_MOTION_RESULT: case YR_B_MOTION: case YR_B_RENDER: case YR_B_LINK: case YR_B_UNLINK: case YR_B_QUEUE_RESULT: case YR_B_LAUNCH_RESULT:
    case YR_B_EFFECT: case YR_B_SCENARIO: case YR_B_REDRAW: case YR_B_WEATHER:
        observe=true;
        break;
    }
    busy=input.stage;
    viewInput=input.stage==YR_B_VIEW;
    ReadOnlyScope guard;
    const auto& list=channels[input.stage];
    // Each listener must see its predecessor's accepted value. Never visit
    // other stages, allocate a snapshot or scan world objects here.
    for (unsigned i=0;i<list.count;++i) {
        const auto& listener=list.listeners[i];
        if (input.stage==YR_B_VISIBLE_ART && (input.kind&YR_B_SELECTION_BEFORE) && !listener.layeredArt) continue;
        if (input.stage==YR_B_TRIGGER_PLAN && criticalRules[i].empty()) {
            const auto flags=input.data.trigger_plan.flags;
            // A pure shield/AE detonation can request shared draws even if
            // this scenario has no critical rules in its warhead catalog.
            if (input.kind==YR_B_HIT_ORDERS ||
                ((flags&(YR_B_CRIT_BEGIN|YR_B_CRIT_ONLY|YR_B_CRIT_RECEIVE)) && !(flags&YR_B_BLAST_EFFECTS))) continue;
        }
        if (input.stage==YR_B_KEY_RELEASE && listener.key!=held.provider) continue;
        if (listener.keyCode && (listener.keyCode!=input.data.input.key ||
            listener.modifiers!=input.data.input.modifiers)) continue;
        auto event=input;
        if (input.stage==YR_B_EXTRA_THREAT && result.value==1) event.data.search.native_score=result.vx;
        if (ranged) event.original|=YR_B_HAS_RANGED;
        if (input.stage==YR_B_RULE_LAYER) {
            const auto slot=uint32_t(input.kind)-1;
            if (slot>=4 || !(layerValues[i].mask&(1u<<slot))) continue;
            event.data.unit_rule.b=layerValues[i].values[slot];
        }
        if (input.stage==YR_B_UNDERLAY || (input.stage==YR_B_MARKER && (!listener.markerDetails ||
            !(input.data.marker.flags&YR_B_MARKER_DETAILS)))) {
            event.data.marker.flags&=~uint32_t(YR_B_MARKER_DETAILS|YR_B_MARKER_SPRITES);
            event.data.marker.sprites=nullptr;
            event.data.marker.brackets=nullptr;
            event.data.marker.measure=nullptr;
            event.data.marker.portrait=nullptr;
        }
        event.current=result.value;
        YR_BReplyV1 reply{sizeof(reply),result.value};
        if ((input.stage==YR_B_STEP || input.stage==YR_B_PATROL) && event.data.step.next)
            event.data.step.next(event.data.step.context,nullptr);
        if (input.stage==YR_B_CELL_PULSE) {
            // Keep legacy listeners on ANIM_TICK in the same ordered channel.
            if (listener.directPulse && input.kind==YR_B_ANIM_TICK) event.kind=YR_B_ANIM_DIRECT;
            if (event.data.pulse.next) event.data.pulse.next(event.data.pulse.context,nullptr);
        }
        int32_t rc;
        if (input.stage==YR_B_TRIGGER_PLAN) {criticalListener=i;criticalListenerHandle=listener.handle;}
        if (viewInput || input.stage==YR_B_VISIBLE_ART || input.stage==YR_B_RENDER || input.stage==YR_B_MARKER ||
            input.stage==YR_B_UNDERLAY) localProvider=listener.key;
        try { rc=listener.function(listener.context,&event,&reply); }
        catch (...) { continue; }
        if (observe || (rc!=YR_B_SET && rc!=YR_B_STOP) || reply.struct_size<sizeof(reply)) continue;
        if constexpr (exclusive) {
            if (input.stage==YR_B_HARVEST_QUOTE) {
                if (reply.value!=2 && (reply.value!=1 || reply.dx<1 ||
                    reply.dx>input.original || reply.dy==INT32_MIN)) continue;
                result=reply;
                break;
            }
            if (input.stage==YR_B_LOCAL_CUE) {
                const auto* n=reply.notice;
                if (reply.value!=2 && (reply.value!=1 || !n || n->struct_size<sizeof(*n) ||
                    n->duration<0 || n->theme[31] || n->eva[39] || n->text[127] ||
                    (!n->theme[0] && !n->eva[0] && !n->text[0]))) continue;
                if (cueProvider) *cueProvider=listener.key;
                result=reply;
                break;
            }
            if (input.stage==YR_B_DISPLACE) {
                if ((reply.value==YR_B_SHIFT_STEP || reply.value==YR_B_SHIFT_ARC) &&
                    reply.displace && reply.displace->struct_size>=sizeof(*reply.displace)) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_FIELD_LIGHT) {
                const auto* p=reply.field_light;
                auto valid=[](int v) { return v>=-2000 && v<=2000; };
                if (reply.value!=1 || !p || p->struct_size<sizeof(*p) ||
                    !valid(p->ambient) || !valid(p->red) || !valid(p->green) || !valid(p->blue)) continue;
                result=reply;
                break;
            }
            if (input.stage==YR_B_AIR_RUN) {
                const bool spy=input.kind==YR_B_RUN_SPY_ENTER || input.kind==YR_B_RUN_SPY_EXIT;
                if (reply.value==2 && spy) { result=reply; break; }
                if (reply.value!=1 || reply.dx<1 || reply.dy<reply.dx || reply.dy>INT_MAX/2 ||
                    reply.air_delay< -1 || reply.air_delay>INT_MAX/2 || (reply.count&~7u) ||
                    (spy && reply.count) || (input.kind==YR_B_RUN_FIRST && reply.dx!=1)) continue;
                result=reply;
                break;
            }
            if (input.stage==YR_B_EXTRA_THREAT) {
                if (reply.value==1 && std::isfinite(reply.vx) && reply.vx>=INT_MIN && reply.vx<=INT_MAX)
                    result=reply;
                continue;
            }
            if (input.stage==YR_B_SEARCH && input.kind==YR_B_SEARCH_BONUS_REAL) {
                if (reply.value==1 && std::isfinite(reply.vx) && reply.vx>=INT_MIN && reply.vx<=INT_MAX) {
                    result=reply;break;
                }
                continue;
            }
            if (input.stage==YR_B_EXTRA_WARHEADS) {
                if (reply.value==1 && reply.extra_warheads) { result=reply;break; }
                continue;
            }
            if (input.stage==YR_B_FOLLOW_ROUTE) {
                if ((reply.value==1 && reply.target.registration) || reply.value==2) { result=reply; break; }
                continue;
            }
            if (input.stage==YR_B_FALL_TARGETS) {
                if (reply.value==1 && reply.selection && reply.count &&
                    reply.count<=unsigned(input.data.descent.limit)) { result=reply; break; }
                continue;
            }
            if (input.stage==YR_B_SHIELD_PLAN) {
                const auto& plan=input.data.shield_plan;
                if (!plan.before || reply.value!=1 || reply.dx<0 || reply.dx>plan.before->maximum ||
                    reply.dy<0 || (reply.dy && reply.dy<input.tick) || reply.count>INT32_MAX ||
                    (reply.dx==plan.before->maximum && reply.dy && plan.before->heal>=0) ||
                    (input.kind==YR_B_SHIELD_RECOVER && reply.count)) continue;
                result=reply;
                break;
            }
            if (input.stage==YR_B_SHIELD_PROFILE) {
                if (reply.value==YR_B_SHIELD_REMOVE ||
                    ((reply.value==YR_B_SHIELD_BIND || reply.value==YR_B_SHIELD_REBIND) &&
                     reply.shield_name && reply.shield_name[0] && strnlen(reply.shield_name,128)<128)) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_AIR_SPAWN) {
                if (reply.value>0 && reply.value<=7 &&
                    (!(reply.value&YR_B_SPAWN_DISTANCE) || (reply.dx>=-262144 && reply.dx<=262144)) &&
                    (!(reply.value&YR_B_SPAWN_HEIGHT) || (reply.dy>0 && reply.dy<=32767))) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_AIR_EDGE) {
                if ((reply.value==YR_B_EDGE_FIXED && unsigned(reply.dx)<4) ||
                    reply.value==YR_B_EDGE_RANDOM ||
                    (reply.value==YR_B_EDGE_CLOSEST && unsigned(reply.dx)<=32767)) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_DEATH_LOADOUT) {
                if (reply.value==1 && reply.dx>=0) { result=reply; break; }
                continue;
            }
            if (input.stage==YR_B_JET_PROFILE) {
                if (reply.value!=1 || !reply.jet || reply.jet->struct_size<sizeof(*reply.jet)) continue;
                const auto& p=*reply.jet;
                if (unsigned(p.turn)>255 || unsigned(p.speed)>32767 || unsigned(p.height)>32767 ||
                    unsigned(p.deviation)>32767 || unsigned(p.no_wobbles)>1 ||
                    !(p.climb>0. && p.climb<=32767.) || !(p.crash>0. && p.crash<=32767.) ||
                    !(p.accel>0. && p.accel<=32767.) || !(p.wobbles>=0. && p.wobbles<=32767.) ||
                    float(p.climb)<=0.f || float(p.crash)<=0.f || float(p.accel)<=0.f) continue;
                result=reply;
                break;
            }
            if (input.stage==YR_B_FLIGHT_RULES) {
                if (reply.value==1 && reply.flight_rules && reply.flight_rules->struct_size>=sizeof(YR_BFlightRulesV1)) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_SW_PICK) {
                if (reply.value==-1 || reply.value==1) { result=reply; break; }
                continue;
            }
            if (input.stage==YR_B_INTERCEPT_AREA) {
                if ((reply.value==1 || reply.value==2) && (!reply.count || reply.projectiles)) {
                    result=reply;
                    break;
                }
                continue;
            }
            if (input.stage==YR_B_INTERCEPT) {
                if (reply.value==YR_B_INTERCEPT_CLAIM ||
                    ((reply.value==YR_B_INTERCEPT_REARM || reply.value==YR_B_INTERCEPT_REPLACE) &&
                     reply.dx>=0 && reply.dy!=INT32_MIN)) { result=reply; break; }
                continue;
            }
            if (input.stage==YR_B_MAP_IMPACT) {
                if (!change) continue;
                const bool request=rc==YR_B_STOP && reply.value==YR_B_REQUEST_ROLLS && !reply.map_change;
                if (request) {
                    if (!sample) break;
                    event.current=YR_B_ROLLS_READY;
                    event.data.map_impact.roll=sample();
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if ((rc!=YR_B_SET && rc!=YR_B_STOP) || reply.struct_size<sizeof(reply)) break;
                }
                const auto* p=reply.map_change;
                auto valid=[](int v) { return v>=-1 && v<=400; };
                if (reply.value!=1 || !p || p->struct_size<sizeof(*p) || p->ore< -1 ||
                    p->crate< -1 || p->crate>=input.data.map_impact.crate_count ||
                    !valid(p->ambient) || !valid(p->red) || !valid(p->green) || !valid(p->blue)) {
                    if (request) break;
                    continue;
                }
                *change=*p;
                result.value=1;
                break;
            } else if (input.stage==YR_B_WIDGET_PICK) {
                if (reply.value!=1 || !reply.target.registration) continue;
                reply.count=1;
            } else if (input.stage==YR_B_CLICK) {
                if (reply.value==1 ? !reply.target.registration : reply.value!=2) continue;
                reply.count=1;
            } else if (input.stage==YR_B_NOTICE) {
                const auto* n=reply.notice;
                if (input.kind==YR_B_FRAME_NOTICE || reply.value!=1 || !n || n->struct_size<sizeof(*n) ||
                    n->duration<0 || n->theme[31] || n->eva[39] || n->text[127] ||
                    (!n->theme[0] && !n->eva[0] && !n->text[0])) continue;
            } else if (input.stage==YR_B_SPARKLES) {
                const int mode=reply.value & ~YR_B_CENTER;
                if (!reply.value || (mode && mode!=YR_B_OCCUPIED && mode!=YR_B_SLOTS && mode!=YR_B_OFFSETS)) continue;
                if (mode==YR_B_OFFSETS ? !reply.offsets || !reply.count || reply.count>256 : reply.count!=0) continue;
            } else if (input.stage==YR_B_MOTION_PLAN || input.stage==YR_B_TRAIL_PLAN) {
                const bool removed=input.stage==YR_B_TRAIL_PLAN ? input.data.trail.removed : input.data.motion.removed;
                if (removed || reply.value!=1 || !reply.emissions ||
                    !reply.count || reply.count>32) continue;
            } else if (input.stage==YR_B_LAYER_INPUT) {
                if (reply.value!=1 || !reply.edits || reply.edits->struct_size<sizeof(*reply.edits)) continue;
            } else if (input.stage==YR_B_LAYER_CHANGE) {
                if (reply.value!=1 || reply.dx<0 || reply.dy< -1 ||
                    (!reply.next_layer && (!reply.dx || reply.dy)) ||
                    (reply.next_layer && (input.kind==YR_B_ACTIVATE_LAYER || input.kind==YR_B_DEATH_LAYER ||
                        !*reply.next_layer || strnlen(reply.next_layer,64)==64))) continue;
            } else if (input.stage==YR_B_ANIM_HIT) {
                if (unsigned(reply.value)>15 || (reply.owner.generation &&
                    (reply.owner.slot<0 || reply.owner.id<=0))) continue;
            } else if (input.stage==YR_B_ANIM_DRAW) {
                if ((reply.value!=1 && reply.value!=2) || unsigned(reply.dx)>32767 ||
                    unsigned(reply.dy)>1 || reply.count>4 ||
                    (reply.owner.generation && (reply.owner.slot<0 || reply.owner.id<=0 ||
                        (reply.vz!=0. && reply.vz!=1.)))) continue;
            } else if (input.stage==YR_B_WORLD_HIT) {
                if ((reply.value!=YR_B_WORLD_AREA && reply.value!=YR_B_WORLD_FULL) ||
                    input.data.world_hit.limit<0 || reply.count>unsigned(input.data.world_hit.limit) ||
                    (reply.count && !reply.selection)) continue;
            } else if (input.stage==YR_B_VOLLEY) {
                if (reply.value!=1 || reply.count>YR_B_MAX_VOLLEY || (reply.count && !reply.actions)) continue;
            } else if (input.stage==YR_B_DISPERSION) {
                if ((reply.value!=1 && reply.value!=2) || reply.dx<0 || reply.dy<reply.dx ||
                    reply.dy>65535 || reply.count>101) continue;
            } else if (input.stage==YR_B_PATROL) {
                if (reply.value!=2 && (reply.value!=1 || reply.dx<0 || reply.dy<0 ||
                    reply.dx>INT16_MAX || reply.dy>INT16_MAX)) continue;
            } else if (input.stage==YR_B_AREA_VIEW) {
                if (reply.value!=1 || reply.dx< -1 || reply.dx>10 || reply.dy< -1 || reply.dy>40) continue;
            } else if (input.stage==YR_B_TERMINAL) {
                if (reply.value!=2 && (reply.value!=1 || reply.impact_damage==INT32_MIN ||
                    reply.dx<0 || reply.dy<0 || int32_t(reply.count)< -32767 || int32_t(reply.count)>32767)) continue;
            } else if (input.stage==YR_B_SITE || input.stage==YR_B_LAND_SITE) {
                if (reply.value!=1 || reply.dx<0 || reply.dy<0) continue;
            } else if (input.stage==YR_B_OFFER) {
                if (reply.dx<0 || (reply.value!=YR_TECHNO_UNIT && reply.value!=YR_TECHNO_INFANTRY &&
                    reply.value!=YR_TECHNO_AIRCRAFT)) continue;
            } else if (input.stage==YR_B_PATH || input.stage==YR_B_INITIAL) {
                const bool mixed=reply.value==YR_B_REQUEST_RANGES;
                const bool requested=rc==YR_B_STOP && (mixed || reply.value==YR_B_REQUEST_ROLLS);
                if (requested) {
                    if (!sample || !reply.count || reply.count>8) break;
                    double draws[8];
                    if (mixed) {
                        if (!ranged || !reply.ranges) break;
                        // Preflight this request only. A bad late bound must
                        // not consume the earlier rows of the scenario RNG.
                        bool valid=true;
                        for (unsigned j=0;j<reply.count;++j) {
                            const auto& row=reply.ranges[j];
                            if (row.kind==0 ? row.low>row.high || int64_t(row.high)-row.low>INT32_MAX :
                                row.kind!=1 || row.low || row.high) { valid=false; break; }
                        }
                        if (!valid) break;
                        for (unsigned j=0;j<reply.count;++j) {
                            const auto& row=reply.ranges[j];
                            draws[j]=row.kind ? sample() : row.low==row.high ? row.low : ranged(row.low,row.high);
                        }
                    } else {
                        if (reply.selection) break;
                        for (unsigned j=0;j<reply.count;++j) draws[j]=sample();
                    }
                    event.current=YR_B_ROLLS_READY;
                    event.data.rolls={{},reply.count,draws};
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if (rc!=YR_B_STOP || reply.struct_size<sizeof(reply)) break;
                }
                const bool validKind=reply.value==YR_B_MANAGED || (input.stage==YR_B_PATH ?
                    (reply.value==YR_B_SEGMENT || reply.value==YR_B_END_SEGMENT ||
                     (reply.value==YR_B_MANAGED_ORIGIN && reply.vx==0. && reply.vy==0. && reply.vz==0.)) : reply.value==YR_B_VELOCITY || reply.value==YR_B_MANAGED_ORIGIN);
                if (!validKind || !ValidVelocity(reply.vx) || !ValidVelocity(reply.vy) || !ValidVelocity(reply.vz)) {
                    if (requested) break;
                    continue;
                }
            } else if (input.stage==YR_B_PARTICLE_MOVE || input.stage==YR_B_SYSTEM_MOVE) {
                if (reply.value!=YR_B_SEGMENT || !ValidVelocity(reply.vx) ||
                    !ValidVelocity(reply.vy) || !ValidVelocity(reply.vz)) continue;
            } else if (input.stage>=YR_B_VOXEL && input.stage<=YR_B_SPRITE) {
                if (reply.value< -1 || reply.value>65535 || reply.dx< -4096 || reply.dx>4096 ||
                    reply.dy< -4096 || reply.dy>4096 || !std::isfinite(reply.vx) ||
                    !std::isfinite(reply.vy) || (reply.vx!=0 && (reply.vx<1 || reply.vx>8000)) ||
                    reply.vy<0 || reply.vy>4001 || !std::isfinite(reply.vz) ||
                    reply.vz<0 || reply.vz>65536 || reply.count>65536) continue;
            } else if (input.stage==YR_B_SUCCESSORS || input.stage==YR_B_SW_PLAN) {
                if (!reply.count || reply.count>32) continue;
                if (sample && rc==YR_B_STOP && reply.value==YR_B_REQUEST_ROLLS && !reply.successors) {
                    const auto n=reply.count;
                    double rolls[32];
                    // One draw per requested roll, never one per weight.
                    for (unsigned j=0;j<n;++j) rolls[j]=sample();
                    event.current=YR_B_ROLLS_READY;
                    event.data.rolls={input.data.super_state,n,rolls};
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if ((rc!=YR_B_STOP && rc!=YR_B_SET) || reply.struct_size<sizeof(reply) ||
                        !reply.count || reply.count>n || !reply.successors) break;
                }
                if (!reply.successors) continue;
            } else if (input.stage==YR_B_LOAD_SETTINGS) {
                if (reply.value!=1 || reply.dx< -4096 || reply.dx>4096 ||
                    reply.dy< -4096 || reply.dy>4096) continue;
            } else if (input.stage==YR_B_PITCH) {
                if (reply.value!=YR_B_VELOCITY ||
                    !ValidVelocity(reply.vx) ||
                    !ValidVelocity(reply.vy) || !ValidVelocity(reply.vz)) continue;
            } else if (input.stage==YR_B_ALERT || input.stage==YR_B_ALERT_PREVIEW) {
                if (unsigned(reply.value)>5 || ((reply.value&YR_B_ALERT_EVA) && !reply.palette_file) ||
                    ((reply.value&YR_B_ALERT_SOUND) && reply.dx<0)) continue;
            } else if (input.stage==YR_B_PIVOT) {
                const auto axis=[](double x) {return x>=-32768. && x<=32767.;};
                if (reply.value!=1 || !axis(reply.vx) || !axis(reply.vy) || !axis(reply.vz) ||
                    reply.dx<1 || reply.dx>8000) continue;
            } else if (input.stage==YR_B_PART_SHADOW) {
                if (reply.vx!=0. && !(reply.vx>=1. && reply.vx<=8000.)) continue;
                if (reply.value!=1 || unsigned(reply.dx)>=unsigned(input.data.picture.image) ||
                    reply.dy< -1 || reply.dy>=input.data.picture.maximum) continue;
            } else if (input.stage==YR_B_SHADOW_LAYERS) {
                if (input.kind<0 || reply.count>unsigned(input.kind) || (reply.count && !reply.layers)) continue;
                reply.value=1;
            } else if (input.stage==YR_B_FUSE) {
                if (!reply.fuses || !reply.count || reply.count>4096) continue;
            } else if (input.stage==YR_B_VISUAL_ENDPOINT) {
                if (reply.value!=1 || reply.dx< -4096 || reply.dx>4096 || reply.dy< -4096 || reply.dy>4096) continue;
            } else if (input.stage==YR_B_HIT_POLICY) {
                if (input.kind==YR_B_POLICY_FOOTPRINT) {
                    if (reply.value!=YR_B_POLICY_MERGE) continue;
                } else if (input.kind==YR_B_POLICY_DIRECT) {
                    if (reply.value!=YR_B_POLICY_SINGLE || reply.dx<0) continue;
                } else if (reply.value!=YR_B_POLICY_DENY &&
                    (input.kind!=YR_B_POLICY_RECEIVE || !reply.value ||
                    (reply.value & ~(YR_B_POLICY_SCALE|YR_B_POLICY_ALLIED|YR_B_POLICY_KEEP_ONE|YR_B_POLICY_KEEP_ZERO|YR_B_POLICY_HEALTH)) ||
                    ((reply.value&YR_B_POLICY_HEALTH) && (input.original!=YR_B_POLICY_HEALTH ||
                        !(reply.value&YR_B_POLICY_SCALE) || !std::isfinite(reply.vy) || !std::isfinite(reply.vz))) ||
                    ((reply.value&YR_B_POLICY_KEEP_ZERO) && !(reply.value&YR_B_POLICY_KEEP_ONE)) ||
                    ((reply.value&YR_B_POLICY_KEEP_ONE) && !(reply.value&YR_B_POLICY_SCALE)) ||
                    ((reply.value & YR_B_POLICY_SCALE) && (!std::isfinite(reply.vx) || reply.vx<0.)))) continue;
            } else if (input.stage==YR_B_BURST_CONTROL) {
                if (reply.value!=1 || reply.dx<0 ||
                    (input.kind!=YR_B_BURST_SWITCH && input.kind!=YR_B_BURST_IDLE)) continue;
            } else if (input.stage==YR_B_DEBRIS_IMPACT) {
                const auto* p=reply.landing;
                if (!p || p->struct_size<sizeof(*p) || (p->flags&~7u) ||
                    p->wake_count>YR_B_ART_CAP || p->splash_count>YR_B_ART_CAP ||
                    (p->wake_count && !p->wakes) || (p->splash_count && !p->splashes)) continue;
            } else if (input.stage==YR_B_IMPACT_STYLE) {
                const auto* p=reply.impact_style;
                if (!p || p->struct_size<sizeof(*p) || p->mode>YR_B_ART_VOXELS || p->count>YR_B_ART_CAP ||
                    (p->z_adjust!=INT32_MIN && (p->z_adjust< -4096 || p->z_adjust>4096)) ||
                    p->scatter_min< -1 || p->scatter_min>p->scatter_max || p->scatter_max>32767 ||
                    (p->scatter_min<0 && p->scatter_max!=-1)) continue;
                if (p->mode==YR_B_ART_VOXELS) {
                    if (input.kind!=YR_B_FRAGMENTS || !p->count || !p->ranges || p->repeat>1) continue;
                } else if (p->mode>=YR_B_ART_PICK) {
                    if (!p->count || !p->animations || (input.kind==YR_B_FRAGMENTS && p->mode!=YR_B_ART_PICK) ||
                        (p->mode==YR_B_ART_ALL && input.kind!=YR_B_HIT_ART) ||
                        (p->mode==YR_B_ART_DAMAGE && p->damage_step<=0)) continue;
                } else if (p->count) continue;
            } else if (input.stage==YR_B_LIGHT_STYLE) {
                if (unsigned(reply.value)>2 || !(reply.vx>=0. && reply.vx<=1.)) continue;
            } else if (input.stage==YR_B_WEAPON_TIME && input.kind==YR_B_FIRE_SEQUENCE) {
                if (reply.value<0 || reply.value>=input.data.scene.resource || unsigned(reply.dy)>1 ||
                    reply.dx< -1 || reply.dx>1000000) continue;
                reply.count=1;
            } else if (input.stage==YR_B_WEAPON_TIME) {
                if (reply.value!=1 || reply.dx<0 || reply.dx>reply.dy || reply.dy>1000000 ||
                    (input.kind==YR_B_BURST_WAIT && reply.dx!=reply.dy)) continue;
                reply.count=1;
            } else if (input.stage==YR_B_ROCK) {
                if (reply.value!=1 || !(reply.vx>=0. && reply.vx<=4.)) continue;
                reply.count=1;
            } else if (input.stage==YR_B_TOOLTIP) {
                if (reply.value!=1 || !ValidTip(reply.tip_text,reply.count)) continue;
            } else if (input.stage==YR_B_ART_LOCAL) {
                if (reply.value!=1 || !reply.count || reply.count>YR_B_PALETTE_FILE ||
                    (reply.count==YR_B_PALETTE_FILE && !reply.palette_file)) continue;
            } else if (input.stage==YR_B_CAMEO) {
                if (reply.value!=1 || !reply.shape_file || !*reply.shape_file ||
                    reply.count>INT32_MAX) continue;
            } else if (input.stage==YR_B_TURRET_IMAGE || (input.stage==YR_B_AIR_DRAW && input.kind==8)) {
                if (reply.value!=1 || !reply.shape_file) continue;
            } else if (input.stage==YR_B_BADGE_POSITION) {
                if (unsigned(reply.value)>1 || reply.count>6 || reply.dx< -4096 || reply.dx>4096 ||
                    reply.dy< -4096 || reply.dy>4096 || (reply.count && input.actor.kind!=YR_TECHNO_BUILDING)) continue;
            } else if (input.stage==YR_B_BOLT_STYLE) {
                if (unsigned(reply.value)>12 || reply.count>7 || unsigned(reply.dy)>2) continue;
            } else if (input.stage==YR_B_RANK_EFFECT) {
                if (reply.count ? (!reply.animations || reply.count>4096) : reply.value<0) continue;
            } else if (input.stage==YR_B_COLORIZE) {
                if (unsigned(reply.value)>65535 || reply.dx< -4000 || reply.dx>4000) continue;
            } else if (input.stage==YR_B_SEQUENCE_RATE) {
                if (reply.value<0 || unsigned(reply.dx)>2) continue;
            } else if (input.stage==YR_B_BADGE) {
                if (reply.value<0 || reply.value>32767 || !reply.badge ||
                    reply.badge->struct_size<sizeof(YR_BBadgeV1)) continue;
            } else if (input.stage==YR_B_UNIT_ART) {
                if (reply.value<0 || reply.value>65536 || reply.count>65536) continue;
            } else if (input.stage==YR_B_SOW) {
                const auto* p=reply.sow;
                if (reply.value!=1 || !p || p->struct_size<sizeof(*p) || !p->offsets ||
                    !p->count || p->count>262144 || p->min_cells<0 || p->max_cells<p->min_cells ||
                    p->max_cells>262144 || uint64_t(p->max_cells)*p->count>1048576 || p->min_stage<0 || p->max_stage<p->min_stage ||
                    p->max_stage>255 || p->particle< -1 || p->resource<0) continue;
            } else if (input.stage==YR_B_SEED) {
                if (reply.value<0 || !reply.count || reply.count>11) continue;
            } else if (input.stage==YR_B_CELL_PULSE) {
                const bool extended=listener.directPulse && input.kind==YR_B_ANIM_TICK;
                if (unsigned(reply.value)>1 || reply.count>(extended ? YR_B_MAX_PULSE : YR_B_MAX_ACTIONS) ||
                    (reply.count && !reply.actions)) continue;
            } else if (input.stage==YR_B_CONTROL_BUDGET) {
                if ((reply.value!=1 && reply.value!=2) || reply.dx<input.data.control.count ||
                    reply.dy<=0 || (!input.data.control.count && reply.dx)) continue;
            } else if (input.stage==YR_B_SEAT_HIT) {
                int seat=-1;
                if (rc==YR_B_STOP && reply.value==YR_B_REQUEST_SEAT) {
                    // Preflight every possible draw before consuming any RNG.
                    if (input.instance<=0 || !input.data.trigger_plan.damage || reply.selection ||
                        reply.count || unsigned(reply.dx)>1 || !std::isfinite(reply.vx) ||
                        !std::isfinite(reply.vy) || (!sample && (reply.vx<1. || reply.vy>0.)) ||
                        (!reply.dx && !ranged)) break;
                    if (reply.vx<1. && sample()>reply.vx) break;
                    const bool fatal=reply.vy>0. && sample()<=reply.vy;
                    if (!reply.dx) {
                        seat=ranged(0,input.instance-1);
                        if (unsigned(seat)>=unsigned(input.instance)) break;
                    }
                    const double facts[]{fatal?1.:0.,double(seat)};
                    event.current=YR_B_SEAT_READY;
                    event.data.trigger_plan.count=2;
                    event.data.trigger_plan.samples=facts;
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if ((rc!=YR_B_SET && rc!=YR_B_STOP) || reply.struct_size<sizeof(reply) ||
                        reply.value!=(fatal?YR_B_SEAT_FATAL:YR_B_SEAT_DAMAGE)) break;
                } else if (rc==YR_B_STOP && reply.value==YR_B_REQUEST_ROLLS && !reply.selection) {
                    if (!sample || !reply.count || reply.count>YR_B_MAX_ACTIONS || reply.dx) break;
                    double rolls[YR_B_MAX_ACTIONS];
                    // Only the requested synchronized draws for this one
                    // penetration decision. Never sample in the local voice hook.
                    for (unsigned i=0;i<reply.count;++i) rolls[i]=sample();
                    event.current=YR_B_ROLLS_READY;
                    event.data.trigger_plan.count=reply.count;
                    event.data.trigger_plan.samples=rolls;
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if ((rc!=YR_B_SET && rc!=YR_B_STOP) || reply.struct_size<sizeof(reply)) break;
                }
                if (input.instance<=0 || reply.count!=unsigned(input.instance) || !reply.selection ||
                    (reply.value!=YR_B_SEAT_DAMAGE && reply.value!=YR_B_SEAT_FATAL) ||
                    reply.dx==INT32_MIN || (reply.value==YR_B_SEAT_FATAL && reply.dx)) break;
                // Let the host check the drawn index in its existing linked
                // list validation pass. Zero means all or legacy selection.
                reply.dy=seat+1;
            } else if (input.stage==YR_B_TRIGGER_PLAN) {
                if (!reply.count || reply.count>YR_B_MAX_ACTIONS) continue;
                if (rc==YR_B_STOP && reply.value==YR_B_REQUEST_ROLLS && !reply.actions) {
                    if (!sample) break;
                    const unsigned shared=input.kind==YR_B_BEFORE_HIT || input.kind==YR_B_HIT_ORDERS ? unsigned(reply.dx) : 0;
                    if (shared>3 || (reply.count==1 && shared>1) || (shared && !blast)) break;
                    static_assert(Capacity<=16);
                    double draws[YR_B_MAX_ACTIONS];
                    // Each requested draw is consumed once, except for the
                    // first two if explicitly shared over this blast.
                    for (unsigned j=0;j<reply.count;++j) {
                        if (!(shared&(1u<<j))) { draws[j]=sample(); continue; }
                        const auto pair=3u<<(2*i);
                        const auto bit=1u<<(2*i+j);
                        auto& entry=blast->slots[i];
                        if ((blast->used&pair) && entry.handle!=listener.handle) blast->used&=~pair;
                        if (!(blast->used&bit)) {
                            entry.handle=listener.handle;
                            entry.value[j]=sample();
                            blast->used|=bit;
                        }
                        draws[j]=entry.value[j];
                    }
                    event.current=YR_B_ROLLS_READY;
                    event.data.trigger_plan.count=reply.count;
                    event.data.trigger_plan.samples=draws;
                    reply={sizeof(reply)};
                    try { rc=listener.function(listener.context,&event,&reply); }
                    catch (...) { break; }
                    if ((rc!=YR_B_SET && rc!=YR_B_STOP) || reply.struct_size<sizeof(reply) ||
                        !reply.count || reply.count>YR_B_MAX_ACTIONS || !reply.actions) break;
                }
                if (!reply.actions) continue;
                if (blast && (input.data.trigger_plan.flags&YR_B_CRIT_BEGIN)) {
                    const auto& context=reply.actions[reply.count-1];
                    if (context.struct_size==sizeof(context) && context.action==YR_B_CRIT_CONTEXT && !std::isnan(context.vx)) {
                        const auto bit=1u<<i,pair=3u<<(2*i);
                        auto& entry=blast->slots[i];
                        if (((blast->used&pair) || (blast->chances&bit)) && entry.handle!=listener.handle) blast->used&=~pair;
                        entry.handle=listener.handle;entry.chance=context.vx;blast->chances|=bit;
                    }
                }
            } else if (input.stage==YR_B_ORDNANCE) {
                if (!reply.actions || !reply.count || reply.count>YR_B_MAX_ACTIONS) continue;
            } else if (input.stage==YR_B_KEY) {
                if (reply.value<YR_B_REPLACE || reply.value>YR_B_HOLD_KEY || reply.count>4096 ||
                    (reply.value==YR_B_SELECT_GROUP && !reply.count) ||
                    (reply.value==YR_B_FOCUS_SELECTION && reply.count!=1) ||
                    (reply.count && (!reply.selection || reply.value==YR_B_CLEAR_SELECTION ||
                        reply.value==YR_B_SELECTION_MISS || reply.value==YR_B_HOLD_KEY))) continue;
                if (reply.value==YR_B_HOLD_KEY) {
                    if (held.key || !input.data.input.key) continue;
                    // One explicit hold request, at most Capacity listeners.
                    // Channel order is by priority, not by provider.
                    const auto& releases=channels[YR_B_KEY_RELEASE];
                    unsigned slot=0;
                    while (slot<releases.count && releases.listeners[slot].key!=listener.key) ++slot;
                    if (slot==releases.count) continue;
                    held={listener.key,input.data.input.key,input.data.input.modifiers};
                }
            } else if (input.stage==YR_B_CRUMBLE && input.data.scene.flags==2) {
                if(reply.count!=0x43524d31u || reply.value<=0 || reply.value>input.data.scene.frame/2)continue;
            } else if (input.stage==YR_B_BRIEFING) {
                if (unsigned(reply.value)>1 || reply.dx< -4096 || reply.dx>4096 ||
                    reply.dy< -4096 || reply.dy>4096) continue;
            } else if (input.stage==YR_B_ATTRIBUTION) {
                if (reply.value==YR_B_NO_OWNER) { result=reply; break; }
                if (reply.value!=1 || !reply.owner.generation || reply.owner.slot<0 || reply.owner.id<=0) continue;
            } else if (reply.value==YR_B_RETARGET_POINT && input.stage==YR_B_FLIGHT) {
                if (reply.dx<0 || reply.dy<0 || int32_t(reply.count)< -32767 || int32_t(reply.count)>32767) continue;
            } else if (reply.value==YR_B_RETARGET && input.stage==YR_B_FLIGHT) {
                if (!reply.target.registration || !reply.target.generation || reply.target.id<=0) continue;
            } else if (reply.value==YR_B_VELOCITY && input.stage==YR_B_FLIGHT) {
                if (!ValidVelocity(reply.vx) || !ValidVelocity(reply.vy) || !ValidVelocity(reply.vz)) continue;
            } else if (reply.value==YR_B_PIERCE && input.stage==YR_B_COLLISION) {
                result=reply; break;
            } else if (reply.value!=YR_B_EXPLODE && reply.value!=YR_B_REMOVE) continue;
            result=reply;
            break;
        }
        if (reply.value<low || reply.value>high) continue;
        if (input.stage==YR_B_AIRBURST_FX && (rc!=YR_B_STOP || input.kind<0 ||
            static_cast<unsigned>(reply.value)>63)) continue;
        if (input.stage==YR_B_GRIND_RESULT && (rc!=YR_B_STOP || reply.value<0 ||
            input.data.grind_result.credits<0)) continue;
        if (input.stage==YR_B_CLUSTER_RANGE &&
            (rc!=YR_B_STOP || reply.value<0 || (reply.value&0xffff)>(reply.value>>16))) continue;
        if (input.stage==YR_B_BAR_LOCAL && input.kind==YR_B_BAR_FILL &&
            !YR_BarFillValid(reply.value,input.data.bar_local.length)) continue;
        if (input.stage==YR_B_CHUTE && reply.value<0 && reply.value!=YR_B_CHUTE_NO_ART) continue;
        if (input.stage==YR_B_RULE_LAYER && reply.value!=layerValues[i].values[uint32_t(input.kind)-1]) continue;
        if (input.stage==YR_B_SPLIT_TARGETS) {
            // Keep the scalar channel's priority/STOP semantics and take all
            // options from the winning provider only. Old providers set value alone.
            result.count=0;
            if (reply.value && (reply.count&YR_B_SPLIT_OPTIONS) && !(reply.count&~7u) &&
                unsigned(reply.dx)<=524288 && reply.dy>=-1 && reply.dy<=2048 &&
                reply.vx>=0. && reply.vx<=1.) {
                result.count=reply.count;
                result.dx=reply.dx;
                result.dy=reply.dy;
                result.vx=reply.vx;
            }
        }
        result.value=reply.value;
        if (input.stage==YR_B_SW_BLOCK ? reply.value!=0 : rc==YR_B_STOP || input.stage==YR_B_FIELD_EMIT ||
            (input.stage==YR_B_PULSE_SLOT && reply.value==YR_B_PULSE_DENY)) break;
    }
    localProvider=0;
    criticalListener=Capacity;criticalListenerHandle=0;
    viewInput=false;
    busy=0;
    if (cancelHeld && input.stage!=YR_B_KEY_RELEASE) {
        cancelHeld=false;
        ReleaseKey(0);
    }
    return result;
}
}
void ReleaseKey(unsigned key) noexcept {
    if (held.key && (!key || held.key==key)) {
        if (busy) { cancelHeld=true; return; }
        auto e=Event(YR_B_KEY_RELEASE);
        e.kind=key ? 0 : 1;
        e.type_index=sizeof(YR_BInputV1);
        e.data.input={held.key,held.modifiers};
        Reduce(e);
        held={};
        cancelHeld=false;
    } else if (busy && !key) cancelHeld=true;
}
bool KeyHeld(unsigned key) noexcept { return key && held.key==key; }
const YR_BEventsV1* Service() noexcept {
    static constexpr YR_BEventsV1 api{sizeof(api),Subscribe,Unsubscribe,Decode,Seat,Waypoint};
    return &api;
}
void Connecting(bool value) noexcept {
    if (busy || simulation) return;
    connecting=value;
    if (value) { connectionStart=serial; firstProvider=0; mixedProviders=false; }
}
int32_t __cdecl SetLayer(uint64_t handle,int32_t kind,int32_t value) noexcept {
    const auto slot=uint32_t(kind)-1;
    if (!connecting || busy || (handle&UINT16_MAX)!=YR_B_RULE_LAYER ||
        (handle>>StageBits)<=connectionStart || slot>=4 ||
        (kind==YR_B_LAYER_UPDATES && unsigned(value)>7) ||
        (kind==YR_B_LAYER_TRAFFIC && unsigned(value)>1) ||
        (kind==YR_B_LAYER_ROTATION && unsigned(value)>3)) return 0;
    const auto& list=channels[YR_B_RULE_LAYER];
    // At most four declarations per provider on connect. Match against
    // the sorted channel (16 slots), never keep a second handle registry.
    for (unsigned i=0;i<list.count;++i) if (list.listeners[i].handle==handle) {
        auto& v=layerValues[i];
        const auto bit=1u<<slot;
        if (v.mask&bit) return 0;
        v.values[slot]=value;
        v.mask|=bit;
        return 1;
    }
    return 0;
}
int32_t __cdecl SetCriticalRule(uint64_t handle,int32_t warhead,uint32_t modes) noexcept {
    if (busy || (handle&UINT16_MAX)!=YR_B_TRIGGER_PLAN || warhead< -1 || warhead>=65536 || modes>7 ||
        (warhead==-1 && modes)) return 0;
    const auto& list=channels[YR_B_TRIGGER_PLAN];
    // Configuration only, at most 16 listeners. Runtime queries read the
    // accumulated counts directly and never revisit this channel.
    for (unsigned slot=0;slot<list.count;++slot) if (list.listeners[slot].handle==handle) {
        if (!Modules::CriticalRulesAllowed(list.listeners[slot].key) && !(warhead==-1 && !simulation)) return 0;
        if (warhead==-1) {ClearCriticalRules(slot);return 1;}
        auto& rules=criticalRules[slot];
        const size_t n=size_t(warhead)+1;
        if (!modes && rules.size()<n) return 1;
        try {
            if (criticalCounts.size()<n) criticalCounts.resize(n);
            if (rules.size()<n) rules.resize(n);
        } catch (...) {return 0;}
        auto& count=criticalCounts[warhead];const auto old=rules[warhead];
        if ((old&1)!=(modes&1)) {if (modes&1) {++count.detonate;++criticalDetonateRules;} else {--count.detonate;--criticalDetonateRules;}}
        if ((old&2)!=(modes&2)) {if (modes&2) {++count.receive;++criticalReceiveRules;} else {--count.receive;--criticalReceiveRules;}}
        if ((old&4)!=(modes&4)) {if (modes&4) {++count.firepower;++criticalFirepowerRules;} else {--count.firepower;--criticalFirepowerRules;}}
        rules[warhead]=uint8_t(modes);return 1;
    }
    return 0;
}
uint32_t CriticalModes(int32_t warhead) noexcept {
    if (unsigned(warhead)>=criticalCounts.size()) return 0;
    const auto& c=criticalCounts[warhead];return (c.detonate ? 1u : 0u)|(c.receive ? 2u : 0u)|(c.firepower ? 4u : 0u);
}
uint32_t ActiveCriticalModes() noexcept {return (criticalDetonateRules ? 1u : 0u)|(criticalReceiveRules ? 2u : 0u)|(criticalFirepowerRules ? 4u : 0u);}
int RuleLayer(int kind,int previous,int parsed,int type) noexcept {
    if (!channels[YR_B_RULE_LAYER].count || uint32_t(kind)-1>=4) return parsed;
    auto e=Event(YR_B_RULE_LAYER,parsed);
    e.kind=kind;
    e.type_index=type;
    const int high=kind==YR_B_LAYER_UPDATES ? 7 : kind==YR_B_LAYER_TRAFFIC ? 1 :
        kind==YR_B_LAYER_ROTATION ? 3 : INT32_MAX;
    const int low=kind==YR_B_LAYER_SIGHT ? INT32_MIN : 0;
    e.data.unit_rule={low,high,previous,0};
    return Reduce(e,low,high);
}
bool ConnectedOwner(uint64_t key) noexcept {
    return connecting && !mixedProviders && (!firstProvider || firstProvider==key);
}
bool SimulationOwners(bool (*accepted)(uint64_t)) noexcept {
    // One negotiation pass. Only the current authority knows which modules
    // opted into sync; connection-local identity alone is insufficient.
    for (unsigned stage=1;stage<YR_B_LIMIT;++stage) {
        if (Local(stage)) continue;
        const auto& c=channels[stage];
        for (unsigned i=0;i<c.count;++i)
            if (!accepted || !accepted(c.listeners[i].key)) return false;
    }
    return true;
}
int32_t BombLease::Observe(const void* bomb) noexcept {
    if (!simulation || !bomb) return -1;
    try {
        auto it=bombs.find(bomb);
        if (it!=bombs.end()) return it->second;
        if (nextBomb==INT32_MAX) return -1;
        return bombs.emplace(bomb,++nextBomb).first->second;
    } catch (...) { return -1; }
}
bool BombLease::Matches(const void* bomb,int32_t key) noexcept {
    auto it=bombs.find(bomb);
    return simulation && key>0 && it!=bombs.end() && it->second==key;
}
void BombLease::Release(const void* bomb) noexcept {
    if (!bombs.empty()) bombs.erase(bomb);
}
void EnableSimulation(bool value) noexcept {
    if (busy || connecting) return;
    if (!value) {
        held={};
        cancelHeld=false;
        if (cleanup) cleanup();
        if (musicCleanup) musicCleanup();
        if (assetCleanup) assetCleanup();
        // Scenario boundary only. Release nodes and buckets for observed
        // attachments even if a failed restore skipped normal destruction.
        // An untouched MSVC unordered_map still allocates on construction.
        if (nextBomb) decltype(bombs){}.swap(bombs);
        nextBomb=0;
    }
    simulation=value;
}
void Disconnect() noexcept {
    if (busy) return;
    connecting=false;
    EnableSimulation(false);
    // Unload barrier, once per module set. Retire all borrowed callbacks
    // including partial connections; never reset serial across reloads.
    if (channels[YR_B_RULE_LAYER].count) std::memset(layerValues,0,sizeof(layerValues));
    for (auto& rules:criticalRules) std::vector<uint8_t>{}.swap(rules);
    std::vector<CriticalCount>{}.swap(criticalCounts);
    criticalDetonateRules=criticalReceiveRules=criticalFirepowerRules=0;
    for (auto& list:channels) if (list.count) list={};
}
uint64_t SimulationManifest() noexcept {
    // Once per session negotiation. No provider addresses or registration
    // order: iterate only the fixed channel directory and its sorted prefix.
    uint64_t digest=14695981039346656037ULL;
    const auto feed=[&](uint64_t n) { digest=(digest^n)*1099511628211ULL; };
    unsigned total=0;
    feed(4); // B unit decisions, repeated targets and projectile endpoint notifications.
    for (unsigned stage=1;stage<YR_B_LIMIT;++stage) {
        const auto& c=channels[stage];
        if (Local(stage) || !c.count) continue;
        feed(stage);
        feed(c.count);
        if (stage==YR_B_SPLIT_TARGETS) feed(1); // Extended split selection changes simulation RNG.
        total+=c.count;
        for (unsigned i=0;i<c.count;++i) {
            feed(uint32_t(c.listeners[i].priority));
            feed(c.listeners[i].key);
            if (stage==YR_B_CELL_PULSE) feed(c.listeners[i].directPulse);
            if (stage==YR_B_RULE_LAYER) {
                const auto& v=layerValues[i];
                feed(v.mask);
                feed(uint32_t(v.values[0])); feed(uint32_t(v.values[1]));
                feed(uint32_t(v.values[2])); feed(uint32_t(v.values[3]));
            }
            if (stage==YR_B_TRIGGER_PLAN && !criticalRules[i].empty()) {
                feed(0x43524954);feed(criticalRules[i].size());
                for (uint8_t mode:criticalRules[i]) feed(mode);
            }
        }
    }
    return total ? (digest ? digest : 1) : 0;
}
bool InCallback() noexcept { return busy; }
bool InTriggerCallback() noexcept { return busy==YR_B_TRIGGER_PLAN; }
bool CapturedCriticalChance(const BlastDraws& blast,double& chance) noexcept {
    if (!InTriggerCallback() || criticalListener>=Capacity || !(blast.chances&(1u<<criticalListener))) return false;
    const auto& entry=blast.slots[criticalListener];
    if (entry.handle!=criticalListenerHandle) return false;
    chance=entry.chance;return true;
}
bool InSimulationCallback() noexcept { return busy && simulation && !Local(busy); }
bool InView() noexcept { return viewInput; }
bool InVoice() noexcept { return busy==YR_B_VOICE; }
uint64_t LocalProvider() noexcept { return localProvider; }
void (*&AssetCleanup() noexcept)() { return assetCleanup; }
void (*&AudioCleanup() noexcept)() { return cleanup; }
void (*&MusicCleanup() noexcept)() { return musicCleanup; }
uint64_t __cdecl BindKey(uint32_t key,uint32_t modifiers,int32_t priority,uint64_t provider,
    YR_BCallbackV1 fn,void* ctx) noexcept {
    return !key ? 0 : AddListener(YR_B_KEY,priority,provider,fn,ctx,key,modifiers);
}
bool Enabled(uint32_t stage) noexcept {
    return stage && stage<YR_B_LIMIT && (channels[stage].count ||
        (stage==YR_B_DAMAGE && channels[YR_B_FUSE].count) ||
        (stage==YR_B_TRIGGER_PLAN && channels[YR_B_SEAT_HIT].count) ||
        (stage==YR_B_MOTION && simulation && channels[YR_B_MOTION_PLAN].count)) && !busy && !connecting &&
        (stage==YR_B_RULE_LAYER ? Modules::TerrainQueriesAllowed() : simulation || Local(stage) ||
         ((stage==YR_B_ORE_RAMP || stage==YR_B_TERRAIN_CYCLE) && Modules::TerrainQueriesAllowed()));
}
YR_BEventV1 Event(uint32_t stage,int32_t value) noexcept {
    YR_BEventV1 e{};
    e.struct_size=sizeof(e);
    e.stage=stage;
    e.original=e.current=value;
    e.owner={-1,-1};
    e.instance=e.type_index=e.kind=e.tick=-1;
    return e;
}
int32_t Reduce(const YR_BEventV1& e,int32_t low,int32_t high) noexcept {
    // Synthetic enablement (e.g. FUSE enabling DAMAGE) may need the
    // caller to run, but there is no callback to reduce on an empty channel.
    if (e.stage<YR_B_LIMIT && !channels[e.stage].count)
        return e.stage==YR_B_HARVEST_QUOTE ? 0 : e.original;
    return Dispatch<false>(e,low,high).value;
}
YR_BReplyV1 ChooseBudget(const YR_BEventV1& e) noexcept {
    if (e.stage!=YR_B_CONTROL_BUDGET) return {};
    return Dispatch<true>(e,0,0);
}
YR_BReplyV1 ChooseTrigger(const YR_BEventV1& e,double (*sample)(),BlastDraws* blast,int (*ranged)(int,int)) noexcept {
    if (e.stage!=YR_B_TRIGGER_PLAN && e.stage!=YR_B_SEAT_HIT) return {};
    return Dispatch<true>(e,0,0,sample,nullptr,blast,nullptr,ranged);
}
bool ChooseMapChange(const YR_BEventV1& e,double (*sample)(),YR_BMapChangeV1& out) noexcept {
    return e.stage==YR_B_MAP_IMPACT && !e.original &&
        Dispatch<true>(e,0,0,sample,&out).value==1;
}
YR_BReplyV1 ChooseSuccessors(const YR_BEventV1& e,double (*sample)()) noexcept {
    if ((e.stage!=YR_B_SUCCESSORS && e.stage!=YR_B_SW_PLAN) || !sample) return {};
    return Dispatch<true>(e,0,0,sample);
}
YR_BReplyV1 ChooseCue(const YR_BEventV1& e,uint64_t& provider) noexcept {
    provider=0;
    if (e.stage!=YR_B_LOCAL_CUE) return {};
    return Dispatch<true>(e,0,0,nullptr,nullptr,nullptr,&provider);
}
YR_BReplyV1 DecideTrajectory(const YR_BEventV1& e,double (*sample)(),int (*ranged)(int,int)) noexcept {
    if (e.stage!=YR_B_INITIAL && e.stage!=YR_B_PATH) return {};
    return Dispatch<true>(e,0,0,sample,nullptr,nullptr,nullptr,sample ? ranged : nullptr);
}
YR_BReplyV1 Decide(const YR_BEventV1& e) noexcept {
    if(e.stage==YR_B_CRUMBLE && e.data.scene.flags==2)return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_EXTRA_THREAT || e.stage==YR_B_TRAIL_PLAN) return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_SEARCH && e.kind==YR_B_SEARCH_BONUS_REAL) return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_EXTRA_WARHEADS && !e.kind) return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_FLIGHT_RULES) return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_SPLIT_TARGETS) return Dispatch<false>(e,0,2);
    if (e.stage==YR_B_AIR_DRAW && e.kind==8) return Dispatch<true>(e,0,0);
    if (e.stage==YR_B_HARVEST_QUOTE || e.stage==YR_B_AIR_RUN || e.stage==YR_B_FOLLOW_ROUTE || e.stage==YR_B_SHIELD_PROFILE || e.stage==YR_B_AIR_SPAWN || e.stage==YR_B_DISPLACE || e.stage==YR_B_FIELD_LIGHT || e.stage==YR_B_FALL_TARGETS || e.stage==YR_B_SHIELD_PLAN || e.stage==YR_B_AIR_EDGE || e.stage==YR_B_DEATH_LOADOUT ||
        e.stage==YR_B_SW_PICK || e.stage==YR_B_JET_PROFILE ||
        e.stage==YR_B_INTERCEPT || e.stage==YR_B_INTERCEPT_AREA) return Dispatch<true>(e,0,0);
    if ((e.stage==YR_B_TOOLTIP || e.stage==YR_B_ART_LOCAL || e.stage==YR_B_WIDGET_PICK || e.stage==YR_B_CAMEO) && !e.original) return Dispatch<true>(e,0,0);
    if (e.stage!=YR_B_CLICK && e.stage!=YR_B_NOTICE && e.stage!=YR_B_SPARKLES && e.stage!=YR_B_MOTION_PLAN && e.stage!=YR_B_PIVOT && e.stage!=YR_B_LAYER_INPUT && e.stage!=YR_B_LAYER_CHANGE && e.stage!=YR_B_ANIM_HIT && e.stage!=YR_B_ANIM_DRAW && e.stage!=YR_B_WORLD_HIT && e.stage!=YR_B_VOLLEY && e.stage!=YR_B_DISPERSION && e.stage!=YR_B_PATROL && e.stage!=YR_B_AREA_VIEW && e.stage!=YR_B_TERMINAL && e.stage!=YR_B_OFFER && e.stage!=YR_B_SITE && e.stage!=YR_B_LAND_SITE && e.stage!=YR_B_SUCCESSORS && e.stage!=YR_B_LOAD_SETTINGS && e.stage!=YR_B_PITCH && e.stage!=YR_B_INITIAL && e.stage!=YR_B_ALERT_PREVIEW && e.stage!=YR_B_ALERT && e.stage!=YR_B_PART_SHADOW && e.stage!=YR_B_CELL_PULSE && e.stage!=YR_B_SHADOW_LAYERS && e.stage!=YR_B_FUSE && e.stage!=YR_B_HIT_POLICY && e.stage!=YR_B_BURST_CONTROL && e.stage!=YR_B_VISUAL_ENDPOINT && e.stage!=YR_B_DEBRIS_IMPACT && e.stage!=YR_B_IMPACT_STYLE && e.stage!=YR_B_LIGHT_STYLE && e.stage!=YR_B_WEAPON_TIME && e.stage!=YR_B_ROCK && e.stage!=YR_B_BADGE_POSITION && e.stage!=YR_B_TURRET_IMAGE && e.stage!=YR_B_BOLT_STYLE && e.stage!=YR_B_RANK_EFFECT && e.stage!=YR_B_COLORIZE && e.stage!=YR_B_SEQUENCE_RATE && e.stage!=YR_B_BADGE && e.stage!=YR_B_UNIT_ART && e.stage!=YR_B_SOW && e.stage!=YR_B_SEED && e.stage!=YR_B_ORDNANCE && e.stage!=YR_B_PATH && e.stage!=YR_B_PARTICLE_MOVE && e.stage!=YR_B_SYSTEM_MOVE && !(e.stage>=YR_B_VOXEL && e.stage<=YR_B_SPRITE) && e.stage!=YR_B_FLIGHT && e.stage!=YR_B_COLLISION && e.stage!=YR_B_KEY && e.stage!=YR_B_ATTRIBUTION && e.stage!=YR_B_BRIEFING) return {};
    return Dispatch<true>(e,0,0);
}
}
