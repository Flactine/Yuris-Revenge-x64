// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/death_effects.h"

static void CheckDeathEffects()
{
    using YR::ECS::DeathEffects;
    struct Chain {
        std::string log;
        bool forced=false,wet=false,intercept=false,gate=true,explodes=true,permitted=true;
        bool replacement=false,inherit=true,cargo=true,site=true,fires=true;
        char invalid=0;
        bool Mark(char c) {log+=c;return invalid!=c;}
        bool Wreck() {return Mark('w');}
        bool AfterKill(int n) {return n==25 && Mark('a');}
        bool Revenge() {return Mark('r');}
        bool ReleaseChildren() {return Mark('c');}
        bool ForcedCargoLoss() const {return forced;}
        bool KillCargo() {return Mark('k');}
        void Remains() {Mark('o');}
        bool ReleaseSlaves() {return Mark('s');}
        void EndDrain() {Mark('d');}
        void WithdrawSlots() {Mark('x');}
        bool ReleaseControl() {return Mark('l');}
        void Sound() {Mark('v');}
        bool Disconnect() {return Mark('u');}
        void StopParticles() {Mark('p');}
        bool WaterImpact() const {return wet;}
        void Debris() {Mark('t');}
        bool Intercept() const {return intercept;}
        bool AllowExplosion() const {return gate;}
        bool Explodes() const {return explodes;}
        bool AllowWeapon() const {return permitted;}
        bool SelectReplacement() const {return replacement;}
        bool InheritCargoLoss() const {return inherit;}
        bool AllowCargoLoss() const {return cargo;}
        bool AllowReplacement() const {return site;}
        bool FireReplacement() {Mark('f');return fires;}
        bool Resume() const {return invalid!=log.back();}
        void FireNative() {Mark('n');}
        bool DetonateBomb() {return Mark('b');}
    } unit;
    const std::string order="warcosdxlvuptknb";
    Check(DeathEffects::Resolve(unit,25) && unit.log==order,
        "E8 wreck and kill reactions precede releases, slot withdrawal, explosion and bomb");
    for (char stop:std::string("warcsluknb")) {
        Chain removed;
        removed.invalid=stop;
        Check(!DeathEffects::Resolve(removed,25) && removed.log==order.substr(0,order.find(stop)+1),
            "E8 nested death removal stops at the callback that consumed the carrier");
    }
    unit={};
    unit.wet=unit.forced=true;
    Check(DeathEffects::Resolve(unit,0) && unit.log=="wckosdxlvupb",
        "E8 water impact still releases forced cargo and detonates the bomb without replaying kill triggers");
    unit={};
    unit.permitted=false;
    unit.replacement=true;
    Check(DeathEffects::Explosion(unit) && unit.log=="k",
        "E8 suppressed death weapon still inherits passenger loss");
    unit={};
    unit.explodes=false;
    unit.replacement=true;
    Check(DeathEffects::Explosion(unit) && unit.log=="f",
        "E8 replacement alone cannot kill passengers");
    unit.log.clear();
    unit.fires=false;
    Check(DeathEffects::Explosion(unit) && unit.log=="f",
        "E8 failed replacement without a native explosion cannot add one");
    unit.log.clear();
    unit.explodes=true;
    Check(DeathEffects::Explosion(unit) && unit.log=="kfn",
        "E8 failed replacement falls back once after cargo loss");
    unit.log.clear();
    unit.invalid='f';
    Check(!DeathEffects::Explosion(unit) && unit.log=="kf",
        "E8 carrier removed during replacement cannot also fire native weapon");
    unit={};
    unit.replacement=true;
    unit.site=unit.cargo=false;
    Check(DeathEffects::Explosion(unit) && unit.log.empty(),
        "E8 cargo and building vetoes suppress independent effects without fallback");
    unit={};
    unit.gate=false;
    Check(DeathEffects::Explosion(unit) && unit.log.empty(),"E8 explosion veto suppresses both native effects");
    unit.intercept=true;
    unit.explodes=unit.inherit=false;
    Check(DeathEffects::Explosion(unit) && unit.log=="n",
        "E8 intercept death bypasses explosion veto but respects passenger policy");

    int draws=0;
    std::vector<int> cells,piles;
    auto place=[&](int index,int amount) {cells.push_back(index);piles.push_back(amount);};
    YR::ECS::OreSpill::Scatter(5,[&]{++draws;return 2;},place);
    Check(draws==3 && cells==std::vector<int>{-1,2,7} && piles==std::vector<int>{2,2,1},
        "E8 spill caps the last pile and stops drawing once empty");
    cells.clear();
    draws=0;
    YR::ECS::OreSpill::Scatter(100,[&]{++draws;return 1;},place);
    Check(draws==9 && cells==std::vector<int>{-1,2,7,1,4,3,0,5,6},
        "E8 spill preserves the original nine-cell order even with surplus ore");
    cells.clear();
    draws=0;
    YR::ECS::OreSpill::Scatter(5,[&]{++draws;return 0;},place);
    YR::ECS::OreSpill::Scatter(0,[&]{++draws;return 1;},place);
    Check(draws==9 && cells.empty(),"E8 zero draws consume positions, empty cargo consumes no RNG");
}

static void CheckNativeDeathEffects()
{
    HouseTypeClass blue("DEATH_BLUE");
    HouseClass owner(&blue);
    UnitTypeClass type("DEATH_TEST");
    type.MaxStrength=type.Cost=100;
    type.DamageSound=-1;
    type.MaxDebris=0;
    type.IsExploding=type.TiberiumSpill=false;
    WarheadTypeClass hit("DEATH_HIT");
    struct Carrier final : UnitClass {
        int disconnects=0,stuns=0;
        bool removeOnRadio=false,removeOnStun=false;
        const WeaponDataStruct* Get_Class_Weapon_Data(int) const override {return nullptr;}
        void SendToEachLink(RadioMessageType command) override {
            if (command==RADIO_OVER_OUT) {
                ++disconnects;
                if (removeOnRadio) IsActive=false;
            }
        }
        void Stun() override {++stuns;if (removeOnStun) IsActive=false;}
        void Do_Shimmer() override {}
        ~Carrier() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
    };
    auto destroy=[&](Carrier& unit) {
        unit.Class=&type;
        unit.House=&owner;
        unit.IsActive=true;
        unit.Strength=100;
        unit.IsToExplode=false;
        unit.CurrentWeaponNumber=0;
        unit.CurrentMission=MISSION_GUARD;
        int damage=120;
        return unit.TechnoClass::Take_Damage(damage,0,&hit,nullptr,true,true,nullptr);
    };
    Carrier normal,radio,stun;
    const auto rng=Scen->RandomNumber.Diagnostic_State_Hash();
    Check(destroy(normal)==RESULT_DESTROYED && normal.DestructionSettled && normal.disconnects==1 &&
        normal.stuns==1 && rng==Scen->RandomNumber.Diagnostic_State_Hash(),
        "E8 native unarmed death tolerates missing weapon data and consumes no debris RNG");
    radio.removeOnRadio=true;
    Check(destroy(radio)==RESULT_ALREADY_DESTROYED && radio.DestructionSettled && radio.disconnects==1 && !radio.stuns,
        "E8 radio callback removal prevents stale stun and secondary explosions");
    stun.removeOnStun=true;
    Check(destroy(stun)==RESULT_ALREADY_DESTROYED && stun.DestructionSettled && stun.disconnects==1 && stun.stuns==1,
        "E8 stun callback removal ends native death after one disconnect");
}
