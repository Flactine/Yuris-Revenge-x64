// SPDX-License-Identifier: GPL-3.0-or-later
// Native integration fixture with the release modules. No test-provider callbacks.
#include "game/extensions/scenario_display.h"
#include "game/extensions/airport.h"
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

static void CheckRanks(HouseClass& owner,UnitTypeClass& jet,UnitTypeClass& tank,bool airport)
{
    using namespace AresRequirements;
    CHECK(GameExtensions::Airport::Restricted(jet)==airport && !GameExtensions::Airport::Restricted(tank));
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
    bool apex=false;
    int peak=0;
    for(int step=0; step<200 && Bullets.Count()>cnt; ++step) {
        int total=Bullets.Count();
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
