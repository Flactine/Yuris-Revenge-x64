// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#define YR_MODULE_SYNC_SERVICE "yr.simulation.sync"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// V1: deterministic dispatch. Enable after subscribe in the same connect.
// Input is local and read-only. submit copies bytes into the native command
// queue. Only the matching provider may submit, once per input notification.
typedef struct YR_SyncInputV1 {
    uint32_t struct_size,key,modifiers;
    int32_t frame,house_slot,house_id;
} YR_SyncInputV1;
typedef void (__cdecl *YR_ModuleInputV1)(void*,const YR_SyncInputV1*);
typedef struct YR_SyncOptionsV1 {
    uint32_t struct_size,wire_mask;
    uint64_t provider,configuration;
    YR_ModuleInputV1 input;
    // Mandatory for stateful modules. Pure, O(1) digest of deterministic
    // state, maintained by the provider. Exclude local UI and runtime handles.
    uint64_t (__cdecl *state_word)(void*);
} YR_SyncOptionsV1;
// source_slot = -1 for deterministic private events and frame notifications.
// sender identity comes from the executed command, never a caller pointer.
typedef struct YR_SyncNoticeV1 {
    YR_SimNoticeV1 base;
    int32_t source_slot,source_id;
    uint32_t sequence;
    int32_t accepted_frame;
    // Optional tail. Nonzero registration only for a revalidated selection
    // member owned by source_id. Check base.struct_size before access.
    YR_TechnoRefV1 selected;
} YR_SyncNoticeV1;
typedef struct YR_ModuleSyncV1 {
    uint32_t struct_size;
    int32_t (__cdecl *enable)(const YR_SyncOptionsV1*);
    int32_t (__cdecl *submit)(uint32_t event,const uint8_t* data,uint32_t length);
    // Optional tail. Same input guard and byte limit as submit. One command
    // per live owned selection member, in selection order. Returns count
    // (zero for none), or a negative error. Stale members skip dispatch.
    int32_t (__cdecl *submit_selection)(uint32_t event,const uint8_t* data,uint32_t length);
} YR_ModuleSyncV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
