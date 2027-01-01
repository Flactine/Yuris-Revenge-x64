// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/building_index.h"

static void RequirementsChecks(RulesClass &rules)
{
    auto savedMode = Session.Type;
    auto savedTheater = Scen->Theater;
    Session.Type = GAME_SKIRMISH;
    Scen->Theater = THEATER_SNOW;
    HouseTypeClass home("RQHOME"), foreign("RQAUX");
    SuperWeaponTypeClass stolenPower("RQPOWER"), extraPower("RQEXTRA");
    stolenPower.RechargeTime = extraPower.RechargeTime = 90;
    HouseClass owner(&home), rival(&foreign);
    owner.IsHuman = true;
    owner.Control.TechLevel = 10;
    BuildingTypeClass first("RQFIRST"), second("RQSECOND"), blocker("RQBLOCK"), plans("RQPLANS");
    UnitTypeClass item("RQITEM"), miner("RQMINER");
    InfantryTypeClass worker("RQWORKER");
    CCINIClass ini;
    ini.Put_String("GenericPrerequisites", "RQYARD", "RQFIRST");
    ini.Put_String("GenericPrerequisites", "POWER", "RQSECOND");
    ini.Put_String("General", "PrerequisiteRqyardAlternate", "RQMINER,RQWORKER");
    ini.Put_String(item.Name(), "Prerequisite", "RQFIRST");
    ini.Put_String(item.Name(), "Prerequisite.List0", "RQYARD,POWER");
    ini.Put_Int(item.Name(), "Prerequisite.Lists", 1);
    ini.Put_String(item.Name(), "Prerequisite.List1", "RQBLOCK");
    ini.Put_String(item.Name(), "Prerequisite.RequiredTheaters", "SNOW,NEWURBAN");
    ini.Put_String(item.Name(), "Prerequisite.StolenTechs", "0,31");
    ini.Put_String(item.Name(), "Prerequisite.Negative", "RQPLANS");
    ini.Put_Int(item.Name(), "TechLevel", 1);
    AresRequirements::ReadGroups(rules, ini);
    Check(item.TechnoTypeClass::Read_INI(ini) && item.Prerequisite.Count() == 2 &&
        item.Requirements.Alternatives.Count() == 2, "List0 replaces primary prerequisites and keeps independent clauses");
    {
        TypeList<AresRequirements::Group> savedGroups;
        TypeList<int> savedMembers;
        savedGroups = rules.RequirementGroups;
        savedMembers = rules.RequirementMembers;
        const auto* savedProc = rules.PrerequisiteProcAlternate;
        const bool savedOwnerRecalc = owner.IsRecalcNeeded, savedRivalRecalc = rival.IsRecalcNeeded;
        const bool savedMinerUnscored = miner.DontScore, savedWorkerUnscored = worker.DontScore;
        struct RestoreActivityRules {
            RulesClass& rules;
            TypeList<AresRequirements::Group>& groups;
            TypeList<int>& members;
            const UnitTypeClass* proc;
            HouseClass& owner;
            HouseClass& rival;
            bool ownerRecalc, rivalRecalc;
            ~RestoreActivityRules() {
                rules.RequirementGroups = groups;
                rules.RequirementMembers = members;
                rules.PrerequisiteProcAlternate = proc;
                CCINIClass unchanged;
                AresRequirements::ReadGroups(rules, unchanged);
                owner.IsRecalcNeeded = ownerRecalc;
                rival.IsRecalcNeeded = rivalRecalc;
            }
        } restore{rules, savedGroups, savedMembers, savedProc, owner, rival,
            savedOwnerRecalc, savedRivalRecalc};
        AircraftTypeClass watchedPlane("RQWATCHPLANE");
        UnitTypeClass unobserved("RQUNOBSERVED");
        rules.PrerequisiteProcAlternate = &item;
        CCINIClass activityRules;
        activityRules.Put_String("General", "PrerequisiteRqyardAlternate", "RQMINER,RQWORKER,RQWATCHPLANE");
        AresRequirements::ReadGroups(rules, activityRules);

        // These objects remain in limbo: no map placement, mission or object AI
        // participates. Each explicit active gain has exactly one active loss.
        const auto transitions = [&](TechnoClass& a, TechnoClass& b, CounterClass& counts,
                bool watched, bool counted, const char* message) {
            const int id = a.Techno_Type_Class()->Fetch_Heap_ID();
            const int initial = counts.Peek(id);
            bool ok = initial == 0 && a.IsInLimbo && b.IsInLimbo;
            const auto clear = [&] { owner.IsRecalcNeeded = rival.IsRecalcNeeded = false; };
            clear();
            owner.Tracking_Active_Add(&a, false);
            ok &= counts.Peek(id) == initial + int(counted) &&
                owner.IsRecalcNeeded == (watched && counted) && !rival.IsRecalcNeeded;
            clear();
            owner.Tracking_Active_Add(&b, false);
            ok &= counts.Peek(id) == initial + 2 * int(counted) &&
                !owner.IsRecalcNeeded && !rival.IsRecalcNeeded;
            clear();
            owner.Tracking_Active_Remove(&a, false);
            ok &= counts.Peek(id) == initial + int(counted) &&
                !owner.IsRecalcNeeded && !rival.IsRecalcNeeded;
            clear();
            owner.Tracking_Active_Remove(&b, false);
            ok &= counts.Peek(id) == initial &&
                owner.IsRecalcNeeded == (watched && counted) && !rival.IsRecalcNeeded;
            Check(ok, message);
        };
        const auto vehicles = [&](UnitTypeClass& type, bool watched, bool counted, const char* message) {
            RegisteredMobile<UnitClass> a(type, owner, true), b(type, owner, true);
            transitions(a, b, owner.AUQuantity, watched, counted, message);
        };
        const auto infantry = [&](bool watched, bool counted, bool technician, const char* message) {
            RegisteredMobile<InfantryClass> a(worker, owner, true), b(worker, owner, true);
            a.IsTechnician = b.IsTechnician = technician;
            transitions(a, b, owner.AIQuantity, watched, counted, message);
        };
        const auto aircraft = [&](bool watched, bool counted, const char* message) {
            RegisteredMobile<AircraftClass> a(watchedPlane, owner, true), b(watchedPlane, owner, true);
            transitions(a, b, owner.AAQuantity, watched, counted, message);
        };
        vehicles(miner, true, true,
            "E10 generic vehicle prerequisite refreshes only on active zero crossings");
        infantry(true, true, false,
            "E10 generic infantry prerequisite refreshes only on active zero crossings");
        aircraft(true, true,
            "E10 generic aircraft prerequisite refreshes only on active zero crossings");
        vehicles(item, true, true,
            "E10 default Proc alternate refreshes only on active zero crossings");
        vehicles(unobserved, false, true,
            "E10 unobserved active vehicle zero crossings do not request technology refresh");
        miner.DontScore = worker.DontScore = watchedPlane.DontScore = true;
        vehicles(miner, true, false, "E10 DontScore vehicle cannot wake generic prerequisite refresh");
        infantry(true, false, false, "E10 DontScore infantry cannot wake generic prerequisite refresh");
        aircraft(true, false, "E10 DontScore aircraft cannot wake generic prerequisite refresh");
        miner.DontScore = savedMinerUnscored;
        worker.DontScore = savedWorkerUnscored;
        watchedPlane.DontScore = false;
        infantry(true, false, true, "E10 technicians do not count as generic prerequisite infantry");
        {
            RegisteredUnit homeMiner(miner, owner, true), foreignMiner(miner, rival, true);
            const auto clear = [&] { owner.IsRecalcNeeded = rival.IsRecalcNeeded = false; };
            clear();
            owner.Tracking_Active_Add(&homeMiner, false);
            bool ok = owner.IsRecalcNeeded && !rival.IsRecalcNeeded &&
                owner.AUQuantity.Peek(miner.HeapID) == 1 && !rival.AUQuantity.Peek(miner.HeapID);
            clear();
            rival.Tracking_Active_Add(&foreignMiner, false);
            ok &= !owner.IsRecalcNeeded && rival.IsRecalcNeeded &&
                owner.AUQuantity.Peek(miner.HeapID) == 1 && rival.AUQuantity.Peek(miner.HeapID) == 1;
            clear();
            owner.Tracking_Active_Remove(&homeMiner, false);
            ok &= owner.IsRecalcNeeded && !rival.IsRecalcNeeded &&
                !owner.AUQuantity.Peek(miner.HeapID) && rival.AUQuantity.Peek(miner.HeapID) == 1;
            clear();
            rival.Tracking_Active_Remove(&foreignMiner, false);
            ok &= !owner.IsRecalcNeeded && rival.IsRecalcNeeded &&
                !owner.AUQuantity.Peek(miner.HeapID) && !rival.AUQuantity.Peek(miner.HeapID);
            Check(ok, "E10 prerequisite activity zero crossings invalidate only their own house");
        }
        {
            // Exercise the native path with the offline rules service disabled.
            const auto mode = Session.Type;
            Session.Type = GAME_IPX;
            RegisteredUnit minerInTransit(miner, owner, true);
            const int yard = item.Prerequisite[0];
            owner.IsRecalcNeeded = rival.IsRecalcNeeded = false;
            owner.Tracking_Active_Add(&minerInTransit, false);
            const bool arrived = owner.IsRecalcNeeded && AresRequirements::Owns(owner, yard);
            owner.IsRecalcNeeded = false;
            owner.Tracking_Active_Remove(&minerInTransit, false);
            minerInTransit.House = &rival;
            rival.Tracking_Active_Add(&minerInTransit, true);
            const bool transferred = owner.IsRecalcNeeded && rival.IsRecalcNeeded &&
                !AresRequirements::Owns(owner, yard) && AresRequirements::Owns(rival, yard);
            rival.IsRecalcNeeded = false;
            rival.Tracking_Active_Remove(&minerInTransit, false);
            Check(arrived && transferred && rival.IsRecalcNeeded && !AresRequirements::Owns(rival, yard),
                "E10 native active transfer invalidates and re-evaluates both houses outside skirmish");
            Session.Type = mode;
        }
        CCINIClass replaceAlternates;
        replaceAlternates.Put_String("General", "PrerequisiteRqyardAlternate", watchedPlane.Name());
        AresRequirements::ReadGroups(rules, replaceAlternates);
        vehicles(miner, false, true, "E10 layered alternate replacement removes the previous vehicle listener");
        infantry(false, true, false, "E10 layered alternate replacement removes the previous infantry listener");
        aircraft(true, true, "E10 layered alternate replacement retains its aircraft listener");
        vehicles(item, true, true, "E10 unrelated group override preserves the default Proc listener");
        CCINIClass replaceProc;
        replaceProc.Put_String("General", "PrerequisiteProcAlternate", miner.Name());
        AresRequirements::ReadGroups(rules, replaceProc);
        vehicles(item, false, true, "E10 explicit Proc alternates replace the default Proc listener");
        vehicles(miner, true, true, "E10 explicit Proc alternates install the replacement vehicle listener");
        aircraft(true, true, "E10 Proc override preserves the unrelated generic aircraft listener");
        AresRequirements::ForgetInputs(rules);
        aircraft(false, true, "E10 removing the rules image drops old mobile listeners");
        AresRequirements::RestoreInputs(rules);
        aircraft(true, true, "E10 restoring effective groups rebuilds aircraft listeners without INI parsing");
        infantry(false, true, false, "E10 restore does not resurrect a replaced group member");
        {
            const int savedPads = rules.PadAircraft.Count();
            rules.PadAircraft.Add(&watchedPlane);
            ProductionIndex::InvalidatePads();
            RegisteredMobile<AircraftClass> plane(watchedPlane, owner, true);
            const auto before = ProductionIndex::Pads(owner, nullptr);
            owner.IsRecalcNeeded = false;
            owner.Tracking_Active_Add(&plane, false);
            const bool arrived = owner.IsRecalcNeeded && ProductionIndex::Pads(owner, nullptr) == before + 1;
            owner.IsRecalcNeeded = false;
            owner.Tracking_Active_Remove(&plane, false);
            Check(arrived && owner.IsRecalcNeeded && ProductionIndex::Pads(owner, nullptr) == before,
                "E10 aircraft technology and the warm airport capacity index change together");
            rules.PadAircraft.Set_Active(savedPads);
            ProductionIndex::InvalidatePads();
        }
        CCINIClass clearAlternates;
        clearAlternates.Put_String("General", "PrerequisiteRqyardAlternate", "none");
        AresRequirements::ReadGroups(rules, clearAlternates);
        aircraft(false, true, "E10 cleared generic alternates remove the previous aircraft listener");
        vehicles(miner, true, true, "E10 clearing a generic group preserves the independent Proc listener");
    }
    auto available = [&]() { return owner.Can_Build(&item, false, false) == 1; };
    {
        BuildingTypeClass factory("RQFACT"), deployed("RQDEPLOY");
        factory.ToBuild = RTTI_UNITTYPE;
        deployed.UndeploysInto = &item;
        deployed.IsTrainable = true;
        deployed.AltCameoData = &item;
        BuildingClass target(&factory, &rival);
        auto *savedPlayer = PlayerPtr;
        PlayerPtr = &owner;
        Check(!deployed.Use_Alternate_Icon() && deployed.Get_Cameo_Data() == deployed.CameoData,
            "an undeployable building starts with its ordinary cameo");
        PlayerPtr = nullptr; // No radar surface in the headless world.
        target.Infiltrate(&owner);
        PlayerPtr = &owner;
        Check(owner.WarFactoryInfiltrated && deployed.Use_Alternate_Icon() &&
            deployed.Get_Cameo_Data() == deployed.AltCameoData,
            "vehicle factory infiltration enables both alternate PCX and SHP for undeployable buildings");
        deployed.UndeploysInto = nullptr;
        Check(!deployed.Use_Alternate_Icon() && deployed.Get_Cameo_Data() == deployed.CameoData,
            "ordinary buildings ignore vehicle factory infiltration");
        deployed.AltCameoData = nullptr;
        owner.WarFactoryInfiltrated = false;
        PlayerPtr = savedPlayer;
    }
    {
        InfantryOrder soldier("RQGI");
        VehicleOrder tank("RQTANK");
        soldier.IsTrainable = tank.IsTrainable = true;
        BuildingTypeClass barracks("RQRAX"), plant("RQWAR");
        barracks.ToBuild = RTTI_INFANTRYTYPE;
        plant.ToBuild = RTTI_UNITTYPE;
        BuildingClass infantrySite(&barracks, &rival), vehicleSite(&plant, &rival);
        auto *savedPlayer = PlayerPtr;
        PlayerPtr = nullptr;
        infantrySite.Infiltrate(&owner);
        PlayerPtr = &owner;
        {
            Queue order(owner, soldier);
            Check(owner.BarracksInfiltrated && !owner.SpyVeterancy &&
                order.factory.Get_Object() && order.factory.Get_Object()->Veterancy.Is_Veteran() &&
                soldier.Use_Alternate_Icon() && !tank.Use_Alternate_Icon(),
                "native barracks infiltration trains the product and updates only infantry icons");
        }
        owner.BarracksInfiltrated = false;
        PlayerPtr = nullptr;
        CCINIClass spy;
        for (auto* site : { &barracks, &plant }) {
            spy.Put_String(site->Name(), "SpyEffect.Custom", "yes");
            spy.Put_String(site->Name(), "SpyEffect.RevealProduction", "yes");
            spy.Put_String(site->Name(), site == &barracks ? "SpyEffect.InfantryVeterancy" :
                "SpyEffect.VehicleVeterancy", "yes");
            site->Requirements.Read(spy, *site);
            site->Intelligence.Read(spy, site->Name());
        }
        {
            Queue pending(owner, tank);
            auto* product = pending.factory.Get_Object();
            infantrySite.Infiltrate(&owner);
            Check(!owner.BarracksInfiltrated && owner.SpyVeterancy == AresRequirements::InfantryRank &&
                product && !product->Veterancy.Is_Veteran(), "custom barracks leaves vehicles untrained");
            PlayerPtr = &owner;
            for (auto& strip : Map.Column) strip.IsToRedraw = false;
            vehicleSite.Infiltrate(&owner);
            bool refreshed = Map.SidebarClass::IsToRedraw;
            for (const auto& strip : Map.Column) refreshed &= strip.IsToRedraw;
            Check(refreshed, "spy training refreshes the cached production strips without changing availability");
            if (product) owner.Just_Built(product);
            Check(!owner.WarFactoryInfiltrated && soldier.Use_Alternate_Icon() && tank.Use_Alternate_Icon() &&
                product && product->Veterancy.Is_Veteran(),
                "infiltration during production trains the vehicle on delivery and preserves barracks training");
            if (product) {
                product->Veterancy.Set_Elite(true);
                AresRequirements::ApplySpyTraining(owner, *product);
                Check(product->Veterancy.Is_Elite(), "spy training never downgrades an elite product");
            }
        }
        {
            Queue next(owner, tank);
            Check(next.factory.Get_Object() && next.factory.Get_Object()->Veterancy.Is_Veteran(),
                "custom vehicle infiltration also trains subsequent orders");
        }
        soldier.IsTrainable = false;
        {
            Queue blocked(owner, soldier);
            Check(!soldier.Use_Alternate_Icon() && blocked.factory.Get_Object() &&
                !blocked.factory.Get_Object()->Veterancy.Is_Veteran(),
                "Trainable=no excludes both the product and its alternate icon");
        }
        owner.SpyVeterancy = 0;
        PlayerPtr = savedPlayer;
    }
    owner.ABQuantity.Increment(first.HeapID);
    owner.ABQuantity.Increment(second.HeapID);
    owner.StolenTechs = 1;
    Check(!available(), "all stolen technologies including bit 31 are required");
    ini.Put_String(plans.Name(), "SpyEffect.Custom", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.StolenTechIndex", "31");
    ini.Put_String(plans.Name(), "SpyEffect.StolenMoneyPercentage", "75%");
    ini.Put_Int(plans.Name(), "SpyEffect.StolenMoneyAmount", 10000);
    ini.Put_Int(plans.Name(), "SpyEffect.PowerOutageDuration", 120);
    ini.Put_Int(plans.Name(), "SpyEffect.SabotageDelay", 45);
    ini.Put_String(plans.Name(), "SpyEffect.RevealRadar", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.RevealProduction", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.NavalVeterancy", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.AircraftVeterancy", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.BuildingVeterancy", "yes");
    ini.Put_String(plans.Name(), "SpyEffect.SuperWeapon", stolenPower.Name());
    ini.Put_String(plans.Name(), "SpyEffect.ResetSuperweapons", "yes");
    plans.Requirements.Read(ini, plans);
    plans.Intelligence.Read(ini, plans.Name());
    plans.IsRadar = true;
    rival.Credits = 20000;
    owner.Credits = 0;
    // This headless fixture has neither palette converters nor a terrain cell for animation redraw.
    struct SpyTarget final : BuildingClass {
        using BuildingClass::BuildingClass;
        int FlashFrames = 0;
        void Clicked_As_Target(int frames) override { FlashFrames = frames; }
    } source(&plans, &rival);
    first.ExtraSupers.Add(extraPower.HeapID);
    source.Upgrades[0] = &first;
    source.UpgradeLevel = 1;
    auto &reset = *rival.SuperWeapon[extraPower.HeapID];
    auto &gift = *owner.SuperWeapon[stolenPower.HeapID];
    reset.Grant(false, false, false);
    reset.Forced_Charge();
    source.Infiltrate(&owner);
    source.Upgrades[0] = nullptr;
    source.UpgradeLevel = 0;
    Check(rival.Credits == 10000 && owner.Credits == 10000 && rival.PowerBlackoutTimer.Value() == 120 &&
        source.IsGoingToBlow && source.CountDown.Value() == 45 && source.FlashFrames == 22,
        "spy combines capped money, blackout and C4 with target feedback");
    Check(gift.IsReady && gift.IsOneTime && !reset.IsReady && reset.Control.Value() == 90,
        "spy grants charged one-shot power and resets additional upgrade powers");
    Check((source.SpiedBy & owner.Spy_Mask()) && (rival.RadarSpied & owner.Spy_Mask()) &&
        owner.SpyVeterancy == (AresRequirements::NavalRank | AresRequirements::AircraftRank | AresRequirements::BuildingRank),
        "radar, production and independent trainable categories combine");
    plans.Intelligence.PermanentWeapon = true;
    source.Infiltrate(&owner);
    Check(!gift.IsReady && !gift.IsOneTime && !gift.NeedsBuilding && owner.Credits == 17500 &&
        rival.RadarSources[owner.HeapID] == 1, "percentage below cap, repeat radar and permanent uncharged power");
    {
        BuildingTypeClass backup("RQBACK");
        backup.IsRadar = backup.Requirements.CustomSpy = backup.Intelligence.RevealRadar = true;
        BuildingClass secondRadar(&backup, &rival);
        secondRadar.Infiltrate(&owner);
        secondRadar.Clear_Radar_Viewers();
        Check((rival.RadarSpied & owner.Spy_Mask()) && rival.RadarSources[owner.HeapID] == 1,
            "losing one of two distinct radar sources keeps the remaining link");
    }
    source.Clear_Radar_Viewers();
    Check(!(rival.RadarSpied & owner.Spy_Mask()) && source.SpiedBy, "production intelligence is independent of radar");
    plans.Intelligence.Percentage = 0;
    plans.Intelligence.KeepRadar = true;
    source.Infiltrate(&owner);
    source.Clear_Radar_Viewers();
    Check(rival.Credits == 0 && owner.Credits == 20000 && (rival.RadarSpied & owner.Spy_Mask()),
        "fixed theft respects remaining funds and retained radar survives removal");
    {
        VehicleOrder boat("RQBOAT");
        boat.IsTrainable = true;
        boat.Naval = true;
        {
            Queue order(owner, boat);
            Check(order.factory.Get_Object()->Veterancy.Is_Veteran(), "spy trains newly ordered ships");
        }
        boat.IsTrainable = false;
        Check(!AresRequirements::SpyVeteran(owner, boat), "nontrainable types ignore spy veterancy");
        boat.Naval = false;
        boat.IsTrainable = true;
        Check(!AresRequirements::SpyVeteran(owner, boat), "naval spy training excludes land vehicles");
    }
    Check(owner.StolenTechs == 0x80000001u && available(), "custom infiltration unlocks multiple stolen technology requirements");
    owner.ABQuantity.Clear();
    owner.ABQuantity.Increment(first.HeapID);
    Check(!available(), "a partial conjunction cannot authorize construction");
    owner.ABQuantity.Increment(blocker.HeapID);
    Check(available(), "an independent alternative authorizes construction");
    owner.ABQuantity.Clear();
    owner.ABQuantity.Increment(second.HeapID);
    owner.AIQuantity.Increment(worker.HeapID);
    Check(available(), "an infantry alternate satisfies a generic group");
    owner.AIQuantity.Clear();
    owner.AUQuantity.Increment(miner.HeapID);
    Check(available(), "vehicle alternate and overridden built-in group satisfy List0");
    owner.AUQuantity.Clear();
    DynamicVectorClass<BuildingTypeClass const *> queue;
    queue.Add(&first); queue.Add(&second);
    Check(!owner.AI_Has_Prerequisites(&item, queue, 1) && owner.AI_Has_Prerequisites(&item, queue, 2),
        "AI planned prerequisites only read the completed planning prefix");
    item.PrerequisiteOverride.Add(second.HeapID);
    Check(available(), "override skips an unsatisfied primary clause");
    Scen->Theater = THEATER_LUNAR;
    Check(!available(), "override cannot bypass theater restrictions");
    Scen->Theater = THEATER_NEW_URBAN;
    owner.ABQuantity.Increment(plans.HeapID);
    Check(!available(), "override cannot bypass negative prerequisites");
    owner.ABQuantity.Clear();
    item.PrerequisiteOverride.Clear();
    owner.ABQuantity.Increment(blocker.HeapID);
    CCINIClass layer;
    layer.Put_String(item.Name(), "FactoryOwners", foreign.Name());
    item.Requirements.Read(layer, item);
    Check(!available(), "foreign plans are unavailable by default");
    plans.Requirements.AllPlans = true;
    source.House = &owner;
    source.IsActive = true;
    source.IsInLimbo = false;
    BuildingIndex::Synchronize(&source);
    Check(available(), "all-plans building uses its initial country after capture");
    item.Requirements.Forbidden = item.Requirements.Owners;
    Check(!available(), "a single source must pass both country filters");
    item.Requirements.Forbidden = 0;
    source.IsInLimbo = true;
    BuildingIndex::Synchronize(&source);
    Check(!available(), "losing a temporary source revokes plans");
    source.UpgradeLevel = 1;
    source.Upgrades[0] = &first;
    first.Requirements.Permanent = true;
    AresRequirements::Capture(source, owner);
    source.UpgradeLevel = 0;
    source.Upgrades[0] = nullptr;
    source.House = &rival;
    Check(available(), "a permanent upgrade grants plans beyond loss of the structure");

    BuildingClass grinder(&first, &owner);
    first.Grinding = true;
    CCINIClass reverse;
    reverse.Put_String(first.Name(), "ReverseEngineersVictims", "yes");
    reverse.Put_String(miner.Name(), "ReversedAs", item.Name());
    reverse.Put_String(first.Name(), "SpyEffect.Custom", "yes");
    reverse.Put_String(first.Name(), "SpyEffect.UndoReverseEngineer", "yes");
    first.Requirements.Read(reverse, first);
    miner.Requirements.Read(reverse, miner);
    item.Level = -1;
    owner.StolenTechs = 0;
    owner.UnitFactories = 1;
    item.Naval = false;
    owner.ABQuantity.Clear();
    Check(!available() && AresRequirements::Reverse(grinder, miner) && available() &&
        !AresRequirements::Reverse(grinder, miner), "reverse as grants a one-time bypass of technology and normal prerequisites");
    owner.ABQuantity.Increment(plans.HeapID);
    Check(!available(), "reverse engineering does not bypass a negative prerequisite");
    owner.ABQuantity.Clear();
    item.BuildLimit = 0;
    Check(!available(), "reverse engineering still honors build limits");
    item.BuildLimit = 1;
    item.Naval = true;
    owner.NumShipyards = 0;
    Check(!available(), "a land factory cannot produce a reversed ship");
    item.Naval = false;
    grinder.Infiltrate(&rival);
    Check(!available() && !owner.ReversedTypes.Count(), "spy reset revokes only the victim's reverse engineering");
    worker.Requirements.Reversible = false;
    Check(!AresRequirements::Reverse(grinder, worker), "non-reversible infantry never grants a blueprint");
    reverse.Put_String(miner.Name(), "ReversedAs", plans.Name());
    miner.Requirements.Read(reverse, miner);
    Check(AresRequirements::Reverse(grinder, miner) && AresRequirements::Reversed(owner, plans),
        "reverse as can grant a building blueprint");
    AresRequirements::Undo(owner);

    AircraftTypeClass plane("RQPLANE");
    BuildingTypeClass labType("RQLAB");
    CCINIClass labs;
    labs.Put_String(labType.Name(), "SecretLab", "yes");
    labs.Put_String(labType.Name(), "SecretLab.PossibleBoons", "RQPLANE,RQWORKER");
    labs.Put_String(plane.Name(), "SecretLab.RequiredHouses", home.Name());
    labs.Put_String(worker.Name(), "SecretLab.ForbiddenHouses", home.Name());
    plane.Requirements.Read(labs, plane);
    worker.Requirements.Read(labs, worker);
    worker.Level = plane.Level = -1;
    Check(labType.Read_INI(labs) && labType.Intelligence.Boons.Count() == 2, "per-lab pool accepts aircraft");
    {
        IStream *pool = nullptr;
        TypeList<TechnoTypeClass const *> restored;
        bool ok = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &pool)) &&
            SUCCEEDED(labType.Intelligence.Boons.Save(pool)) && SUCCEEDED(pool->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(restored.Load(pool)) && restored.Count() == 2;
        if (ok) {
            Swizzle_Pointer(&restored[0]);
            Swizzle_Pointer(&restored[1]);
            ok = SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&plane), &plane)) &&
                SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&worker), &worker)) &&
                SUCCEEDED(Swizzler.Reset()) && restored[0] == &plane && restored[1] == &worker;
        }
        Check(ok, "mixed lab boons restore ordered type references after load");
        Swizzler.Discard();
        if (pool) {
            restored.Clear();
            ULARGE_INTEGER truncated{};
            truncated.QuadPart = sizeof(int) + sizeof(TechnoTypeClass const *);
            Check(SUCCEEDED(pool->SetSize(truncated)) && SUCCEEDED(pool->Seek({}, STREAM_SEEK_SET, nullptr)) &&
                FAILED(restored.Load(pool)) && !restored.Count(), "truncated lab pools discard all partial entries");
            pool->Release();
        }
    }
    BuildingClass lab(&labType, &owner);
    lab.IsActive = true;
    lab.IsInLimbo = false;
    owner.SecretLabs.Add(&lab);
    home.IsMultiplayPassive = true;
    AresRequirements::PickBoon(lab, false);
    Check(!lab.BoonPicked && !lab.SecretProduction, "passive lab defers its first assignment");
    home.IsMultiplayPassive = false;
    AresRequirements::PickBoon(lab, true);
    Check(lab.SecretProduction == &plane && BuildingIndex::HasBoon(&owner, &plane) &&
        owner.Can_Build(&plane, false, false) > 0, "lab filters countries and grants aircraft at pick time");
    owner.SecretLabs.Delete(&lab);
    lab.House = &rival;
    rival.SecretLabs.Add(&lab);
    BuildingIndex::Synchronize(&lab);
    AresRequirements::PickBoon(lab, true);
    Check(lab.SecretProduction == &plane && !BuildingIndex::HasBoon(&owner, &plane) &&
        BuildingIndex::HasBoon(&rival, &plane), "default boon transfers without rechecking countries");
    labType.Intelligence.GenerateOnCapture = true;
    AresRequirements::PickBoon(lab, true);
    Check(lab.SecretProduction == &worker && !BuildingIndex::HasBoon(&rival, &plane) &&
        BuildingIndex::HasBoon(&rival, &worker), "capture regeneration removes stale technology");
    rival.Buildings.Add(&lab);
    BuildingIndex::Rebuild();
    Check(BuildingIndex::HasBoon(&rival, &worker), "post-load rebuild restores a boon without rerolling");
    rival.Buildings.Delete(&lab);
    lab.IsInLimbo = true;
    BuildingIndex::Synchronize(&lab);
    Check(!BuildingIndex::HasBoon(&rival, &worker), "removed labs revoke their boons");
    rival.SecretLabs.Delete(&lab);
    lab.House = &owner;

    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    TypeList<AresRequirements::Group> groups;
    TypeList<int> clauses;
    bool roundTrip = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(rules.RequirementGroups.Save(stream)) && SUCCEEDED(item.Requirements.Alternatives.Save(stream)) &&
        SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(groups.Load(stream)) &&
        SUCCEEDED(clauses.Load(stream)) && groups.Count() == rules.RequirementGroups.Count() &&
        clauses.Count() == 2 && clauses[0] == blocker.HeapID && clauses[1] == INT_MIN;
    if (stream) stream->Release();
    Check(roundTrip, "group records and alternative boundaries survive native list serialization");
    AresRequirements::ForgetInputs(rules);
    rules.RequirementGroups.Clear();
    rules.RequirementMembers.Clear();
    Session.Type = savedMode;
    Scen->Theater = savedTheater;
}
