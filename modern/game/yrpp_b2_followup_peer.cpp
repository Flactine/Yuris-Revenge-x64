// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_b2_plans.h>
namespace {
int32_t __cdecl Start(const YR_ExtensionHostV1*,void** state) { *state=nullptr; return 0; }
void __cdecl Stop(void*) {}
int32_t __cdecl Choose(int op,int a,int b,int c,int,int* out) {
    switch (op) {
    case YR_B2_INHERIT_AMOUNT: *out=a==0 ? 0 : a==1 ? c/2 : c; break;
    case YR_B2_MANUAL_SAVE: *out=a; break;
    case YR_B2_SHIELD_EVENT: *out=a==600; break;
    case YR_B2_SPEECH: *out=a==3 ? -1 : 4; break;
    case YR_B2_LIFT_MEMBER: *out=b==42; break;
    case YR_B2_EXIT_ANIM: *out=c; break;
    case YR_B2_SITE_ORDER: *out=0x11b; break;
    case YR_B2_LINE_RETRY: *out=c ? 1 : 3601; break;
    case YR_B2_COUNT_GATE: *out=1; break;
    case YR_B2_PREFER_NODE: *out=0; break;
    case YR_B2_REPAIR_LEVEL: *out=c; break;
    case YR_B2_PASSIVE_TARGET: *out=0; break;
    case YR_B2_RADAR_TIME: *out=c/2; break;
    case YR_B2_SPY_FIRST: *out=1; break;
    case YR_B2_FOLLOW_RADIUS: *out=512; break;
    case YR_B2_REPAIR_MEMBER: *out=0; break;
    case YR_B2_WEIGHT_TRIGGER: *out=2; break;
    case YR_B2_ATTACH_LEADER: *out=0; break;
    case YR_B2_NEXT_BRANCH: *out=2; break;
    case YR_B2_DELAY_CURRENT: *out=120; break;
    case YR_B2_MOVE_DISTANCE: *out=0; break;
    case YR_B2_PATROL_PERIOD: *out=7; break;
    case YR_B2_ALLY_ANGER: *out=0; break;
    case YR_B2_STRAY_RANGE: *out=1; break;
    case YR_B2_DEFENSE_FUNDS: *out=1; break;
    case YR_B2_HEAL_SHARE: *out=1; break;
    case YR_B2_DEFENSE_BAR: *out=1; break;
    case YR_B2_BUNKER_ORIGIN: *out=3; break;
    case YR_B2_FORM_RANGE: *out=0; break;
    case YR_B2_SATELLITE: *out=1; break;
    case YR_B2_VIRTUAL_GRID: *out=1; break;
    default: return 0;
    }
    return 1;
}
int32_t __cdecl Publish(void*,const YR_ServicesV1* registry) {
    static YR_WorldChoicesV1 api{};
    api.base.base.base.struct_size=sizeof(api);
    api.base.base.base.semantics=1;
    api.choose=Choose;
    return registry->publish(registry->context,YR_WORLD_RULES_SERVICE,1,&api,sizeof(api));
}
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t v) {
    static const YR_ExtensionApiV1 api{sizeof(api),1,Start,Stop,nullptr};
    return v==1 ? &api : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t v) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,Publish,nullptr,nullptr};
    return v==1 ? &hooks : nullptr;
}
