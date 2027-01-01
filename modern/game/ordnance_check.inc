// SPDX-License-Identifier: GPL-3.0-or-later
// Native integration fixture with the release modules. No test-provider callbacks.
#include "game/extensions/scenario_display.h"
#include "game/extensions/airport.h"
#include "game/extensions/unit_spawn.h"
#include "game/ares_requirements.h"
#include "ilocos.h"

namespace Ordnance {
struct Target final : UnitClass {
    int hits{};
    ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
        ++hits;
        return RESULT_LIGHT;
    }
    ~Target() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
};

// The QLTK profile uses the medium armor alias and a very small blast.
// An impact at the cell boundary misses a stationary vehicle at its center.
struct Qilin {
    UnitTypeClass type{"QLTK"};
    WarheadTypeClass ap{"120mmAP"};
    WeaponTypeClass gun{"105mmc"};
    BulletTypeClass shell{"Cannon120mm"}, disabled{"ORD_NO_SNAP"}, through{"ORD_THROUGH"};

    explicit Qilin(CCINIClass& ini,AnimTypeClass& impact) {
        ini.Put_String("CombatDamage","DirectionalArmor","yes");
        ini.Put_String("CombatDamage","DirectionalArmor.FrontMultiplier",".95");
        ini.Put_String("CombatDamage","DirectionalArmor.SideMultiplier","1.05");
        ini.Put_String("CombatDamage","DirectionalArmor.BackMultiplier","1.15");
        ini.Put_String(type.Name(),"DirectionalArmor.FrontMultiplier",".75");
        ini.Put_String(ap.Name(),"Directional","yes");
        type.MaxStrength=445;
        type.Armor=ARMOR_MEDIUM;
        type.IsVoxel=false;
        type.Weapons[0].Weapon=&gun;
        ap.SpreadFactor=.3f;
        ap.PercentAtMax=.5f;
        ap.MaxAffect=1;
        ap.ExplosionSet.Add(&impact);
        ap.PreventScatter=true;
        ap.Malicious=false;
        gun.WarheadPtr=&ap;
        gun.Bullet=&shell;
        gun.Range=6*CELL_LEPTON;
        gun.Attack=80;
        gun.MaxSpeed=MPHType(40);
        ini.Put_String(gun.Name(),"Projectile",shell.Name());
        ini.Put_String(gun.Name(),"Warhead",ap.Name());
        ini.Put_Int(gun.Name(),"Damage",gun.Attack);
        ini.Put_Int(gun.Name(),"Range",6);
        ini.Put_Int(gun.Name(),"Speed",40);
        for (auto* p:{&shell,&disabled,&through}) {
            const auto* id=p->Name();
            p->Cluster=1;
            p->IsInvisible=p->IsSentient=false;
            p->SubjectToCliffs=p->SubjectToWalls=true;
            ini.Put_String(id,"Trajectory","Straight");
            ini.Put_Int(id,"Trajectory.Speed",100);
            ini.Put_String(id,"ApplyRangeModifiers","yes");
            ini.Put_Int(id,"Trajectory.DetonationDistance",0);
            ini.Put_Int(id,"Trajectory.TargetSnapDistance",p==&disabled ? 0:1);
            ini.Put_String(id,"Trajectory.Straight.PassThrough",p==&through ? "yes":"no");
            ini.Put_String(id,"Trajectory.LeadTimeCalculate","yes");
            ini.Put_String(id,"PassThroughVehicles","no");
            ini.Put_String(id,"PassThroughBuilding","no");
        }
    }
    __declspec(noinline) void CheckShots(HouseClass& owner,Cell at) {
        CHECK(!owner.Is_Ally(PlayerPtr));
        CHECK(ap.Versus(type.Armor)==1.);
        const auto savedFrame=Frame;
        const auto cap=Rule->MaxDamage;
        Rule->MaxDamage=1000;
        Actor shooter,target,blocker;
        for (auto* u:{&shooter,&target,&blocker}) {
            u->Class=&type;
            u->House=u==&shooter ? &owner:PlayerPtr;
            u->IsActive=u->IsDown=true;
            u->IsInLimbo=false;
            u->Strength=type.MaxStrength;
            u->ArmorBias=u->FirepowerBias=1.;
        }
        shooter.Position=Coord(Cell(at.X,at.Y-6));
        target.Position=Coord(at);
        blocker.Position=Coord(Cell(at.X,at.Y-2));
        auto& middle=Map[blocker.PositionCoord];
        Map[at].OccupierPtr=&target;
        const int initial=Bullets.Count(),before=Anims.Count();
        auto fire=[&](BulletTypeClass& projectile,DirType facing,bool intercept,int expected,bool ground=false) {
            CHECK(projectile.TrajectoryFlags&YR_SHOT_CUSTOM);
            target.PrimaryFacing.Set(facing);
            blocker.PrimaryFacing.Set(DIR_N);
            target.Strength=blocker.Strength=type.MaxStrength;
            middle.OccupierPtr=intercept ? &blocker : nullptr;
            gun.Bullet=&projectile;
            auto* shot=Create_Bullet(&projectile,&target,&shooter,gun.Attack,&ap,40,false);
            CHECK(shot);
            shot->Set_Weapon_Type(&gun);
            // PrimaryFireFLH=375,0,110, facing south. Also test the
            // native +1 correction for a muzzle on the ground.
            const Coord muzzle=shooter.PositionCoord+Coord(0,375,ground ? 0:110);
            CHECK(shot->Unlimbo(muzzle,TVelocity3D<double>(0.,1.,0.)));
            CHECK(shot->PositionCoord==shot->SourceCoords && shot->SourceCoords.Z==(ground ? 1:110));
            for (int t=0;t<32 && Bullets.Count()>initial;++t) {
                shot->AI();
                if (!t) CHECK(Bullets.Count()==initial+1 && shot->PositionCoord==shot->SourceCoords);
                ++Frame;
                Process_Deferred_Deletion();
            }
            CHECK(Bullets.Count()==initial && Anims.Count()==before+1);
            const auto point=Anims[before]->Get_Coord();
            const auto center=intercept ? blocker.PositionCoord:target.PositionCoord;
            const int loss=type.MaxStrength-target.Strength,other=type.MaxStrength-blocker.Strength;
            std::printf("QLTK %s facing=%d intercept=%d ground=%d offset=(%d,%d,%d) damage=%d blocker=%d\n",
                projectile.Name(),facing.As_Int()&65535,intercept,ground,point.X-center.X,point.Y-center.Y,point.Z-center.Z,loss,other);
            CHECK(loss==(intercept ? 0:expected) && other==(intercept ? expected:0));
            CHECK(expected ? point==center : point.X==center.X && point.Y==center.Y-CELL_LEPTON/2);
            Anims[before]->Delete_Me();
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==before);
        };
        fire(disabled,DIR_N,false,0);
        fire(through,DIR_N,false,0);
        fire(shell,DIR_N,false,60);
        fire(shell,DIR_E,false,83);
        fire(shell,DIR_S,false,91);
        fire(shell,DIR_N,true,60);
        fire(shell,DIR_N,false,60,true);
        Map[at].OccupierPtr=middle.OccupierPtr=nullptr;
        shooter.IsDown=target.IsDown=blocker.IsDown=false;
        Rule->MaxDamage=cap;
        Frame=savedFrame;
        std::puts("PASS QLTK directional hits, intervening target, zero snap and through rounds");
    }
};

static void CheckRanks(HouseClass& owner,UnitTypeClass& jet,UnitTypeClass& tank,bool airport)
{
    using namespace AresRequirements;
    CHECK(GameExtensions::Airport::Restricted(jet)==airport && !GameExtensions::Airport::Restricted(tank));
    if (GameExtensions::Airport::Native(jet)) {
        owner.BuildAirportUnit=jet.HeapID;
        owner.BuildUnit=tank.HeapID;
        owner.Clear_AI_Mobile_Request(&tank);
        CHECK(owner.BuildUnit==UNIT_NONE && owner.BuildAirportUnit==jet.HeapID);
        owner.BuildUnit=tank.HeapID;
        owner.Clear_AI_Mobile_Request(&jet);
        CHECK(owner.BuildAirportUnit==UNIT_NONE && owner.BuildUnit==tank.HeapID);
        owner.Clear_AI_Mobile_Request(&tank);
        std::puts("PASS independent AI airport Jumpjet and tank requests");
    }
    auto* saved=PlayerPtr;
    PlayerPtr=&owner;
    jet.AltCameoData=&tank;
    tank.AltCameoData=&jet;
    auto check=[&](UnitTypeClass& type,bool promoted) {
        CHECK(SpyVeteran(owner,type)==promoted && type.Use_Alternate_Icon()==promoted);
        CHECK(type.Get_Cameo_Data()==(promoted ? type.AltCameoData : type.CameoData));
    };
    owner.WarFactoryInfiltrated=true;
    check(jet,!airport);
    check(tank,true);
    owner.WarFactoryInfiltrated=false;
    owner.SpyVeterancy=VehicleRank;
    check(jet,!airport);
    check(tank,true);
    owner.SpyVeterancy=AircraftRank;
    check(jet,airport);
    check(tank,false);
    jet.IsTrainable=false;
    check(jet,false);
    jet.IsTrainable=true;
    jet.AltCameoData=nullptr;
    tank.AltCameoData=nullptr;
    owner.SpyVeterancy=0;
    PlayerPtr=saved;
}

static void BindShell(CCINIClass& ini,WeaponTypeClass& gun,BulletTypeClass& shell,
    WarheadTypeClass& wh,int burst,const char* child)
{
    const bool root=burst==3;
    gun.Bullet=&shell;
    gun.WarheadPtr=&wh;
    gun.Range=root ? -512 : 1280;
    gun.Attack=child ? 1 : 75;
    gun.MinimumRange=0;
    gun.MaxSpeed=MPHType(root ? 35 : 40);
    shell.Cluster=1;
    shell.IsSentient=shell.IsInvisible=false;
    ini.Put_String(gun.Name(),"Projectile",shell.Name());
    ini.Put_String(gun.Name(),"Warhead",wh.Name());
    ini.Put_Int(gun.Name(),"Damage",gun.Attack);
    ini.Put_Int(gun.Name(),"Range",gun.Range/256);
    ini.Put_Int(gun.Name(),"Speed",gun.MaxSpeed);
    const auto s=shell.Name();
    ini.Put_String(s,"Trajectory","Parabola");
    ini.Put_String(s,"Trajectory.DetonationDistance",child ? "-1" : "0.2");
    ini.Put_String(s,"Trajectory.TargetSnapDistance",child ? "0" : "0.2");
    ini.Put_String(s,"Trajectory.Parabola.OpenFireMode","Angle");
    ini.Put_Int(s,"Trajectory.Parabola.LaunchAngle",child ? 65 : 0);
    if (!child) return;
    ini.Put_Int(s,"Trajectory.Parabola.DetonationAngle",0);
    ini.Put_String(s,"DisperseWeapons",child);
    ini.Put_Int(s,"DisperseBursts",burst);
    ini.Put_Int(s,"DisperseCounts",1);
    ini.Put_Int(s,"DisperseCycle",1);
    ini.Put_Int(s,"DisperseEffectiveRange",-1);
    ini.Put_String(s,"DisperseRetarget","yes");
}

static __declspec(noinline) int Run(HouseTypeClass& country,bool airport)
{
    namespace G=GameExtensions;
    using Result=N::SuperWeapons::Result;
    using N::SuperWeapons::Engine::ExecuteMapStrike;
    using N::SuperWeapons::Engine::ExecuteOrder;
    CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    DWORD cookie{};
    CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
        CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
    const auto savedPlay=Map.PlayRect,savedLocal=Map.LocalRect;
    Map.PlayRect=Map.LocalRect=Rect(0,0,32,32);
    CHECK(Map.Array.Length()==0);
    constexpr int size=64;
    Map.Array.Resize(size*MAP_CELL_W);
    for(int i=0;i<Map.Array.Length();++i) Map.Array[i]=nullptr;
    const auto all=std::make_unique<CellClass[]>(size*size);
    for(int y=0;y<size;++y) for(int x=0;x<size;++x) {
        auto& t=all[y*size+x];
        t.CellID=Cell(x,y);
        t.Land=LAND_CLEAR;
        Map.Array[x+y*MAP_CELL_W]=&t;
    }
    const Cell at(44,30);
    auto& tile=Map[at];
    auto* oldRule=RuleINI;
    CCINIClass ini;
    RuleINI=&ini;
    Rule->Gravity=6;
    ini.Put_Int("AudioVisual","Gravity",6);
    AnimTypeClass fx("ORD_IMPACT"),water("ORD_SPLASH"),extra("ORD_EXTRA");
    for(auto* a:{&fx,&water,&extra}) a->End=a->LoopEnd=2;
    Rule->SplashList.Add(&water);
    WarheadTypeClass wh("ORD_WH"),multi("ORD_MULTI");
    wh.ExplosionSet.Add(&fx);
    wh.SpreadFactor=.1f;
    wh.MaxAffect=1;
    ini.Put_String(multi.Name(),"AnimList","ORD_IMPACT,ORD_EXTRA");
    ini.Put_String(multi.Name(),"AnimList.CreateAll","yes");
    ini.Put_String(multi.Name(),"CreateAnimsOnZeroDamage","yes");
    BulletTypeClass projectile("ORD_SHELL");
    projectile.IsInvisible=projectile.IsSentient=false;
    projectile.Cluster=1;
    WeaponTypeClass gun("ORD_GUN");
    gun.Attack=1;
    gun.Range=4096;
    gun.MinimumRange=0;
    gun.Bullet=&projectile;
    gun.WarheadPtr=&wh;
    gun.MaxSpeed=MPHType(35);
    ini.Put_Int(gun.Name(),"Damage",1);
    WeaponTypeClass barrage("BarrageDeath"),sub("BarrageFragment"),last("BarrageFragment2");
    BulletTypeClass mother("BarrageProj"),second("NHFragProj"),third("NHFragProj2");
    BindShell(ini,barrage,mother,wh,3,sub.Name());
    BindShell(ini,sub,second,wh,12,last.Name());
    BindShell(ini,last,third,wh,0,nullptr);

    Qilin qilin(ini,fx);
    UnitTypeClass jet("ORD_JET"),tank("ORD_TANK");
    jet.Locomotor=CLSID_JumpjetLocomotion;
    jet.Speed=SPEED_WINGED;
    tank.Speed=SPEED_TRACK;
    jet.IsTrainable=tank.IsTrainable=true;
    jet.Naval=tank.Naval=false;
    ini.Put_String(jet.Name(),"Production.FromAirport","yes");
    BuildingTypeClass pad("ORD_AIRPORT"),cannon("ORD_SITE"),yard("ORD_YARD");
    pad.ToBuild=RTTI_AIRCRAFTTYPE;
    pad.IsWeaponsFactory=pad.Naval=false;
    ini.Put_String(pad.Name(),"Production.AirportJumpjets","yes");
    ini.Put_String(pad.Name(),"Production.AirportJumpjets.Native","yes");
    ini.Put_String(pad.Name(),"Production.Types",jet.Name());
    SuperWeaponTypeClass blast("ORD_SW"),trigger("ORD_FIRE"),emp("ORD_PULSE"),self("ORD_SELF"),
        noPayload("ORD_NO"),zero("ORD_ZERO"),next("ORD_MORE"),absent("ORD_ABSENT");
    BuildingTypeClass provider("ORD_INCOME"),permit("ORD_TECH"),lock("ORD_LOCK"),permanent("ORD_KEEP");
    SuperWeaponTypeClass income("ORD_CASH"),license("ORD_LICENSE"),empty("ORD_EMPTY"),offer("ORD_OFFER");
    WarheadTypeClass harmless("NoneWarhead");
    ini.Put_String(income.Name(),"Type","GenericWarhead");
    ini.Put_String(income.Name(),"Action","Custom");
    ini.Put_String(income.Name(),"SW.Warhead",harmless.Name());
    ini.Put_Int(income.Name(),"SW.Damage",1);
    ini.Put_String(income.Name(),"SW.AffectsHouse","owner");
    ini.Put_String(income.Name(),"SW.AutoFire","yes");
    ini.Put_String(income.Name(),"SW.AITargeting","Self");
    ini.Put_String(income.Name(),"SW.VirtualCharge","no");
    ini.Put_String(income.Name(),"DisableableFromShell","no");
    ini.Put_Int(income.Name(),"Money.Amount",500);
    ini.Put_String(income.Name(),"RechargeTime","2.8");
    provider.ExtraSupers.Add(income.HeapID);
    for (auto* sw:{&license,&empty}) {
        ini.Put_String(sw->Name(),"Type","UnitDelivery");
        ini.Put_String(sw->Name(),"Action","TimeB");
        ini.Put_String(sw->Name(),"SW.AlwaysGranted","yes");
        ini.Put_String(sw->Name(),"SW.UseAITargeting","yes");
        ini.Put_String(sw->Name(),"SW.AITargeting","Base");
        ini.Put_String(sw->Name(),"SW.AllowAI","no");
        ini.Put_Int(sw->Name(),"SW.Shots",1);
        ini.Put_Int(sw->Name(),"Money.Amount",-1000);
    }
    ini.Put_String(license.Name(),"LimboDelivery.Types",permit.Name());
    ini.Put_String(license.Name(),"SW.NegBuildings",permit.Name());
    ini.Put_String(offer.Name(),"Type","GenericWarhead");
    ini.Put_String(offer.Name(),"SW.NegBuildings",lock.Name());
    for (auto* type:{&lock,&permanent}) {
        ini.Put_String(type->Name(),"AutoDeath.Behavior","vanish");
        ini.Put_Int(type->Name(),"AutoDeath.AfterDelay",2);
    }
    ini.Put_String(permanent.Name(),"AutoDeath.AllowLimboed","no");
    if (airport) {
        // Real Kaleidoscope selection checks use a super's negative buildings.
        ini.Put_String("Protocols","Enabled","yes");
        ini.Put_Int("Protocols","SelectionCooldown",6750);
        ini.Put_String("ProtocolTypes","0","ORD_FUND");
        ini.Put_String("ProtocolTypes","1","ORD_SECOND");
        for (auto* choice:{"ORD_FUND","ORD_SECOND"}) {
            ini.Put_Int(choice,"Protocol.PointCosts",0);
            ini.Put_String(choice,"Protocol.Countries",country.Name());
            ini.Put_String(choice,"Protocol.Availability.SuperWeapon",offer.Name());
        }
        ini.Put_String("ORD_FUND","Protocol.Effects","ORD_BLOCK,ORD_PROVIDER");
        ini.Put_String("ORD_BLOCK","Protocol.Effect","LimboBuilding");
        ini.Put_String("ORD_BLOCK","Protocol.Target",lock.Name());
        ini.Put_Int("ORD_BLOCK","Protocol.LimboID",1);
        ini.Put_String("ORD_PROVIDER","Protocol.Effect","LimboBuilding");
        ini.Put_String("ORD_PROVIDER","Protocol.Target",provider.Name());
        ini.Put_Int("ORD_PROVIDER","Protocol.LimboID",1);
        ini.Put_String("ORD_SECOND","Protocol.Effects","ORD_REWARD");
        ini.Put_String("ORD_REWARD","Protocol.Effect","Money");
        ini.Put_Int("ORD_REWARD","Protocol.Amount",25);
    }
    for (auto* sw:{&income,&license,&empty,&offer}) {
        ini.Put_String(sw->Name(),"IsPowered","yes");
        CHECK(sw->Read_INI(ini));
        sw->SW.Radar=0;
        sw->SW.Animation=sw->SW.Sound=sw->StartSound=sw->ActivationSound=-1;
    }
    cannon.SuperWeapon=emp.HeapID;
    cannon.SuperWeapon2=self.HeapID;
    for(auto* type:{&cannon,&yard}) {
        type->IsEMPulseCannon=true;
        type->IsNukeSilo=false;
        type->MaxStrength=100;
        type->Weapons[0].Weapon=&barrage;
    }
    ini.Put_String(blast.Name(),"SW.Warhead",wh.Name());
    ini.Put_Int(noPayload.Name(),"Money.Amount",-100);
    ini.Put_String(trigger.Name(),"Detonate.Weapon",gun.Name());
    ini.Put_Int(trigger.Name(),"Money.Amount",-100);
    ini.Put_String(absent.Name(),"Detonate.Weapon","ORD_MISSING");
    ini.Put_String(zero.Name(),"Detonate.Weapon",gun.Name());
    ini.Put_Int(zero.Name(),"Detonate.Damage",0);
    ini.Put_String(self.Name(),"EMPulse.Cannons",cannon.Name());
    ini.Put_String(self.Name(),"SW.AutoFire","yes");
    ini.Put_String(self.Name(),"SW.ManualFire","no");
    ini.Put_String(self.Name(),"SW.AITargeting","Self");
    ini.Put_String(self.Name(),"EMPulse.TargetSelf","yes");
    ini.Put_String(self.Name(),"SW.RangeMaximum","1.5");
    ini.Put_String(emp.Name(),"SW.Next",next.Name());
    ini.Put_String(emp.Name(),"SW.Next.RealLaunch","no");
    ini.Put_String(emp.Name(),"SW.Next.IgnoreInhibitors","yes");
    ini.Put_String(emp.Name(),"SW.Next.IgnoreDesignators","yes");
    ini.Put_Int(emp.Name(),"Money.Amount",-2500);
    for(auto* sw:{&emp,&next}) {
        ini.Put_String(sw->Name(),"Action","EMPulse");
        ini.Put_String(sw->Name(),"SW.FireIntoShroud","yes");
        ini.Put_String(sw->Name(),"EMPulse.Cannons",sw==&emp ? cannon.Name() : yard.Name());
        ini.Put_String(sw->Name(),"EMPulse.PulseBall","none");
        ini.Put_Int(sw->Name(),"EMPulse.PulseDelay",300);
        ini.Put_Int(sw->Name(),"SW.RangeMinimum",0);
        ini.Put_Int(sw->Name(),"SW.RangeMaximum",192);
    }
    for(auto* sw:{&blast,&trigger,&emp,&self,&noPayload,&zero,&next,&absent}) {
        const bool pulse=sw==&emp || sw==&self || sw==&next;
        ini.Put_String(sw->Name(),"Type",pulse ? "EMPulse" : "GenericWarhead");
        ini.Put_String(sw->Name(),"IsPowered","no");
        ini.Put_Int(sw->Name(),"SW.Damage",1);
        ini.Put_Int(sw->Name(),"SW.MaxCount",-1);
        CHECK(sw->Read_INI(ini));
        sw->SW.Radar=0;
        sw->SW.Animation=sw->SW.Sound=sw->StartSound=sw->ActivationSound=-1;
    }
    HouseClass source(&country);
    BuildingClass launcher(&cannon,&source),other(&yard,&source);
    for(auto* site:{&launcher,&other}) {
        site->IsActive=site->IsOn=site->IsPoweredOn=site->ActuallyPlacedOnMap=true;
        site->IsInLimbo=false;
        site->Strength=100;
        site->CurrentMission=MISSION_GUARD;
        site->MissionQueue=MISSION_NONE;
        site->Position=Coord(site==&launcher ? Cell(22,30) : Cell(23,28),0);
        CHECK(source.Buildings.Add(site));
    }
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(start.Begin(GAME_NORMAL));
    start.Commit();
    G::ConfigureScenarioDisplay(nullptr);
    CHECK(B::Enabled(YR_B_TRIGGER_PLAN) && B::Enabled(YR_B_FLIGHT_RULES) && G::RulesActive());
    CheckRanks(source,jet,tank,airport);
    std::puts("PASS rank and veteran icons use the production source");
    const bool active=GameActive;
    GameActive=true;
    ++ScenarioInit;
    qilin.CheckShots(source,at);
    const int before=Anims.Count(),cnt=Bullets.Count();
    auto clear=[&] {
        for(int i=before;i<Anims.Count();++i) Anims[i]->Delete_Me();
        Process_Deferred_Deletion();
        CHECK(Anims.Count()==before && Bullets.Count()==cnt);
    };
    auto ready=[&](SuperWeaponTypeClass& sw)->SuperClass& {
        auto& act=*source.SuperWeapon[sw.HeapID];
        act.IsPresent=act.IsReady=true;
        act.IsSuspended=false;
        return act;
    };
    auto expect=[&](SuperWeaponTypeClass& sw,Result expected,std::initializer_list<const AnimTypeClass*> effects={}) {
        CHECK(ExecuteMapStrike(*source.SuperWeapon[sw.HeapID],at)==expected);
        CHECK(Anims.Count()==before+int(effects.size()));
        int i=before;
        for(auto* type:effects) {
            const auto* a=Anims[i++];
            CHECK(a->Type==type && !a->IsInLimbo && a->Owner==&source);
            CHECK(a->Get_Coord()==tile.As_Coord());
        }
        clear();
    };
    expect(noPayload,Result::Rejected);
    expect(absent,Result::Rejected);
    expect(zero,Result::Activated);
    wh.IsConventional=true;
    tile.Land=LAND_WATER;
    expect(blast,Result::Activated,{&water});
    expect(trigger,Result::Activated,{&water});
    tile.IsUnderBridge=true;
    expect(blast,Result::Activated,{&fx});
    expect(trigger,Result::Activated,{&fx});
    tile.IsUnderBridge=false;
    tile.Land=LAND_CLEAR;
    wh.IsConventional=false;
    blast.SW.Warhead=Warheads.ID(&multi);
    blast.SW.Damage=0;
    expect(blast,Result::Activated,{&fx,&extra});
    blast.SW.Warhead=Warheads.ID(&wh);
    blast.SW.Damage=1;
    Target mobile;
    mobile.House=PlayerPtr;
    mobile.Class=&tank;
    mobile.IsActive=mobile.IsDown=true;
    mobile.IsInLimbo=false;
    mobile.Strength=100;
    mobile.PositionCoord=tile.As_Coord();
    tile.OccupierPtr=&mobile;
    expect(blast,Result::Activated,{&fx});
    CHECK(mobile.hits==1);
    expect(trigger,Result::Activated,{&fx});
    CHECK(mobile.hits==2);
    trigger.SW.Warhead=Warheads.ID(&wh);
    expect(trigger,Result::Activated,{&fx,&fx});
    CHECK(mobile.hits==4);
    trigger.SW.Warhead=-1;
    source.Credits=600;
    auto& no=ready(noPayload);
    CHECK(ExecuteOrder(no,at,false,false)==Result::Rejected && source.Credits==600 && no.IsReady);
    auto& paid=ready(trigger);
    CHECK(ExecuteOrder(paid,at,false,false)==Result::Activated && source.Credits==500 &&
        !paid.IsReady && paid.ShotsFired==1 && mobile.hits==5 && Anims.Count()==before+1);
    tile.OccupierPtr=nullptr;
    mobile.IsDown=false;
    clear();
    std::puts("PASS GenericWarhead, Detonate.Weapon, dual and empty payloads, land, water, bridge and zero damage");

    {
        namespace C=G::Counters;
        const int savedFrame=Frame;
        const auto base=source.BaseCenter;
        const bool human=source.IsHuman;
        source.IsHuman=true;
        source.BaseCenter=at;
        Frame=100;
        source.Credits=0;
        auto& cash=ready(income);
        CHECK(income.SW.Auto && income.SW.Warhead==Warheads.ID(&harmless));
        CHECK(!AresSW::Tick(cash) && cash.IsReady && !cash.ShotsFired);
        Frame+=15;
        CHECK(yard.ExtraSupers.Add(income.HeapID));
        CHECK(cash.AI(false) && source.Credits==500 && !cash.IsReady && cash.ShotsFired==1);
        yard.ExtraSupers.Delete(income.HeapID);
        CHECK(C::GrantVirtual(source,provider.HeapID,1));
        Frame+=income.RechargeTime;
        cash.AI(false);
        CHECK(cash.IsReady && source.Credits==500);
        CHECK(cash.AI(false) && source.Credits==1000 && !cash.IsReady && cash.ShotsFired==2);
        CHECK(C::RevokeVirtual(source,provider.HeapID,1,1)==1);
        CHECK(!C::VirtualProvider(source,income.HeapID) && cash.Lose());
        std::puts("PASS automatic income from a real extra slot and a limbo-only provider, with recharge");

        auto& bad=ready(empty);
        CHECK(ExecuteOrder(bad,CELL_NONE,true,false)==Result::Rejected && source.Credits==1000 &&
            bad.DeliveryFrame<0 && bad.IsReady && !bad.ShotsFired);
        auto& buy=ready(license);
        CHECK(AresSW::Instant(license) && AresSW::Available(buy));
        source.Credits=999;
        CHECK(ExecuteOrder(buy,CELL_NONE,true,false)==Result::Rejected && !C::VirtualCount(source,permit.HeapID));
        source.Credits=1000;
        CHECK(buy.CanFire() && source.Place_Special_Blast(SuperWeaponType(license.HeapID),Cell(0,0)));
        CHECK(buy.ShotsFired==1 && buy.DeliveryFrame<0 && !buy.IsPresent && source.Credits==0 &&
            C::VirtualCount(source,permit.HeapID)==1);
        CHECK(ExecuteOrder(buy,CELL_NONE,true,false)==Result::Rejected && source.Credits==0);
        CHECK(C::RevokeVirtual(source,permit.HeapID,-1,1)==1);
        license.SW.Deferment=0;
        CHECK(ExecuteMapStrike(buy,at)==Result::Activated && C::VirtualCount(source,permit.HeapID)==1);
        CHECK(C::RevokeVirtual(source,permit.HeapID,-1,1)==1);
        std::puts("PASS limbo-only UnitDelivery charges once, supports immediate strikes and refuses empty grants");

        const int id=lock.HeapID;
        auto& candidate=*source.SuperWeapon[offer.HeapID];
        CHECK(G::Units::VirtualVanishDelay(lock)==2 && !G::Units::VirtualVanishDelay(permanent));
        CHECK(AresSW::Available(candidate) && C::GrantVirtual(source,id,1) && !AresSW::Available(candidate));
        CHECK(C::GrantVirtual(source,permanent.HeapID,1));
        ++Frame;
        C::ExpireVirtual(source);
        CHECK(!AresSW::Available(candidate) && C::GrantVirtual(source,id,1) && C::GrantVirtual(source,id,1));
        CHECK(C::GrantVirtual(source,id,2) && C::RevokeVirtual(source,id,1,1,true)==1);
        IStream* stream=nullptr;
        CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
        CHECK(SUCCEEDED(C::Save(stream,source.CounterData)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
        C::Clear(source.CounterData);
        CHECK(SUCCEEDED(C::Load(stream,source.CounterData)));
        stream->Release();
        ++Frame;
        C::ExpireVirtual(source);
        CHECK(C::VirtualCount(source,id)==2 && !AresSW::Available(candidate));
        CHECK(C::RevokeVirtualGroup(source,2,1)==1 && C::GrantVirtual(source,id,2));
        ++Frame;
        C::ExpireVirtual(source);
        CHECK(C::VirtualCount(source,id)==1 && !AresSW::Available(candidate));
        ++Frame;
        C::ExpireVirtual(source);
        CHECK(!C::VirtualCount(source,id) && AresSW::Available(candidate));
        CHECK(C::VirtualCount(source,permanent.HeapID)==1 && C::RevokeVirtualGroup(source,1,1)==1);
        if (airport) {
            CHECK(C::Active(YR_CT_PANEL) && C::Active(YR_CT_PICK));
            YR_ChoiceV1 rows[2]{};
            YR_CounterViewV1 menu{sizeof(menu),0,2,rows};
            const auto refresh=[&] {
                C::Run(YR_CT_PANEL,&source,nullptr,nullptr,nullptr,0,nullptr,nullptr,-1,-1,&menu);
                CHECK(menu.count==2);
            };
            refresh();
            CHECK(rows[0].enabled && rows[1].enabled);
            CHECK(!cash.IsPresent);
            C::Run(YR_CT_PICK,&source,"ORD_FUND",nullptr,nullptr,0);
            source.AISupers();
            CHECK(cash.IsPresent && !cash.Is_Suspended() && !cash.IsReady);
            refresh();
            CHECK(rows[0].level==1 && menu.cooldown==6750 && !rows[1].enabled &&
                C::VirtualCount(source,id)==1 && C::VirtualCount(source,provider.HeapID)==1);
            Frame+=2;
            C::ExpireVirtual(source);
            CHECK(!C::VirtualCount(source,id) && AresSW::Available(candidate));
            CHECK(income.RechargeTime>0 && income.RechargeTime<6747);
            Frame+=income.RechargeTime;
            cash.AI(false);
            CHECK(cash.IsReady);
            CHECK(cash.AI(false) && !cash.IsReady && source.Credits==500);
            Frame+=6747-income.RechargeTime;
            refresh();
            CHECK(menu.cooldown==1 && !rows[1].enabled);
            C::Run(YR_CT_PICK,&source,"ORD_SECOND",nullptr,nullptr,1);
            CHECK(source.Credits==500);
            ++Frame;
            refresh();
            CHECK(!menu.cooldown && rows[1].enabled);
            C::Run(YR_CT_PICK,&source,"ORD_SECOND",nullptr,nullptr,1);
            refresh();
            CHECK(rows[1].level==1 && source.Credits==525 && menu.cooldown==6750);
            CHECK(C::RevokeVirtualGroup(source,1,1)==1);
            source.Update_Present_Super_Weapons();
            CHECK(!cash.IsPresent);
            std::puts("PASS protocol income, second selection denied at 6749 and accepted at 6750");
        }
        source.BaseCenter=base;
        source.IsHuman=human;
        Frame=savedFrame;
        clear();
        std::puts("PASS timed virtual protocol blockers, restored deadlines, early removal, regrant and AllowLimboed=no");
    }

    CHECK((mother.TrajectoryFlags&YR_SHOT_GROUND_FOOT) && (second.TrajectoryFlags&YR_SHOT_GROUND_FOOT) &&
        (third.TrajectoryFlags&YR_SHOT_CUSTOM) && !(third.TrajectoryFlags&YR_SHOT_GROUND_FOOT));
    mobile.PositionCoord=Coord(at.X*256+40,at.Y*256+92,512);
    auto* probe=Create_Bullet(&mother,&mobile,&launcher,1,&wh,35,false);
    CHECK(probe);
    probe->Set_Weapon_Type(&barrage);
    CHECK(probe->Unlimbo(launcher.Center_Coord(),TVelocity3D<double>(1.,0.,1.)));
    CHECK(probe->TarCom==&tile && probe->TargetCoords==tile.As_Coord());
    probe->Release();
    mobile.IsInLimbo=true;
    auto& sc=ready(self);
    cannon.Weapons[0].Weapon=&gun;
    wh.IsConventional=true;
    const auto center=launcher.Center_Coord();
    Map[center].Land=LAND_WATER;
    CHECK(self.Action==ACTION_NONE && AresSW::Tick(sc));
    CHECK(Anims.Count()==before+1 && Anims[before]->Type==&water && Anims[before]->Get_Coord()==center &&
        Anims[before]->Owner==&source && launcher.PulseIndex==-1);
    clear();
    Map[center].Land=LAND_CLEAR;
    wh.IsConventional=false;
    cannon.Weapons[0].Weapon=&barrage;
    std::puts("PASS EMPulse.TargetSelf uses the firing site for the instant impact");

    auto& pulse=ready(emp);
    // Exercise the real BulletClass::AI clock during a managed flight. Even
    // with a rotating strip configured, the native sequence plays its intro
    // once, includes AnimHigh, and then repeats from AnimLow.
    mother.NoRotate=false;
    mother.AnimLength=11;
    mother.AnimLow=2;
    mother.AnimHigh=4;
    mother.AnimRate=2;
    source.Credits=10000;
    CHECK(AresSW::PreviewTarget(pulse,at));
    CHECK(ExecuteOrder(pulse,at,false,false)==Result::Activated && source.Credits==7500 && !pulse.IsReady);
    CHECK(launcher.PulseIndex==emp.HeapID && other.PulseIndex==next.HeapID &&
        !source.SuperWeapon[next.HeapID]->IsPresent && !AresPowers::CanPulse(pulse,at));
    // The free successor has its own site. Retire it before tracing one complete salvo.
    B::EndPulse(other);
    bool charged=false;
    for(int i=0;i<200 && launcher.PulseIndex>=0;++i) {
        const int ticks=launcher.Do_MISSION_MISSILE();
        Frame+=ticks;
        if(ticks==300) {
            CHECK(!charged && Bullets.Count()==cnt);
            charged=true;
        }
    }
    CHECK(charged && launcher.PulseIndex==-1 && Bullets.Count()==cnt+1 && Bullets[cnt]->Class==&mother);
    constexpr int sequence[]={0,0,1,1,2,2,3,3,4,4,2,2,3};
    int checkedFrames=0;
    bool apex=false;
    int peak=0;
    for(int step=0; step<200 && Bullets.Count()>cnt; ++step) {
        int total=Bullets.Count();
        if (step<int(std::size(sequence))) {
            CHECK(Bullets[cnt]->Class==&mother && Bullets[cnt]->Shape_Number()==sequence[step]);
            ++checkedFrames;
        }
        for(int i=total-1;i>=cnt;--i) if(Bullets[i]->IsActive && !Bullets[i]->IsInLimbo) Bullets[i]->AI();
        ++Frame;
        Process_Deferred_Deletion();
        peak=(std::max)(peak,Bullets.Count()-cnt);
        if (!apex && Bullets.Count()==cnt+3) {
            for(int i=cnt;i<cnt+3;++i)
                CHECK(Bullets[i]->Class==&second && Bullets[i]->SourceCoords.Z>2000);
            apex=true;
        }
    }
    CHECK(apex && peak==36 && Bullets.Count()==cnt && Anims.Count()==before+36 && source.Credits==7500);
    CHECK(checkedFrames==int(std::size(sequence)));
    std::puts("PASS projectile AnimLow/AnimHigh intro, inclusive loop and two-tick rate during flight");
    clear();
    std::puts("PASS artillery charge, linked free strike, 65-degree arc, 3 children and 36 terminal impacts");
    for(auto* site:{&launcher,&other}) {
        source.Buildings.Delete(site);
        site->IsInLimbo=true;
    }
    --ScenarioInit;
    GameActive=active;
    G::ClearScenarioDisplay();
    G::GameModule().Stop();
    Rule->SplashList.Delete(&water);
    RuleINI=oldRule;
    Map.Array.Resize(0);
    Map.PlayRect=savedPlay;
    Map.LocalRect=savedLocal;
    CoRevokeClassObject(cookie);
    CoUninitialize();
    return 0;
}
}
