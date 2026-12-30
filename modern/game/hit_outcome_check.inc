// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hit_outcome.h"
#include "game/engine_hit_watch.h"
#include "game/ecs/detection.h"

static void CheckHitOutcome()
{
    using Receipt=YR::ECS::HitOutcome;
    using Resume=Receipt::Resume;
    using Path=Receipt::Path;
    using Change=YR::Common::Combat::Change;
    struct Sink {
        std::string log;
        int hp=75,report=0,notified=0,hit=0,before=0,anger=0,blink=0;
        bool fatal=false,delay=false,positive=false,negative=false;
        Resume effect=Resume::Continue,after=Resume::Continue;
        int Health() const {return hp;}
        void Report(int n) {log+='r';report=n;}
        void Notify(int n) {log+='n';notified=n;}
        void Counters(int n,int old,bool lethal) {log+='c';hit=n;before=old;fatal=lethal;}
        void DelayHealing() {log+='h';}
        bool Effects() const {return true;}
        Resume Apply(bool d,bool heal) {log+='e';positive=d;negative=heal;return effect;}
        void Anger(int n) {log+='a';anger=n;}
        bool DelayDeath() {log+='d';return delay;}
        void Flash() {log+='f';}
        void Reveal(int n) {log+='v';blink=n;}
        bool Trigger(int n) const {return n==hit;}
        Resume AfterHit(int n) {log+='t';hit=n;return after;}
    } unit;
    const Receipt hit{{RESULT_LIGHT,{100,75,Change::Damage}},30,false,false};
    unit.hp=100;
    auto result=hit.Resolve(unit);
    Check(result.result==RESULT_LIGHT && result.path==Path::Survivor && unit.log=="rncheafvt" &&
        unit.report==25 && unit.notified==25 && unit.hit==25 && unit.before==100 && !unit.fatal &&
        unit.positive && !unit.negative && unit.anger==30 && unit.blink==60,
        "E8 restored hull keeps the committed loss, damage input and downstream trigger order distinct");
    unit={};
    const Receipt heal{{RESULT_NONE,{30,60,Change::Heal}},-50,true,false};
    result=heal.Resolve(unit);
    Check(result.path==Path::Survivor && result.result==RESULT_NONE && unit.log=="rcea" &&
        unit.hit==-30 && !unit.positive && unit.negative && !unit.notified,
        "E8 healing feeds negative charge and hit accounting without damage notification");
    unit={};
    const Receipt blocked{{RESULT_NONE,{60,60,Change::Set}},0,false,false};
    result=blocked.Resolve(unit);
    Check(unit.log=="rcea" && !unit.hit && !unit.positive && !unit.negative,
        "E8 zero HP change is reported without a damage or heal delta");
    unit={};
    unit.hp=0;
    const Receipt dead{{RESULT_DESTROYED,{10,0,Change::Damage}},100,false,false};
    result=dead.Resolve(unit);
    Check(result.path==Path::Death && result.result==RESULT_DESTROYED && unit.log=="rncadf" &&
        unit.fatal && unit.hit==10 && unit.before==10,"E8 death receives only remaining HP as loss");
    unit={};
    unit.hp=0;unit.delay=true;
    result=dead.Resolve(unit);
    Check(result.path==Path::Stop && result.result==RESULT_ALREADY_DESTROYED && unit.log=="rncad",
        "E8 delayed building is settled before returning without explosion, flash or reaction");
    unit={};
    const Receipt removed{{RESULT_ALREADY_DESTROYED,{5,0,Change::Damage}},5,false,false};
    result=removed.Resolve(unit);
    Check(result.path==Path::Stop && unit.log.empty(),"E8 invalid receipt never emits a second event");
    unit={};
    unit.effect=Resume::Transferred;
    result=hit.Resolve(unit);
    Check(result.path==Path::Stop && result.result==RESULT_LIGHT && unit.log=="rnche",
        "E8 transferred driver cannot receive outer hostility or reaction orders");
    unit={};
    unit.effect=Resume::Removed;
    result=hit.Resolve(unit);
    Check(result.path==Path::Stop && result.result==RESULT_ALREADY_DESTROYED && unit.log=="rnche",
        "E8 lethal driver callback stops the old hit");
    unit={};
    unit.after=Resume::Transferred;
    auto forced=hit;
    forced.forced=true;
    result=forced.Resolve(unit);
    Check(result.path==Path::Stop && result.result==RESULT_LIGHT && unit.log=="rnchafvt",
        "E8 forced hit skips effect but cannot order a transferred survivor");
    unit={};
    unit.after=Resume::Removed;
    result=hit.Resolve(unit);
    Check(result.path==Path::Stop && result.result==RESULT_ALREADY_DESTROYED && unit.log=="rncheafvt",
        "E8 after-hit removal cannot trigger retaliation or a second death");
    Check(Receipt::Delay(10,0.5,128.,64)==7 && Receipt::Delay(10,1.5,128.,64)==12 &&
        Receipt::Delay(10,0.5,0.,64)==10 && Receipt::Delay(10,0.5,-1.,64)==10,
        "E8 fractional distance delays truncate once, invalid spread retains base duration");
    Check(Receipt::Delay(INT_MAX,4.,128.,128)==INT_MAX && Receipt::Delay(20,0.5,128.,0)==20 &&
        Receipt::Anger(200,3,9)==66 && Receipt::Anger(10,-3,7)==-4 &&
        !Receipt::Anger(100,20,0) && Receipt::Anger(INT_MAX,INT_MAX,1)==INT_MAX,
        "E8 receipt conversions preserve native truncation and bound overflow or zero health divisors");
}

static void CheckNativeHitOutcome()
{
    using YR::Common::Combat::Engine::HitSource;
    HouseTypeClass blue("HIT_BLUE"),red("HIT_RED");
    HouseClass owner(&blue),enemy(&red);
    UnitTypeClass type("HIT_UNIT");
    type.MaxStrength=type.Cost=100;
    type.DamageSound=-1;
    type.CanDisguise=true;
    type.PermaDisguise=false;
    type.Healing.CombatDelay=33;
    WarheadTypeClass wh("HIT_RECEIPT");
    struct Subject final : UnitClass {
        int reveals=0;
        void ClearDisguise() override {++reveals;Disguised=false;}
        void Do_Shimmer() override {}
        ~Subject() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
    } target,sender;
    target.Class=sender.Class=&type;
    target.House=&owner;
    sender.House=&enemy;
    target.Strength=sender.Strength=100;
    target.IsActive=sender.IsActive=true;
    target.Disguised=true;
    target.CurrentMission=MISSION_NONE;
    struct Spy final : InfantryClass {
        ~Spy() override {House=nullptr;IsInLimbo=true;}
    } spy;
    spy.House=&owner;
    spy.Disguised=true;
    Check(!target.IsDisguisedAs(nullptr) && !spy.IsDisguisedAs(nullptr) &&
        !target.IsClearlyVisibleTo(nullptr) && !spy.IsClearlyVisibleTo(nullptr),
        "E8 no local viewer makes neither vehicle nor infantry read a nonexistent sensor slot");
    int queries=0;
    auto covered=[&](HousesType) {++queries;return true;};
    auto exposed=[&](HousesType) {++queries;return false;};
    target.DisguisedAsHouse=&owner;
    Check(!YR::ECS::Detection::Fooled(target,&owner,exposed) &&
        !YR::ECS::Detection::Fooled(target,&enemy,exposed) && !queries,
        "E8 owner and implausible disguise avoid a map lookup");
    target.DisguisedAsHouse=&enemy;
    Check(!YR::ECS::Detection::Fooled(target,&enemy,covered) &&
        YR::ECS::Detection::Fooled(target,&enemy,exposed) && queries==2,
        "E8 only a matching enemy disguise consults the sensor cell once");
    target.DisguisedAsHouse=nullptr;
    int damage=11;
    auto result=target.TechnoClass::Take_Damage(damage,0,&wh,nullptr,true,true,nullptr);
    Check(result==RESULT_LIGHT && target.Strength==89 && target.reveals==1 && !target.Disguised &&
        int(target.InfantryBlinkTimer)==22 && int(target.SelfHealDelay)==33,
        "E8 native hit breaks temporary disguise and delays recovery exactly once");
    target.Disguised=true;
    type.PermaDisguise=true;
    target.SelfHealDelay=7;
    damage=-5;
    result=target.TechnoClass::Take_Damage(damage,0,&wh,nullptr,true,true,nullptr);
    Check(result==RESULT_NONE && target.Strength==94 && target.reveals==1 && target.Disguised &&
        int(target.SelfHealDelay)==7,"E8 native healing does not restart combat delay");
    damage=10;
    result=target.TechnoClass::Take_Damage(damage,0,&wh,nullptr,true,true,nullptr);
    Check(result==RESULT_LIGHT && target.Strength==84 && target.reveals==1 && target.Disguised,
        "E8 permanent disguise survives native damage");

    TechnoClass* source=&sender;
    const HitSource initial(source);
    sender.House=&owner;
    initial.Refresh(source,target);
    Check(!source,"E8 captured shooter cannot transfer hostility or counter credit to the new owner");
    source=&sender;
    HouseClass* explicitKiller=&owner;
    initial.Refresh(source,target,&explicitKiller);
    Check(!source && explicitKiller==&owner,"E8 transfer cannot overwrite an explicit killer house");
    source=&sender;
    HouseClass* inherited=nullptr;
    initial.Refresh(source,target,&inherited);
    Check(!source && inherited==&enemy,"E8 transfer keeps implicit credit on the pre-capture house");
    sender.House=&enemy;
    source=&sender;
    sender.DestructionSettled=true;
    sender.Strength=1;
    initial.Refresh(source,target);
    Check(!source,"E8 delayed death with one placeholder HP cannot continue as an active shooter");
    source=&sender;
    const HitSource late(source);
    late.Refresh(source,target);
    Check(source==&sender,"E8 projectile may arrive after its shooter died before entry");
    sender.Strength=0;
    initial.Refresh(source,sender);
    Check(source==&sender,"E8 fatal self-hit retains its own source for the death path");
}
