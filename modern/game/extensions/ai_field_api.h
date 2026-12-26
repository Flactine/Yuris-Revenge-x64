// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include <stdint.h>
#define PH_AI_FIELD_SERVICE "Phobos.AIField"
// Service ABI 2 writes the complete settings structure. ABI 1 retains its frozen output prefix.
#pragma pack(push,8)
typedef struct PH_FieldSettingsV1 {
    int32_t mode,diagnostics,trace,scan,interval,arbitrate,submit,reserve,candidates,factories,age_step,age_limit;
    int32_t support,combat_deploy,radius,naval_radius,chase,naval_chase,quiet,duration,responders;
    int32_t garrison,max_unready,reactive,defense_quiet,defense_reserve;
    int32_t assault_period,assault_budget,forward_bases,rescue,avoid,map_adapt;
    double naval_weight,air_weight;
    int32_t probe;
    int32_t defense_predict;
    double defense_lookahead;
} PH_FieldSettingsV1;
typedef struct PH_GarrisonEntryV1 {int32_t type,count;} PH_GarrisonEntryV1;
typedef struct PH_GarrisonPlanV1 {
    int32_t count,total,roles,priority,allowed;
    PH_GarrisonEntryV1 entries[64];
} PH_GarrisonPlanV1;
typedef int32_t (__cdecl *PH_AIResolveV1)(void*,const char*,int32_t tank);
typedef int32_t (__cdecl *PH_AICountryV1)(void*,const char*);
typedef int32_t (__cdecl *PH_AIPlanSinkV1)(void*,const PH_GarrisonPlanV1*);
typedef struct PH_SupportIncidentV1 {
    int32_t protect_x,protect_y,attacker_x,attacker_y,frame,last_damage;
    int32_t active,hostile,visible,victim_alive,victim_ours,sea,discovered_sea,cross_domain;
} PH_SupportIncidentV1;
typedef struct PH_SupportOrderV1 {
    int32_t protect_x,protect_y,home_x,home_y,unit_x,unit_y,target_x,target_y,now,started;
    int32_t active,same_task,live_target,in_range,sea,air;
} PH_SupportOrderV1;
typedef struct PH_TaskWalletV1 {int32_t money,fragile;int64_t unpaid,promised;} PH_TaskWalletV1;
typedef struct PH_TaskOfferV1 {int32_t source,recovery,air_defense,attacked,cost,startup,age;int64_t credit;} PH_TaskOfferV1;
typedef struct PhobosAIFieldV1 {
    uint32_t struct_size,semantics;
    int32_t (__cdecl *settings)(const YR_SidebarConfigV2*,PH_FieldSettingsV1*);
    // Configure only. No callback or borrowed name survives the call.
    int32_t (__cdecl *garrison)(const YR_SidebarConfigV2*,const char* building,int32_t tank,
        int32_t capacity,void*,PH_AIResolveV1,PH_AICountryV1,PH_AIPlanSinkV1);
    int32_t (__cdecl *support_offer)(const PH_FieldSettingsV1*,const PH_SupportIncidentV1*,int32_t assigned,int32_t ready,int32_t in_range);
    // Continue=0,Release=1,Restore=2,Return=3,AirControl=4.
    int32_t (__cdecl *support_review)(const PH_FieldSettingsV1*,const PH_SupportOrderV1*,int32_t threat);
    int32_t (__cdecl *arbitrate)(const PH_FieldSettingsV1*,const PH_TaskWalletV1*,const PH_TaskOfferV1*);
    int32_t (__cdecl *assault_wave)(const PH_FieldSettingsV1*,int32_t frame,int32_t slot,int32_t roster,int32_t epoch);
    int32_t (__cdecl *type_options)(const YR_SidebarConfigV2*,const char*,double* spacing,int32_t* deploy);
    int32_t (__cdecl *map_weight)(const PH_FieldSettingsV1*,int32_t native,int32_t roles,int32_t known,int32_t island);
} PhobosAIFieldV1;
#pragma pack(pop)
