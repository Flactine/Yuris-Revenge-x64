// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/yrpp_b2_routes.h"
#include <cassert>
#include <cstdio>
using namespace GameExtensions::TechRoutes;
int main() {
    Choices choices(4);
    int calls=0, roll=0;
    auto draw=[&](int lo,int hi){assert(lo==0 && hi==99999999); ++calls; return roll;};
    auto legacy=[](const int*,uint32_t,int){return -1;};
    assert(!choices.Add(0,1) && !choices.Add(1,-1));
    assert(choices.Add(1,0) && choices.Add(2,25000000) && choices.Add(3,0));
    assert(!choices.Add(4,75000001) && !choices.Pick(draw,legacy) && !calls);
    assert(choices.Add(4,75000000));
    assert(choices.Pick(draw,legacy)==2);
    roll=24999999;
    assert(choices.Pick(draw,legacy)==2);
    roll=25000000;
    assert(choices.Pick(draw,legacy)==4);
    roll=99999999;
    assert(choices.Pick(draw,legacy)==4 && calls==4);
    auto overrideSlot=[](const int* bounds,uint32_t count,int value) {
        assert(count==4 && bounds[1]==25000000 && value==99999999);
        return 1;
    };
    assert(choices.Pick(draw,overrideSlot)==2);
    assert(choices.Pick(draw,[](auto...){return 2;})==4);
    assert(choices.Pick(draw,[](auto...){return 4;})==4 && calls==7);
    std::vector<uint32_t> slots{2,4}, flags{0,1,1};
    assert(Selected(slots,1,false)==4 && !Selected(slots,0,true) && !Selected(slots,-1,false));
    assert(!Listed(flags,-1) && !Listed(flags,0) && Listed(flags,1) && Listed(flags,2) && !Listed(flags,3));
    slots.clear();
    assert(!Selected(slots,1,false) && calls==7);
    YR_AIPlansV1 p{};
    assert(Rank(&p,2,3,4)==4 && Site(nullptr,2,3,4,0,true)==YR_B2_SKIP);
    p.root_rank=[](int,int,int,int* result){ *result=0; return 1; };
    assert(Rank(&p,2,3,4)==0 && Rank(&p,2,3,-1)==-1);
    p.route=[](const char*,const int*,uint32_t,int,int* slot){*slot=1;return 1;};
    assert(choices.Pick(draw,[&](auto... args){return PickSlot(&p,"TEST",args...);})==2 && calls==8);
    p.site=[](int,int,int,int,int,int* action){*action=YR_B2_SKIP;return 1;};
    assert(Site(&p,1,2,3,4,false)==YR_B2_SKIP && Site(nullptr,1,2,3,4,false)==YR_B2_COMMIT);
    YR_ExpansionPlanV1 plan{sizeof(plan),150,30,0,{4,-1,2,3,0}};
    assert(ValidPlan(plan));
    plan.order[1]=4;
    assert(!ValidPlan(plan));
    plan.order[1]=5;
    assert(!ValidPlan(plan));
    plan.order[1]=1;
    plan.retry=0;
    assert(!ValidPlan(plan));
    std::puts("B20 distribution, boundaries, one draw, selection fallback, whitelist OK");
}
