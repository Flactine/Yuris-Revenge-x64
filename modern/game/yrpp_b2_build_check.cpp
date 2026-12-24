// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/yrpp_b2_limits.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace GameExtensions;
int main() {
    static_assert(offsetof(YR_BuildPlansV1,deploy)==sizeof(YR_MapPlansV1));
    static_assert(offsetof(YR_SuperPlansV1,tab)==sizeof(YR_SuperRulesV1));
    YR_SuperPlansV1 sw{};
    YR_RuleSourceV1 src{};
    auto fallback=[](){return 3;};
    assert(Phase3Rules::ResolveTab(nullptr,src,fallback)==3);
    sw.tab=[](const YR_RuleSourceV1*,int* tab){*tab=0;return 1;};
    assert(!sw.base.delivery && Phase3Rules::ResolveTab(&sw,src,fallback)==0);
    sw.tab=[](const YR_RuleSourceV1*,int* tab){*tab=4;return 1;};
    assert(Phase3Rules::ResolveTab(&sw,src,fallback)==3);
    assert(Phase3Rules::ResolveTab(&sw,src,[]{return -1;})==1);
    Phase3Rules::BoundDelivery b{};
    YR_WeedPlanV1 v{sizeof(v),40,1,5,25,0.6};
    assert(Phase3Rules::ApplyWeeds(b,v) && b.rule.amount==40 && b.nearFrames==5 && b.farFrames==25);
    v.threshold=std::numeric_limits<double>::quiet_NaN();
    v.amount=90;
    assert(!Phase3Rules::ApplyWeeds(b,v) && b.rule.amount==40);
    v.threshold=1;
    v.near_frames=0;
    assert(!Phase3Rules::ApplyWeeds(b,v));
    YR_BuildPlansV1 plan{};
    plan.deploy=[](int,int,int* action){*action=YR_B2_DEPLOY_WAIT;return 1;};
    assert(B2::Deploy(&plan,1,2)==YR_B2_DEPLOY_WAIT && B2::Deploy(nullptr,1,2)==YR_B2_DEPLOY_SEARCH);
    YR_DeployStyleV1 art{};
    art.struct_size=sizeof(art);
    art.z=8192;
    assert(B2::Preview(art));
    art.z=-8193;
    assert(!B2::Preview(art));
    int drop=7;
    YR_SidebarConfigV2 cfg{};
    plan.crate=[](const YR_SidebarConfigV2*,const char*,int* value){*value=19;return 1;};
    assert(!B2::Crate(&plan,cfg,"test",drop) && drop==7);
    plan.crate=[](const YR_SidebarConfigV2*,const char*,int* value){*value=-1;return 1;};
    assert(B2::Crate(&plan,cfg,"test",drop) && drop==-1);
    auto resolve=[](const char* id){return *id=='A' ? 1 : *id=='B' ? 2 : -1;};
    B2::LimitInput input(resolve);
    auto emit=decltype(input)::Emit;
    YR_LimitPlanV1 group{sizeof(group),7,1,0};
    auto alt=[](int slot){return slot==1 ? 2 : 1;};
    assert(emit(&input,"A",2,4,0) && emit(&input,"B",3,2,1));
    assert(input.Finish(group,alt) && input.members.size()==2 && input.members[1].weight==2);
    assert(input.extras.size()==1 && input.extras[0].weight==3);
    B2::LimitInput explicitPair(resolve);
    assert(emit(&explicitPair,"A",1,4,0) && emit(&explicitPair,"B",3,4,0));
    assert(explicitPair.Finish(group,alt) && explicitPair.members.size()==2 && explicitPair.members[1].weight==3);
    B2::LimitInput bad(resolve);
    assert(emit(&bad,"A",1,4,0) && !emit(&bad,"A",1,4,0) && !bad.Finish(group,alt));
    B2::LimitInput missing(resolve);
    assert(!emit(&missing,"X",1,4,0) && !missing.Finish(group,alt));
    B2::LimitInput mismatch(resolve);
    assert(emit(&mismatch,"A",1,4,0) && emit(&mismatch,"B",1,5,0) && !mismatch.Finish(group,alt));
    std::puts("B23 tabs, weeds, blocked deploy, art, crates, group emission and aliases OK");
}
