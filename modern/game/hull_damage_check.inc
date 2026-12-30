// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hull_damage.h"

static void CheckHullDamage()
{
    using YR::ECS::HullDamage;
    using Severity=HullDamage::Severity;
    struct Victim {
        int hp=100,maximum=100;
        bool cull=false,immortal=false,canCrawl=false;
        std::string log;
        bool Cull() {log+='C';return cull;}
        bool PreventKill() {log+='P';return immortal;}
        void Set(int value) {hp=value;log+=value ? 'H' : '0';}
        bool CanCrawl() {log+='?';return canCrawl;}
        int Maximum() const {return maximum;}
        void Explode() {log+=hp==0 ? 'X' : '!';}
        void Crawl() {log+=hp>0 ? 'R' : '!';}
    } unit;
    auto resolve=[&](int amount,bool forced=false) {
        unit.log.clear();
        return HullDamage::Resolve(unit,amount,unit.hp,unit.maximum,.25,forced);
    };
    Check(resolve(50).severity==Severity::Light && unit.log=="C",
          "E8 landing on half health does not cross it");
    Check(resolve(51).severity==Severity::Half,"E8 crossing half reports yellow");
    Check(resolve(75).severity==Severity::Half,"E8 landing on red retains yellow");
    Check(resolve(76).severity==Severity::Major,"E8 crossing both thresholds reports red only");
    unit.hp=50;
    Check(resolve(1).severity==Severity::Half,"E8 dropping below half from exact half reports yellow");
    unit.hp=25;
    Check(resolve(1).severity==Severity::Light,"E8 exact red start is not above red");
    unit.hp=26;
    Check(resolve(2).severity==Severity::Major,"E8 strict red crossing from yellow");
    unit.maximum=99;
    unit.hp=49;
    Check(resolve(1).severity==Severity::Half,"E8 odd maximum uses native integer half");
    unit.hp=25;
    Check(resolve(1).severity==Severity::Major,"E8 fractional red threshold is not rounded");

    unit={};
    unit.cull=true;
    auto hit=resolve(2);
    Check(hit.amount==100 && !hit.remaining && unit.log=="CP",
          "E8 successful cull checks kill protection after raising damage");
    unit.immortal=true;
    hit=resolve(2);
    Check(hit.amount==99 && hit.remaining==1 && unit.log=="CP",
          "E8 kill suppression applies to culling");
    hit=resolve(INT_MAX);
    Check(hit.remaining==1 && unit.log=="P","E8 natural lethal damage skips cull roll");
    unit.hp=1;
    hit=resolve(1);
    Check(!hit.amount && hit.remaining==1 && hit.severity==Severity::Light,
          "E8 protected one-health target loses nothing");
    unit.canCrawl=true;
    hit=resolve(INT_MAX,true);
    Check(hit.amount==1 && !hit.remaining && unit.log.empty() &&
          hit.Commit(unit,true)==Severity::Light && unit.log=="0",
          "E8 forced overkill clamps to health and bypasses cull, protection and crawl");

    unit={};
    unit.hp=60;
    unit.canCrawl=true;
    hit=resolve(11);
    Check(hit.Commit(unit,false)==Severity::Half && unit.hp==49 && unit.log=="CH",
          "E8 nonlethal hit never queries crawl state");
    hit=resolve(49);
    Check(hit.Commit(unit,false)==Severity::Major && unit.hp==25 && unit.log=="P0?XHR",
          "E8 cyborg reaches zero, explodes, recovers and crawls in order");
    unit.canCrawl=false;
    hit=resolve(25);
    Check(hit.Commit(unit,false)==Severity::Light && !unit.hp && unit.log=="P0?",
          "E8 prone cyborg cannot recover twice");
    unit.maximum=3;
    unit.hp=1;
    unit.canCrawl=true;
    hit=resolve(1);
    Check(hit.Commit(unit,false)==Severity::Major && unit.hp==1,
          "E8 cyborg restoration has a one-health floor");
}
