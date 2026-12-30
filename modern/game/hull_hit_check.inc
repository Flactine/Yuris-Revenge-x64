// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hull_hit.h"

static void CheckHullHit()
{
    using YR::ECS::HullHit;
    using Result=HullHit::Result;
    struct Target {
        bool relative{},techno=true,minimum{},broken{},removed{},evade{},expired{};
        int hp=60,max=100,armorResult=9,absorbed{},frames{};
        int armorInput{},shieldInput{},unscaled{},credit{},flash{};
        std::string order;
        bool Relative() const {return relative;}
        bool Techno() const {return techno;}
        int Convert(int amount) {order+='R';return amount*3;}
        int Armor(int amount) {order+='A';armorInput=amount;return armorResult;}
        bool BuildingMinimum() {order+='M';return minimum;}
        bool Absorb(int& amount,int raw) {
            order+='S';
            shieldInput=amount;
            unscaled=raw;
            amount-=absorbed;
            return broken;
        }
        bool FinishBreak() {order+='B';hp=41;max=88;return !removed;}
        bool ApplyEvasion(int& damage) {
            order+='E';
            if (evade) damage=0;
            return !expired;
        }
        int Health() const {return hp;}
        int Maximum() const {return max;}
        bool Heal(unsigned amount,int maximum) {
            order+='H';
            if (hp==maximum) return false;
            hp=amount>=unsigned(maximum-hp) ? maximum : hp+int(amount);
            return true;
        }
        bool Credit(int previous) {order+='C';credit=previous;return !removed;}
        int FlashDuration() const {return frames;}
        void Flash(int value) {order+='F';flash=value;}
    } t;
    int damage=0,before=0,maximum=0;
    auto hit=[&](int amount,int distance=0,bool forced=false) {
        damage=amount;
        before=t.hp;
        maximum=t.max;
        return HullHit::Resolve(t,damage,before,maximum,distance,forced);
    };
    t.relative=true;
    t.techno=false;
    Check(hit(12)==Result::Damage && t.order=="RASE" && t.armorInput==36 && t.unscaled==36 &&
          t.shieldInput==9 && damage==9,"E8 non-techno relative conversion precedes armor");
    t={};
    t.relative=true;
    Check(hit(12)==Result::Damage && t.order=="ASE" && t.armorInput==12,
          "E8 techno relative share is not converted twice");
    t={};
    t.minimum=true;
    t.armorResult=0;
    t.absorbed=1;
    Check(hit(12)==Result::Complete && t.order=="AMS" && t.shieldInput==1 && !damage,
          "E8 building minimum is consumed by shield without retry or evasion");
    t={};
    t.relative=t.minimum=true;
    t.armorResult=0;
    Check(hit(12)==Result::Complete && t.order=="AS" && !t.shieldInput && t.unscaled==12,
          "E8 zero relative result still offers unscaled hit to shield without minimum");
    t={};
    t.broken=true;
    t.absorbed=4;
    Check(hit(12)==Result::Damage && damage==5 && before==41 && maximum==88 && t.order=="ASBE",
          "E8 surviving break updates health and maximum before remaining damage");
    t={};
    t.broken=t.removed=true;
    Check(hit(12)==Result::Removed && t.order=="ASB" && before==60,
          "E8 break callback retirement skips health reread and evasion");
    t={};
    t.broken=true;
    t.absorbed=9;
    Check(hit(12)==Result::Complete && t.order=="ASB" && !damage,
          "E8 break still fires on full shield absorption");
    t={};
    t.broken=t.evade=true;
    t.absorbed=3;
    Check(hit(12)==Result::Complete && t.order=="ASBE" && !damage,
          "E8 evasion applies only to residual hull damage after break");
    t={};
    t.evade=t.expired=true;
    Check(hit(12)==Result::Removed && !damage,"E8 evasion effect retirement stops outer hit");
    t={};
    t.relative=true;
    Check(hit(-12,8)==Result::Complete && !damage && t.order.empty(),
          "E8 out-of-range relative repair skips armor and feedback");
    Check(hit(-12,7)==Result::Complete && damage==-9 && t.armorInput==12 && t.order=="AHCF" &&
          t.hp==69 && t.credit==60 && t.flash==7,"E8 repair scales magnitude then credits before flash");
    t={};
    t.armorResult=-9;
    t.frames=-1;
    Check(hit(15)==Result::Complete && t.order=="AHC" && t.hp==69,
          "E8 negative armor result heals without shield or disabled flash");
    t={};
    t.armorResult=-9;
    t.removed=true;
    Check(hit(-9)==Result::Removed && t.order=="AHC","E8 removal on repair credit skips flash");
    t={};
    t.relative=t.minimum=t.evade=true;
    Check(hit(12,0,true)==Result::Damage && damage==12 && t.order.empty(),
          "E8 forced hit bypasses relative conversion, armor, shield and evasion");
    t.frames=13;
    Check(hit(INT_MIN,100,true)==Result::Complete && t.hp==100 && t.order=="HCF" && t.flash==13,
          "E8 forced INT_MIN repair safely clamps to maximum");
    t.order.clear();
    Check(hit(-1,0,true)==Result::Complete && t.order=="H","E8 full health skips repair credit and flash");
    Check(HullHit::Negate(INT_MIN)==INT_MAX && HullHit::Negate(-4)==4,
          "E8 relative repair magnitude is representable for extreme damage");
}
