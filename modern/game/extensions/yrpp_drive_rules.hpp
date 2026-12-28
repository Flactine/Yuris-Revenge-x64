// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_plans.h"
#include "yrpp_ini.hpp"
#include <type_traits>

// Value-only INI helpers for independent hosts and providers. No game pointers,
// callbacks or text are retained after the type is bound.
namespace YRpp::Drive {
inline bool Valid(const YR_DriveDynamicsV1& p) noexcept {
    if (p.struct_size!=sizeof(p) || p.enabled>1) return false;
    if (!p.enabled && !p.braking) return true;
    const auto& s=p.stages;
    if (!s[0] || s[0]>=s[1] || s[1]>=s[2] || s[2]>=10000 ||
        !p.braking || p.braking>10000 || !p.emergency || p.emergency>10000 ||
        p.uphill>40000 || p.downhill>40000) return false;
    for (int i=0;i<4;++i)
        if (!p.acceleration[i] || p.acceleration[i]>10000 || p.turn[i]>10000) return false;
    return true;
}

inline bool Basis(std::string_view text,uint32_t& result,uint32_t limit,bool zero=false) noexcept {
    const bool percent=!text.empty() && text.back()=='%';
    if (percent) text.remove_suffix(1);
    double x{};
    if (!Ini::Decimal(text,x) || x<0. || x>double(limit)/(percent ? 100. : 10000.)) return false;
    const auto points=uint32_t(x*(percent ? 100. : 10000.)+0.5);
    if (!zero && !points) return false;
    result=points;
    return true;
}

inline YR_DriveDynamicsV1 Dynamics(const YR_SidebarConfigV2& ini,const char* section,
                                      YR_DriveDynamicsV1 p={}) {
    p.struct_size=sizeof(p);
    const auto read=[&](const char* key,auto parse) {
        Ini::Read<192>(ini,section,key,YR_INI_RULES,YR_INI_MAP,parse);
    };
    read("AdvancedDrive.DynamicSpeed",[&](auto s){return Ini::Boolean(s,p.enabled);});
    // Preserve authored parameters if a subsequent map layer enables the model.
    if (!p.braking) p={sizeof(p),p.enabled,{1200,700,400,200},{3000,6000,8000},{8500,6000,3000,0},1000,2500,0,0};
    const auto list=[&]<size_t N>(const char* key,uint32_t (&out)[N],bool zero) {
        read(key,[&](std::string_view s) {
            std::array<uint32_t,N> a{};
            uint32_t count{};
            if (!Ini::List(s,a,count,[&](auto v,auto& n){return Basis(v,n,10000,zero);}) || count!=N)
                return false;
            if constexpr (N==3) if (a[0]>=a[1] || a[1]>=a[2] || a[2]>=10000) return false;
            std::memcpy(out,a.data(),sizeof(out));
            return true;
        });
    };
    list("AdvancedDrive.Acceleration",p.acceleration,false);
    list("AdvancedDrive.Acceleration.Stages",p.stages,false);
    list("AdvancedDrive.TurnSpeed",p.turn,true);
    read("AdvancedDrive.Braking",[&](auto s){return Basis(s,p.braking,10000);});
    read("AdvancedDrive.Braking.Emergency",[&](auto s){return Basis(s,p.emergency,10000);});
    read("AdvancedDrive.Uphill",[&](auto s){return Basis(s,p.uphill,40000);});
    read("AdvancedDrive.Downhill",[&](auto s){return Basis(s,p.downhill,40000);});
    return p;
}
inline bool Valid(const YR_DrivePlanV1& p) noexcept {
    return p.struct_size==sizeof(p) && (p.enabled|p.reverse|p.face|p.hover|p.sink|p.spin|p.tilt)<=1 &&
           unsigned(p.range)<=131072 && unsigned(p.minimum)<=131072 &&
           unsigned(p.duration)<=1000000 && p.height>=-1 && p.height<=2048 &&
           p.ratio>=0 && p.ratio<=4 && (p.damp==-1 || (p.damp>=0 && p.damp<=1)) &&
           (p.bob==-1 || (p.bob>=0 && p.bob<=120));
}

inline YR_DrivePlanV1 Parameters(const YR_SidebarConfigV2& ini,const char* section,
                                 YR_DrivePlanV1 p={}) {
    if (p.struct_size!=sizeof(p)) p={sizeof(p),0,1,1,0,1,1,1,4096,640,150,-1,.85,-1.,-1.};
    const auto read=[&](const char* key,auto parse) {
        Ini::Read<128>(ini,section,key,YR_INI_RULES,YR_INI_MAP,parse);
    };
    read("Locomotor",[&](std::string_view text) {
        if (text.empty()) return false;
        const auto matches=[&](std::string_view name) {
            return text.size()==name.size() && !_strnicmp(text.data(),name.data(),name.size());
        };
        p.enabled=matches("AdvancedDrive") || matches("{4A582751-9839-11D1-B709-00A024DDAFD1}");
        return true;
    });
    const auto flag=[&](const char* key,uint32_t& dest) {
        read(key,[&](auto v) {return Ini::Boolean(v,dest);});
    };
    const auto integer=[&](const char* key,int32_t& dest,int lo,int hi) {
        read(key,[&](auto v) {
            int32_t x{};
            if (!Ini::Integer(v,x) || x<lo || x>hi) return false;
            dest=x;
            return true;
        });
    };
    const auto number=[&](const char* key,auto& dest,double hi,double scale=1.,bool inherit=false) {
        read(key,[&](std::string_view v) {
            const bool percent=!v.empty() && v.back()=='%';
            if (percent) v.remove_suffix(1);
            double x{};
            if (!Ini::Decimal(v,x)) return false;
            if (percent) x/=100.;
            if (x>hi || (x<0 && !(inherit && x==-1))) return false;
            dest=static_cast<std::remove_reference_t<decltype(dest)>>(x*scale);
            return true;
        });
    };
    flag("AdvancedDrive.Reverse",p.reverse);
    flag("AdvancedDrive.Reverse.FaceTarget",p.face);
    number("AdvancedDrive.Reverse.FaceTargetRange",p.range,512,256.);
    number("AdvancedDrive.Reverse.MinimumDistance",p.minimum,512,256.);
    integer("AdvancedDrive.Reverse.RetreatDuration",p.duration,0,1000000);
    number("AdvancedDrive.Reverse.Speed",p.ratio,4);
    flag("AdvancedDrive.Hover",p.hover);
    flag("AdvancedDrive.Hover.Sink",p.sink);
    flag("AdvancedDrive.Hover.Spin",p.spin);
    flag("AdvancedDrive.Hover.Tilt",p.tilt);
    number("AdvancedDrive.Hover.Height",p.height,2048,1.,true);
    number("AdvancedDrive.Hover.Dampen",p.damp,1,1.,true);
    number("AdvancedDrive.Hover.Bob",p.bob,120,1.,true);
    return p;
}
} // namespace YRpp::Drive
