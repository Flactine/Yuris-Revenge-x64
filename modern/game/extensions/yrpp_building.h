// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
typedef struct PH_FacilityOptionsV1 PH_FacilityOptionsV1;
typedef struct PH_BuildingOptionsV1 PH_BuildingOptionsV1;
typedef struct PH_FacilityRulesV1 PH_FacilityRulesV1;
// C ABI, game thread only. No engine object addresses. All pointers are
// borrowed for one call. The caller initializes outputs and copies results.
// A typed source preserves the engine's INI parsing and map precedence.
// Local/art sources never participate in gameplay decisions.
#pragma pack(push,8)
enum { YR_RULE_VALUE, YR_ART_VALUE, YR_PLAYER_VALUE };
enum { YR_INTEGER, YR_BOOLEAN, YR_ZONE, YR_SUPER_ID, YR_PRESENT };
// resolve(YR_LAND_ID, name) reads the native LandName table. Zero is
// Clear. Null, empty, <none>, unknown or unsupported names return -1.
enum { YR_SOUND_ID, YR_ANIM_ID, YR_SPEED_ID, YR_BUILDING_ID, YR_LAND_ID=4 };
typedef struct YR_BindSourceV1 {
    void* context;
    int32_t (__cdecl *number)(void*,uint32_t,const char*,const char*,uint32_t,int32_t);
    int32_t (__cdecl *text)(void*,uint32_t,const char*,const char*,char*,uint32_t);
    double (__cdecl *real)(void*,const char*,const char*,double);
    int32_t (__cdecl *resolve)(uint32_t,const char*);
} YR_BindSourceV1;
typedef struct YR_IntervalV1 { int32_t low,high; } YR_IntervalV1;
typedef struct YR_FacilityPlanV1 {
    int32_t victimWeapon,infiltratorWeapon;
    YR_IntervalV1 guard;
    double occupyDamage,occupyROF,bunkerDamage,bunkerROF,extraDamage,extraROF;
    int32_t bunkerDelay,up,down,sell,online,charge,satellite,drown,power,aiPower,aiEnhancers,jam,gain;
    int32_t bunkerAny,customAI,range;
    uint32_t fields;
} YR_FacilityPlanV1;
typedef struct YR_BuildingPlanV1 {
    int32_t vehicle,face,sell,delay,speed,zone;
    int32_t idle,lowIdle,fire,lowFire,idleRate,fireRate;
    int32_t random,hideAlpha,depth,obstacle,turret;
} YR_BuildingPlanV1;
typedef struct YR_PreviewV1 {
    int32_t x,y,z,frame,alpha,preview,remap;
    char shape[256],palette[256];
} YR_PreviewV1;
typedef struct YR_GridV1 {
    int32_t expand,corners,preview,fill,disableYellow,disableRed,opacity,refresh;
    int32_t colors[3][3],alpha,land[3],water[3],styles[4];
} YR_GridV1;
typedef struct YR_BuildDefaultsV1 {
    YR_IntervalV1 guard;
    int32_t bunkerDelay,hover;
    YR_BuildingPlanV1 building;
    YR_PreviewV1 preview;
    YR_GridV1 grid;
    int32_t mobile,directRally,cleanAir,placing,direction,productionPose,fieldPose,defaultPose;
} YR_BuildDefaultsV1;
typedef struct YR_NoticeV1 { int32_t x,y; uint32_t audience; } YR_NoticeV1;
typedef struct YR_TransferV1 {
    int32_t request,show,target,income;
    YR_NoticeV1 source,destination;
} YR_TransferV1;
typedef struct YR_PowerPartV1 {
    int64_t supply,budget,loadDelta,extra,budgetExtra;
} YR_PowerPartV1;
typedef struct YR_RoofV1 {
    char Anim[16],AnimDamaged[16],AnimGarrisoned[16];
    int32_t x,y,YSort,ZAdjust,Powered,PoweredLight,PoweredEffect,PoweredSpecial;
} YR_RoofV1;
typedef struct YR_FactoryPlanV1 {
    int32_t direction,bib,rows,defaultPose,hasRoof,upgrade;
    YR_RoofV1 roof;
} YR_FactoryPlanV1;
typedef struct YR_FactoryFactsV1 {
    int32_t id,upgrade,linear,naval,warFactory,docks,canAnimate;
    const char *name,*art;
} YR_FactoryFactsV1;
typedef struct YR_LandingV1 {
    int32_t carrier,dock,slot,heading,pose,production,defaultPose,landing,airport,current,fallback;
} YR_LandingV1;
typedef struct YR_HealPlanV1 { int32_t limit,allies,controlled; } YR_HealPlanV1;
// Session state is reset at bind, disconnect and teardown. Optional policy
// is used only when all required slots fit. Runtime arguments are facts,
// validated IDs and scalar outputs. No callbacks may submit orders.
typedef struct YR_BuildingPolicyV1 {
    uint32_t struct_size;
    void (__cdecl *reset)(void);
    int32_t (__cdecl *begin)(const YR_BindSourceV1*,const YR_SidebarConfigV2*,YR_BuildDefaultsV1*);
    int32_t (__cdecl *facility)(const YR_BindSourceV1*,const char*,int32_t,int32_t,const PH_FacilityOptionsV1*,YR_FacilityPlanV1*);
    int32_t (__cdecl *building)(const YR_BindSourceV1*,const char*,const char*,const PH_BuildingOptionsV1*,YR_BuildingPlanV1*,YR_PreviewV1*);
    int32_t (__cdecl *factory)(const YR_BindSourceV1*,const YR_FactoryFactsV1*,YR_FactoryPlanV1*);
    int32_t (__cdecl *product)(const YR_BindSourceV1*,const char*,int32_t,int32_t);
    int32_t (__cdecl *country)(const YR_BindSourceV1*,const char*);
    void (__cdecl *training)(int32_t,void*,void (__cdecl *)(void*,const char*,int32_t));
    int32_t (__cdecl *terrain)(const YR_BindSourceV1*,const char*,int32_t);
    int32_t (__cdecl *campaign)(const YR_BindSourceV1*);
    int32_t (__cdecl *upgrade)(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t);
    int32_t (__cdecl *automatic)(int32_t,int32_t,int32_t,int32_t);
    int32_t (__cdecl *landing)(const YR_LandingV1*);
    uint32_t (__cdecl *form)(uint32_t,uint32_t);
    int32_t (__cdecl *deploy)(int32_t,int32_t,int32_t,int32_t,int32_t);
    int32_t (__cdecl *animation)(const YR_BuildingPlanV1*,int32_t,int32_t,int32_t,uint64_t*,int32_t);
    int32_t (__cdecl *validate)(uint64_t);
    int32_t (__cdecl *capture)(const PH_FacilityRulesV1*,const PH_FacilityRulesV1*,int32_t);
    int32_t (__cdecl *charge)(const YR_FacilityPlanV1*,int64_t,int32_t,int32_t);
    int32_t (__cdecl *level)(const YR_BindSourceV1*,const char*);
    int32_t (__cdecl *service)(const PH_FacilityRulesV1*,int32_t);
    void (__cdecl *repair)(const PH_FacilityRulesV1*,int32_t,int32_t,int32_t,double,int32_t*,int32_t*);
    double (__cdecl *factor)(const YR_FacilityPlanV1*,const YR_FacilityPlanV1*,int32_t,int32_t,double);
    void (__cdecl *healing)(int32_t,int32_t,int32_t,int32_t,YR_HealPlanV1*);
    void (__cdecl *pip)(int32_t,int32_t,int32_t*,int32_t*,int32_t*);
    int32_t (__cdecl *surplus)(int32_t,int32_t,int32_t);
    int32_t (__cdecl *sound)(const YR_FacilityPlanV1*,int32_t,int32_t);
    const char* (__cdecl *voice)(int32_t);
    int32_t (__cdecl *transfer)(int32_t,int32_t,int32_t,int32_t,int32_t,YR_TransferV1*);
    int32_t (__cdecl *effect)(int32_t);
    void (__cdecl *component)(const YR_FacilityPlanV1*,int64_t,int32_t,int32_t,double,int64_t,YR_PowerPartV1*);
    int32_t (__cdecl *output)(int64_t,double,double,double);
    void (__cdecl *mobile)(const YR_FacilityPlanV1*,double,int64_t,YR_PowerPartV1*);
    int32_t (__cdecl *discount)(const YR_SidebarConfigV2*,const char*,void*,void (__cdecl *)(void*,const char*,int32_t));
    int32_t (__cdecl *copies)(int32_t,int32_t);
    int32_t (__cdecl *accepts)(int32_t,int32_t,int32_t);
    int32_t (__cdecl *academy)(int32_t,int32_t,int32_t);
    int32_t (__cdecl *face)(const YR_BuildingPlanV1*,int32_t,int32_t (__cdecl *)(void));
    void (__cdecl *capture_art)(const YR_SidebarConfigV2*,const char*,char*,char*,uint32_t);
    // Zero-based upgrade slot. Bits 0..3 represent main, light, effect and special power.
    uint32_t (__cdecl *upgrade_art)(const YR_BindSourceV1*,const char*,int32_t,uint32_t);
    int32_t (__cdecl *requires_link)(int32_t warFactory,int32_t vehicleCloning);
    int32_t (__cdecl *use_pointer)(int32_t onBattlefield);
} YR_BuildingPolicyV1;
#pragma pack(pop)
