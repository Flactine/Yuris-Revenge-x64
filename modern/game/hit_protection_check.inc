// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hit_protection.h"

static void CheckHitProtection()
{
    using Rules=YR::ECS::HitProtection;
    using Route=Rules::Route;
    struct Defender {
        bool curtain=false,warhead=true,zero=false,immune=false,same=false,warp=false;
        bool bunker=false,psycho=false,remove=false,armorCurtain=false;
        int protection=0,flash=0,ready=-1;
        std::string log;
        bool Curtain() const {return curtain;}
        int Protection(int) {log+='p';return protection;}
        bool Warhead() const {return warhead;}
        bool AllowZero() const {return zero;}
        int Health() const {return 100;}
        void Penetrate() {log+='x';}
        bool Effects() const {return true;}
        bool Warping() const {return warp;}
        bool Immune() const {return immune;}
        bool SameType() const {return same;}
        bool ZeroEffects(bool negative) {log+=negative ? 'h' : 'e';return !remove;}
        bool Armor(int& n) {log+='a';n/=2;curtain|=armorCurtain;return !remove;}
        void Light(int n) {log+='l';flash=n;}
        void Readiness(int n) {log+='r';ready=n;}
        bool Bunker() const {return bunker;}
        bool Psychedelic() const {return psycho;}
        bool Frenzy(int&) {log+='f';return true;}
    } unit;
    const Rules hit{},heal{false,true,false},relative{false,true,true},force{true,false,false};
    int n=0;
    Check(hit.Resolve(unit,n)==Route::Blocked && unit.log.empty(),
        "E8 disallowed zero cannot gain minimum damage");
    unit.zero=true;
    Check(hit.Resolve(unit,n)==Route::Blocked && unit.log=="e","E8 zero damage can apply hit effects once");
    unit={};
    Check(relative.Resolve(unit,n)==Route::Blocked && unit.log=="h",
        "E8 relative zero retains incoming heal sign without AllowZeroDamage");
    unit={};unit.zero=unit.immune=true;
    Check(hit.Resolve(unit,n)==Route::Blocked && unit.log.empty(),"E8 special immunity blocks zero effects");
    unit={};unit.zero=unit.remove=true;
    Check(hit.Resolve(unit,n)==Route::Removed && unit.log=="e","E8 zero effect removal aborts outer damage");
    unit={};unit.curtain=unit.zero=true;
    Check(hit.Resolve(unit,n)==Route::Blocked && unit.log=="px" && !unit.flash,
        "E8 zero penetrating effect does not emit a curtain flash");
    unit={};unit.curtain=true;unit.protection=1;
    n=10;
    Check(hit.Resolve(unit,n)==Route::Hull && n==5 && unit.log=="par",
        "E8 positive override permits mitigation through curtain");
    unit={};unit.curtain=true;unit.protection=-1;
    n=-10;
    Check(heal.Resolve(unit,n)==Route::Blocked && !n && unit.log=="p",
        "E8 explicit curtain denial blocks repair before readiness");
    unit={};unit.curtain=true;n=-10;
    Check(heal.Resolve(unit,n)==Route::Hull && unit.ready==-10 && unit.log=="pr",
        "E8 ordinary repair skips armor and survives default curtain");
    unit={};n=-20;
    Check(relative.Resolve(unit,n)==Route::Hull && unit.ready==-10 && unit.log=="ar",
        "E8 relative repair passes through armor without a positive minimum");
    unit={};unit.armorCurtain=true;n=9;
    Check(hit.Resolve(unit,n)==Route::Blocked && !n && unit.flash==8 && unit.log=="axl",
        "E8 protection changed during armor starts is observed before readiness");
    unit={};unit.remove=true;n=9;
    Check(hit.Resolve(unit,n)==Route::Removed && unit.log=="a","E8 removal from armor starts stops all later gates");
    unit={};unit.same=true;n=1;
    Check(hit.Resolve(unit,n)==Route::Blocked && n==1 && unit.log=="a",
        "E8 type immunity preserves the post-armor minimum in the legacy reference");
    unit={};unit.warp=true;n=8;
    Check(hit.Resolve(unit,n)==Route::Blocked && !n && unit.log=="a","E8 warp rejects before magazine changes");
    unit={};unit.bunker=true;n=8;
    Check(hit.Resolve(unit,n)==Route::Blocked && !n && unit.ready==4,"E8 bunker gates hull only after readiness");
    unit={};unit.curtain=unit.warp=unit.bunker=true;n=8;
    Check(force.Resolve(unit,n)==Route::Hull && unit.log=="r" && n==8,
        "E8 forced attack bypasses curtain, warp, armor and bunker");
    unit={};unit.immune=true;n=8;
    Check(force.Resolve(unit,n)==Route::Blocked && !n && unit.ready==8,
        "E8 forced attack retains special immunity after readiness");
    unit={};unit.psycho=true;n=30;
    Check(hit.Resolve(unit,n)==Route::Frenzy && n==15 && unit.log=="arf",
        "E8 frenzy receives adjusted damage and bypasses hull commit");
    unit={};unit.warhead=false;unit.bunker=unit.immune=true;n=9;
    Check(hit.Resolve(unit,n)==Route::Hull && n==4 && unit.log=="ar",
        "E8 absent warhead cannot select special gates");
    Check(Rules::Readiness(10,10,25,100,1.)==7 && Rules::Readiness(10,10,100,100,2.)==0 &&
        Rules::Readiness(10,10,-25,100,1.)==12 && Rules::Readiness(10,10,30,0,1.)==10 &&
        Rules::Readiness(INT_MAX,INT_MAX,INT_MIN,1,1.)==INT_MAX,
        "E8 readiness truncation, repair overfill, invalid maximum and overflow bounds");
}

static void CheckNativeProtection()
{
    HouseTypeClass blue("PROTECT_BLUE");
    HouseClass owner(&blue);
    UnitTypeClass type("PROTECT_UNIT");
    type.MaxStrength=type.Cost=100;
    type.MaxAmmo=10;
    type.DamageReducesReadiness=true;
    type.ReadinessReductionMultiplier=1.f;
    type.ImmuneToPoison=true;
    type.DamageSound=-1;
    WarheadTypeClass wh("PROTECT_HIT");
    wh.Poison=true;
    wh.AllowZeroDamage=true;
    wh.DisableWeaponsDuration=7;
    wh.EffectsRequireVerses=false;
    wh.EffectsRequireDamage=false;
    struct Guard final : UnitClass {
        void Do_Shimmer() override {}
        ~Guard() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
    } unit;
    unit.Class=&type;
    unit.House=&owner;
    unit.IsActive=true;
    unit.Strength=100;
    unit.Ammo=10;
    unit.CurrentMission=MISSION_NONE;
    int damage=25;
    const auto result=unit.TechnoClass::Take_Damage(damage,0,&wh,nullptr,true,true,nullptr);
    Check(!damage && result==RESULT_NONE && unit.Ammo==7 && unit.Strength==100 && !int(unit.WeaponLock),
        "E8 native forced poison immunity rejects hull damage after readiness debit");
    unit.TechnoClass::Take_Damage(damage,0,&wh,nullptr,false,true,nullptr);
    Check(!int(unit.WeaponLock) && unit.Ammo==7,
        "E8 poison immunity suppresses zero-damage lock without another readiness debit");
    type.ImmuneToPoison=false;
    unit.TechnoClass::Take_Damage(damage,0,&wh,nullptr,false,true,nullptr);
    Check(int(unit.WeaponLock)==7 && unit.Ammo==7 && unit.Strength==100,
        "E8 permitted zero hit applies native weapon lock without starting hull damage");
}
