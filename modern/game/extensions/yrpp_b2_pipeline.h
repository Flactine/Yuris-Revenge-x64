// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_B2_PIPELINE_SERVICE "YR.Planning.Pipeline"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Offline ABI 1, semantics 1. Pure synchronous calls on the simulation thread.
// All pointers are borrowed for the call, including strings. No reentry.
// Return 1 for a complete answer, 0 for unknown domains or abstention.
// Invalid answers fall back to legacy policy. Never grants a host permission.
enum { YR_PLAN_ROUTES=1, YR_PLAN_GRAPH, YR_PLAN_QUEUE, YR_PLAN_EFFECTS,
       YR_PLAN_CHARGE, YR_PLAN_RALLY };
enum { YR_PLAN_ROUTE=1, YR_PLAN_MEMBER, YR_PLAN_WEIGHT, YR_PLAN_EDGE,
       YR_PLAN_NODE, YR_PLAN_GATE };
typedef struct YR_PlanItemV1 {
    int32_t kind,a,b,c,d;
    double value;
    const char* name;
} YR_PlanItemV1;
typedef int32_t (__cdecl *YR_PlanSinkV1)(void*,const char* key,const char* value);
typedef struct YR_PlanInputV1 {
    uint32_t struct_size;
    void* context;
    // Named section (1..256 bytes), rules then map overrides, folded keys
    // in sorted order, original values (<=8192 bytes). Sink returns 1 to
    // continue. Up to 4096 visits, 65536 source entries including overrides.
    int32_t (__cdecl *visit)(void*,const char*,void*,YR_PlanSinkV1);
    // 1 accepted, 0 aborts entire domain. Up to 65536 records. Names 1..256
    // bytes when required. Initialize all unused fields to zero.
    int32_t (__cdecl *emit)(void*,const YR_PlanItemV1*);
} YR_PlanInputV1;
// ROUTES: ROUTE(name) in one-based order, MEMBER(a=route,name=building),
// WEIGHT(a=route,b=millionths of percent,name=country). Unique per pair,
// sum 100000000 per country. At most 1048576 dense building slots.
// GRAPH: EDGE(a=one-based prior node) immediately before its parent,
// NODE(a=PH_AI_* kind,b=subject,c=comparison,d=edge count,value=threshold,
// name=type/super/route for referenced leaves). Depth <=128. GATE(name=trigger,
// a=one-based root or -2 for levels only,b=min,c=max or -1). See ai_conditions_api.h.
// Both domains replace the whole corresponding table, including empty.
// choose writes exactly one int32_t. Fields below are (kind,a,b,c,d,value,name).
// QUEUE: up to 16 pending items (position,owner,manager,RTTI,type,frame,product).
// Return array index for first attempt; reservations and source checks remain.
// EFFECTS: available (1 radar,2 defender,3 infiltrator; defender,spy,type,
// duration or weapon index,0,null). Return decimal permutation in execution
// order, e.g. 312, or 0 to suppress. Committed effects are not reversible.
// CHARGE: one (1 waiting,2 before debit,3 paid; owner,type,cost,default delay,
// stored,null). 1: display timer 1..3600; 2: 0 proceed or 1 hold this
// update (re-evaluated on the next update); 3: observation only.
// RALLY: one (0 gathering or 1 moving,team,member,distance,tolerance,0,null).
// Return 0 outside, 1 close, 2 ask the existing economy listener.
typedef struct YR_PipelineV1 {
    uint32_t struct_size,semantics;
    int32_t (__cdecl *compile)(int32_t domain,const YR_PlanInputV1*);
    int32_t (__cdecl *choose)(int32_t domain,const YR_PlanItemV1*,uint32_t count,int32_t* out);
} YR_PipelineV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
