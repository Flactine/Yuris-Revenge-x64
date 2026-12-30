// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/kill_experience.h"
#include <limits>

static void CheckKillExperience()
{
    using XP=YR::ECS::KillExperience;
    using Grant=XP::Grant;
    Check(Grant::Whole(.99)==0 && Grant::Whole(1.)==1 && Grant::Whole(-2.)==0 &&
        Grant::Whole(std::numeric_limits<double>::quiet_NaN())==0 &&
        Grant::Whole(std::numeric_limits<double>::infinity())==INT_MAX,
        "E8 fractional, invalid and huge experience shares stay in native range");
    Check(Grant{nullptr,9}.Weighted(1.5)==13 && Grant{nullptr,INT_MAX}.Weighted(2.)==INT_MAX,
        "E8 attached experience is applied to whole points with a second truncation");

    HouseTypeClass a("XP_BLUE"),b("XP_RED");
    HouseClass owner(&a),enemy(&b);
    UnitTypeClass vehicle("XP_BUS"),unit("XP_UNIT"),master("XP_MASTER");
    vehicle.IsTrainable=unit.IsTrainable=master.IsTrainable=true;
    struct Vehicle final : UnitClass {
        ~Vehicle() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
    } bus,passenger,controller;
    bus.Class=&vehicle;
    passenger.Class=&unit;
    controller.Class=&master;
    bus.House=passenger.House=controller.House=&owner;
    bus.IsActive=passenger.IsActive=controller.IsActive=true;
    auto resolve=[&](TechnoClass& shooter) {return XP::Resolve(shooter,&enemy,101);};
    Check(!XP::Resolve(bus,&owner,100).shooter.recipient && !XP::Resolve(bus,&enemy,0).shooter.recipient,
        "E8 allied target and zero reward skip all experience");

    passenger.SpawnOwner=&bus;
    bus.MindControlledBy=&controller;
    master.Experience.MindControlSelf=.25;
    master.Experience.MindControlVictim=.5;
    vehicle.Experience.SpawnOwner=.25;
    vehicle.Experience.Spawn=.75;
    auto plan=resolve(passenger);
    std::string order;
    plan.Apply([&](TechnoClass& who,Grant grant) {
        order+=&who==&controller ? 'c' : &who==&bus ? 'l' : &who==&passenger ? 's' : '!';
        if (grant.recipient!=&who) order+='!';
    },[&](TechnoClass&) {order+='p';});
    Check(order=="cls" && plan.controller.base==25 && plan.launcher.base==12 &&
        plan.shooter.base==37 && plan.shooter.Weighted(1.5)==55,
        "E8 controller, launcher and shot shares apply in order before per-unit multipliers");
    bus.MindControlledBy=nullptr;
    unit.IsTrainable=false;
    unit.MissileSpawn=true;
    plan=resolve(passenger);
    Check(plan.shooter.recipient==&bus && plan.shooter.base==101 && !plan.launcher.recipient,
        "E8 untrainable missile redirects once to its launcher");
    passenger.SpawnOwner=nullptr;
    Check(!resolve(passenger).shooter.recipient,"E8 orphan missile has no experience beneficiary");
    unit.IsTrainable=true;
    unit.MissileSpawn=false;

    vehicle.Gunner=true;
    vehicle.Experience.FromPassengers=false;
    vehicle.Experience.PromotePassengers=false;
    vehicle.Experience.Passenger=.375;
    bus.Cargo.Attach(&passenger);
    Check(!resolve(bus).shooter.recipient,"E8 disabled gunner promotion does not reward the carrier");
    vehicle.Experience.PromotePassengers=true;
    plan=resolve(bus);
    Check(plan.shooter.recipient==&passenger && plan.shooter.base==37 && plan.immediate,
        "E8 gunner receives weighted points and immediate silent promotion");
    vehicle.Experience.Passenger=.001;
    order.clear();
    resolve(bus).Apply([&](TechnoClass&,Grant) {order+='x';},[&](TechnoClass& who) {
        order+=&who==&passenger ? 'p' : '!';
    });
    Check(order=="p","E8 sub-point gunner share still refreshes the existing rank");
    bus.Cargo.Detach_Object();
    vehicle.Gunner=false;
    vehicle.Experience.FromPassengers=true;
    vehicle.Experience.Passenger=.5;
    passenger.InOpenToppedTransport=true;
    passenger.Transporter=&bus;
    bus.Veterancy.Experience=0;
    Check(resolve(passenger).shooter.recipient==&bus,
        "E8 open-topped shot trains its non-elite allied carrier");
    bus.Veterancy.Set_Elite(true);
    plan=resolve(passenger);
    Check(plan.shooter.recipient==&passenger && plan.shooter.base==50 && !plan.immediate,
        "E8 elite open-topped carrier passes experience to its passenger");
    passenger.InOpenToppedTransport=false;
    passenger.Transporter=nullptr;

    {
        struct Plane final : AircraftClass {
            ~Plane() override {Airstrike=nullptr;Class=nullptr;House=nullptr;IsInLimbo=true;}
        } plane;
        AircraftTypeClass aircraft("XP_JET");
        aircraft.IsTrainable=true;
        AirstrikeClass strike;
        plane.Class=&aircraft;
        plane.House=&owner;
        plane.Airstrike=&strike;
        strike.Owner=&passenger;
        unit.Experience.FromAirstrike=true;
        unit.Experience.Airstrike=.75;
        plan=resolve(plane);
        Check(plan.shooter.recipient==&passenger && plan.shooter.base==75,
            "E8 airstrike director receives its configured reward");
        unit.Experience.FromAirstrike=false;
        Check(resolve(plane).shooter.recipient==&plane,"E8 disabled director credit stays on the plane");
        plane.Airstrike=nullptr;
        plane.Class=nullptr;
    }
    {
        BuildingTypeClass bunker("XP_GARR");
        InfantryTypeClass soldier("XP_SOLD");
        bunker.IsTrainable=false;
        soldier.IsTrainable=true;
        struct Gun final : InfantryClass {
            ~Gun() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
        } first,second;
        struct Fort final : BuildingClass {
            bool CanOccupyFire() const override {return true;}
            ~Fort() override {Occupants.Clear();Class=nullptr;House=nullptr;IsInLimbo=true;}
        } fort;
        fort.Class=&bunker;
        first.Class=second.Class=&soldier;
        fort.House=first.House=second.House=&owner;
        fort.Occupants.Add(&first);
        fort.Occupants.Add(&second);
        fort.FiringOccupantIndex=1;
        plan=resolve(fort);
        Check(plan.shooter.recipient==&second && plan.immediate && plan.shooter.base==101,
            "E8 only the firing garrison occupant receives immediate experience");
        fort.FiringOccupantIndex=2;
        Check(!resolve(fort).shooter.recipient,"E8 stale garrison seat is not redirected to another occupant");
    }
}
