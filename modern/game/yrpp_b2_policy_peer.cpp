// SPDX-License-Identifier: GPL-3.0-or-later
// Compile twice against the public SDK only. No game or peer import library.
#include <yrpp_b2_plans.h>
namespace {
int32_t __cdecl Start(const YR_ExtensionHostV1* host,void** state) {
    if (!host || !state || host->struct_size<sizeof(*host) || host->abi_version!=1) return 1;
    *state=nullptr;
    return 0;
}
void __cdecl Stop(void*) {}
int32_t __cdecl Publish(void*,const YR_ServicesV1* r) {
    if (!r || r->struct_size<sizeof(*r) || r->abi_version!=1 || !r->publish) return 1;
#ifdef TEST_AI
    static YR_TeamPlansV1 team{};
    team.base.base.struct_size=sizeof(team);
    team.base.base.semantics=1;
    team.base.weight=[](const char*,const char* route,const char*,int* weight) {
        *weight=*route=='A' ? 70000000 : 30000000;
        return 1;
    };
    team.base.allow=[](const char*,const char*,int listed,int* yes){*yes=!listed;return 1;};
    team.base.expansion=[](const YR_SidebarConfigV2*,YR_ExpansionPlanV1* out) {
        *out={sizeof(*out),180,45,1,{YR_B2_HELIPAD,YR_B2_WEAPONS,-1,-1,-1}};
        return 1;
    };
    team.target=[](int,YR_TargetPlanV1* out){out->predicate=YR_B2_WATER;out->neutral=1;return 1;};
    team.sample=[](int,int,int,int* out){*out=YR_B2_SAMPLE_OBJECT;return 1;};
    team.reward=[](int value,int* give,int* keep){*give=value;*keep=1;return 1;};
    team.enemy=[](int,int* mode){*mode=1;return 1;};
    team.timeout=[](int,int* repeat,int* guard){*repeat=0;*guard=0;return 1;};
    team.condition=[](const char*,const char*,const char*,uint32_t* kind,uint32_t* subject,uint32_t* op) {
        *kind=6; *subject=1; *op=3;
        return 1;
    };
    team.base.route=[](const char*,const int32_t*,uint32_t,int32_t,int32_t* slot){*slot=1;return 1;};
    team.base.demand=[](int,int,int,int* yes){*yes=0;return 1;};
    team.base.root_rank=[](int,int,int i,int* rank){*rank=20-i;return 1;};
    team.base.site=[](int,int,int,int,int,int* out){*out=YR_B2_KEEP;return 1;};
    team.retry_frames=[](int,int,int* frames){*frames=11;return 1;};
    team.arrived=[](int,int,int nearby,int eligible,int* out){*out=nearby>eligible/2;return 1;};
    team.raid=[](const YR_SidebarConfigV2*,uint32_t* flags){*flags=3;return 1;};
    team.levels=[](int,int,const char*,const char*,const char*,int* lo,int* hi){*lo=2;*hi=6;return 1;};
    team.chrono=[](const YR_SidebarConfigV2*,int count,YR_ChronoTypeV1 type,int* a,int* b) {
        const char* name=nullptr;
        int next=-1;
        if (count<2 || type(0,&name,&next)!=1 || !name || next!=1) return 0;
        *a=0; *b=next;
        return 1;
    };
    return r->publish(r->context,YR_AI_PLANNING_SERVICE,1,&team,sizeof(team));
#else
    static YR_BuildPlansV1 world{};
    world.base.base.struct_size=sizeof(world);
    world.base.base.semantics=1;
    world.base.save=[](int,const char*,void*,YR_PlanBoolV1,int* yes){*yes=0;return 1;};
    world.base.variables=[](int ending,void*,YR_PlanBoolV1,YR_ExportPlanV1* out){
        out->enabled=!ending;
        return 1;
    };
    world.base.anger=[](int,int* op,int* allies){*op=YR_B2_ANGER_CLEAR;*allies=0;return 1;};
    world.base.banner=[](int,int* op,int* reset){*op=YR_B2_BANNER_GLOBAL;*reset=1;return 1;};
    world.base.style=[](const YR_SidebarConfigV2*,const char*,YR_BannerStyleV1* out) {
        out->duration=45; out->horizontal=2;
        return 1;
    };
    world.preview=[](const YR_SidebarConfigV2*,const char*,YR_DeployStyleV1* out){out->z=-17;return 1;};
    world.base.radar=[](int,int,int* apply){*apply=1;return 1;};
    world.deploy=[](int,int,int* result){*result=YR_B2_DEPLOY_WAIT;return 1;};
    world.crate=[](const YR_SidebarConfigV2*,const char*,int* value){*value=18;return 1;};
    world.has_limit=[](const YR_SidebarConfigV2*,const char*,int* present){*present=1;return 1;};
    world.limit=[](const YR_SidebarConfigV2*,const char*,void* ctx,YR_LimitEmitV1 emit,YR_LimitPlanV1* v) {
        v->factor=1; v->flags=1;
        return emit(ctx,"TEST",1,4,0);
    };
    static YR_SuperPlansV1 sw{};
    sw.base.struct_size=sizeof(sw);
    sw.base.semantics=1;
    sw.weeds=[](const YR_RuleSourceV1*,const YR_SuperDeliveryDataV1*,int capacity,YR_WeedPlanV1* out) {
        *out={sizeof(*out),capacity/2,1,10,100,0.75};
        return 1;
    };
    sw.tab=[](const YR_RuleSourceV1*,int* tab){*tab=2;return 1;};
    if (r->publish(r->context,YR_WORLD_RULES_SERVICE,1,&world,sizeof(world))!=0) return 1;
    return r->publish(r->context,YR_SUPER_RULES_SERVICE,1,&sw,sizeof(sw));
#endif
}
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t version) {
    static const YR_ExtensionApiV1 api{sizeof(api),1,Start,Stop,nullptr};
    return version==1 ? &api : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,Publish,nullptr,nullptr};
    return version==1 ? &hooks : nullptr;
}
