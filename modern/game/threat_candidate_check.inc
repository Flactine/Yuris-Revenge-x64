// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/threat_candidate.h"
#include <cmath>

static void CheckThreatCandidates(HouseClass& owner)
{
    using YR::ECS::CandidateSearch;
    UnitTypeClass type("E8_CANDIDATE");
    type.MaxStrength = 100;
    type.MaxSpeed = MPHType(5);
    type.MovementRestrictedTo = LAND_NONE;
    type.VHPScan = 0;
    type.LandTargeting = 0;
    type.ThreatRange = 12;
    WeaponTypeClass gun("E8_SCAN_GUN");
    gun.Range = 256;
    gun.WarheadPtr = nullptr;
    struct Probe final : UnitClass {
        Coord center{0,0,0};
        mutable int centers = 0, airReads = 0, armedReads = 0, checks = 0, strangeReads = 0;
        mutable int selections = 0, slots = 0, fireCalls = 0;
        mutable bool withRange = false;
        bool armed = false, air = false, reachable = false;
        int selected = -1;
        WeaponDataStruct bank{};
        Coord Center_Coord() const override { ++centers; return center; }
        bool In_Air() const override { ++airReads; return air; }
        bool IsStrange() const override { ++strangeReads; return true; }
        bool Is_Weapon_Equipped() const override { ++armedReads; return armed; }
        bool In_Range(AbstractClass*, int slot) const override { ++checks; return reachable && slot == 1; }
        int What_Weapon_Should_I_Use(AbstractClass*) const override { ++selections; return selected; }
        const WeaponDataStruct* Get_Class_Weapon_Data(int slot) const override {
            ++slots;
            return slot == TechnoTypeClass::MAX_WEAPONS-1 ? &bank : nullptr;
        }
        FireErrorType Can_Fire(AbstractClass*, int, bool range) const override {
            ++fireCalls;
            withRange = range;
            return FIRE_ILLEGAL;
        }
        ~Probe() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } actor, target;
    actor.Class = target.Class = &type;
    actor.House = target.House = &owner;
    actor.IsActive = target.IsActive = true;
    actor.Strength = target.Strength = 100;
    target.center = Coord(3,4,12);
    int guards = 0;
    bool blocked = false;
    const auto accepts = [&](int limit) {
        return CandidateSearch{THREAT_RANGE,0,limit}.InBounds(actor,target,1,[&] { ++guards; return blocked; });
    };
    Check(accepts(-1) && !actor.armedReads && !actor.centers && !target.centers && !target.airReads &&
        !guards && !actor.checks, "E8 global search skips discarded geometry");
    actor.armed = true;
    Check(!accepts(0) && actor.armedReads == 1 && actor.checks == 1 && !actor.centers &&
        !target.centers && !target.airReads && !guards, "E8 armed zero range delegates directly to native reach");
    actor.armed = false;
    Check(!accepts(0) && actor.centers == 1 && target.centers == 1 && target.airReads == 1 &&
        actor.checks == 1 && !guards, "E8 unarmed zero range uses spatial threat radius");
    type.ThreatRange = 13;
    Check(accepts(0) && !guards, "E8 exact unarmed threat boundary is inclusive");
    target.air = true;
    actor.centers = target.centers = target.airReads = 0;
    Check(accepts(5) && actor.centers == 1 && target.centers == 1 && target.airReads == 1 &&
        guards == 1 && actor.armedReads == 3, "E8 airborne candidate samples each center once and ignores Z");
    blocked = true;
    Check(!accepts(4) && guards == 1 && actor.checks == 1, "E8 search radius rejects before guard movement checks");
    Check(!accepts(5) && actor.checks == 2, "E8 stationary guard must be able to reach target");
    actor.reachable = true;
    Check(accepts(5) && actor.checks == 3, "E8 stationary guard uses selected weapon slot");
    Check(CandidateSearch::Within(Coord(10,1,0),actor.center,false,10) &&
        !CandidateSearch::Within(Coord(INT_MIN,0,0),Coord(INT_MAX,0,0),true,INT_MAX),
        "E8 fractional distance truncates and extreme coordinates cannot wrap");
    CandidateSearch search{THREAT_RANGE,1u << 31,-1};
    Check(search.MatchesType(31,target) && !search.MatchesType(-1,target) && !search.MatchesType(63,target) &&
        !target.strangeReads, "E8 candidate type mask bounds the shift");
    search.mask = 1u << RTTI_UNIT;
    Check(search.MatchesType(RTTI_UNIT,target) && !target.strangeReads &&
        search.MatchesType(RTTI_BUILDING,target) && target.strangeReads == 1,
        "E8 strange target fallback is lazy");

    target.air = false;
    actor.SpeedHeld = actor.DriverKilled = false;
    int score = -1;
    const auto scan = [&] { return actor.CanAutoTargetObject(THREAT_RANGE,1<<RTTI_UNIT,512,&target,score); };
    target.selected = TechnoTypeClass::MAX_WEAPONS;
    const double unarmed = actor.Target_Threat(&target);
    Check(std::isfinite(unarmed) && actor.selections == 1 && target.selections == 1 && !actor.slots && !target.slots,
        "E8 forward and reverse threat selection bypass invalid slot storage");
    actor.selected = target.selected = 1;
    Check(actor.Target_Threat(&target) == unarmed && actor.slots == 1 && target.slots == 1,
        "E8 missing virtual slots keep unarmed scoring");
    Check(!scan() && actor.fireCalls == 1 && !actor.withRange && score == -1,
        "E8 missing candidate slot still reaches native movement fire veto");
    actor.SpeedHeld = true;
    Check(!scan() && actor.fireCalls == 2 && actor.withRange, "E8 held unit invokes ranged fire veto");
    actor.SpeedHeld = false;
    actor.selected = target.selected = TechnoTypeClass::MAX_WEAPONS-1;
    actor.bank.Weapon = target.bank.Weapon = &gun;
    actor.slots = target.slots = 0;
    Check(actor.Target_Threat(&target) == unarmed && actor.slots == 1 && target.slots == 1,
        "E8 threat scoring resolves both final slots even without a warhead");
    target.Layer = LAYER_UNDERGROUND;
    actor.selected = 1;
    actor.slots = 0;
    Check(!scan() && actor.slots == 1 && actor.fireCalls == 2,
        "E8 below-ground search rejects a missing slot before fire policy");
}
