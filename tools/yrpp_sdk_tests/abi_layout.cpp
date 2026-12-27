// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_catalog.hpp>
#include <cstdio>

int main() {
    static_assert(sizeof(void*)==8);
    static_assert(sizeof(YR_RenderDeviceInfoV1)==16);
    static_assert(sizeof(YR_RenderFrameV1)==96 && offsetof(YR_RenderFrameV1,device)==16 &&
        offsetof(YR_RenderFrameV1,width)==32 && offsetof(YR_RenderFrameV1,right)==48 &&
        offsetof(YR_RenderFrameV1,screen_width)==64 && offsetof(YR_RenderFrameV1,sun_ray_x)==80);
    static_assert(sizeof(YR_RenderParametersV1)==128);
    static_assert(sizeof(YR_RenderPassDescV1)==48 && offsetof(YR_RenderPassDescV1,inputs)==40);
    static_assert(sizeof(YR_SeasonalRenderPassV1)==64 && offsetof(YR_SeasonalRenderPassV1,pass)==0 &&
        offsetof(YR_SeasonalRenderPassV1,period)==48 && offsetof(YR_SeasonalRenderPassV1,rates)==56);
    static_assert(sizeof(YR_WeatherOptionsV1)==16 && sizeof(YR_WeatherPlanV1)==16 &&
        sizeof(YR_ImpactV1)==32 && sizeof(YR_AtmosphereV1)==16 &&
    sizeof(YR_WeatherRenderPassV1)==128 && offsetof(YR_WeatherRenderPassV1,season)==0 &&
        offsetof(YR_WeatherRenderPassV1,control)==80);
    std::puts("table\tservice\tabi\tsize\talign\tmember\toffset\tbytes");
#define YRPP_TABLE(T,Id,Role,Base,Sized,Versioned) \
    static_assert(std::is_standard_layout_v<T> && std::is_trivially_copyable_v<T>); \
    static_assert(alignof(T)<=8 && sizeof(T)>=sizeof(Base)); \
    std::printf("%s\t%s\t1\t%zu\t%zu\t-\t0\t%zu\n",#T,Id,sizeof(T),alignof(T),sizeof(Base));
#define YRPP_MEMBER(T,F) \
    static_assert(offsetof(T,F)+sizeof(T::F)<=sizeof(T)); \
    std::printf("%s\t%s\t1\t%zu\t%zu\t%s\t%zu\t%zu\n",#T,YRpp::Services::Contract<T>::id, \
        sizeof(T),alignof(T),#F,offsetof(T,F),sizeof(T::F));
#include <yrpp_contracts.inc>
#undef YRPP_MEMBER
#undef YRPP_TABLE
}
