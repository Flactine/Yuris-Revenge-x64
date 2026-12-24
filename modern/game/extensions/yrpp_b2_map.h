// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include <cstring>
#include <string_view>

namespace GameExtensions::B2 {
inline bool ExportName(const char (&field)[64]) {
    if (!*field) return true;
    if (!std::memchr(field,0,sizeof(field))) return false;
    const std::string_view name(field);
    return name.size()>11 && name.starts_with("yrvars-") && name.ends_with(".ini") &&
        name.substr(7,name.size()-11).find_first_not_of(
            "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")==name.npos;
}
inline bool ValidExport(const YR_ExportPlanV1& plan) {
    return plan.struct_size>=sizeof(plan) && unsigned(plan.enabled)<=1 &&
        ExportName(plan.local_name) && ExportName(plan.global_name) &&
        (!*plan.local_name || !*plan.global_name || _stricmp(plan.local_name,plan.global_name)!=0);
}
inline bool Asset(const char (&name)[128]) {
    return !name[127] && !std::strpbrk(name,"\\/:*?\"<>|\r\n") && !std::strstr(name,"..");
}
inline bool ValidStyle(const YR_BannerStyleV1& v) {
    return v.struct_size>=sizeof(v) && Asset(v.pcx) && Asset(v.shp) && Asset(v.palette) && !v.csf[127] &&
        unsigned(v.format)<=3 && v.rgb>=-1 && v.rgb<=0xffffff && unsigned(v.background)<=1 &&
        unsigned(v.refresh)<=1 && unsigned(v.clamp)<=1 && unsigned(v.horizontal)<=2 && unsigned(v.vertical)<=2;
}
inline int Banner(const YR_MapPlansV1* api,int id,bool& restart) {
    int32_t op=-1,reset=-1;
    restart=false;
    if (api && api->banner && api->banner(id,&op,&reset)==1 && unsigned(reset)<=1 &&
        (op==YR_B2_BANNER_SKIP || (id==802 ? op==YR_B2_BANNER_DELETE :
            op==YR_B2_BANNER_LOCAL || op==YR_B2_BANNER_GLOBAL))) {
        restart=reset!=0;
        return op;
    }
    return id==802 ? YR_B2_BANNER_DELETE : id==801 ? YR_B2_BANNER_GLOBAL : YR_B2_BANNER_LOCAL;
}
inline int Anger(const YR_MapPlansV1* api,int id,bool& allies) {
    int32_t op=-1,include=-1;
    if (api && api->anger && api->anger(id,&op,&include)==1 && unsigned(op)<=YR_B2_ANGER_SKIP &&
        unsigned(include)<=1) {
        allies=include!=0;
        return op;
    }
    allies=id==607;
    return allies ? YR_B2_ANGER_CLEAR : YR_B2_ANGER_EDIT;
}
inline bool Radar(const YR_MapPlansV1* api,bool human,int mode) {
    if (unsigned(mode)>3) return false;
    int32_t apply=-1;
    if (api && api->radar && api->radar(human,mode,&apply)==1 && unsigned(apply)<=1) return apply!=0;
    return human;
}
template<class Fallback>
bool Save(const YR_MapPlansV1* api,int id,const char* label,void* ctx,YR_PlanBoolV1 read,Fallback fallback) {
    int32_t enabled=-1;
    return api && api->save && api->save(id,label,ctx,read,&enabled)==1 && unsigned(enabled)<=1
        ? enabled!=0 : fallback();
}
}
