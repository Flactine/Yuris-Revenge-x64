// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
// Reserve tail counters for operation checks, preserving the shared fixture ABI.
enum { PROBE_BEGIN_LAYER=220,PROBE_END_LAYER,PROBE_NEXT_LAYER,PROBE_CANCEL_LAYER,
       PROBE_LAST_LAYER,PROBE_DEATH_LAYER,PROBE_STACK_LAYER,PROBE_BAD_LAYER };
enum { PROBE_IDLE=228,PROBE_MISS };
enum { PROBE_BLAST=197,PROBE_BLAST_OK,PROBE_BLAST_BAD,PROBE_HOLD_COMMIT=200,PROBE_GROUP=201,PROBE_KEY_COMMIT,PROBE_KEY_REJECT,PROBE_KEY_EMPTY };
enum { PROBE_EMIT=205,PROBE_EMIT_BAD,PROBE_EMIT_PRIVATE };
enum { PROBE_MOTION=208,PROBE_MOTION_STOP,PROBE_MOTION_CLEAR,PROBE_MOTION_GUARD };
enum { PROBE_EDIT_OK=212,PROBE_EDIT_BAD,PROBE_EDIT_DROP,PROBE_EDIT_SPY };
enum { PROBE_FOCUS=216,PROBE_RESTORE,PROBE_SWITCH,PROBE_TERMINAL };
enum { PROBE_DIRECT=230,PROBE_DIRECT_DENIED,PROBE_SNAPSHOT,PROBE_ROLLS,PROBE_BIRTH,PROBE_RESULT };
enum { PROBE_AMMO=236,PROBE_AMMO_REJECT,PROBE_AMMO_EXPIRED,PROBE_KEY_CANCEL };
enum { PROBE_ALERT=240,PROBE_CHAIN_ORDER,PROBE_CHAIN_ERROR,PROBE_CHILD,PROBE_PARENT,
       PROBE_BUDGET_USED,PROBE_BUDGET_BLOCKED,PROBE_BUDGET_SUCCESS };
enum { PROBE_ACTOR=248,PROBE_LAYER,PROBE_EXPIRED,PROBE_QUERY,PROBE_PREFIX,PROBE_PERMISSION,PROBE_SURFACE,PROBE_REJECTED };
// Later events are tested by their effect. Never index the fixture's
// operation counters with their event numbers.
static_assert(YR_B_SW_PLAN_RESULT<PROBE_BLAST && YR_B_LIMIT<=0x10000);
struct BattleResults {
    uint32_t calls[256],ticks,restores,clears;
    int32_t bomb,second,delivery,removed,expired,malformed,blocked;
    int32_t strict,skip,applied,attribution,delayed;
};
struct PulseStats {
    int32_t candidate,aim,fire,queued,fired,cancelled,slot,weapon,site,pending,rebound,errors;
};
struct BattleProbe {
    uint32_t struct_size;
    void (__cdecl *read)(BattleResults*);
    void (__cdecl *pulse)(int32_t selection,int32_t blocked,PulseStats*);
    uint32_t (__cdecl *crumble)();
    uint32_t (__cdecl *land_site)();
    uint32_t (__cdecl *timing)(uint32_t);
    int32_t (__cdecl *harvest)(YR_BHarvestV1*,int32_t);
    void (__cdecl *mount)(const YR_TechnoRefV1*,const char*);
};
