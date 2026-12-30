// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/combat_art.h"

static void CheckCombatArt()
{
    using YR::ECS::CombatArt;
    using YR::ECS::CombatLight;
    using Source=CombatArt::Source;
    Check(CombatArt::Magnitude(INT_MIN)==INT_MAX && CombatArt::Magnitude(-42)==42 &&
          CombatArt::Magnitude(0)==0,"E8 combat animation magnitude saturates at INT_MIN");
    Check(CombatArt::Band(24,25,2)==0 && CombatArt::Band(25,25,2)==1 &&
          CombatArt::Band(INT_MAX,25,2)==1,"E8 explosion damage band boundary and saturation");
    Check(CombatArt::Band(INT_MAX,INT_MAX,4)==1 && CombatArt::Band(0,0,2)==-1 &&
          CombatArt::Band(1,25,0)==-1,"E8 art indexing avoids overflow and empty lists");

    int cells=0,heights=0;
    auto splash=[&](bool water,bool conventional,bool bridge,int z) {
        return CombatArt::SplashEligible(water,conventional,z,[&] {++cells;return bridge;},
            [&] {++heights;return 128;});
    };
    Check(!splash(false,true,false,0) && !splash(true,false,false,0) && !cells && !heights,
          "E8 non-splash impacts avoid map lookups");
    Check(!splash(true,true,true,0) && cells==1 && !heights,
          "E8 bridge suppresses splash before terrain height lookup");
    Check(splash(true,true,false,127) && !splash(true,true,false,128) && heights==2,
          "E8 splash excludes exact airburst ceiling");

    int draws=0;
    auto draw=[&](int lo,int hi) {++draws;return lo==0 ? hi : -1;};
    Check(CombatArt::Ground(99,true,2,true,draw).source==Source::Lightning &&
          CombatArt::Ground(99,false,0,true,draw).source==Source::None && !draws,
          "E8 lightning precedes EM and empty explosion lists skip random draws");
    const auto band=CombatArt::Ground(49,false,4,false,draw);
    Check(band.source==Source::Explosion && band.index==1 && !draws,
          "E8 normal explosion uses 25 damage bands");
    Check(CombatArt::Ground(1,false,1,true,draw).index==0 && draws==1 &&
          CombatArt::Ground(1,false,3,true,draw).index==2 && draws==2,
          "E8 EM picker invocation contract includes singleton");

    struct Asset {
        int End;
        bool image;
        bool Get_Image_Data() const {return image;}
    } a{0,false},b{-1,true},missing{-1,false};
    struct Assets {
        Asset* data[4];
        int Count() const {return 4;}
        Asset* operator[](int n) const {return data[n];}
    } types{{&a,&b,&missing,nullptr}};
    std::int32_t ids[]={1,0};
    draws=0;
    auto water=[&](int power,int count,int step,bool omit=false) {
        return CombatArt::Water(power,count,omit,ids,2,step,types,draw);
    };
    Check(water(17,3,0,true).source==Source::None && !draws,
          "E8 explicit splash omission suppresses native fallback");
    Check(water(9,0,10).index==1 && water(10,0,10).index==0 &&
          water(10,0,10).source==Source::Custom && !draws,"E8 plugin damage step selects resolved ID");
    Check(water(1,3,0).index==0 && draws==1,"E8 random water list picks once");
    ids[1]=2;
    const auto fallback=water(35,3,0);
    Check(fallback.source==Source::Splash && fallback.index==1 && draws==1,
          "E8 missing art at list tail rejects before sampling");
    ids[1]=3;
    Check(water(80,0,0).source==Source::None && draws==1,
          "E8 empty fallback keeps splash separate from ground explosions");
    ids[1]=-1;
    Check(water(34,2,0).index==0 && water(INT_MAX,2,0).index==1 && draws==1,
          "E8 negative animation ID falls back to saturated native splash index");

    Check(CombatLight::Size(1,.5f)==31 && CombatLight::Size(10,2.f)==63 &&
          CombatLight::Size(80,.001f)==0,"E8 explicit light scale bypasses damage minimum");
    Check(CombatLight::Size(-1,0.f)==21 && CombatLight::Size(120,-1.f)==30 &&
          CombatLight::Size(500,0.f)==63 && CombatLight::Size(INT_MAX,0.f)==21,
          "E8 automatic light size preserves native shift and limits");
    unsigned flags=0xDE;
    draws=0;
    Check(CombatLight::Style(-1,0.,true,flags,draw) && !CombatLight::Style(-1,0.,false,flags,draw) &&
          !CombatLight::Style(0,.5,true,flags,draw) && !CombatLight::Style(2,1.,true,flags,draw) &&
          !draws && flags==0xDE,"E8 light defaults and certain skip leave flags and randomness untouched");
    int sample=499999;
    auto local=[&](int lo,int hi) {++draws;return lo==0 && hi==999999 ? sample : -1;};
    Check(!CombatLight::Style(2,.5,true,flags,local) && flags==0xDE && draws==1,
          "E8 skipped flash does not rewrite flags");
    sample=500000;
    Check(CombatLight::Style(2,.5,false,flags,local) && flags==0xD1 && draws==2,
          "E8 probability boundary accepts and rewrites only low nibble");

    int flashes=0;
    auto style=[](bool detail,bool,unsigned&) {return detail;};
    auto flash=[&](unsigned mask) {++flashes;return mask!=1;};
    Check(CombatLight::Select(99,0.f,0x10,true,false,style,flash).size<0 &&
          CombatLight::Select(99,0.f,0,false,true,style,flash).size<0 && !flashes,
          "E8 detail or frame rate rejection skips the flash callback");
    Check(CombatLight::Select(99,0.f,2,false,false,style,flash).size==24 && flashes==1,
          "E8 low flag bits bypass native detail gate");
    auto rewrite=[](bool,bool,unsigned& mask) {mask=1;return true;};
    Check(CombatLight::Select(99,0.f,14,true,true,rewrite,flash).size<0 && flashes==2,
          "E8 final flash veto sees style-adjusted flags");
    Check(CombatLight::Select(99,.001f,0,true,true,style,flash).size==0 && flashes==3,
          "E8 zero-size scaled light is distinct from rejected light");
}
