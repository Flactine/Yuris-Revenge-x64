// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/armor_damage.h"
#include <limits>

static void CheckArmorDamage()
{
    using YR::ECS::ArmorHit;
    using YR::ECS::ArmorProfile;
    ArmorProfile profile{1.f,.5f,2.5,500};
    int reads=0;
    auto read=[&] {++reads;return profile;};
    Check(ArmorHit{-101,7}.Resolve(read)==-101 && !ArmorHit{-101,8}.Resolve(read) && !reads,
          "E8 legacy repair bypasses profile and stops at distance eight");
    Check(ArmorHit{15,128}.Resolve(read)==27 && reads==1,
          "E8 truncate single-precision falloff before double armor scaling");
    Check(ArmorHit{-15,128,true}.Resolve(read)==-27 && reads==2,
          "E8 signed falloff truncates toward zero twice");
    Check(ArmorHit{15,256}.Resolve(read)==17 && ArmorHit{15,0}.Resolve(read)==37,
          "E8 falloff endpoints use percent-at-max and full center power");
    Check(ArmorHit{15,768}.Resolve(read)==0 && ArmorHit{-15,768,true}.Resolve(read)==17,
          "E8 extrapolation clamps ordinary negative base only");
    profile={0.f,0.f,-1.25,50};
    Check(ArmorHit{11,999}.Resolve(read)==-13 && ArmorHit{-11,999,true}.Resolve(read)==13,
          "E8 zero spread skips falloff and retains signed armor multipliers");
    Check(ArmorHit{-200,64,true}.Resolve(read)==50 && ArmorHit{200,64}.Resolve(read)==-250,
          "E8 MaxDamage is an upper bound after armor, not an absolute limit");
    profile={1.f/512.f,0.f,1.,500};
    Check(ArmorHit{31,32}.Resolve(read)==31,"E8 sub-lepton spread truncates to zero");
    profile={.5f,0.f,1.,500};
    Check(ArmorHit{31,64}.Resolve(read)==15 && ArmorHit{31,128}.Resolve(read)==0,
          "E8 fractional cell spread converts to leptons before interpolation");
    profile={1.f,1.f,1.,INT_MAX};
    Check(ArmorHit{16777217,200}.Resolve(read)==16777217,
          "E8 constant falloff preserves integer precision beyond float mantissa");
    profile={1.f,1.5f,.5,500};
    Check(ArmorHit{100,256}.Resolve(read)==75,"E8 percent-at-max may amplify the edge");
    profile={1.f,1.f,4.,500};
    Check(ArmorHit{INT_MIN,0,true}.Resolve(read)==-INT_MAX &&
          ArmorHit{INT_MIN,0}.Resolve(read)==INT_MIN,
          "E8 signed policy saturates without negating INT_MIN, legacy repair remains exact");
    profile.versus=std::numeric_limits<double>::quiet_NaN();
    Check(!ArmorHit{-5,0,true}.Resolve(read),"E8 invalid signed armor multiplier produces zero");
    profile={1.f,0.f,1.,500};
    Check(ArmorHit{-1,INT_MIN,true}.Resolve(read)==-8388609,
          "E8 signed falloff widens span minus distance before converting to float");

    profile.percentAtMax=.5f;
    int order=0;
    auto adjust=[&](int value) {order=order*10+1;return -value;};
    auto policy=[&](int value) {order=order*10+2;return value==-100;};
    auto hit=ArmorHit::Adjust(100,128,adjust,policy);
    Check(order==12 && hit.signedScale && hit.Resolve(read)==-75,
          "E8 signed policy sees replacement amount after armor callback");
    order=0;
    hit=ArmorHit::Adjust(-100,128,adjust,policy);
    Check(order==1 && !hit.signedScale && hit.Resolve(read)==75,
          "E8 replacement positive amount skips signed policy");
    order=0;
    hit=ArmorHit::Adjust(10,128,[&](int) {++order;return 0;},policy);
    Check(order==1 && !hit.signedScale && !hit.Resolve(read),
          "E8 zero replacement cannot enter signed policy");
    order=0;
    reads=0;
    hit=ArmorHit::Adjust(10,8,adjust,policy);
    Check(order==12 && !hit.signedScale && !hit.Resolve(read) && !reads,
          "E8 declined negative scaling restores legacy repair radius");
}
