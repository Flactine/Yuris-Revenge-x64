// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Recya 314a8b2 ShieldClass.cpp:435-491, 764-1041.
// Exercise the same class the native Techno uses. A script never writes HP
// or a deadline to make an AI transition succeed.
#include "extensions/shield_class.h"
#include <cstdio>
#include <float.h>
int Frame;
int main() {
    using namespace GameExtensions::Shield;
    int failures=0;
    ShieldTypeClass r{100,5,25,45,7};
    ShieldClass s;
    auto check=[&](bool ok,const char* label) {
        std::printf("%s %s frame=%d hp=%d deadline=%d\n",ok?"PASS":"FAIL",label,Frame,s.HP,s.Deadline());
        if(!ok) ++failures;
    };
    struct Host {
        bool Respawned() { return true; }
        bool Healed() { return true; }
        bool Idle() { return true; }
    } host;
    auto tick=[&](int f,bool power=true,bool supplied=true) {
        Frame=f;
        s.AI(&r,power,supplied,host);
    };
    auto hit=[&](int raw,int armor,double absorb=1.,double pass=0.,double versus=1.) {
        int shown=0;
        return s.ReceiveDamage(&r,raw,armor,absorb,pass,1.,versus,1.,INT_MIN,INT_MAX,shown);
    };
    s.Initialize(40);
    check(hit(3,3,.5,.5)==1 && s.HP==39,"truncate both fractions");
    s.Initialize(80);
    check(!hit(-45,-45) && s.HP==100,"repair without spill");
    check(hit(-7,-7)==-7 && s.HP==100,"full shield passes repair");
    s.Initialize(15);
    check(hit(22,22)==7 && !s.HP,"break and overflow");
    s.Initialize(5);
    int clamped=0;
    check(s.ReceiveDamage(&r,10,-10,1.,0.,1.,-1.,1.,5,INT_MAX,clamped)==15 && !s.HP && clamped==5,
          "negative verses with minimum forcing break uses unclamped -10 and signed divisor");
    const auto previous=_controlfp(0,0);
    _controlfp(_RC_CHOP,_MCW_RC);
    volatile int incoming=40,adjusted=30;
    s.Initialize(27);
    int hull=hit(incoming,adjusted,1.,0.,.75);
    _controlfp(previous,_MCW_RC);
    check(hull==4 && !s.HP,"overflow multiplies before division");
    r.SelfHealing=-30; r.SelfHealing_Rate=4;
    s.Initialize(100);
    tick(11);
    check(s.HP==70 && s.Deadline()==15,"drain starts at full health");
    s.Initialize(50);
    tick(11); tick(15);
    check(!s.HP && s.Deadline()==22,"drain breaks then schedules respawn");
    r.SelfHealing=15; r.SelfHealing_Rate=0;
    s.Initialize(10);
    tick(0);
    check(s.HP==25,"zero rate first legal update");
    tick(1);
    check(s.HP==40 && s.Timers.SelfHealing.IsTicking() && s.Deadline()==1,"zero rate advances across frame zero");
    r.SelfHealing=5; r.SelfHealing_Rate=45;
    s.Initialize(10); tick(0);
    check(s.HP==15 && s.Deadline()==45,"legacy first AI resumes at zero remaining");
    s.Initialize(90); tick(0); tick(45);
    check(s.HP==100 && s.Deadline()==90,"exact fill retains the next cycle");
    Frame=60; hit(10,10); s.SetSelfHealingRestartInCombat(&r);
    tick(89); check(s.HP==90,"no premature heal after damage");
    tick(90); check(s.HP==95,"RestartInCombat=no keeps F90");
    r.Respawn=150; r.SelfHealing=0;
    s.Initialize(0); tick(45);
    check(s.HP==150,"absolute respawn without healing is not capped");
    r.SelfHealing=5; r.Respawn=25;
    s.Initialize(50); tick(0);
    s.SetSelfHealing(&r,20,10,90,true,0,true);
    tick(20);
    check(s.Deadline()==35 && s.Timers.SelfHealing.StartTime==0,"expiry writes TimeLeft only");
    tick(35);
    check(s.HP==60,"expiry uses base amount");
    s.SetSelfHealing(&r,0,0,-1,false,-1,true);
    check(s.Deadline()==125,"reset reuses the last WH rate");
    s.SetRespawn(&r,60,70,30,true,25,false,1,2);
    s.SetSelfHealing(&r,10,12,90,true,20,true);
    hit(99,99); s.SetRespawnRestartInCombat(&r); s.SetSelfHealingRestartInCombat(&r);
    tick(36,false); tick(46,false);
    check(s.Timers.Respawn_CombatRestart.InProgress() && s.Timers.SelfHealing_CombatRestart.InProgress()
        && s.Timers.Respawn_WHModifier.InProgress() && !s.Timers.SelfHealing_WHModifier.HasStarted()
        && !s.Timers.SelfHealing.HasStarted() && !s.Timers.Respawn.HasStarted(),"independent six-clock state while disabled");
    tick(60); tick(89);
    check(!s.HP && s.Deadline()==90,"combat restart precedes respawn");
    tick(90);
    check(s.HP==70 && s.Deadline()==135,"respawn and healing restart in the same AI");
    // The old extension evaluates rate ratios in binary64 at nearest.
    // Only then does it truncate, retaining the original StartTime.
    volatile int oldRate=90,newRate=9,expiryRate=27;
    _controlfp(_RC_CHOP,_MCW_RC);
    Frame=0;
    r.SelfHealing_Rate=r.Respawn_Rate=oldRate;
    s.Initialize(10); tick(0);
    s.SetSelfHealing(&r,50,10,newRate,false,0,false);
    check(s.Deadline()==9,"heal rate 9/90 * 90 retains all nine frames");
    s.Initialize(0);
    s.SetRespawn(&r,0,0,-1,false,-1,true,0,0);
    s.SetRespawn(&r,50,25,newRate,false,0,false,1,2);
    check(s.Deadline()==9,"respawn rate 9/90 * 90 retains all nine frames");
    r.SelfHealing_Rate=r.Respawn_Rate=expiryRate;
    s.Initialize(10);
    s.SetSelfHealing(&r,10,10,oldRate,false,0,true);
    tick(10);
    check(s.Deadline()==24 && s.Timers.SelfHealing.StartTime==0,"heal expiry 27/90 * 80");
    Frame=0;
    s.Initialize(0);
    s.SetRespawn(&r,10,25,oldRate,false,0,true,1,2);
    tick(10);
    check(s.Deadline()==24 && s.Timers.Respawn.StartTime==0,"respawn expiry 27/90 * 80");
    check((_controlfp(0,0)&_MCW_RC)==_RC_CHOP,"rate updates preserve host rounding");
    _controlfp(previous,_MCW_RC);
    return failures ? 1:0;
}
