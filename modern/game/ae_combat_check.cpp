// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit offline acceptance fixture. Production game objects + real independent DLL.
// No provider source/import library, graphics resources, or synthetic ABI callbacks.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "infantry.h"
#include "infatype.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "ccini.h"
extern CCINIClass ArtINI;
#include "session.h"
#include "warhead.h"
#include "combat.h"
#include "weapon.h"
#include "unit.h"
#include "bullet.h"
#include "bullettype.h"
#include "classfactory.h"
#include "drive.h"
#include "walk.h"
#include "anim.h"
#include "animtype.h"
#include "tactical.h"
#include "_tactica.h"
#include "tiberium.h"
#include "overlay.h"
#include "overtype.h"
#include "isotype.h"
#include "tracker.h"
#include "unittype.h"
#include "game/extensions/attach_effect.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/yrpp_a_actions_api.h"
#include "game/extensions/yrpp_b_api.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/attach_shp.h"
#include "game/extensions/battle_visuals.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/shields.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/engine_scenario.h"
#include "game/engine_combat.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <memory>

namespace GameExtensions {
int ReadBattleLayer(const TechnoClass&,int,YR_BLayerV1*) noexcept;
double PhobosCritChance(const TechnoClass&,const char*,double) noexcept;
}
namespace G=GameExtensions;
namespace N=YR::Common;
namespace {
unsigned checks{};
void Check(bool ok,const char* message,int line) {
    ++checks;
    if (!ok) {std::printf("FAIL AE combat:%d %s\n",line,message);std::fflush(stdout);std::_Exit(1);}
}
#define CHECK(x) Check(bool(x),#x,__LINE__)
bool Near(double a,double b) {return std::abs(a-b)<1e-10;}
struct Painter final:InfantryClass {
    ~Painter() override { Class=nullptr;House=nullptr;IsInLimbo=true; }
};
struct Actor final:UnitClass {
    Actor(UnitTypeClass& type,HouseClass& owner,int hp=800) {
        Class=&type;House=&owner;IsActive=true;Strength=hp;IsInLimbo=false;
        ArmorBias=FirepowerBias=1.;
    }
    ~Actor() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
};
int Hit(Actor& target,Actor& source,WarheadTypeClass& wh,int amount=20,bool forced=false) {
    const int before=target.Strength;
    target.TechnoClass::Take_Damage(amount,0,&wh,&source,forced,true,source.House);
    return before-target.Strength;
}
YR_BLayerV1 Layer(const Actor& target,int index=0) {
    YR_BLayerV1 out{sizeof(out)};
    CHECK(G::ReadBattleLayer(target,index,&out));return out;
}
YR_BLayerIdentityV1 IdentityLayer(const Actor& target,int index=0) {
    YR_BLayerIdentityV1 out{};out.base.base.base.struct_size=sizeof(out);
    CHECK(G::ReadBattleLayer(target,index,&out.base.base.base));
    CHECK(out.base.base.base.struct_size>=sizeof(out));return out;
}
}
int wmain(int argc,wchar_t** argv) {
    CHECK(argc==1 || (argc==2 && (!std::wcscmp(argv[1],L"--core") || !std::wcscmp(argv[1],L"--explosion") || !std::wcscmp(argv[1],L"--scene"))));
    const bool explosionOnly=argc==2 && !std::wcscmp(argv[1],L"--explosion");
    const bool sceneOnly=argc==2 && !std::wcscmp(argv[1],L"--scene");
    const bool responses=argc==1;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    struct World {RulesClass rules;ScenarioClass scenario;};
    auto world=std::make_unique<World>();Rule=&world->rules;Scen=&world->scenario;
    Rule->VeteranCap=2;Rule->VeteranRatio=1;Session.Type=GAME_NORMAL;
    HouseTypeClass country("AEC_SIDE"),enemyCountry("AEC_ENEMY"),allyCountry("AEC_ALLY");
    auto owner=std::make_unique<HouseClass>(&country);
    auto enemy=std::make_unique<HouseClass>(&enemyCountry);
    auto ally=std::make_unique<HouseClass>(&allyCountry);
    owner->IsHuman=true;enemy->IsHuman=false;PlayerPtr=owner.get();
    CHECK(!owner->Is_Ally(enemy.get()));
    owner->Make_Ally(ally.get(),false);ally->Make_Ally(owner.get(),false);
    CHECK(owner->Is_Ally(ally.get()));
    auto& module=G::GameModule();module.Load_Configured();
    CHECK(module.FindService(YR_ATTACH_EFFECT_SERVICE,1,sizeof(YR_AttachSyncV1)));
    CHECK(!module.FindService(YR_ATTACH_EFFECT_SERVICE,2,1));
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(start.Begin(GAME_NORMAL));start.Commit();
    CCINIClass rules;RuleINI=&rules;
    const auto put=[&](const char* s,const char* key,const char* value){CHECK(rules.Put_String(s,key,value));};
    int registry=0;
    const auto fx=[&](const char* id) {
        char key[24]{};std::snprintf(key,sizeof(key),"%d",++registry);
        put("AETypes",key,id);put(id,"Duration","-1");
    };
    fx("AEC_REFLECT7");fx("AEC_REFLECT11");fx("AEC_VAMPIRE5");fx("AEC_VAMPIRE9");
    for (const auto* id:{"AEC_REFLECT7","AEC_REFLECT11"}) {
        put(id,"ReflectDamage","yes");put(id,"ReflectDamage.Warhead","AEC_GOOD");
        put(id,"ReflectDamage.AffectsHouse","enemies");put(id,"ReflectDamage.Warhead.Detonate","no");
    }
    put("AEC_REFLECT7","ReflectDamage.Override","7");put("AEC_REFLECT7","ReflectDamage.Delay","5");
    put("AEC_REFLECT11","ReflectDamage.Override","11");put("AEC_REFLECT11","ReflectDamage.Delay","9");
    fx("AEC_REFLECT_STACK");put("AEC_REFLECT_STACK","Cumulative","yes");put("AEC_REFLECT_STACK","Cumulative.MaxCount","2");
    put("AEC_REFLECT_STACK","ReflectDamage","yes");put("AEC_REFLECT_STACK","ReflectDamage.Warhead","AEC_GOOD");
    put("AEC_REFLECT_STACK","ReflectDamage.Override","3");put("AEC_REFLECT_STACK","ReflectDamage.Delay","5");
    for (const auto* id:{"AEC_VAMPIRE5","AEC_VAMPIRE9"}) {
        put(id,"Vampire","yes");put(id,"Vampire.Warhead","AEC_GOOD");
        put(id,"Vampire.AffectsHouse","enemies");put(id,"Vampire.AffectsTarget","units");
        put(id,"Vampire.Warhead.Detonate","no");
    }
    put("AEC_VAMPIRE5","Vampire.Override","5");put("AEC_VAMPIRE5","Vampire.Delay","5");
    put("AEC_VAMPIRE9","Vampire.Override","9");put("AEC_VAMPIRE9","Vampire.Delay","9");
    fx("AEC_VAMPIRE_STACK");put("AEC_VAMPIRE_STACK","Cumulative","yes");put("AEC_VAMPIRE_STACK","Cumulative.MaxCount","2");
    put("AEC_VAMPIRE_STACK","Vampire","yes");put("AEC_VAMPIRE_STACK","Vampire.Warhead","AEC_GOOD");
    put("AEC_VAMPIRE_STACK","Vampire.Override","3");put("AEC_VAMPIRE_STACK","Vampire.Delay","5");
    fx("AEC_ARMOR");put("AEC_ARMOR","ArmorMultiplier","2");
    put("AEC_ARMOR","ArmorMultiplier.AllowWarheads","AEC_GOOD,AEC_BLOCKED");
    put("AEC_ARMOR","ArmorMultiplier.DisallowWarheads","AEC_BLOCKED");
    put("AEC_ARMOR","ArmorMultiplier.AffectsHouse","enemies");put("AEC_ARMOR","ArmorMultiplier.Delay","5");
    fx("AEC_NOARMOR");put("AEC_NOARMOR","ArmorMultiplier","4");put("AEC_NOARMOR","ArmorMultiplier.Chance","0");
    fx("AEC_ARMOR_STACK");put("AEC_ARMOR_STACK","Cumulative","yes");put("AEC_ARMOR_STACK","Cumulative.MaxCount","2");
    put("AEC_ARMOR_STACK","ArmorMultiplier","2");put("AEC_ARMOR_STACK","ArmorMultiplier.Delay","5");
    put("AEC_ARMOR_STACK","ArmorMultiplier.AffectsHouse","enemies");
    fx("AEC_IMMORTAL");put("AEC_IMMORTAL","Unkillable","yes");
    fx("AEC_RANGE");put("AEC_RANGE","WeaponRange.Multiplier","150%");put("AEC_RANGE","WeaponRange.ExtraRange","1.25");
    put("AEC_RANGE","WeaponRange.AllowWeapons","AEC_GUN,AEC_SPARE");put("AEC_RANGE","WeaponRange.DisallowWeapons","AEC_SPARE");
    fx("AEC_CRIT2");put("AEC_CRIT2","Crit.Multiplier","2");put("AEC_CRIT2","Crit.ExtraChance","10%");
    put("AEC_CRIT2","Crit.AllowWarheads","AEC_GOOD,AEC_BLOCKED");put("AEC_CRIT2","Crit.DisallowWarheads","AEC_BLOCKED");
    fx("AEC_CRIT3");put("AEC_CRIT3","Crit.Multiplier","3");put("AEC_CRIT3","Crit.ExtraChance","-5%");
    put("AEC_CRIT3","Crit.AllowWarheads","AEC_GOOD");
    fx("AEC_CRIT_PENDING");put("AEC_CRIT_PENDING","Delay.Init","3");put("AEC_CRIT_PENDING","Duration","4");
    put("AEC_CRIT_PENDING","Crit.Multiplier","2");
    fx("AEC_TIMED");put("AEC_TIMED","Duration","8");put("AEC_TIMED","Duration.ApplyFirepowerMult","yes");
    put("AEC_TIMED","Duration.ApplyArmorMultOnTarget","yes");put("AEC_TIMED","SpeedMultiplier","2");
    fx("AEC_INFANTRY");put("AEC_INFANTRY","AffectsTarget","infantry");put("AEC_INFANTRY","SpeedMultiplier","2");
    fx("AEC_UNITS");put("AEC_UNITS","AffectsTarget","units");put("AEC_UNITS","SpeedMultiplier","2");
    fx("AEC_HITDISCARD");put("AEC_HITDISCARD","DiscardOn","ReceivedDamage");
    put("AEC_HITDISCARD","DiscardOn.ReceivedDamage.AffectsHouse","enemies");put("AEC_HITDISCARD","SpeedMultiplier","2");
    fx("AEC_DAMAGECOUNT");put("AEC_DAMAGECOUNT","DiscardOn","ReceivedDamage");
    put("AEC_DAMAGECOUNT","DiscardOn.ReceivedDamage.Count","2");put("AEC_DAMAGECOUNT","SpeedMultiplier","2");
    fx("AEC_DAMAGEALLY");put("AEC_DAMAGEALLY","DiscardOn","ReceivedDamage");
    put("AEC_DAMAGEALLY","DiscardOn.ReceivedDamage.AffectsHouse","allies");put("AEC_DAMAGEALLY","SpeedMultiplier","2");
    fx("AEC_REFLECT_DISCARD");put("AEC_REFLECT_DISCARD","ReflectDamage","yes");put("AEC_REFLECT_DISCARD","ReflectDamage.Override","7");
    put("AEC_REFLECT_DISCARD","ReflectDamage.Warhead","AEC_GOOD");put("AEC_REFLECT_DISCARD","DiscardOn","ReceivedDamage");
    put("AEC_REFLECT_DISCARD","DiscardOn.ReceivedDamage.AffectsHouse","enemies");
    fx("AEC_MISSIONDISCARD");put("AEC_MISSIONDISCARD","DiscardOn","mission");
    put("AEC_MISSIONDISCARD","DiscardOn.Missions","Attack");put("AEC_MISSIONDISCARD","SpeedMultiplier","2");
    fx("AEC_AI_MISSION");put("AEC_AI_MISSION","DiscardOn","mission");
    put("AEC_AI_MISSION","DiscardOn.Missions","Attack");put("AEC_AI_MISSION","DiscardOn.AIMissions","Hunt");
    fx("AEC_LAND");put("AEC_LAND","DiscardOn","landtype");put("AEC_LAND","DiscardOn.LandTypes","Road");
    fx("AEC_HARVEST");put("AEC_HARVEST","DiscardOn","harvesting");
    put("AEC_HARVEST","DiscardOn.ConsiderHarvestingAsStationary","no");
    fx("AEC_IN");put("AEC_IN","DiscardOn","inrange");
    fx("AEC_OUT");put("AEC_OUT","DiscardOn","outofrange");
    fx("AEC_INFIX");put("AEC_INFIX","DiscardOn","inrange");put("AEC_INFIX","DiscardOn.RangeOverride","8");
    fx("AEC_BREAK_CLOAK");put("AEC_BREAK_CLOAK","ForceDecloak","yes");
    fx("AEC_TO_AI");put("AEC_TO_AI","DiscardOn","ownerchange");put("AEC_TO_AI","DiscardOn.OwnerChange.ComputerToHuman","no");
    fx("AEC_OWNERDISCARD");put("AEC_OWNERDISCARD","DiscardOn","ownerchange");put("AEC_OWNERDISCARD","SpeedMultiplier","2");
    fx("AEC_ZEROREFLECT");put("AEC_ZEROREFLECT","ReflectDamage","yes");put("AEC_ZEROREFLECT","ReflectDamage.Chance","0");
    put("AEC_ZEROREFLECT","ReflectDamage.Override","100");
    fx("AEC_OVERRIDE0");put("AEC_OVERRIDE0","ReflectDamage","yes");
    put("AEC_OVERRIDE0","ReflectDamage.Multiplier","10");put("AEC_OVERRIDE0","ReflectDamage.Override","0");
    fx("AEC_VAMPIRE0");put("AEC_VAMPIRE0","Vampire","yes");
    put("AEC_VAMPIRE0","Vampire.Multiplier","10");put("AEC_VAMPIRE0","Vampire.Override","0");
    fx("AEC_VAMPIRE_INVOKER");put("AEC_VAMPIRE_INVOKER","Vampire","yes");
    put("AEC_VAMPIRE_INVOKER","Vampire.Override","13");put("AEC_VAMPIRE_INVOKER","Vampire.AffectsHouse","enemies");
    put("AEC_VAMPIRE_INVOKER","Vampire.UseInvokerAsOwner","yes");put("AEC_VAMPIRE_INVOKER","Vampire.Warhead","AEC_GOOD");
    for (const auto* id:{"AEC_SUP_R7","AEC_SUP_R11"}) {
        fx(id);put(id,"ReflectDamage","yes");put(id,"ReflectDamage.Warhead","AEC_GOOD");
    }
    put("AEC_SUP_R7","ReflectDamage.Override","7");put("AEC_SUP_R7","Groups","SuppressedAlpha");
    put("AEC_SUP_R11","ReflectDamage.Override","11");put("AEC_SUP_R11","Groups","SuppressedBeta");
    fx("AEC_REALCRIT");put("AEC_REALCRIT","Duration","3");put("AEC_REALCRIT","Crit.ExtraChance","100%");
    put("AEC_REALCRIT","Crit.AllowWarheads","AEC_CRITICAL,AEC_CRIT_DETONATE");
    fx("AEC_SHP_HALF");put("AEC_SHP_HALF","SHPScale.Multiplier","50%");put("AEC_SHP_HALF","SHPScale.Transition","4");
    fx("AEC_SHP_DOUBLE");put("AEC_SHP_DOUBLE","SHPScale.Multiplier","2");put("AEC_SHP_DOUBLE","SHPScale.Transition","8");
    fx("AEC_REVENGE");put("AEC_REVENGE","RevengeWeapon","AEC_GUN");
    fx("AEC_REFLECT_BLAST");put("AEC_REFLECT_BLAST","ReflectDamage","yes");
    put("AEC_REFLECT_BLAST","ReflectDamage.Override","27");put("AEC_REFLECT_BLAST","ReflectDamage.Warhead.Detonate","yes");
    fx("AEC_VAMPIRE_BLAST");put("AEC_VAMPIRE_BLAST","Vampire","yes");
    put("AEC_VAMPIRE_BLAST","Vampire.Override","19");put("AEC_VAMPIRE_BLAST","Vampire.Warhead.Detonate","yes");
    fx("AEC_DEATH_EXPIRE");put("AEC_DEATH_EXPIRE","Cumulative","yes");put("AEC_DEATH_EXPIRE","Cumulative.MaxCount","2");
    put("AEC_DEATH_EXPIRE","ExpireWeapon","AEC_GUN");put("AEC_DEATH_EXPIRE","ExpireWeapon.TriggerOn","death");
    put("AEC_DEATH_EXPIRE","ExpireWeapon.CumulativeOnlyOnce","yes");
    fx("AEC_ANIM_CHAIN");put("AEC_ANIM_CHAIN","Cumulative","yes");
    put("AEC_ANIM_CHAIN","CumulativeAnimations","AEC_ANIM_ONE,AEC_ANIM_THREE");
    put("AEC_ANIM_CHAIN","CumulativeAnimations.RestartOnChange","yes");
    fx("AEC_CHAIN_AFTER");
    fx("AEC_ANIM_BIRTH");put("AEC_ANIM_BIRTH","Animation","AEC_ANIM_THREE");
    fx("AEC_ANIM_ARMOR");put("AEC_ANIM_ARMOR","ArmorMultiplier","2");
    put("AEC_ANIM_ARMOR","ArmorMultiplier.HitAnim","AEC_ANIM_THREE");
    put("AEC_ANIM_ARMOR","ArmorMultiplier.AllowWarheads","AEC_GOOD");
    put("AEC_APPLY_WH","AttachEffect.AttachTypes","AEC_ANIM_BIRTH");
    put("ArmorTypes","AEC_RECIPIENT","none");
    put("ArmorTypes","MissileArmor","none");
    Rule->ArmorTypes.Read(rules);
    const auto recipientArmor=Armor_From_Name("AEC_RECIPIENT");
    CHECK(recipientArmor>=ARMOR_COUNT);
    WarheadTypeClass filter("AEC_FILTER_WH");
    // This armor matrix calls Take_Damage directly. The blast-only and
    // zero-damage controls below exercise the other timing paths.
    put(filter.Name(),"ApplyPerTargetEffectsOnDetonate","no");
    put(filter.Name(),"AttachEffect.RemoveTypes","AEC_CHAIN_AFTER");
    put(filter.Name(),"AttachEffect.AttachTypes","AEC_ANIM_BIRTH");
    put(filter.Name(),"Verses","0%,0%,0%,0%,0%,0%,0%,0%,0%,0%,0%");
    put(filter.Name(),"Versus.AEC_RECIPIENT","-1%");
    CHECK(filter.Read_INI(rules) && filter.EffectsRequireVerses);
    CHECK(filter.Versus(ARMOR_NONE)==0. && Near(filter.Versus(recipientArmor),-.01));
    put("AEC_RECEIPT_WH","AttachEffect.AttachTypes","AEC_ANIM_BIRTH");
    put("AEC_RECEIPT_WH","ApplyPerTargetEffectsOnDetonate","no");
    put("AEC_CHAIN_WH","AttachEffect.RemoveTypes","AEC_ANIM_CHAIN,AEC_ANIM_BIRTH,AEC_ANIM_ARMOR");
    put("AEC_CHAIN_WH","AttachEffect.AttachTypes","AEC_CHAIN_AFTER");
    fx("AEC_ANIM_STACK");put("AEC_ANIM_STACK","Cumulative","yes");put("AEC_ANIM_STACK","Cumulative.MaxCount","3");
    put("AEC_ANIM_STACK","CumulativeAnimations","AEC_ANIM_ONE,AEC_ANIM_TWO,AEC_ANIM_THREE");
    put("AEC_ANIM_STACK","CumulativeAnimations.RestartOnChange","no");put("AEC_ANIM_STACK","Animation.UseInvokerAsOwner","yes");
    fx("AEC_ANIM_OFF");put("AEC_ANIM_OFF","Animation","AEC_ANIM_ONE");put("AEC_ANIM_OFF","Powered","yes");
    put("AEC_ANIM_OFF","Animation.OfflineAction","pausedtemporal");
    fx("AEC_ANIM_HIDEWHEN");put("AEC_ANIM_HIDEWHEN","Animation","AEC_ANIM_ONE");
    put("AEC_ANIM_HIDEWHEN","Animation.HideIfAttachedWith","AEC_ANIM_BLOCKER");fx("AEC_ANIM_BLOCKER");
    fx("AEC_ANIM_KEEP");put("AEC_ANIM_KEEP","Animation","AEC_ANIM_TWO");
    ArtINI.Put_String("AEC_ANIM_ONE","DetachOnCloak","yes");ArtINI.Put_String("AEC_ANIM_TWO","DetachOnCloak","no");
    AnimTypeClass animOne("AEC_ANIM_ONE"),animTwo("AEC_ANIM_TWO"),animThree("AEC_ANIM_THREE");
    for (auto* art:{&animOne,&animTwo,&animThree}) {art->End=art->LoopEnd=16;art->Rate=1;art->Layer=LAYER_GROUND;}
    put("AEC_SUP_ALL","SuppressReflectDamage","yes");
    put("AEC_SUP_TYPE","SuppressReflectDamage","yes");put("AEC_SUP_TYPE","SuppressReflectDamage.Types","AEC_SUP_R7");
    put("AEC_SUP_GROUP","SuppressReflectDamage","yes");put("AEC_SUP_GROUP","SuppressReflectDamage.Groups","SuppressedBeta");
    put("AEC_SUP_FALSE","SuppressReflectDamage","no");put("AEC_SUP_FALSE","SuppressReflectDamage.Types","AEC_SUP_R7");
    put("AEC_SUP_EMPTY","SuppressReflectDamage","yes");put("AEC_SUP_EMPTY","SuppressReflectDamage.Types","");
    put("AEC_SUP_MISS","SuppressReflectDamage","yes");put("AEC_SUP_MISS","SuppressReflectDamage.Groups","UnrelatedGroup");
    put("AEC_SUP_REVENGE","SuppressRevengeWeapons","yes");put("AEC_SUP_REVENGE","SuppressRevengeWeapons.Types","AEC_GUN");
    put("AEC_SUP_REVENGE","SuppressReflectDamage.Groups","none");
    put("AEC_CRITICAL","Crit.Chance","0");put("AEC_CRITICAL","Crit.ExtraDamage","13");
    put("AEC_CRITICAL","Crit.AffectsHouse","enemies");put("AEC_CRITICAL","Crit.Warhead","none");
    put("AEC_CRITICAL","ApplyPerTargetEffectsOnDetonate","no");
    put("AEC_CRIT_DETONATE","Crit.Chance","0");put("AEC_CRIT_DETONATE","Crit.ExtraDamage","13");
    put("AEC_CRIT_DETONATE","Crit.AffectsHouse","enemies");put("AEC_CRIT_DETONATE","Crit.Warhead","none");
    // Native warhead critical rules below deliberately use no attach effect.
    for (const auto* id:{"AEC_NATIVE_DIRECT","AEC_NATIVE_BLAST","AEC_NATIVE_CUSTOM_DIRECT","AEC_NATIVE_CUSTOM_FULL",
            "AEC_NATIVE_SELF","AEC_NATIVE_CYCLE_A","AEC_NATIVE_CYCLE_B"}) {
        put(id,"Crit.Chance","100%");put(id,"Crit.AffectsHouse","enemies");
        put(id,"Crit.ExtraDamage","11");
        if (std::strcmp(id,"AEC_NATIVE_BLAST")) put(id,"ApplyPerTargetEffectsOnDetonate","no");
    }
    for (const auto* id:{"AEC_SHARED","AEC_INDEPENDENT","AEC_POWER"}) {
        put(id,"Crit.Chance","50%");put(id,"Crit.AffectsHouse","enemies");
        put(id,"Crit.ExtraDamage","12");
    }
    put("AEC_INDEPENDENT","Crit.ApplyChancePerTarget","yes");
    put("AEC_POWER","Crit.Chance","100%");
    put("AEC_POWER","Crit.SuppressWhenIntercepted","yes");
    put("AEC_POWER","Crit.ExtraDamage.ApplyFirepowerMult","yes");
    put("AEC_NATIVE_DIRECT","Crit.ExtraDamage","13");
    put("AEC_NATIVE_BLAST","Crit.ExtraDamage","17");
    put("AEC_NATIVE_CUSTOM_DIRECT","Crit.Warhead","AEC_NATIVE_CHILD");
    put("AEC_NATIVE_CUSTOM_DIRECT","Crit.Warhead.FullDetonation","no");
    put("AEC_NATIVE_CUSTOM_FULL","Crit.Warhead","AEC_NATIVE_CHILD");
    put("AEC_NATIVE_CUSTOM_FULL","Crit.Warhead.FullDetonation","yes");
    put("AEC_NATIVE_SELF","Crit.Warhead","AEC_NATIVE_SELF");
    put("AEC_NATIVE_SELF","Crit.Warhead.FullDetonation","no");
    put("AEC_NATIVE_CYCLE_A","Crit.Warhead","AEC_NATIVE_CYCLE_B");
    put("AEC_NATIVE_CYCLE_A","Crit.Warhead.FullDetonation","no");
    put("AEC_NATIVE_CYCLE_B","Crit.ExtraDamage","5");
    put("AEC_NATIVE_CYCLE_B","Crit.Warhead","AEC_NATIVE_CYCLE_A");
    put("AEC_NATIVE_CYCLE_B","Crit.Warhead.FullDetonation","no");
    UnitTypeClass type("AEC_UNIT");type.MaxStrength=1000;type.Cost=100;type.Armor=ARMOR_NONE;type.IsVoxel=false;
    UnitTypeClass voxelType("AEC_VOXEL");voxelType.MaxStrength=1000;voxelType.Cost=100;voxelType.IsVoxel=true;
    WeaponTypeClass gun("AEC_GUN"),spare("AEC_SPARE");gun.Range=1024;spare.Range=1536;
    WeaponTypeClass markedGun("AEC_MARKED"),fallback("AEC_BASIC");
    put("AEC_MARKED","AttachEffect.RequiredTypes","AEC_RANGE");
    InfantryTypeClass painterType("GGIA");
    WarheadTypeClass painterHit("BulldogPainterWH2");
    put("BulldogPainterWH2","AttachEffect.AttachTypes","AIMAE");
    put("BulldogPainterWH2","Verses","1%,1%,1%,3%,3%,3%,3%,3%,3%,3%,3%");
    put("BulldogPainterWH2","AffectsAllies","no");
    put("BulldogPainterWH2","CellSpread",".3");
    CHECK(painterHit.Read_INI(rules));
    WeaponTypeClass missile("JavelinMis"),laser("TargetPainter4");
    put("AttachEffectTypes","12","AIMAE");put("AIMAE","Duration","100");
    put("AttachEffectTypes","34","DoNotHitMeAgain");put("DoNotHitMeAgain","Duration","10");
    put("JavelinMis","AttachEffect.RequiredTypes","AIMAE");
    put("TargetPainter4","AttachEffect.DisallowedGroups","AIMAE");
    put("TargetPainter4","AttachEffect.DisallowedTypes","DoNotHitMeAgain");
    put("TargetPainter4","AttachEffect.IgnoreFromSameSource","yes");
    put("TargetPainter4","AttachEffect.AttachTypes","DoNotHitMeAgain");
    UnitTypeClass gat("AEC_GAT");
    BulletTypeClass shotType("AEC_PROJECTILE");
    BulletTypeClass stinger("StingerHeatSeeker");
    WeaponTypeClass blockedShot("RocketBlocked");
    WarheadTypeClass interceptHit("AEC_INTERCEPT");
    put("AudioVisual","Gravity","6");
    put("AEC_UNIT","Interceptor","yes");
    put("RocketBlocked","Damage","32");
    put("RocketBlocked","Warhead","AEC_OTHER");
    put(interceptHit.Name(),"Versus.MissileArmor","50%");
    CHECK(interceptHit.Read_INI(rules));
    put(stinger.Name(),"Arm","2");
    put(stinger.Name(),"Shadow","no");
    put(stinger.Name(),"Proximity","no");
    put(stinger.Name(),"Ranged","yes");
    put(stinger.Name(),"AA","yes");
    put(stinger.Name(),"AG","yes");
    put(stinger.Name(),"Image","StingerRocket");
    put(stinger.Name(),"SubjectToCliffs","no");
    put(stinger.Name(),"SubjectToElevation","no");
    put(stinger.Name(),"SubjectToWalls","no");
    put(stinger.Name(),"Trajectory","Missile");
    put(stinger.Name(),"Trajectory.Missile.PreAimCoord","125,0,220");
    put(stinger.Name(),"Trajectory.Missile.LaunchSpeed","20");
    put(stinger.Name(),"Trajectory.Missile.Acceleration","6");
    put(stinger.Name(),"Trajectory.Missile.ReduceCoord","no");
    put(stinger.Name(),"RetargetRadius","5");
    put(stinger.Name(),"Trajectory.Speed","200.0");
    put(stinger.Name(),"Interceptable","true");
    put(stinger.Name(),"Interceptable.DeleteOnIntercept","false");
    put(stinger.Name(),"Strength","5");
    put(stinger.Name(),"Armor","MissileArmor");
    put(stinger.Name(),"Interceptable.WeaponOverride","RocketBlocked");
    put(stinger.Name(),"Acceleration","6");
    CHECK(stinger.Read_INI(rules));
    type.Weapons[0].Weapon=&gun;type.Weapons[1].Weapon=&spare;
    WarheadTypeClass good("AEC_GOOD"),blocked("AEC_BLOCKED"),other("AEC_OTHER");
    blockedShot.Attack=32;blockedShot.WarheadPtr=&other;blockedShot.Bullet=&shotType;
    UnitTypeClass ship("MJBSHIP");ship.IsTurretEquipped=true;ship.MaxSpeed=MPHType(3);
    ship.ROT=2;ship.TurretROT=3;ship.Weapons[0].Weapon=&gun;
    put("General","ExpandTurretRotation","yes");
    put("AudioVisual","Turret.IdleRotate","yes");
    put("AudioVisual","Turret.IdleRestartMin","2");put("AudioVisual","Turret.IdleRestartMax","2");
    put("AudioVisual","Turret.IdleIntervalMin","5");put("AudioVisual","Turret.IdleIntervalMax","5");
    put(ship.Name(),"Turret.BodyFoundation","yes");put(ship.Name(),"Turret.BodyOrientation","yes");
    put(ship.Name(),"Turret.BodyOrientationAngle","90");put(ship.Name(),"Turret.BodyOrientationSymmetric","yes");
    put(ship.Name(),"Turret.Restriction","120");
    WarheadTypeClass supAll("AEC_SUP_ALL"),supType("AEC_SUP_TYPE"),supGroup("AEC_SUP_GROUP"),supFalse("AEC_SUP_FALSE"),
        supEmpty("AEC_SUP_EMPTY"),supMiss("AEC_SUP_MISS"),supRevenge("AEC_SUP_REVENGE"),critical("AEC_CRITICAL"),criticalDetonate("AEC_CRIT_DETONATE");
    WarheadTypeClass chain("AEC_CHAIN_WH"),blastApply("AEC_APPLY_WH"),apply("AEC_RECEIPT_WH");
    WarheadTypeClass shared("AEC_SHARED"),each("AEC_INDEPENDENT"),power("AEC_POWER");
    WarheadTypeClass nativeDirect("AEC_NATIVE_DIRECT"),nativeBlast("AEC_NATIVE_BLAST"),nativeCustom("AEC_NATIVE_CUSTOM_DIRECT"),
        nativeFull("AEC_NATIVE_CUSTOM_FULL"),nativeChild("AEC_NATIVE_CHILD"),nativeSelf("AEC_NATIVE_SELF"),
        nativeCycleA("AEC_NATIVE_CYCLE_A"),nativeCycleB("AEC_NATIVE_CYCLE_B");
    for (auto* wh:{&chain,&blastApply,&apply,&good,&blocked,&other,&supAll,&supType,&supGroup,&supFalse,&supEmpty,&supMiss,&supRevenge,&critical,&criticalDetonate,
            &shared,&each,&power,&nativeDirect,&nativeBlast,&nativeCustom,&nativeFull,&nativeChild,&nativeSelf,&nativeCycleA,&nativeCycleB}) {
        put(wh->Name(),"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        CHECK(wh->Read_INI(rules));wh->AffectsOwner=1;wh->AffectsAllies=true;wh->AllowZeroDamage=false;
    }
    put(nativeChild.Name(),"Verses","200%,200%,200%,200%,200%,200%,200%,200%,200%,200%,200%");
    CHECK(nativeChild.Read_INI(rules));
    // Phobos-Recya 314a8b2. Separate objects keep the production rule lookups
    // and the original unshielded controls live in the same session.
    auto guard=std::make_unique<UnitTypeClass>("AEC_GUARD");
    guard->MaxStrength=1000;guard->Cost=100;guard->Armor=ARMOR_NONE;
    guard->IsVoxel=false;guard->CanRetaliate=false;
    put("ShieldTypes","1","AEC_FIELD");
    put("AEC_FIELD","Strength","100");put("AEC_FIELD","Armor","none");
    put("AEC_FIELD","ApplyArmorMult","yes");
    put("AEC_FIELD","SelfHealing.RestartInCombat","yes");put("AEC_FIELD","SelfHealing.RestartInCombatDelay","13");
    put("AEC_FIELD","Respawn.RestartInCombat","yes");put("AEC_FIELD","Respawn.RestartInCombatDelay","17");
    put("AEC_GUARD","ShieldType","AEC_FIELD");
    put("AEC_GUARD","DirectionalArmor","yes");
    put("AEC_GUARD","DirectionalArmor.FrontField","0.5");put("AEC_GUARD","DirectionalArmor.BackField","0.25");
    put("AEC_GUARD","DirectionalArmor.FrontMultiplier","2");put("AEC_GUARD","DirectionalArmor.BackMultiplier","1");
    put("AEC_GUARD","DirectionalArmor.SideMultiplier","3");
    fx("AEC_REFLECT_CHANGE");put("AEC_REFLECT_CHANGE","ReflectDamage","yes");
    put("AEC_REFLECT_CHANGE","ReflectDamage.Warhead","AEC_CHANGE");
    put("AEC_REFLECT_CHANGE","ReflectDamage.Warhead.Detonate","no");
    put("AEC_REFLECT_CHANGE","ReflectDamage.UseInvokerAsOwner","no");
    put("AEC_REFLECT_CHANGE","ReflectDamage.Override","7");put("AEC_REFLECT_CHANGE","ReflectDamage.AffectsHouse","enemies");
    WarheadTypeClass bearing("AEC_BEARING"),allied("AEC_ALLIED"),change("AEC_CHANGE"),partial("AEC_PARTIAL");
    put("AEC_BEARING","Directional","yes");
    put("AEC_ALLIED","Shield.ReceivedDamage.Minimum","3");
    put("AEC_CHANGE","ChangeOwner","yes");put("AEC_CHANGE","ApplyPerTargetEffectsOnDetonate","no");
    put("AEC_PARTIAL","Shield.PassPercent","50%");
    for (auto* wh:{&bearing,&allied,&change,&partial}) {
        put(wh->Name(),"Verses","100%,100%,100%,100%,100%,100%,100%,100%,100%,100%,100%");
        put(wh->Name(),"NoCellSpread","yes");put(wh->Name(),"AffectsEnemies","yes");
        put(wh->Name(),"AffectsOwner","no");put(wh->Name(),"AffectsAllies","no");
        CHECK(wh->Read_INI(rules));wh->PreventScatter=true;wh->Malicious=false;
    }
    gun.WarheadPtr=&good;spare.WarheadPtr=&good;Rule->C4Warhead=&good;
    // ART cap belongs to the product. Pre-clamping 1.5 to 1.25 and only
    // then applying 0.5 would incorrectly produce 0.625 instead of 0.75.
    CHECK(ArtINI.Put_String("AEC_UNIT","SHP.Scale","1.5"));
    CHECK(ArtINI.Put_String("AEC_UNIT","SHP.Scale.Max","1.25"));
    G::ConfigView config(nullptr,nullptr);
    const auto configure=[&]() {
        CHECK(G::BeginRules(config));G::ConfigureRuleType(config,type);G::ConfigureRuleType(config,voxelType);
        G::ConfigureRuleType(config,painterType);
        G::ConfigureRuleType(config,gat);G::ConfigureRuleType(config,ship);G::ConfigureRuleType(config,*guard);G::FinalizeRules(config);
        CHECK(G::UnifiedEffect("AEC_REFLECT7"));
    };
    configure();
    const auto sceneCase=[&]() {
        // These death/detonation paths require actual locomotor and bullet
        // COM objects. Keep their registration and sparse map local to this
        // case; no diagnostic hooks or game assets are installed.
        CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        DWORD cookie{};
        CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
            CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
        const int oldSize=Map.Array.Length();
        if (oldSize<MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
        for (int i=oldSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
        const auto oldPlay=Map.PlayRect,oldLocal=Map.LocalRect;
        Map.PlayRect=Map.LocalRect=Rect(0,0,16,16);
        const int oldZoneCount=Map.CellZoneCount;
        auto* oldZones=Map.CellZones;auto* oldSubzones=Map.CellSubzones;
        const int zoneSide=Map.PlayRect.Width+Map.PlayRect.Height+1;
        Map.CellZoneCount=zoneSide*zoneSide;
        auto zones=std::make_unique<CellZoneStruct[]>(Map.CellZoneCount);
        auto subzones=std::make_unique<CellSubzoneStruct[]>(Map.CellZoneCount);
        Map.CellZones=zones.get();Map.CellSubzones=subzones.get();
        CellClass cells[2];cells[0].CellID=Cell(7,7);cells[1].CellID=Cell(11,11);
        const int first=cells[0].CellID.X+cells[0].CellID.Y*MAP_CELL_W;
        const int second=cells[1].CellID.X+cells[1].CellID.Y*MAP_CELL_W;
        auto* oldFirst=Map.Array[first];auto* oldSecond=Map.Array[second];
        Map.Array[first]=&cells[0];Map.Array[second]=&cells[1];
        const bool oldSelf=type.DamageSelf,oldRetaliate=type.CanRetaliate;
        auto* oldBullet=gun.Bullet;auto* oldSpareBullet=spare.Bullet;const int oldAttack=gun.Attack,oldBurst=gun.Burst;const auto oldSpeed=gun.MaxSpeed;
        const auto oldSpread=good.SpreadFactor,oldPercent=good.PercentAtMax;
        const bool oldScatter=good.PreventScatter,oldMalicious=good.Malicious;
        type.DamageSelf=true;type.CanRetaliate=false;
        gun.Attack=41;gun.Bullet=&shotType;spare.Bullet=&shotType;gun.MaxSpeed=MPHType(100);gun.Burst=1;
        good.SpreadFactor=.5f;good.PercentAtMax=1.;good.PreventScatter=true;good.Malicious=false;
        CHECK(G::Battle::PrepareDefaultProjectile()>=0);
        std::puts("CASE scene COM and sparse map ready");
        // Advance monotonically before creating actors. A native zero-length
        // timer created in a later frame would appear live after a rewind.
        Frame+=10;
        const auto place=[&](Actor& actor,int slot) {
            actor.Position=Coord(cells[slot].CellID);
            actor.Locomotion=static_cast<ILocomotion*>(new DriveLocomotionClass);
            CHECK(actor.Locomotion!=nullptr);CHECK(SUCCEEDED(actor.Locomotion->Link_To_Object(&actor)));
            actor.IsDown=true;cells[slot].OccupierPtr=&actor;
        };
        const auto detach=[&](Actor& a,Actor& b) {
            cells[0].OccupierPtr=cells[1].OccupierPtr=nullptr;
            a.IsDown=b.IsDown=false;a.IsInLimbo=b.IsInLimbo=true;
        };
#include "ae_flight_check.inc"
        const int sceneStart=Frame;
        {
            Actor target(type,*owner),invoker(type,*enemy);place(target,0);place(invoker,1);
            const int before=Anims.Count();
            const auto visible=[&]() -> AnimClass* {
                AnimClass* result=nullptr;
                for (int i=before;i<Anims.Count();++i) if (Anims[i]->OwnerObject==&target && Anims[i]->IsActive && !Anims[i]->TimeToDie) {
                    CHECK(!result);result=Anims[i];
                }
                return result;
            };
            const auto removeArt=[&](const char* id) {
                CHECK(G::RemovePhobosEffect(target,id));
                while (Anims.Count()>before) {auto* art=Anims[Anims.Count()-1];CHECK(art->OwnerObject==&target);ObjectsToDelete.Delete(art);delete art;}
                CHECK(Anims.Count()==before);
            };
            // The warhead's add and remove lists use the signed, unrounded
            // armor multiplier, even when the hit itself does no HP damage.
            CHECK(G::ApplyPhobosEffect(target,"AEC_CHAIN_AFTER",-1,&invoker));
            Hit(target,invoker,filter,1);
            CHECK(G::HasPhobosEffect(target,"AEC_CHAIN_AFTER"));
            CHECK(!G::HasPhobosEffect(target,"AEC_ANIM_BIRTH") && !visible());
            type.Armor=recipientArmor;
            Hit(target,invoker,filter,1);
            CHECK(!G::HasPhobosEffect(target,"AEC_CHAIN_AFTER"));
            CHECK(G::HasPhobosEffect(target,"AEC_ANIM_BIRTH") && visible());
            removeArt("AEC_ANIM_BIRTH");
            type.Armor=ARMOR_NONE;
            filter.EffectsRequireVerses=false;
            Hit(target,invoker,filter,1);
            CHECK(G::HasPhobosEffect(target,"AEC_ANIM_BIRTH") && visible());
            removeArt("AEC_ANIM_BIRTH");
            filter.EffectsRequireVerses=true;
            std::puts("PASS AE add/remove and attached art respect zero, negative custom armor and explicit bypass");
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_STACK",-1,&invoker));
            auto* image=visible();CHECK(image && image->Type==&animOne && image->Owner==enemy.get() && image->AnimationInvoker==&invoker);
            const int identity=image->Fetch_ID();image->Animation.Set_Stage(5);
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_STACK",2,&invoker));
            image=visible();CHECK(image && image->Type==&animTwo && image->Fetch_ID()==identity && image->Animation.Fetch_Stage()==5);
            Frame+=2;G::PauseForObservation(target);image=visible();
            CHECK(image && image->Type==&animOne && image->Fetch_ID()==identity);
            removeArt("AEC_ANIM_STACK");
            {
                // The new cumulative variant starts on a live ore cell. Its
                // native chain explosion removes both layers, replaces them
                // with a different AE and retires the anim during Start().
                auto* prior=TacticalMap;
                auto tactical=std::make_unique<Tactical>();
                TacticalMap=tactical.get();
                IsometricTileTypeClass blank(ISOTILE_CLEAR,0,0,"AEC_TILE");
                TiberiumClass ore("AEC_ORE");OverlayTypeClass gold;
                gold.IsTiberium=true;ore.Overlay=&gold;ore.Variety=ore.FrameCount=1;
                ore.HasExplosionDamage=true;ore.ExplosionDamage=9;ore.ExplosionWarhead=&chain;
                chain.SpreadFactor=.5f;chain.PercentAtMax=1.;chain.PreventScatter=true;chain.Malicious=false;
                animThree.TiberiumChainReaction=true;
                cells[0].Overlay=gold.HeapID;cells[0].OverlayData=2;
                CHECK(cells[0].Tiberium_Type_Here()==ore.HeapID);
                const int health=target.Strength;
                const bool active=GameActive;GameActive=true;
                CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_CHAIN",-1,&invoker));
                CHECK(visible() && visible()->Type==&animOne && visible()->LoopDelay==0);
                CHECK(!target.IsIronCurtained() && visible()->Center_Coord().As_Cell()==cells[0].CellID);
                CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_CHAIN",-1,&invoker));
                CHECK(cells[0].Overlay==OVERLAY_NONE);
                CHECK(target.Strength==health-9);
                CHECK(!G::HasPhobosEffect(target,"AEC_ANIM_CHAIN") && !visible());
                CHECK(G::HasPhobosEffect(target,"AEC_CHAIN_AFTER"));
                removeArt("AEC_CHAIN_AFTER");
                // A warhead can create an animation on its first hit. Armor
                // impact art has its own iteration over matching layers.
                cells[0].Overlay=gold.HeapID;cells[0].OverlayData=2;
                // A direct receipt of a blast-only WH (including a shared
                // secondary hit) must not start the animation. The same WH
                // detonated at the cell must start it exactly once.
                CHECK(Hit(target,invoker,blastApply)==20);
                CHECK(cells[0].Overlay==gold.HeapID && !G::HasPhobosEffect(target,"AEC_ANIM_BIRTH") && !visible());
                blastApply.SpreadFactor=.5f;blastApply.PercentAtMax=1.;blastApply.PreventScatter=true;blastApply.Malicious=false;
                const int beforeBlast=target.Strength;
                Explosion_Damage(target.PositionCoord,20,&invoker,&blastApply,false,invoker.House);
                CHECK(target.Strength==beforeBlast-29);
                CHECK(cells[0].Overlay==OVERLAY_NONE && !G::HasPhobosEffect(target,"AEC_ANIM_BIRTH"));
                CHECK(G::HasPhobosEffect(target,"AEC_CHAIN_AFTER") && !visible());
                removeArt("AEC_CHAIN_AFTER");
                cells[0].Overlay=gold.HeapID;cells[0].OverlayData=2;
                CHECK(Hit(target,invoker,apply,0)==0);
                CHECK(cells[0].Overlay==gold.HeapID && !G::HasPhobosEffect(target,"AEC_ANIM_BIRTH") && !visible());
                CHECK(Hit(target,invoker,apply)==29);
                CHECK(cells[0].Overlay==OVERLAY_NONE && !G::HasPhobosEffect(target,"AEC_ANIM_BIRTH"));
                CHECK(G::HasPhobosEffect(target,"AEC_CHAIN_AFTER") && !visible());
                removeArt("AEC_CHAIN_AFTER");
                cells[0].Overlay=gold.HeapID;cells[0].OverlayData=2;
                CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_ARMOR",-1,&invoker));
                CHECK(Hit(target,invoker,good)==19);
                CHECK(cells[0].Overlay==OVERLAY_NONE && !G::HasPhobosEffect(target,"AEC_ANIM_ARMOR"));
                CHECK(G::HasPhobosEffect(target,"AEC_CHAIN_AFTER") && visible() && !visible()->LoopDelay);
                removeArt("AEC_CHAIN_AFTER");
                GameActive=active;
                animThree.TiberiumChainReaction=false;
                TacticalMap=prior;
                std::puts("PASS native ore explosions during cumulative restart, first application and armor hit art");
            }
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_OFF"));image=visible();CHECK(image && !image->Paused && !image->UnderTemporal);
            target.Deactivated=true;++Frame;G::PauseForObservation(target);image=visible();CHECK(image && image->Paused && image->UnderTemporal);
            target.Deactivated=false;++Frame;G::PauseForObservation(target);image=visible();CHECK(image && !image->Paused && !image->UnderTemporal);
            removeArt("AEC_ANIM_OFF");
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_HIDEWHEN"));CHECK(visible());
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_BLOCKER"));CHECK(!visible());
            CHECK(G::RemovePhobosEffect(target,"AEC_ANIM_BLOCKER"));CHECK(visible());
            target.Cloak=CLOAKED;++Frame;G::PauseForObservation(target);CHECK(!visible());
            target.Cloak=UNCLOAKED;++Frame;G::PauseForObservation(target);CHECK(visible());removeArt("AEC_ANIM_HIDEWHEN");
            CHECK(G::ApplyPhobosEffect(target,"AEC_ANIM_KEEP"));image=visible();CHECK(image && image->Type==&animTwo);
            target.Cloak=CLOAKED;++Frame;G::PauseForObservation(target);CHECK(visible()==image);
            CHECK(G::ApplyPhobosEffect(target,"AEC_BREAK_CLOAK"));CHECK(target.Should_Uncloak());
            // Native AI consumes this policy through Do_Uncloak; applying
            // the rule itself does not advance the unit's cloak animation.
            target.Do_Uncloak(true);CHECK(target.Cloak==UNCLOAKING);
            CHECK(G::RemovePhobosEffect(target,"AEC_BREAK_CLOAK"));target.Cloak=UNCLOAKED;removeArt("AEC_ANIM_KEEP");
            detach(target,invoker);
        }
        std::puts("PASS native animation cumulative variants invoker ownership offline hide cloak and force-decloak lifecycle");
        Frame=sceneStart+8;
        {
            Actor unit(type,*owner),foe(type,*enemy);place(unit,0);place(foe,1);
            const auto oldAllowed=type.CloakAllowed;
            type.CloakAllowed=true;unit.IsCloakable=true;
            CHECK(unit.Can_Cloak(false) && !unit.Should_Uncloak());
            CHECK(G::ApplyPhobosEffect(unit,"AEC_BREAK_CLOAK"));
            CHECK(!unit.Can_Cloak(false) && !unit.Can_Cloak(true) && unit.Should_Uncloak());
            CHECK(G::RemovePhobosEffect(unit,"AEC_BREAK_CLOAK"));CHECK(unit.Can_Cloak(false));
            type.CloakAllowed=oldAllowed;unit.IsCloakable=false;
            const auto oldLand=cells[0].Land;
            cells[0].Land=LandType(0);
            CHECK(G::ApplyPhobosEffect(unit,"AEC_LAND"));CHECK(G::HasPhobosEffect(unit,"AEC_LAND"));
            cells[0].Land=LandType(1);G::PauseForObservation(unit);CHECK(!G::HasPhobosEffect(unit,"AEC_LAND"));
            cells[0].Land=oldLand;
            CHECK(G::ApplyPhobosEffect(unit,"AEC_HARVEST"));CHECK(G::HasPhobosEffect(unit,"AEC_HARVEST"));
            unit.IsHarvesting=true;G::PauseForObservation(unit);CHECK(!G::HasPhobosEffect(unit,"AEC_HARVEST"));
            unit.IsHarvesting=false;
            // Two sparse cells are 1448 leptons apart. Range 1024 rises
            // to 1856 through AEC_RANGE. Both paths must see the same fold.
            CHECK(unit.Distance(&foe)>1024 && unit.Distance(&foe)<1856);
            CHECK(G::ApplyPhobosEffect(unit,"AEC_IN"));CHECK(G::ApplyPhobosEffect(unit,"AEC_OUT"));
            CHECK(G::ApplyPhobosEffect(unit,"AEC_INFIX"));
            unit.TarCom=&foe;G::PauseForObservation(unit);
            CHECK(G::HasPhobosEffect(unit,"AEC_IN"));
            CHECK(!G::HasPhobosEffect(unit,"AEC_OUT") && !G::HasPhobosEffect(unit,"AEC_INFIX"));
            CHECK(G::ApplyPhobosEffect(unit,"AEC_RANGE"));G::PauseForObservation(unit);
            CHECK(!G::HasPhobosEffect(unit,"AEC_IN") && unit.Weapon_Range(0)==1856);
            unit.TarCom=nullptr;
            CHECK(G::ApplyPhobosEffect(foe,"AEC_AI_MISSION"));
            foe.CurrentMission=MISSION_ATTACK;G::PauseForObservation(foe);CHECK(G::HasPhobosEffect(foe,"AEC_AI_MISSION"));
            foe.CurrentMission=MISSION_HUNT;G::PauseForObservation(foe);CHECK(!G::HasPhobosEffect(foe,"AEC_AI_MISSION"));
            CHECK(G::ApplyPhobosEffect(foe,"AEC_TO_AI"));
            foe.Set_Owner(owner.get());CHECK(G::HasPhobosEffect(foe,"AEC_TO_AI"));
            foe.Set_Owner(enemy.get());CHECK(!G::HasPhobosEffect(foe,"AEC_TO_AI"));
            detach(unit,foe);
        }
        std::puts("PASS native decloak, land, harvesting, selected range, AI mission and owner-change discard");
        Frame=sceneStart+10;
        {
            Actor target(type,*owner),attacker(type,*enemy);place(target,0);place(attacker,1);
            CHECK(!G::ActivePhobosTypes(target) && !G::ActivePhobosTypes(attacker));
            nativeChild.SpreadFactor=.5f;nativeChild.PercentAtMax=1.;nativeChild.PreventScatter=true;nativeChild.Malicious=false;
            CHECK(Hit(target,attacker,nativeCustom)==42); // 20 + custom WH 11*200%.
            CHECK(Hit(target,attacker,nativeFull)==42);   // Same override through a real full bullet detonation.
            nativeSelf.SpreadFactor=.5f;nativeSelf.PercentAtMax=1.;nativeSelf.PreventScatter=true;nativeSelf.Malicious=false;
            nativeCycleA.SpreadFactor=nativeCycleB.SpreadFactor=.5f;
            nativeCycleA.PercentAtMax=nativeCycleB.PercentAtMax=1.;
            nativeCycleA.PreventScatter=nativeCycleB.PreventScatter=true;
            nativeCycleA.Malicious=nativeCycleB.Malicious=false;
            CHECK(Hit(target,attacker,nativeSelf)==31);   // Self reference applies one bonus, then stops.
            CHECK(Hit(target,attacker,nativeSelf)==31);   // The guard is scoped, not a permanent suppression.
            CHECK(Hit(target,attacker,nativeCycleA)==36);// A20 -> B11 -> A5; the second A cannot recurse.
            CHECK(!G::ActivePhobosTypes(target) && !G::ActivePhobosTypes(attacker));
            detach(target,attacker);
        }
        std::puts("PASS native no-AE custom critical warhead full detonation and scoped recursion guards");
        {
            Actor target(type,*owner),attacker(type,*enemy);place(target,0);place(attacker,1);
            std::puts("CASE scene reflection and vampire detonations");
            CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT_BLAST"));
            CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==773);
            CHECK(G::RemovePhobosEffect(target,"AEC_REFLECT_BLAST"));
            CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_BLAST"));
            CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==792);
            CHECK(G::RemovePhobosEffect(attacker,"AEC_VAMPIRE_BLAST"));
            CHECK(G::ApplyPhobosEffect(target,"AEC_REVENGE"));
            CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==792);
            CHECK(Hit(target,attacker,good,900)==740);CHECK(target.Strength==0 && attacker.Strength==751);
            detach(target,attacker);
            std::puts("PASS scene nonlethal versus lethal revenge and detonation responses");
        }
        {
            std::puts("CASE scene forced lethal");
            Actor target(type,*owner,40),attacker(type,*enemy);place(target,0);place(attacker,1);
            CHECK(G::ApplyPhobosEffect(target,"AEC_IMMORTAL"));CHECK(Hit(target,attacker,good,100)==39);
            target.Strength=40;CHECK(Hit(target,attacker,good,40,true)==40);CHECK(target.Strength==0);
            detach(target,attacker);
        }
        {
            std::puts("CASE scene suppressed revenge");
            Actor target(type,*owner,40),attacker(type,*enemy);place(target,0);place(attacker,1);
            CHECK(G::ApplyPhobosEffect(target,"AEC_REVENGE"));
            CHECK(Hit(target,attacker,supRevenge,100)==40);CHECK(target.Strength==0 && attacker.Strength==800);
            detach(target,attacker);
        }
        {
            std::puts("CASE scene reflected attacker death");
            Actor target(type,*owner);auto* attacker=new Actor(type,*enemy,10);place(target,0);place(*attacker,1);
            const N::Combat::Engine::Identity identity(attacker);
            CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT_BLAST"));CHECK(G::ApplyPhobosEffect(*attacker,"AEC_VAMPIRE_BLAST"));
            CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT7"));
            CHECK(Hit(target,*attacker,good)==20);CHECK(target.Strength==780);
            // Native virtual Unit receive may retire or delete its receiver.
            // Never touch the old pointer unless its registration still agrees.
            if (identity.Matches(attacker)) {
                CHECK(attacker->Strength==0);detach(target,*attacker);
                ObjectsToDelete.Delete(attacker);delete attacker;
            } else {
                cells[0].OccupierPtr=cells[1].OccupierPtr=nullptr;
                target.IsDown=false;target.IsInLimbo=true;
            }
            // The first blast killed the attacker. The second lease did not
            // fire, so a different attacker can still trigger it this tick.
            target.IsInLimbo=false;target.IsDown=true;cells[0].OccupierPtr=&target;
            CHECK(G::RemovePhobosEffect(target,"AEC_REFLECT_BLAST"));
            Actor next(type,*enemy);place(next,1);
            CHECK(Hit(target,next,good)==20);CHECK(next.Strength==793);
            CHECK(Hit(target,next,good)==20);CHECK(next.Strength==793);
            detach(target,next);
        }
        {
            Actor target(type,*owner,40),attacker(type,*enemy),witness(type,*owner);
            place(target,0);place(attacker,1);place(witness,0);
            cells[0].OccupierPtr=&target;target.Next=&witness;
            CHECK(G::ApplyPhobosEffect(target,"AEC_DEATH_EXPIRE"));CHECK(G::ApplyPhobosEffect(target,"AEC_DEATH_EXPIRE"));
            const auto firstLease=IdentityLayer(target,0),secondLease=IdentityLayer(target,1);
            CHECK(firstLease.base.base.base.count==2 && firstLease.serial && secondLease.serial && firstLease.serial!=secondLease.serial);
            CHECK(Hit(target,attacker,good,100)==40);CHECK(target.Strength==0);
            CHECK(witness.Strength==759); // Two ending layers, exactly one 41-damage shot.
            target.Next=nullptr;witness.IsDown=false;witness.IsInLimbo=true;detach(target,attacker);
        }
        std::puts("PASS death expire weapon cumulative-only-once emits one shot for two ending leases");
#include "shield_hit13_check.inc"
        gun.Bullet=oldBullet;spare.Bullet=oldSpareBullet;gun.Attack=oldAttack;gun.Burst=oldBurst;gun.MaxSpeed=oldSpeed;
        good.SpreadFactor=oldSpread;good.PercentAtMax=oldPercent;good.PreventScatter=oldScatter;good.Malicious=oldMalicious;
        type.DamageSelf=oldSelf;type.CanRetaliate=oldRetaliate;
        Map.Array[first]=oldFirst;Map.Array[second]=oldSecond;Map.PlayRect=oldPlay;Map.LocalRect=oldLocal;
        Map.CellZones=oldZones;Map.CellSubzones=oldSubzones;Map.CellZoneCount=oldZoneCount;
        if (oldSize<MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
        CHECK(SUCCEEDED(CoRevokeClassObject(cookie)));CoUninitialize();
        std::puts("PASS real COM/map detonation healing lethal revenge suppression forced kill and reflected attacker death");
    };
    if (sceneOnly) sceneCase();
    if (sceneOnly) {
        G::EndRules();N::Engine::Retire();module.Stop();RuleINI=nullptr;
        std::printf("PASS AE scene acceptance (%u checks)\n",checks);std::fflush(stdout);std::_Exit(0);
    }
    const auto explosionCase=[&]() {
        // Minimal production sparse map, following area_damage_check.inc.
        // No world initialization, graphics assets, COM bullet, or mock damage.
        const int oldSize=Map.Array.Length();
        if (oldSize<MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
        for (int i=oldSize;i<MAP_CELL_TOTAL;++i) Map.Array[i]=nullptr;
        auto* oldCell=Map.Array[0];CellClass center;center.CellID=Cell(0,0);Map.Array[0]=&center;
        criticalDetonate.SpreadFactor=.5f;criticalDetonate.PercentAtMax=1.;criticalDetonate.PreventScatter=true;
        criticalDetonate.Malicious=false;
        nativeBlast.SpreadFactor=.5f;nativeBlast.PercentAtMax=1.;nativeBlast.PreventScatter=true;nativeBlast.Malicious=false;
        Frame=50;
        {
            Actor target(type,*owner),attacker(type,*enemy);
            target.Position=Coord(center.CellID);target.IsDown=true;center.OccupierPtr=&target;
            CHECK(!G::ActivePhobosTypes(target) && !G::ActivePhobosTypes(attacker));
            CHECK(G::Battle::MayReceiveCritical(nativeDirect));CHECK(!G::Battle::MayReceiveCritical(nativeBlast));
            CHECK(Hit(target,attacker,nativeDirect)==33);
            const int before=target.Strength;
            Explosion_Damage(target.PositionCoord,20,&attacker,&nativeBlast,false,attacker.House);
            CHECK(target.Strength==before-37);
            CHECK(!G::ActivePhobosTypes(target) && !G::ActivePhobosTypes(attacker));
            center.OccupierPtr=nullptr;target.IsDown=false;target.IsInLimbo=true;
        }
        std::puts("PASS native no-AE 100-percent critical direct and explosion damage exactly once");
        {
            const auto savedRng=Scen->RandomNumber;
            Actor a(type,*owner),b(type,*owner),attacker(type,*enemy);
            a.Position=b.Position=Coord(center.CellID);
            a.IsDown=b.IsDown=true;center.OccupierPtr=&a;a.Next=&b;
            for (auto* wh:{&shared,&each,&power}) {
                wh->SpreadFactor=.5f;wh->PercentAtMax=1.;wh->PreventScatter=true;wh->Malicious=false;
            }
            // Compare the two recipients of each actual explosion. A fixed
            // stream exercises misses, hits and a split outcome, without
            // asserting a statistical rate or borrowing the game's live RNG.
            for (auto* wh:{&shared,&each}) {
                Scen->RandomNumber=Random2Class(123);
                bool hit=false,miss=false,split=false;
                for (int i=0;i<24;++i) {
                    a.Strength=b.Strength=800;
                    Explosion_Damage(a.PositionCoord,20,&attacker,wh,false,attacker.House);
                    CHECK((a.Strength==780 || a.Strength==768) && (b.Strength==780 || b.Strength==768));
                    hit|=a.Strength==768;miss|=a.Strength==780;split|=a.Strength!=b.Strength;
                }
                CHECK(hit && miss && split==(wh==&each));
            }
            // The projectile multiplier was 1.5 at launch. The shooter's
            // current multiplier has since changed, and must not replace it.
            attacker.FirepowerBias=3.;
            for (bool intercepted:{false,true}) {
                a.Strength=b.Strength=800;
                G::Directional::Shot shot{};
                shot.firepower=1.5;shot.intercepted=intercepted;
                G::Directional::Explosion pending(shot);
                Explosion_Damage(a.PositionCoord,20,&attacker,&power,false,attacker.House);
                CHECK(a.Strength==(intercepted ? 780 : 762) && b.Strength==a.Strength);
            }
            center.OccupierPtr=nullptr;a.Next=nullptr;a.IsDown=b.IsDown=false;a.IsInLimbo=b.IsInLimbo=true;
            Scen->RandomNumber=savedRng;
        }
        std::puts("PASS same blast shared vs per-target crit, launch-time firepower and interception");
        {
            Actor target(type,*owner),attacker(type,*enemy);
            target.Position=Coord(center.CellID);target.IsDown=true;center.OccupierPtr=&target;
            const int hp=target.Strength;
            Explosion_Damage(target.PositionCoord,20,&attacker,&criticalDetonate,false,attacker.House);
            CHECK(target.Strength==hp-20);
            CHECK(G::ApplyPhobosEffect(attacker,"AEC_REALCRIT"));
            CHECK(Near(G::PhobosCritChance(attacker,"AEC_CRIT_DETONATE",0),1));
            CHECK(G::Battle::MayReceiveCritical(critical));
            CHECK(!G::Battle::MayReceiveCritical(criticalDetonate));
            const int before=target.Strength;
            Explosion_Damage(target.PositionCoord,20,&attacker,&criticalDetonate,false,attacker.House);
            if (before-target.Strength!=33) std::printf("DIAG critical blast health loss=%d expected=33\n",before-target.Strength);
            CHECK(target.Strength==before-33);
            // The detonate-mode critical must not execute again on receive.
            CHECK(Hit(target,attacker,criticalDetonate)==20);
            CHECK(G::RemovePhobosEffect(attacker,"AEC_REALCRIT"));
            const int removed=target.Strength;
            Explosion_Damage(target.PositionCoord,20,&attacker,&criticalDetonate,false,attacker.House);
            CHECK(target.Strength==removed-20);
            center.OccupierPtr=nullptr;target.IsDown=false;target.IsInLimbo=true;
        }
        Map.Array[0]=oldCell;if (oldSize<MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
        std::puts("PASS production explosion critical extra damage once, receive-mode separation and removal");
    };
    if (explosionOnly || responses) explosionCase();
    if (explosionOnly) {
        G::EndRules();N::Engine::Retire();module.Stop();RuleINI=nullptr;
        std::printf("PASS AE explosion critical acceptance (%u checks)\n",checks);std::fflush(stdout);std::_Exit(0);
    }
    if (responses) {
    Frame=100;
    {
        Actor victim(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(victim,"AEC_REFLECT7"));CHECK(G::ApplyPhobosEffect(victim,"AEC_REFLECT11"));
        const int hp=attacker.Strength;CHECK(Hit(victim,attacker,good)==20);CHECK(attacker.Strength==hp-18);
        CHECK(Hit(victim,attacker,good)==20);CHECK(attacker.Strength==hp-18);
        Frame+=5;CHECK(Hit(victim,attacker,good)==20);CHECK(attacker.Strength==hp-25);
        Frame+=4;CHECK(Hit(victim,attacker,good)==20);CHECK(attacker.Strength==hp-36);
        CHECK(G::RemovePhobosEffect(victim,"AEC_REFLECT7"));CHECK(G::RemovePhobosEffect(victim,"AEC_REFLECT11"));
        CHECK(G::ApplyPhobosEffect(victim,"AEC_ZEROREFLECT"));const int before=attacker.Strength;
        CHECK(Hit(victim,attacker,good)==20);CHECK(attacker.Strength==before);
    }
    std::puts("PASS reflection real damage, independent lease cooldowns and zero chance");
    Frame=150;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT_STACK"));const int hp=attacker.Strength;
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-3);
        Frame+=2;CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT_STACK"));CHECK(Layer(target).count==2);
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-6);
        Frame+=3;CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-9);
    }
    std::puts("PASS same-definition cumulative leases retain staggered cooldowns");
    Frame=175;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT7"));CHECK(Hit(target,attacker,good)==20);
        const int hp=attacker.Strength;
        IStream* stream=nullptr;CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
        CHECK(SUCCEEDED(G::Obs::Save(target,stream)));CHECK(SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
        {
            Actor restored(type,*owner);CHECK(SUCCEEDED(G::Obs::Load(restored,stream)));G::PauseForObservation(restored);
            CHECK(Hit(restored,attacker,good)==20);CHECK(attacker.Strength==hp);
            Frame+=5;CHECK(Hit(restored,attacker,good)==20);CHECK(attacker.Strength==hp-7);
        }
        stream->Release();
    }
    std::puts("PASS reflection cooldown survives the production object stream round trip");
    Frame=200;
    {
        Actor target(type,*owner),attacker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE5"));CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE9"));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==114);
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==114);
        Frame+=5;CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==119);
        Frame+=4;CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==128);
        Actor friendly(type,*enemy);const int hp=attacker.Strength;
        Frame+=10;CHECK(Hit(friendly,attacker,good)==20);CHECK(attacker.Strength==hp);
    }
    std::puts("PASS vampire real healing, independent lease cooldowns and house filter");
    Frame=230;
    {
        Actor target(type,*owner),attacker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_STACK"));CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==103);
        Frame+=2;CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_STACK"));CHECK(Layer(attacker).count==2);
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==106);
        Frame+=3;CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==109);
    }
    std::puts("PASS same-definition vampire layers retain staggered cooldowns");
    Frame=240;
    {
        struct Case {WarheadTypeClass* wh;int reflected;};
        const Case cases[]={{&supAll,0},{&supType,11},{&supGroup,7},{&supFalse,18},{&supEmpty,0},{&supMiss,18},{&good,18}};
        for (const auto& test:cases) {
            Actor target(type,*owner),attacker(type,*enemy);
            CHECK(G::ApplyPhobosEffect(target,"AEC_SUP_R7"));CHECK(G::ApplyPhobosEffect(target,"AEC_SUP_R11"));
            const int hp=attacker.Strength;CHECK(Hit(target,attacker,*test.wh)==20);CHECK(attacker.Strength==hp-test.reflected);
            ++Frame;
        }
        const auto* ae=static_cast<const YR_AttachEffectV1*>(module.FindService(YR_ATTACH_EFFECT_SERVICE,1,sizeof(YR_AttachEffectV1)));
        CHECK(ae && ae->binding);
        const auto* binding=ae->binding("AEC_SUP_REVENGE",YR_AE_WARHEAD);
        CHECK(binding && binding->struct_size>=sizeof(YR_AttachResponseBindingV1));
        const auto& reply=*reinterpret_cast<const YR_AttachResponseBindingV1*>(binding);
        CHECK(reply.suppress_revenge && reply.revenge_type_count==1 && !std::strcmp(reply.revenge_types[0],"AEC_GUN"));
        CHECK((reply.response_set&(YR_AE_RESPONSE_REVENGE|YR_AE_RESPONSE_REVENGE_TYPES|YR_AE_RESPONSE_REFLECT_GROUPS))==21);
        CHECK(reply.reflect_group_count==1 && !std::strcmp(reply.reflect_groups[0],"none"));
    }
    std::puts("PASS real response suppression all type group false empty and unmatched filters");
    Frame=260;
    {
        Actor target(type,*owner),attacker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(target,"AEC_OVERRIDE0"));CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE0"));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100);
    }
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_SUP_R7"));CHECK(G::ApplyPhobosEffect(attacker,"AEC_SUP_R7"));
        CHECK(Hit(target,attacker,good)==20);CHECK(target.Strength==780);CHECK(attacker.Strength==793);
    }
    std::puts("PASS explicit Override zero and mutually reflecting actors terminate without a second reflection");
    Frame=270;
    {
        // Gate 1 passes (attacker enemy), gate 2 fails (healer owns target).
        Actor target(type,*owner),attacker(type,*enemy,100),invoker(type,*owner,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_INVOKER",0,&invoker));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100 && invoker.Strength==100);
    }
    {
        // Gate 1 fails (attacker owns target), even though healer is enemy.
        Actor target(type,*owner),attacker(type,*owner,100),invoker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_INVOKER",0,&invoker));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100 && invoker.Strength==100);
    }
    {
        Actor target(type,*owner),attacker(type,*enemy,100),invoker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_INVOKER",0,&invoker));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100 && invoker.Strength==113);
    }
    {
        Actor target(type,*owner),attacker(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_INVOKER"));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100);
    }
    {
        Actor target(type,*owner),attacker(type,*enemy,100);
        auto invoker=std::make_unique<Actor>(type,*enemy,100);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_VAMPIRE_INVOKER",0,invoker.get()));invoker.reset();
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==100);
    }
    std::puts("PASS both vampire house gates and healing redirected to the live invoker");
    Frame=278;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT_DISCARD"));const int hp=attacker.Strength;
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-7);
        CHECK(!G::HasPhobosEffect(target,"AEC_REFLECT_DISCARD"));
        CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-7);
    }
    std::puts("PASS the received hit reflects before that same lease is discarded");
    Frame=280;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(Hit(target,attacker,critical)==20);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_REALCRIT"));
        CHECK(Near(G::PhobosCritChance(attacker,"AEC_CRITICAL",0),1));
        CHECK(G::Battle::MayReceiveCritical(critical));
        const int criticalLoss=Hit(target,attacker,critical);
        if (criticalLoss!=33) std::printf("DIAG real critical health loss=%d expected=33\n",criticalLoss);
        CHECK(criticalLoss==33);
        // The omitted ApplyPerTargetEffectsOnDetonate defaults to yes: its
        // crit belongs to the explosion path, not this direct receive call.
        CHECK(Near(G::PhobosCritChance(attacker,"AEC_CRIT_DETONATE",0),1));
        CHECK(Hit(target,attacker,criticalDetonate)==20);
        Frame+=3;G::PauseForObservation(attacker);CHECK(!G::HasPhobosEffect(attacker,"AEC_REALCRIT"));
        CHECK(Hit(target,attacker,critical)==20);
        CHECK(G::ApplyPhobosEffect(attacker,"AEC_REALCRIT"));CHECK(G::RemovePhobosEffect(attacker,"AEC_REALCRIT"));
        CHECK(Hit(target,attacker,critical)==20);
    }
    std::puts("PASS real receive-path critical extra damage before AE expiry and after expiry/removal");
    }
    Frame=300;
    {
        Actor target(type,*owner),attacker(type,*enemy),friendly(type,*owner);
        CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR"));
        CHECK(Hit(target,attacker,good)==10);CHECK(Hit(target,attacker,good)==20);
        Frame+=5;CHECK(Hit(target,attacker,good)==10);
        Frame+=5;CHECK(Hit(target,attacker,blocked)==20);CHECK(Hit(target,attacker,other)==20);
        CHECK(Hit(target,friendly,good)==20);
        CHECK(G::RemovePhobosEffect(target,"AEC_ARMOR"));CHECK(G::ApplyPhobosEffect(target,"AEC_NOARMOR"));
        CHECK(Hit(target,attacker,good)==20);
    }
    std::puts("PASS conditional armor allow deny house delay and zero chance");
    Frame=330;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR_STACK"));CHECK(Hit(target,attacker,good)==10);
        Frame+=2;CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR_STACK"));CHECK(Layer(target).count==2);
        CHECK(Hit(target,attacker,good)==10);
        Frame+=3;CHECK(Hit(target,attacker,good)==10);
        Frame+=5;CHECK(Hit(target,attacker,good)==5);
    }
    std::puts("PASS cumulative armor layers maintain independent staggered delays");
    Frame=350;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR"));const auto initial=IdentityLayer(target);
        CHECK(initial.serial && initial.base.known==1 && initial.base.remaining==0);
        CHECK(Hit(target,attacker,good)==10);const auto cooling=IdentityLayer(target);
        CHECK(cooling.serial==initial.serial && cooling.base.known==1 && cooling.base.remaining==5);
        const auto random=Scen->RandomNumber.Diagnostic_State_Hash();
        for (int i=0;i<3;++i) {
            const auto query=IdentityLayer(target);
            CHECK(query.serial==cooling.serial && query.base.remaining==5 && query.base.base.hits==cooling.base.base.hits);
        }
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==random);
        Frame+=1;CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR"));const auto refreshed=IdentityLayer(target);
        CHECK(refreshed.serial==initial.serial && refreshed.base.remaining==4);
        CHECK(G::RemovePhobosEffect(target,"AEC_ARMOR"));CHECK(G::ApplyPhobosEffect(target,"AEC_ARMOR"));
        CHECK(IdentityLayer(target).serial!=initial.serial);
    }
    std::puts("PASS layer identity refresh replacement and read-only armor cooldown projections");
    Frame=400;
    {
        Actor survivor(type,*owner,40),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(survivor,"AEC_IMMORTAL"));
        CHECK(Hit(survivor,attacker,good,100)==39);CHECK(survivor.Strength==1);
        // Keep this headless actor alive: the native destruction pipeline
        // requires a fully placed scenario, outside this receive-path fixture.
        survivor.Strength=40;survivor.ArmorBias=4.;
        CHECK(Hit(survivor,attacker,good,20,true)==20);CHECK(survivor.Strength==20);
    }
    std::puts("PASS unkillable ordinary lethal hit and forced armor bypass");
    Frame=500;
    {
        Actor actor(type,*owner);
        CHECK(actor.Weapon_Range(0)==1024 && actor.Weapon_Range(1)==1536);
        CHECK(G::ApplyPhobosEffect(actor,"AEC_RANGE"));
        CHECK(actor.Weapon_Range(0)==1856);CHECK(actor.Weapon_Range(1)==1536);
        CHECK(G::RemovePhobosEffect(actor,"AEC_RANGE"));CHECK(actor.Weapon_Range(0)==1024);
        CHECK(!G::ApplyPhobosEffect(actor,"AEC_INFANTRY"));CHECK(Near(G::PhobosSpeed(actor),1));
        CHECK(G::ApplyPhobosEffect(actor,"AEC_UNITS"));CHECK(Near(G::PhobosSpeed(actor),2));
        CHECK(G::RemovePhobosEffect(actor,"AEC_UNITS"));
    }
    std::puts("PASS production weapon range and effect target-type filtering");
    {
        // The ordinary and stage-based selectors must apply the same
        // effect gate as Can_Fire, including both sides of a stage pair.
        markedGun.WarheadPtr=fallback.WarheadPtr=&good;
        markedGun.Bullet=fallback.Bullet=&shotType;
        markedGun.Range=fallback.Range=1536;
        gat.MaxStrength=1000;
        gat.Weapons[0].Weapon=&markedGun;gat.Weapons[1].Weapon=&fallback;
        CellClass tile;
        tile.CellID=Cell(1,1);tile.Land=LAND_CLEAR;
        const int length=Map.Array.Length(), slot=MAP_CELL_H+1;
        if (length<=slot) {
            CHECK(Map.Array.Resize(slot+1));
            // The blast also queries adjacent cells. Resize leaves new pointers uninitialized.
            for (int i=length;i<slot;++i) Map.Array[i]=nullptr;
        }
        auto* old=length>slot ? Map.Array[slot] : nullptr;
        Map.Array[slot]=&tile;
        Actor actor(gat,*owner),target(type,*enemy);
        target.Position=Coord(tile.CellID);
        actor.Position=Coord(128,384,0);
        CHECK(actor.What_Weapon_Should_I_Use(&target)==1);
        {
            missile.WarheadPtr=&good;laser.WarheadPtr=&painterHit;
            laser.Attack=1;missile.Attack=14;shotType.IsAntiAircraft=true;
            missile.Bullet=laser.Bullet=&shotType;
            missile.Range=1728;laser.Range=2560;
            painterType.Weapons[0].Weapon=&missile;
            painterType.Weapons[1].Weapon=&laser;
            painterType.MaxStrength=135;
            Painter painter;
            painter.Class=&painterType;painter.House=owner.get();
            painter.IsActive=true;painter.IsInLimbo=false;painter.Strength=135;
            painter.Position=actor.Position;
            target.Locomotion=static_cast<ILocomotion*>(new DriveLocomotionClass);
            painter.Locomotion=static_cast<ILocomotion*>(new WalkLocomotionClass);
            CHECK(SUCCEEDED(target.Locomotion->Link_To_Object(&target)));
            CHECK(SUCCEEDED(painter.Locomotion->Link_To_Object(&painter)));
            painter.Ammo=-1;
            CHECK(painter.What_Weapon_Should_I_Use(&target)==1);
            // WoD's original painter used ROF=100 for a 100-tick mark.
            // Both slots share Arm and jitter. Tick the target every frame:
            // legacy Phobos effects use an object clock.
            laser.ROF=15; missile.ROF=15;
            const auto bias=owner->ROFBias;
            owner->ROFBias=1.;
            painter.BurstIndex=1;
            const int delay=painter.Rearm_Delay(1);
            painter.BurstIndex=0;
            owner->ROFBias=bias;
            CHECK(delay>=15 && delay<=17);
            CHECK(painter.Can_Fire(&target,0,true)==FIRE_CANT);
            CHECK(painter.Can_Fire(&target,1,true)==FIRE_OK);
            int paintDamage=1;
            target.TechnoClass::Take_Damage(paintDamage,0,&painterHit,&painter,false,true,owner.get());
            // The default per-target timing is detonation. A direct receipt
            // alone must not grant the mark or switch to the missile.
            CHECK(!G::HasPhobosEffect(target,"AIMAE"));
            CHECK(painter.What_Weapon_Should_I_Use(&target)==1);
            CHECK(!target.IsDown && !tile.OccupierPtr);
            target.IsDown=true;
            tile.OccupierPtr=&target;
            Explosion_Damage(target.PositionCoord,laser.Attack,&painter,&painterHit,false,owner.get());
            tile.OccupierPtr=nullptr;
            target.IsDown=false;
            CHECK(G::HasPhobosEffect(target,"AIMAE"));
            CHECK(painter.What_Weapon_Should_I_Use(&target)==0);
            painter.Arm=delay;
            CHECK(painter.Can_Fire(&target,0,true)==FIRE_REARM);
            for(int i=0;i<delay;++i) {++Frame;G::PauseForObservation(target);}
            CHECK(painter.What_Weapon_Should_I_Use(&target)==0);
            CHECK(painter.Can_Fire(&target,0,true)==FIRE_OK);
            for(int i=delay;i<99;++i) {++Frame;G::PauseForObservation(target);}
            CHECK(G::HasPhobosEffect(target,"AIMAE"));
            CHECK(painter.What_Weapon_Should_I_Use(&target)==0);
            ++Frame;G::PauseForObservation(target);
            CHECK(!G::HasPhobosEffect(target,"AIMAE"));
            CHECK(painter.What_Weapon_Should_I_Use(&target)==1);
            std::puts("PASS GGIA selects painter, marked missile, then painter again");
        }
        gat.IsGattling=true;gat.WeaponStages=3;gat.TurretCount=1;gat.WeaponCount=6;
        for (int i=0;i<3;++i) {
            gat.Weapons[i*2].Weapon=&markedGun;
            gat.Weapons[i*2+1].Weapon=&fallback;
            actor.CurrentGattlingStage=i;
            CHECK(actor.What_Weapon_Should_I_Use(&target)==i*2+1);
            CHECK(G::ApplyPhobosEffect(target,"AEC_RANGE"));
            CHECK(actor.What_Weapon_Should_I_Use(&target)==i*2);
            CHECK(G::RemovePhobosEffect(target,"AEC_RANGE"));
            CHECK(actor.What_Weapon_Should_I_Use(&target)==i*2+1);
        }
        Map.Array[slot]=old;
        if (length<=slot) Map.Array.Resize(length);
    }
    std::puts("PASS actual Phobos effect filters pick a valid weapon within each gattling stage");
    Frame=600;
    {
        Actor actor(type,*owner);
        CHECK(Near(G::PhobosCritChance(actor,"AEC_GOOD",.2),.2));
        CHECK(G::ApplyPhobosEffect(actor,"AEC_CRIT2"));CHECK(G::ApplyPhobosEffect(actor,"AEC_CRIT3"));
        CHECK(Near(G::PhobosCritChance(actor,"aec_good",.2),1.25));
        CHECK(Near(G::PhobosCritChance(actor,"AEC_BLOCKED",.2),.2));
        CHECK(Near(G::PhobosCritChance(actor,"AEC_OTHER",.2),.2));
        CHECK(G::RemovePhobosEffect(actor,"AEC_CRIT2"));CHECK(G::RemovePhobosEffect(actor,"AEC_CRIT3"));
        CHECK(G::ApplyPhobosEffect(actor,"AEC_CRIT_PENDING"));
        CHECK(Near(G::PhobosCritChance(actor,"AEC_GOOD",.2),.2));
        Frame+=3;G::PauseForObservation(actor);CHECK(Near(G::PhobosCritChance(actor,"AEC_GOOD",.2),.4));
        Frame+=4;G::PauseForObservation(actor);CHECK(Near(G::PhobosCritChance(actor,"AEC_GOOD",.2),.2));
    }
    std::puts("PASS AE critical chance ordered fold, original-warhead filters and lifecycle");
    Frame=700;
    {
        Actor target(type,*owner),source(type,*enemy);source.FirepowerBias=3.;target.ArmorBias=2.;
        CHECK(G::ApplyPhobosEffect(target,"AEC_TIMED",0,&source));
        CHECK(Layer(target).end==Frame+12);CHECK(Near(G::PhobosSpeed(target),2));
        Frame+=1;CHECK(G::ApplyPhobosEffect(target,"AEC_TIMED",0,&source));CHECK(Layer(target).end==Frame+12);
        Frame+=12;G::PauseForObservation(target);CHECK(!G::HasPhobosEffect(target,"AEC_TIMED"));
    }
    std::puts("PASS duration source firepower target armor and refresh without repeated scaling");
    Frame=750;
    {
        Actor shape(type,*owner),voxel(voxelType,*owner);
        const auto picture=[&]() {
            return G::Battle::Picture(YR_B_SHP,&shape,7,1000,G::PhobosSHPScale(shape)).scale;
        };
        CHECK(picture()==1250);
        CHECK(Near(G::PhobosSHPScale(shape),1) && !G::PhobosSHPAnimating(shape));
        CHECK(G::ApplyPhobosEffect(shape,"AEC_SHP_HALF"));CHECK(Near(G::PhobosSHPScale(shape),1));
        Frame+=2;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),.75));
        CHECK(Near(G::PhobosSHPBoundsScale(shape),1));
        CHECK(picture()==1125);
        IStream* stream=nullptr;CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
        CHECK(SUCCEEDED(G::Obs::Save(shape,stream)));CHECK(SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
        {
            Actor restored(type,*owner);CHECK(SUCCEEDED(G::Obs::Load(restored,stream)));
            G::PauseForObservation(restored);CHECK(Near(G::PhobosSHPScale(restored),.75));
        }
        stream->Release();
        Frame+=2;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),.5));
        CHECK(picture()==750);
        CHECK(G::RemovePhobosEffect(shape,"AEC_SHP_HALF"));CHECK(Near(G::PhobosSHPScale(shape),.5));
        Frame+=2;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),.75));
        Frame+=2;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),1));
        CHECK(G::ApplyPhobosEffect(shape,"AEC_SHP_DOUBLE"));
        Frame+=4;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),1.5));
        CHECK(Near(G::PhobosSHPBoundsScale(shape),2));
        CHECK(picture()==1250);
        CHECK(G::RemovePhobosEffect(shape,"AEC_SHP_DOUBLE"));CHECK(Near(G::PhobosSHPScale(shape),1.5));
        Frame+=4;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),1.25));
        CHECK(Near(G::PhobosSHPBoundsScale(shape),1.5));
        CHECK(picture()==1250);
        Frame+=4;G::PauseForObservation(shape);CHECK(Near(G::PhobosSHPScale(shape),1));
        CHECK(G::ApplyPhobosEffect(voxel,"AEC_SHP_HALF"));
        Frame+=4;G::PauseForObservation(voxel);CHECK(Near(G::PhobosSHPScale(voxel),1));
    }
    {
        // Exercise the real native indexed sampler, including padded source
        // stride and transparent palette index zero; no graphics device needed.
        unsigned char source[]={1,0,99,99,3,4,99,99};
        const unsigned char expected[]={1,1,0,0,1,1,0,0,3,3,4,4,3,3,4,4};
        {
            G::Battle::ScaleScope scope;scope.set(source,2000,true);
            CHECK(G::Battle::ScaleScope::accurate(source));
            Rect preview(1,-1,2,2);int pw=4,ph=4;
            CHECK(G::Battle::ScaleScope::geometry(preview,pw,ph));
            CHECK(preview.X==2 && preview.Y==-2 && preview.Width==4 && preview.Height==4 && pw==8 && ph==8);
            const void* pixels=source;Rect frame(1,-1,2,2);int w=4,h=4;
            G::Battle::ScaleScope::sample(false,pixels,frame,w,h,4);
            CHECK(pixels!=source && frame.Width==4 && frame.Height==4 && w==8 && h==8);
            CHECK(!std::memcmp(pixels,expected,sizeof(expected)));
        }
        CHECK(!G::Battle::ScaleScope::active(source));
        CHECK(G::ComposePhobosSHPScale(1000,.5)==500 && G::ComposePhobosSHPScale(1000,100)==8000);
    }
    std::puts("PASS SHP tween retarget recovery stream restore VXL isolation and native indexed sampler");
    Frame=800;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_HITDISCARD"));CHECK(Near(G::PhobosSpeed(target),2));
        CHECK(Hit(target,attacker,good)==20);CHECK(!G::HasPhobosEffect(target,"AEC_HITDISCARD"));
        target.CurrentMission=MISSION_GUARD;
        CHECK(G::ApplyPhobosEffect(target,"AEC_MISSIONDISCARD"));CHECK(Near(G::PhobosSpeed(target),2));
        target.CurrentMission=MISSION_ATTACK;G::PauseForObservation(target);
        CHECK(!G::HasPhobosEffect(target,"AEC_MISSIONDISCARD"));
        target.CurrentMission=MISSION_GUARD;
        CHECK(G::ApplyPhobosEffect(target,"AEC_OWNERDISCARD"));
        // Owner-change discard is event-driven. A field edit is not capture;
        // full Captured also requires native house tracking/map placement.
        target.House=enemy.get();G::PauseForObservation(target);
        CHECK(G::HasPhobosEffect(target,"AEC_OWNERDISCARD"));
        CHECK(G::RemovePhobosEffect(target,"AEC_OWNERDISCARD"));target.House=owner.get();
    }
    std::puts("PASS damage and mission discard; direct house edits do not synthesize capture events");
    Frame=820;
    {
        Actor target(type,*owner),ownSource(type,*owner),enemySource(type,*enemy);
        CHECK(G::ApplyPhobosEffect(target,"AEC_DAMAGECOUNT"));
        CHECK(Hit(target,ownSource,good)==20);CHECK(G::HasPhobosEffect(target,"AEC_DAMAGECOUNT"));
        CHECK(Hit(target,enemySource,good)==20);CHECK(!G::HasPhobosEffect(target,"AEC_DAMAGECOUNT"));
    }
    {
        Actor target(type,*owner),ownSource(type,*owner),enemySource(type,*enemy),allySource(type,*ally);
        CHECK(G::ApplyPhobosEffect(target,"AEC_DAMAGEALLY"));
        CHECK(Hit(target,ownSource,good)==20);CHECK(G::HasPhobosEffect(target,"AEC_DAMAGEALLY"));
        CHECK(Hit(target,enemySource,good)==20);CHECK(G::HasPhobosEffect(target,"AEC_DAMAGEALLY"));
        CHECK(Hit(target,allySource,good)==20);CHECK(!G::HasPhobosEffect(target,"AEC_DAMAGEALLY"));
    }
    std::puts("PASS received-damage count default all and allies excludes owner");
    if (responses) sceneCase();
    // No live actor, borrowed rule or cooldown survives reconfiguration.
    G::EndRules();put("AEC_REFLECT7","ReflectDamage.Override","3");configure();Frame=100;
    {
        Actor target(type,*owner),attacker(type,*enemy);
        if (responses) {
            CHECK(G::ApplyPhobosEffect(target,"AEC_REFLECT7"));const int hp=attacker.Strength;
            CHECK(Hit(target,attacker,good)==20);CHECK(attacker.Strength==hp-3);
        }
        CHECK(G::ApplyPhobosEffect(target,"AEC_RANGE"));CHECK(target.Weapon_Range(0)==1856);
    }
    G::EndRules();N::Engine::Retire();module.Stop();RuleINI=nullptr;
    CHECK(!module.FindService(YR_ATTACH_EFFECT_SERVICE,1,1));
    std::printf("PASS AE combat acceptance (%u checks)\n",checks);std::fflush(stdout);
    std::_Exit(0);
}
