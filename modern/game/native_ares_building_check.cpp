// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "building_index.h"
#include "building_shadow.h"
#include "factory_defense.h"
#include "game/ecs/mission_targeting.h"
#include "building.h"
#include "builtype.h"
#include "factory.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "super.h"
#include "suprtype.h"
#include "unit.h"
#include "unittype.h"
#include <cstdio>
#include <cstring>
#include <climits>
#include <new>

namespace {
// Zeroed world fixtures live until process exit; tests launch no game or assets.
template<class T> T& Make() { return *new (new unsigned char[sizeof(T)]{}) T(NoInitClass()); }
int failures = 0;
void Check(bool ok, char const* name) { std::printf("%s %s\n", ok ? "PASS" : "FAIL", name); failures += !ok; }

class Factory final : public BuildingClass {
public:
    Factory(NoInitClass const& n) : BuildingClass(n) {}
    bool Armed = false;
    int Shots = 0;
    int Searches = 0;
    AbstractClass* Found = nullptr;
    FireErrorType Error = FIRE_OK;
    bool Is_Weapon_Equipped() const override { return Armed; }
    int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
    FireErrorType Can_Fire(AbstractClass*, int, bool) const override { return Error; }
    BulletClass* Fire_At(AbstractClass*, int) override { ++Shots; return nullptr; }
    void Assign_Target(AbstractClass* target) override { TarCom = target; }
    bool Target_Something_Nearby(const Coord&, ThreatType threat) override {
        ++Searches;
        Assign_Target(Found);
        return threat == THREAT_RANGE && TarCom;
    }
    bool Enter_Idle_Mode(bool, bool) override { QueueMission(MISSION_GUARD, false); return false; }
    int Result = 2, Calls = 0;
    bool Borrowed = false;
    BuildingClass* Source = nullptr;
    FactoryClass* Expected = nullptr;
    BuildingClass* Withdraw = nullptr;
    BuildingClass* Register = nullptr;
    int Exit_Object(TechnoClass*, Cell) override
    {
        ++Calls;
        Borrowed = BuildingClass::Factory == Expected && Source->Factory == nullptr;
        if (Withdraw) { BuildingIndex::Remove(Withdraw); Withdraw = nullptr; }
        if (Register) { BuildingIndex::Synchronize(Register); Register = nullptr; }
        return Result;
    }
};
void Setup(BuildingClass& building, BuildingTypeClass& type, HouseClass& owner)
{
    building.Class = &type; building.House = &owner;
    // NoInit skips RadioClass's mandatory contact slot. Closing a factory
    // door queries contact zero even when the produced vehicle has left.
    building.SetLinkCount(1);
    building.IsActive = true; building.IsInLimbo = false; building.IsOn = true; building.Strength = 100;
    building.CurrentMission = MISSION_GUARD; building.MissionQueue = MISSION_NONE;
}

void ExitSharing(HouseClass& owner, HouseClass& other)
{
    auto& a = *new BuildingTypeClass("IDXFACTORYA");
    auto& b = *new BuildingTypeClass("IDXFACTORYB");
    auto& unitType = *new UnitTypeClass("IDXPRODUCT");
    a.ToBuild = b.ToBuild = RTTI_UNITTYPE; a.IsWeaponsFactory = b.IsWeaponsFactory = true;
    auto& source = Make<Factory>(); auto& first = Make<Factory>(); auto& second = Make<Factory>();
    Setup(source, a, owner); Setup(first, b, owner); Setup(second, a, owner);
    auto& gun = Make<Factory>();
    Setup(gun, a, owner);
    gun.Armed = true;
    a.CanPassiveAquire = true;
    a.OpportunityFire = false;
    a.IsTurretEquipped = true;
    gun.CurrentMission = MISSION_ATTACK;
    gun.TarCom = &first;
    gun.QueueMission(MISSION_UNLOAD, false);
    gun.QueueMission(MISSION_ATTACK, true);
    Check(gun.MissionQueue == MISSION_UNLOAD && gun.Ready_To_Next_Mission() && gun.Commence(), "attack cannot steal a reserved exit");
    gun.IsReadyToCommence = false;
    const int doorTimer = gun.Mission_Timer_Value();
    const int doorPhase = gun.Status;
    gun.ShouldLoseTargetNow = true;
    Check(!YR::ECS::MissionTargeting::Release(gun) && gun.TarCom == &first && gun.ShouldLoseTargetNow,
        "E9 armed factory exit retains its passive target before dispatch");
    YR::ECS::MissionTargeting::Scan(gun);
    Check(!gun.Searches && gun.TarCom == &first && gun.CurrentMission == MISSION_UNLOAD &&
        gun.MissionQueue == MISSION_NONE && gun.Status == doorPhase && gun.Mission_Timer_Value() == doorTimer,
        "E9 armed factory exit with a target skips reacquisition and preserves the door");
    gun.TarCom = nullptr;
    gun.Found = &first;
    gun.ShouldLoseTargetNow = false;
    YR::ECS::MissionTargeting::Scan(gun);
    Check(gun.Searches == 1 && gun.TarCom == &first && gun.ShouldLoseTargetNow &&
        gun.CurrentMission == MISSION_UNLOAD && gun.MissionQueue == MISSION_NONE && gun.Status == doorPhase &&
        gun.Mission_Timer_Value() == doorTimer && !gun.IsReadyToCommence,
        "E9 armed factory exit reacquires through targeting without taking the door mission");
    gun.ShouldLoseTargetNow = false;
    for (int phase = 0; phase < 5; ++phase) {
        gun.Status = phase;
        gun.QueueMission(MISSION_ATTACK, true);
        FactoryDefense::Tick(gun);
        Check(gun.Shots == phase + 1 && gun.Status == phase && gun.Mission_Timer_Value() == doorTimer &&
            gun.CurrentMission == MISSION_UNLOAD && gun.MissionQueue == MISSION_NONE &&
            !gun.IsReadyToCommence, "fire keeps the door phase, timer and mission");
    }
    gun.Error = FIRE_RANGE;
    FactoryDefense::Tick(gun);
    Check(!gun.TarCom && gun.Shots == 5 && gun.MissionQueue == MISSION_NONE && gun.Status == 4,
        "losing a target does not interrupt closing");
    Check(gun.CanOpportunityFire(), "armed exit can reacquire targets without OpportunityFire");
    a.CanPassiveAquire = false;
    Check(!gun.CanOpportunityFire(), "CanPassiveAquire=no remains effective during exit");
    a.CanPassiveAquire = true;
    gun.Error = FIRE_REARM; gun.TarCom = &first;
    FactoryDefense::Tick(gun);
    Check(gun.Shots == 5 && gun.TarCom && gun.Status == 4, "rearm does not consume the target or reset the door");
    gun.Error = FIRE_OK; gun.TarCom = &first; gun.EMPLockRemaining = 1;
    FactoryDefense::Tick(gun);
    gun.EMPLockRemaining = 0; gun.Armed = false;
    FactoryDefense::Tick(gun);
    gun.Armed = true; gun.MissionQueue = MISSION_DECONSTRUCTION;
    FactoryDefense::Tick(gun);
    Check(gun.Shots == 5, "EMP, unarmed sites and queued sales cannot fire during exit");

    gun.MissionQueue = MISSION_NONE;
    static const Cell exits[11]{};
    a.ExitList = exits;
    // NoInit skips the normal RadioClass constructor. Door recovery reads slot 0.
    gun.SetLinkCount(1);
    gun.Do_MISSION_UNLOAD();
    Check(gun.Ready_To_Next_Mission() && gun.Commence() && gun.CurrentMission == MISSION_GUARD,
        "a closed armed exit returns to guard without waiting for a turret animation");
    gun.IsReadyToCommence = false;
    gun.QueueMission(MISSION_UNLOAD, true);
    Check(gun.CurrentMission == MISSION_UNLOAD && gun.Status == 0, "next vehicle starts with a fresh door phase");

    auto& factory = Make<FactoryClass>(); source.BuildingClass::Factory = &factory;
    source.CurrentMission = MISSION_UNLOAD;
    auto& product = Make<UnitClass>(); product.Class = &unitType; product.House = &owner;
    source.RadioLinks[0] = &product;
    unitType.JumpJet = true;
    Check(YR::Display::Factory_Art(source).roof, "E7 factory art uses the roof for a jumpjet product");
    unitType.JumpJet = false;
    Check(!YR::Display::Factory_Art(source).roof, "E7 changing the product type refreshes the normal door");
    unitType.BalloonHover = true;
    Check(YR::Display::Factory_Art(source).roof, "E7 hovering products use the roof by default");
    source.RadioLinks[0] = nullptr;
    Check(!YR::Display::Factory_Art(source).roof, "E7 releasing the radio link retires the roof selection");
    unitType.BalloonHover = false;
    first.Source = second.Source = &source; first.Expected = second.Expected = &factory;
    auto reset = [&] {
        BuildingIndex::Clear(); first.Calls = second.Calls = 0;
        BuildingIndex::Synchronize(&source); BuildingIndex::Synchronize(&first); BuildingIndex::Synchronize(&second);
    };
    auto exit = [&] { return source.BuildingClass::Exit_Object(&product, CELL_NONE); };
    reset();
    Check(exit() == 2 && first.Calls == 1 && first.Borrowed, "different factory types share the same land production line");
    Check(source.BuildingClass::Factory == &factory && !first.BuildingClass::Factory,
        "successful exit restores both factory ownership pointers");
    owner.Buildings.Clear(); reset();
    Check(exit() == 2 && first.Calls == 1, "exit lookup uses the index without reading the house's full building list");
    BuildingIndex::Remove(&second);
    b.Naval = true; BuildingIndex::Synchronize(&first); first.Calls = 0;
    Check(exit() == 1 && first.Calls == 0, "naval factories cannot receive land products");
    b.Naval = false; b.ToBuild = RTTI_INFANTRYTYPE; BuildingIndex::Synchronize(&first);
    Check(exit() == 1 && first.Calls == 0, "a different production category is excluded by the index");
    b.ToBuild = RTTI_UNITTYPE; BuildingIndex::Synchronize(&first);
    first.House = &other; BuildingIndex::Synchronize(&first);
    Check(exit() == 1 && first.Calls == 0, "capture removes a factory from its former owner's candidates");
    first.House = &owner; BuildingIndex::Synchronize(&first);
    first.IsInLimbo = true; BuildingIndex::Synchronize(&first);
    Check(exit() == 1 && first.Calls == 0, "removed factories have no exit candidate");
    first.IsInLimbo = false; BuildingIndex::Synchronize(&first);
    first.IsOn = false;
    Check(exit() == 1 && first.Calls == 0, "disabled candidates are not used");
    first.IsOn = true; first.Strength = 0;
    Check(exit() == 1 && first.Calls == 0, "destroying candidates are not used");
    first.Strength = 100; first.MissionQueue = MISSION_DECONSTRUCTION;
    Check(exit() == 1 && first.Calls == 0, "a queued sale cannot receive production");
    first.MissionQueue = MISSION_CONSTRUCTION;
    Check(exit() == 1 && first.Calls == 0, "a queued construction transition cannot receive production");
    first.MissionQueue = MISSION_NONE; first.CurrentMission = MISSION_UNLOAD;
    Check(exit() == 1 && first.Calls == 0, "busy exit missions are skipped");
    first.CurrentMission = MISSION_ATTACK; first.Armed = true;
    Check(exit() == 2 && first.Calls == 1, "an attacking factory can receive a vehicle");
    first.MissionQueue = MISSION_UNLOAD; first.Calls = 0;
    Check(exit() == 1 && first.Calls == 0, "a reserved exit cannot receive another vehicle");
    first.Armed = false; first.MissionQueue = MISSION_NONE;
    first.CurrentMission = MISSION_GUARD; first.BuildingClass::Factory = &factory;
    Check(exit() == 1 && first.Calls == 0, "a factory's own production is never overwritten");
    first.BuildingClass::Factory = nullptr; first.Result = 0; second.Result = 2; reset();
    Check(exit() == 2 && first.Calls == 1 && second.Calls == 1 && second.Borrowed,
        "a blocked first exit tries the next matching factory");
    second.Result = 0; reset();
    Check(exit() == 1 && first.Calls == 1 && second.Calls == 1 && source.BuildingClass::Factory == &factory,
        "all blocked exits keep the product waiting without surrendering its factory");
    first.Withdraw = &second; reset();
    Check(exit() == 1 && first.Calls == 1 && second.Calls == 0,
        "a withdrawn next candidate is skipped safely during a callback");
    first.Register = &second; reset(); BuildingIndex::Remove(&second);
    Check(exit() == 1 && first.Calls == 1 && second.Calls == 0,
        "newly registered candidates wait for the next bounded exit attempt");
    second.Result = 2;
    Check(exit() == 2 && second.Calls == 1, "the following exit attempt sees the new candidate");
    const auto token = BuildingIndex::LastToken(); BuildingIndex::Synchronize(&first);
    Check(BuildingIndex::LastToken() == token, "idempotent presence updates preserve candidate order");
    BuildingIndex::Clear();
}

void Prerequisites(HouseClass& owner, HouseClass& other)
{
    auto& coreType = *new BuildingTypeClass("IDXCORE");
    auto& plainType = *new BuildingTypeClass("IDXPLAIN");
    auto& upgrade = *new BuildingTypeClass("IDXUPGRADE");
    auto& upgrade2 = *new BuildingTypeClass("IDXUPGRADE2");
    auto& target = *new UnitTypeClass("IDXUNLOCKED");
    std::strcpy(upgrade.PowersUpBuilding, coreType.Name());
    std::strcpy(upgrade2.PowersUpBuilding, coreType.Name());
    coreType.Upgrades = 3; coreType.SuperWeapon = static_cast<SuperWeaponType>(0);
    coreType.SuperWeapon2 = static_cast<SuperWeaponType>(1);
    SuperWeaponTypes[0]->AuxBuilding = &upgrade; SuperWeaponTypes[1]->AuxBuilding = &upgrade2;
    auto& core = Make<BuildingClass>(); auto& plain = Make<BuildingClass>();
    Setup(core, coreType, owner); Setup(plain, plainType, owner);
    core.UpgradeLevel = 3; core.Upgrades[0] = &upgrade; core.Upgrades[2] = &upgrade2;
    owner.Buildings.Add(&core); owner.Buildings.Add(&plain);
    owner.Tracking_Active_Add(&core, false); owner.Tracking_Active_Add(&plain, false);
    target.Level = 1; target.Prerequisite.Add(upgrade.HeapID);
    auto available = [&] { return owner.Can_Build(&target, false, false) == 1; };
    Check(available(), "an older upgraded building satisfies the specific prerequisite");
    Check(core.FirstActiveSWIdx() == 0 && core.SecondActiveSWIdx() == 1,
        "installed upgrades satisfy both super weapon AuxBuilding slots");
    Check(owner.ABQuantity.Total() == 2 && owner.ABQuantity.Value(upgrade.HeapID) == 0,
        "derived upgrade counts never inflate the physical building total");
    owner.Buildings.Clear();
    Check(available() && core.FirstActiveSWIdx() == 0,
        "frequent availability queries need no traversal of owned buildings");
    owner.Buildings.Add(&core); owner.Buildings.Add(&plain);
    core.IsOn = false;
    Check(available(), "power-off does not remove an installed prerequisite"); core.IsOn = true;
    DynamicVectorClass<BuildingTypeClass const*> planned;
    Check(owner.AI_Has_Prerequisites(&target, planned, 0), "AI planning recognizes installed upgrades from the index");
    TypeList<int>* groups[] = { &Rule->PrerequisitePower, &Rule->PrerequisiteFactory, &Rule->PrerequisiteBarracks,
        &Rule->PrerequisiteRadar, &Rule->PrerequisiteTech, &Rule->PrerequisiteProc };
    // Each built-in generic group is a distinct documented prerequisite category.
    for (int group = 0; group < 6; ++group) {
        groups[group]->Add(upgrade.HeapID); target.Prerequisite.Clear(); target.Prerequisite.Add(-1 - group);
        Check(available(), "an upgrade can satisfy a configured generic prerequisite group");
        groups[group]->Clear();
    }
    target.Prerequisite.Clear(); target.Prerequisite.Add(upgrade.HeapID); target.Prerequisite.Add(plainType.HeapID);
    Check(available(), "upgrades combine with normal prerequisites as an AND condition");
    owner.ABQuantity.Decrement(plainType.HeapID);
    Check(!available(), "a missing ordinary prerequisite still prevents production");
    owner.ABQuantity.Increment(plainType.HeapID);
    target.Prerequisite.Clear(); target.Level = -1; target.PrerequisiteOverride.Add(upgrade.HeapID);
    Check(available(), "an upgrade satisfies PrerequisiteOverride");
    target.PrerequisiteOverride.Clear(); target.Level = 1; target.Prerequisite.Add(upgrade.HeapID);
    Check(core.Remove_Upgrade() && core.FirstActiveSWIdx() == 0 && core.SecondActiveSWIdx() == SUPER_NONE,
        "selling the last upgrade slot immediately updates AuxBuilding availability");
    core.Upgrades[1] = &upgrade; core.UpgradeLevel = 2; BuildingIndex::Synchronize(&core);
    BuildingIndex::Synchronize(&core);
    Check(core.Remove_Upgrade() && available(), "duplicate upgrade slots keep one remaining prerequisite");
    Check(core.Remove_Upgrade() && !available(), "removing the final copy clears the prerequisite exactly once");
    Check(!owner.AI_Has_Prerequisites(&target, planned, 0), "AI planning loses removed actual upgrades");
    planned.Add(&upgrade);
    Check(owner.AI_Has_Prerequisites(&target, planned, 1), "AI planning retains hypothetical queued upgrade types");
    core.UpgradeLevel = 1; core.Upgrades[0] = &upgrade; BuildingIndex::Synchronize(&core);
    owner.Tracking_Active_Remove(&core, false);
    Check(!available(), "the native active-removal entry clears upgrade ownership");
    owner.Tracking_Active_Add(&core, false);
    Check(available(), "the native active-add entry restores installed upgrade ownership");
    owner.Tracking_Active_Remove(&core, false); owner.Buildings.Delete(&core);
    core.House = &other; other.Buildings.Add(&core); other.Tracking_Active_Add(&core, true);
    Check(!available() && other.Has_Building_Prerequisite(upgrade.HeapID),
        "ownership events move the upgrade contribution to its capturing house");
    BuildingIndex::Forget(&other);
    Check(!other.Has_Building_Prerequisite(upgrade.HeapID), "destroyed owner records cannot survive address reuse");
    BuildingIndex::Rebuild(); BuildingIndex::Rebuild();
    Check(!available() && other.Has_Building_Prerequisite(upgrade.HeapID),
        "post-load rebuild restores owner-relative counts without duplication");
    Check(core.Remove_Upgrade() && !other.Has_Building_Prerequisite(upgrade.HeapID),
        "one final removal clears a repeatedly rebuilt count");
    core.Upgrades[0] = &upgrade; core.UpgradeLevel = 1; BuildingIndex::Synchronize(&core);
    core.Detach(&upgrade, true);
    Check(!other.Has_Building_Prerequisite(upgrade.HeapID), "type invalidation clears its indexed upgrade slot");
    target.Prerequisite.Clear(); target.Prerequisite.Add(INT_MAX);
    Check(!available(), "an absent prerequisite type cannot access past the registry");
    target.Prerequisite.Clear(); target.Prerequisite.Add(-99);
    Check(!available(), "an unknown generic prerequisite is rejected safely");
    core.Upgrades[0] = &upgrade; BuildingIndex::Synchronize(&core); BuildingIndex::Clear();
    Check(!other.Has_Building_Prerequisite(upgrade.HeapID), "scenario reset drops all derived ownership state");
}

class WaitingBuilder final : public BuildingClass {
public:
    WaitingBuilder(NoInitClass const& n) : BuildingClass(n) {}
    int Exit_Object(TechnoClass*, Cell) override { return 1; }
};
class WaitingOrder final : public UnitTypeClass {
public:
    WaitingOrder() : UnitTypeClass("IDXWAITING") {}
    BuildingClass* Builder = nullptr;
    BuildingClass* Who_Can_Build_Me(bool, bool, bool, HouseClass*) const override { return Builder; }
};
class WaitingProduct final : public TechnoClass {
public:
    WaitingProduct(WaitingOrder const& type, HouseClass& owner) : TechnoClass(&owner), type_(&type) {}
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const* Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const*) const override {}
    bool ForceCreate(Coord&, unsigned) override { return false; }
private:
    WaitingOrder const* type_;
};
void WaitingProduction(HouseClass& owner)
{
    auto& type = *new WaitingOrder;
    auto& builderType = *new BuildingTypeClass("IDXWAITFACT");
    auto& builder = Make<WaitingBuilder>(); Setup(builder, builderType, owner);
    type.Builder = &builder;
    auto* product = new WaitingProduct(type, owner);
    product->PurchasePrice = 100;
    auto* factory = new FactoryClass;
    factory->Set(*product);
    owner.Set_Factory(factory, RTTI_UNITTYPE, false, 0);
    const int money = owner.Available_Money();
    Check(!owner.Place_Object(RTTI_UNITTYPE, type.HeapID, false, CELL_NONE) &&
        owner.Fetch_Factory(RTTI_UNITTYPE, false, 0) == factory && factory->Get_Object() == product &&
        factory->Has_Completed() && owner.Available_Money() == money,
        "the native player production path retains a waiting product without refund or deletion");
    if (owner.Fetch_Factory(RTTI_UNITTYPE, false, 0) == factory) {
        factory->Abandon(); owner.Set_Factory(nullptr, RTTI_UNITTYPE, false, 0); delete factory;
    }
}
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Rule = new RulesClass; Scen = new ScenarioClass;
    new SuperWeaponTypeClass("IDXSW1"); new SuperWeaponTypeClass("IDXSW2");
    auto* country = new HouseTypeClass("IDXCOUNTRY");
    auto& owner = *new HouseClass(country); auto& other = *new HouseClass(country);
    owner.IsHuman = true; owner.Control.TechLevel = 10; Session.Type = GAME_NORMAL;
    ExitSharing(owner, other);
    Prerequisites(owner, other);
    WaitingProduction(owner);
    BuildingIndex::Clear();
    std::printf("building failures=%d\n", failures);
    return failures ? 1 : 0;
}
