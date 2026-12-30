// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/ai_assault.h"
#include "house.h"
#include "building.h"
#include "builtype.h"
#include "unit.h"
#include "unittype.h"
#include "weapon.h"
#include "warhead.h"
#include "bullettype.h"

static void CheckAssaultObjectives(HouseClass& owner)
{
    struct Site final : BuildingClass {
        WeaponDataStruct bank{};
        Coord Center_Coord() const override { return Get_Coord(); }
        bool In_Air() const override { return false; }
        const WeaponDataStruct* Get_Class_Weapon_Data(int slot) const override {
            return slot==0 ? &bank : nullptr;
        }
        void Init(BuildingTypeClass& type,HouseClass& house,Coord at) {
            Class=&type; House=&house;
            ObjectClass::Set_Coord(at);
            IsActive=IsDown=IsDiscoveredByComputer=true;
            IsInLimbo=IsSinking=DestructionSettled=false;
            Strength=100;
        }
        ~Site() override {
            IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr;
        }
    };
    struct Vehicle final : UnitClass {
        WeaponDataStruct bank{};
        Coord Center_Coord() const override { return Get_Coord(); }
        bool In_Air() const override { return false; }
        int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
        const WeaponDataStruct* Get_Class_Weapon_Data(int slot) const override {
            return slot==0 ? &bank : nullptr;
        }
        void Init(UnitTypeClass& type,HouseClass& house,Coord at) {
            Class=&type; House=&house;
            ObjectClass::Set_Coord(at);
            IsActive=IsDown=IsDiscoveredByComputer=true;
            IsInLimbo=IsSinking=DestructionSettled=false;
            Strength=100;
            CurrentMission=MISSION_GUARD; MissionQueue=MISSION_NONE;
        }
        ~Vehicle() override {
            TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
            IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr;
        }
    };

    HouseClass enemy(owner.Class);
    const int cursor=owner.AIJobs.assault_cursor;
    Check(!owner.Is_Ally(&enemy),"E9 assault fixture uses a distinct hostile house");
    UnitTypeClass tankType("E9_ASSAULT_TANK"),controlType("E9_ASSAULT_CONTROL");
    tankType.LandTargeting=0;
    tankType.OpenTopped=false;
    tankType.ImmuneToPsionics=tankType.ImmuneToPsionicWeapons=false;
    BuildingTypeClass yardType("E9_ASSAULT_YARD"),factoryType("E9_ASSAULT_FACTORY"),siteType("E9_ASSAULT_SITE");
    yardType.IsConstructionYard=true;
    yardType.ToBuild=siteType.ToBuild=RTTI_NONE;
    factoryType.IsConstructionYard=siteType.IsConstructionYard=false;
    factoryType.ToBuild=RTTI_UNITTYPE;
    yardType.IsImmune=factoryType.IsImmune=siteType.IsImmune=false;
    yardType.Armor=factoryType.Armor=siteType.Armor=ArmorType(0);
    BulletTypeClass round("E9_ASSAULT_ROUND");
    round.IsAntiGround=true; round.IsAntiAircraft=false;
    WarheadTypeClass warhead("E9_ASSAULT_WARHEAD");
    warhead.Modifier[0]=1.0;
    WeaponTypeClass gun("E9_ASSAULT_GUN"),controlGun("E9_ASSAULT_CONTROL_GUN");
    gun.Bullet=&round; gun.WarheadPtr=&warhead;
    controlGun.Range=256;
    Site yard,factory,site;
    yard.Init(yardType,enemy,Coord(2048,0,0));
    factory.Init(factoryType,enemy,Coord(0,1024,0));
    site.Init(siteType,enemy,Coord(0,2048,0));
    enemy.Buildings.Add(&yard); enemy.Buildings.Add(&factory); enemy.Buildings.Add(&site);
    Vehicle tank,controller;
    tank.Init(tankType,owner,Coord(0,0,0));
    controller.Init(controlType,enemy,Coord(1024,0,0));
    tank.bank.Weapon=&gun;
    controller.bank.Weapon=&controlGun;
    std::map<int,TechnoClass*> fields{{controller.Fetch_ID(),&controller}};
    const auto compare=[&](BuildingClass* expected,int start,int budget,bool avoid,int next,const char* name) {
        owner.AIJobs.assault_cursor=start;
        auto* direct=GameExtensions::AIField::ChooseObjective(owner,enemy,tank,fields,budget,avoid,false);
        const int directCursor=owner.AIJobs.assault_cursor;
        owner.AIJobs.assault_cursor=start;
        auto* planned=GameExtensions::AIField::ChooseObjective(owner,enemy,tank,fields,budget,avoid,true);
        Check(direct==expected && planned==direct && directCursor==next &&
            owner.AIJobs.assault_cursor==directCursor,name);
    };

    // Three candidates and one controller enter the bounded batch path.
    compare(&yard,0,3,false,0,"E9 assault direct and planned prefer a yard over a nearer factory");
    compare(&factory,0,3,true,0,"E9 assault direct and planned avoid a controller crossing");
    controller.ObjectClass::Set_Coord(Coord(1024,256,0));
    compare(&yard,0,3,true,0,"E9 assault exact controller tangency remains safe");
    controller.ObjectClass::Set_Coord(Coord(1024,255,0));
    compare(&factory,0,3,true,0,"E9 assault one lepton inside the controller range is blocked");
    tankType.ImmuneToPsionics=true;
    compare(&yard,0,3,true,0,"E9 assault psionic immunity bypasses route avoidance");
    tankType.ImmuneToPsionics=false;
    tankType.ImmuneToPsionicWeapons=true;
    compare(&yard,0,3,true,0,"E9 assault psionic weapon immunity also bypasses avoidance");
    tankType.ImmuneToPsionicWeapons=false;
    controller.House=&owner;
    compare(&yard,0,3,true,0,"E9 assault an allied controller does not block the route");
    controller.House=&enemy;
    controller.IsDiscoveredByComputer=false;
    compare(&yard,0,3,true,0,"E9 assault an undiscovered controller does not block the route");
    controller.IsDiscoveredByComputer=true;
    yard.bank.Weapon=&controlGun;
    fields.clear(); fields.emplace(yard.Fetch_ID(),&yard);
    compare(&yard,0,3,true,0,"E9 assault a controller objective does not block its own route");
    fields.clear(); fields.emplace(controller.Fetch_ID(),&controller);

    yard.IsInLimbo=true;
    compare(&factory,0,3,false,0,"E9 assault a hidden building cannot become an objective");
    yard.IsInLimbo=false;
    yard.DestructionSettled=true;
    compare(&factory,0,3,false,0,"E9 assault a settled building cannot become an objective");
    yard.DestructionSettled=false;
    yardType.IsImmune=true;
    compare(&factory,0,3,false,0,"E9 assault an immune building fails native attack admission");
    yardType.IsImmune=false;
    yard.IsDiscoveredByComputer=false;
    compare(&factory,0,3,false,0,"E9 assault undiscovered objectives are skipped before ranking");
    compare(nullptr,0,1,true,1,"E9 assault a rejected objective still advances the bounded cursor");
    compare(&factory,0,2,true,2,"E9 assault budget includes rejected slots and preserves the next cursor");
    siteType.ToBuild=RTTI_UNITTYPE;
    site.ObjectClass::Set_Coord(factory.Get_Coord());
    compare(&factory,0,3,true,0,"E9 assault equal rank and distance retain the first roster entry");
    compare(&site,2,3,true,2,"E9 assault equal ranks retain the first entry after cursor rotation");
    site.ObjectClass::Set_Coord(Coord(0,512,0));
    compare(&site,0,3,true,0,"E9 assault distance breaks a tie within the same priority");
    compare(&site,-1,3,true,0,"E9 assault negative cursor restarts at the first roster slot");
    yard.IsDiscoveredByComputer=true;
    compare(&yard,14,2,false,1,"E9 assault an oversized cursor wraps before consuming its budget");
    tank.bank.Weapon=nullptr;
    compare(nullptr,0,3,true,0,"E9 assault an unarmed unit cannot select an otherwise valid objective");
    compare(nullptr,2,0,true,2,"E9 assault zero budget leaves the cursor untouched");

    enemy.Buildings.Delete(&yard); enemy.Buildings.Delete(&factory); enemy.Buildings.Delete(&site);
    owner.AIJobs.assault_cursor=cursor;
}
