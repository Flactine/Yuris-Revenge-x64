// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/yrpp_b2_team.h"
#include <cassert>
#include <cstdio>
using namespace GameExtensions;
int main() {
    static_assert(offsetof(YR_TeamPlansV1,target)==sizeof(YR_AIPlansV1));
    YR_TeamPlansV1 p{};
    assert(B2::Target(nullptr,27).neutral==2 && B2::Target(nullptr,8).neutral==1);
    assert(B2::Target(&p,40).neutral==0);
    p.target=[](int,YR_TargetPlanV1* out){out->predicate=YR_B2_DEPLOY_FACTORY;out->neutral=1;return 1;};
    assert(B2::Target(&p,700).predicate==38);
    p.target=[](int,YR_TargetPlanV1* out){out->predicate=1;out->weapon_scale=65;return 1;};
    assert(B2::Target(&p,15).predicate==15);
    assert(B2::Sampling(&p,10000,1,1)==YR_B2_SAMPLE_TYPE && !B2::Sampling(&p,10050,1,0));
    p.sample=[](int,int,int,int* m){*m=YR_B2_SAMPLE_OBJECT;return 1;};
    assert(B2::Sampling(&p,10000,1,1)==YR_B2_SAMPLE_OBJECT);
    p.retry_frames=[](int,int left,int* v){*v=left;return 1;};
    assert(B2::Retry(&p,10000,3)==3 && B2::Retry(&p,10050,-1)==30);
    int draws=0;
    auto draw=[&](){++draws;return 0;};
    assert(B2::Enemy(&p,2,draw)==0 && draws==1);
    p.enemy=[](int,int* mode){*mode=1;return 1;};
    assert(B2::Enemy(&p,2,draw)==1 && draws==1);
    int reward=10;
    p.reward=[](int amount,int* v,int* keep){*v=amount/2;*keep=amount/2;return 1;};
    assert(B2::Award(&p,reward)==5 && reward==5);
    assert(B2::Award(nullptr,reward)==5 && !reward);
    bool repeat=false,guard=true;
    p.timeout=[](int,int* r,int* g){*r=1;*g=0;return 1;};
    B2::Timeout(&p,-15,repeat,guard);
    assert(repeat && !guard);
    p.timeout=[](int,int* r,int* g){*r=0;*g=2;return 1;};
    B2::Timeout(&p,15,repeat,guard);
    assert(repeat && !guard);
    std::puts("B21 target, sampling, retry, enemy RNG, reward and timeout fallback OK");
}
