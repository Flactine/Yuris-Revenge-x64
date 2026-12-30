// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hit_reaction.h"

static void CheckHitReaction()
{
    using YR::ECS::HitReaction;
    struct Actor {
        std::string trace;
        bool human=false,withinSight=false,inRange=false,scatter=false,idle=true,mobile=true;
        bool green=true,driver=false;
        int slot=2;
        void Feedback() {trace+='v';}
        void DamageSound() {trace+='d';}
        void AlertBase() {trace+='b';}
        void RememberHostile() {trace+='h';}
        void Shimmer() {trace+='s';}
        bool AboveYellow() const {return green;}
        void ClearSmoke() {trace+='c';}
        void StartSmoke() {trace+='p';}
        bool DriverLost() const {return driver;}
        int Weapon() {trace+='w';return slot;}
        bool InRange(int weapon) {trace+=weapon==slot ? 'r' : '!';return inRange;}
        bool Human() const {return human;}
        bool Nearby() {trace+='n';return withinSight;}
        void Attack() {trace+='a';idle=false;}
        bool IdleFoot() const {return idle;}
        bool MobileForScatter() const {return mobile;}
        bool CanScatter() const {return scatter;}
        void Scatter() {trace+='x';}
    } unit;
    auto run=[&](ResultType result,bool heal=false) {HitReaction::Apply(unit,result,heal);};
    unit.scatter=true;
    run(RESULT_LIGHT);
    Check(unit.trace=="dbhscwra","E8 AI counterattack reuses its weapon and rechecks orders before scatter");
    unit={};unit.human=true;unit.green=false;
    run(RESULT_HALF);
    Check(unit.trace=="vhspwrn","E8 player counterattack outside sight falls back without automatic scatter");
    unit={};unit.human=unit.withinSight=true;unit.green=false;
    run(RESULT_MAJOR);
    Check(unit.trace=="hspwrna","E8 player within sight may return fire after red damage");
    unit={};unit.human=unit.scatter=true;
    run(RESULT_LIGHT);
    Check(unit.trace=="dbhscwrnx","E8 enabled scatter still applies after declining a distant counterattack");
    unit={};unit.slot=-1;
    run(RESULT_LIGHT);
    Check(unit.trace=="dbhscwx","E8 idle mobile AI may scatter without a valid weapon");
    unit={};unit.slot=-1;unit.human=true;
    run(RESULT_NONE);
    Check(unit.trace=="hscw","E8 manual units skip fallback scatter when disabled");
    unit={};unit.slot=-1;unit.scatter=true;unit.mobile=false;
    run(RESULT_MAJOR);
    Check(unit.trace=="hscw","E8 aircraft, movement and tether reject fallback scatter");
    unit={};unit.slot=-1;unit.idle=false;
    run(RESULT_HALF);
    Check(unit.trace=="vhscw","E8 existing attack or movement order blocks forced scatter");
    unit={};
    run(RESULT_NONE,true);
    Check(unit.trace=="hsc","E8 repair can clear smoke but cannot retaliate");
    unit={};unit.driver=true;
    run(RESULT_LIGHT);
    Check(unit.trace=="dbhsc","E8 driver loss cancels combat orders");
    unit={};
    run(RESULT_DESTROYED);
    run(RESULT_ALREADY_DESTROYED);
    Check(unit.trace.empty(),"E8 destroyed or replaced objects have no survivor reaction");
}

static void CheckNativeReturnFire()
{
    HouseTypeClass blue("FIRE_BLUE"),red("FIRE_RED");
    HouseClass owner(&blue),enemy(&red);
    UnitTypeClass type("RETURN_FIRE");
    type.CanRetaliate=true;
    type.MaxSpeed=MPHType(5);
    type.MovementRestrictedTo=LAND_NONE;
    type.MaxStrength=type.Cost=100;
    type.DamageSound=-1;
    WeaponTypeClass gun("FIRE_GUN");
    WarheadTypeClass hit("FIRE_HIT");
    gun.Attack=50;
    gun.AmbientDamage=0;
    gun.WarheadPtr=nullptr;
    struct Shooter final : UnitClass {
        WeaponDataStruct bank{};
        mutable int selections=0,checks=0,rangeSlot=-1,reads=0;
        int selected=0,commands=0,scatters=0;
        bool Is_Weapon_Equipped() const override {return true;}
        int What_Weapon_Should_I_Use(AbstractClass*) const override {
            ++selections;
            return selections==1 ? selected : 1;
        }
        const WeaponDataStruct* Get_Class_Weapon_Data(int index) const override {
            ++reads;
            return index==0 ? &bank : nullptr;
        }
        int GetFireErrorWithoutRange(AbstractClass*,int) const override {++checks;return FIRE_OK;}
        bool In_Range(AbstractClass*,int which) const override {rangeSlot=which;return true;}
        void Override_Mission(MissionType mission,AbstractClass* target,AbstractClass*) override {
            if (mission==MISSION_ATTACK && target) ++commands;
            TarCom=target;
        }
        void Scatter(const Coord&,bool,bool) override {++scatters;}
        void Do_Shimmer() override {}
        ~Shooter() override {TarCom=nullptr;Class=nullptr;House=nullptr;IsInLimbo=true;}
    } unit,attacker;
    unit.Class=attacker.Class=&type;
    unit.House=&owner;
    attacker.House=&enemy;
    unit.IsActive=attacker.IsActive=true;
    unit.Strength=attacker.Strength=100;
    unit.bank.Weapon=&gun;
    unit.CurrentMission=MISSION_NONE;
    const auto original=MissionControl[MISSION_GUARD].IsRetaliate;
    MissionControl[MISSION_GUARD].IsRetaliate=true;
    Check(!unit.Is_Allowed_To_Retaliate(&attacker,&hit) && !unit.selections,
        "E8 native mission gap cannot read a missing retaliation policy");
    unit.CurrentMission=MISSION_GUARD;
    Check(unit.Combat_Damage()==50 && !unit.Combat_Damage(1) && !unit.Combat_Damage(-2),
        "E8 sparse virtual weapons safely skip a missing bank and invalid direct slot");
    unit.selected=-1;
    Check(!unit.Is_Allowed_To_Retaliate(&attacker,&hit) && unit.selections==1 && !unit.checks,
        "E8 invalid retaliation slot never reaches Can_Fire");
    unit.selected=1;
    unit.selections=0;
    Check(!unit.Is_Allowed_To_Retaliate(&attacker,&hit) && unit.selections==1 && unit.checks==1,
        "E8 missing selected virtual weapon cannot issue a counterattack");
    unit.selected=unit.selections=unit.checks=0;
    int damage=10;
    const auto result=unit.TechnoClass::Take_Damage(damage,0,&hit,&attacker,true,true,nullptr);
    Check(result==RESULT_LIGHT && unit.Strength==90 && unit.selections==1 && unit.checks==1 &&
        unit.rangeSlot==0 && unit.commands==1 && unit.TarCom==&attacker && !unit.scatters,
        "E8 full native hit selects and validates one weapon for one counterattack");
    unit.TarCom=nullptr;
    MissionControl[MISSION_GUARD].IsRetaliate=original;
}
