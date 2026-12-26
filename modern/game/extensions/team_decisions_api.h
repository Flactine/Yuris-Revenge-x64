// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "extension.h"
#define PH_TEAM_DECISIONS_SERVICE "Phobos.TeamDecisions"
// Service ABI 2 writes the complete settings structure. ABI 1 retains its frozen output prefix.
#pragma pack(push,8)
typedef struct PH_TeamSettingsV1 {
    int32_t extended_stray,scheduler,retarget,review_interval,hold,assault_period,assault_budget;
    double risk,improvement;
    int32_t search_radius,scan_budget,pair_budget,order_budget,horizon;
    int32_t threat_radius;
} PH_TeamSettingsV1;
typedef struct PH_PatrolV1 {int32_t mask,list,mode,allies,attackable;} PH_PatrolV1;
typedef struct PH_ScheduleRulesV1 {int32_t group,priority,maximum,timeout,map_roles;} PH_ScheduleRulesV1;
typedef struct PH_PreparationV1 {
    int32_t origin,created,frame,timeout,total,required,launched,full,forced,dirty,cancelling,released;
} PH_PreparationV1;
typedef struct PH_ExchangeV1 {
    double reward,loss,travel,dps,health;
    int32_t known,eligible,in_range;
} PH_ExchangeV1;
typedef struct PhobosTeamDecisionsV1 {
    uint32_t struct_size,semantics;
    int32_t (__cdecl *settings)(const YR_SidebarConfigV2*,PH_TeamSettingsV1*);
    int32_t (__cdecl *trigger)(const YR_SidebarConfigV2*,const char*,PH_ScheduleRulesV1*);
    int32_t (__cdecl *patrol)(int32_t,PH_PatrolV1*);
    int32_t (__cdecl *close)(int32_t moving,int32_t cell,int32_t stray,int32_t distance,
        void*,int32_t (__cdecl *occupied)(void*,int32_t));
    // 0 native, 1 wait, 2 release. No world pointers or retained callbacks.
    int32_t (__cdecl *timeout)(const PH_PreparationV1*);
    // 0 keep,1 switch,2 hold,3 stale. Snapshot positions must still match.
    int32_t (__cdecl *review)(const PH_ExchangeV1*,const PH_ExchangeV1*,double cost,double risk,
        double improvement,int32_t elapsed,int32_t hold,double target_moved,double leader_moved);
} PhobosTeamDecisionsV1;
#pragma pack(pop)
