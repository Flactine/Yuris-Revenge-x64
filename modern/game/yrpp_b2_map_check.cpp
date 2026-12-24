// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/yrpp_b2_map.h"
#include <cassert>
#include <cstdio>
using namespace GameExtensions;
int main() {
    static_assert(offsetof(YR_MapPlansV1,save)==sizeof(YR_WorldRulesV1));
    YR_MapPlansV1 p{};
    bool allies{},restart{};
    assert(B2::Anger(&p,606,allies)==YR_B2_ANGER_EDIT && !allies);
    assert(B2::Anger(nullptr,607,allies)==YR_B2_ANGER_CLEAR && allies);
    p.anger=[](int,int* op,int* a){*op=YR_B2_ANGER_CLEAR;*a=0;return 1;};
    assert(B2::Anger(&p,606,allies)==YR_B2_ANGER_CLEAR && !allies);
    assert(!B2::Radar(nullptr,false,1) && B2::Radar(&p,true,0));
    p.radar=[](int,int,int* yes){*yes=1;return 1;};
    assert(B2::Radar(&p,false,3) && !B2::Radar(&p,true,4));
    assert(B2::Banner(&p,802,restart)==YR_B2_BANNER_DELETE && !restart);
    p.banner=[](int,int* op,int* r){*op=YR_B2_BANNER_GLOBAL;*r=1;return 1;};
    assert(B2::Banner(&p,800,restart)==YR_B2_BANNER_GLOBAL && restart);
    assert(B2::Banner(&p,802,restart)==YR_B2_BANNER_DELETE && !restart);
    YR_BannerStyleV1 style{};
    style.struct_size=sizeof(style);
    assert(B2::ValidStyle(style));
    strcpy_s(style.shp,"../bad.shp");
    assert(!B2::ValidStyle(style));
    YR_ExportPlanV1 plan{};
    plan.struct_size=sizeof(plan);
    assert(B2::ValidExport(plan));
    strcpy_s(plan.local_name,"yrvars-test.ini");
    strcpy_s(plan.global_name,"yrvars-TEST.ini");
    assert(!B2::ValidExport(plan));
    strcpy_s(plan.global_name,"yrvars-2.ini");
    assert(B2::ValidExport(plan));
    strcpy_s(plan.global_name,"rulesmd.ini");
    assert(!B2::ValidExport(plan));
    strcpy_s(plan.global_name,"yrvars-..\\x.ini");
    assert(!B2::ValidExport(plan));
    std::memset(plan.global_name,'X',sizeof(plan.global_name));
    assert(!B2::ValidExport(plan));
    auto prior=[] {return true;};
    assert(B2::Save(&p,0,nullptr,nullptr,nullptr,prior));
    p.save=[](int id,const char*,void*,YR_PlanBoolV1,int* out){*out=id==0 ? 0 : 2;return 1;};
    assert(!B2::Save(&p,0,nullptr,nullptr,nullptr,prior));
    assert(B2::Save(&p,500,"key",nullptr,nullptr,prior));
    std::puts("B22 save, scoped filenames, order and banner validation OK");
}
