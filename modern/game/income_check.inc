// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/ares_income.h"
#include "tiberium.h"

static void IncomeChecks(RulesClass &rules)
{
    using namespace AresIncome;
    const int savedFrame = Frame;
    const auto savedDelay = rules.DisplayCreditsDelay;
    HouseTypeClass faction("ECOWNER"), other("ECOTHER");
    faction.IncomeMult = other.IncomeMult = 1.0f;
    HouseClass owner(&faction), rival(&other);
    owner.Credits = rival.Credits = 0;
    owner.IsHuman = rival.IsHuman = true;
    TiberiumClass ore("ECORE"), gems("ECGEMS");
    ore.CreditValue = 10;
    gems.CreditValue = 30;
    BuildingTypeClass refinery("ECREF"), silo("ECSILO"), rig("ECRIG"), up1("ECUP1"), up2("ECUP2");
    CCINIClass spill;
    spill.Put_String(silo.Name(), "Name", "Silo");
    spill.Put_String(silo.Name(), "Storage", "4");
    spill.Put_String(silo.Name(), "TiberiumSpill", "yes");
    Check(silo.TechnoTypeClass::Read_INI(spill) && silo.Capacity == 4 && silo.TiberiumSpill,
        "the techno INI loader enables resource spill independently of the refinery");
    refinery.Capacity = 2;
    refinery.IsRefinery = true;
    BuildingClass dock(&refinery, &owner), bunker(&silo, &owner);
    Register(owner, dock);
    const auto oldSessionType = Session.Type;
    Session.Type = GAME_SKIRMISH;
    Deposit(owner, dock, 2, ore.HeapID);
    Check(!CanStore(refinery) && owner.Capacity == 0 && owner.Credits == 20,
        "legacy refinery credits directly without storage pips");
    refinery.UseStorage = true;
    Register(owner, dock);
    Register(owner, dock);
    Register(owner, bunker);
    Check(owner.Capacity == 6 && owner.StorageRefineries == 1 && !NeedsSilos(owner),
        "storage capacity and registration are idempotent");
    Deposit(owner, dock, 5, ore.HeapID);
    Deposit(owner, dock, 4, gems.HeapID, 1.0f / 3.0f);
    Check(owner.HarvestedCredits == 110, "harvest statistics count stored ore and liquid bonuses but not overflow");
    Check(owner.Credits == 30 && owner.Available_Money() == 110 && owner.StorageSpace == nullptr &&
        owner.Tiberium.Get_Amount(ore.HeapID) == 5 && owner.Tiberium.Get_Amount(gems.HeapID) == 1 &&
        NeedsSilos(owner), "full silos discard overflow and keep purifier money liquid");
    owner.Spend_Money(36);
    Check(owner.Available_Money() == 74 && owner.StorageSpace && !NeedsSilos(owner) && owner.Credits == 4,
        "spending uses cash first and returns change from whole bails");
    Remove(owner, bunker, false);
    Register(rival, bunker);
    Check(owner.Capacity == 2 && rival.Capacity == 4 && owner.Available_Money() == 34 &&
        rival.Available_Money() == 40, "capture transfers intact silo stock exactly once");
    Remove(rival, bunker, true);
    Remove(rival, bunker, true);
    Check(!rival.StorageSupply && !rival.StorageSpace && rival.Credits == 40 &&
        rival.Available_Money() == 40 && !bunker.Storage.Get_Total_Amount(),
        "liquidation does not credit the same ore twice");
    Check(owner.HarvestedCredits == 110 && rival.HarvestedCredits == 0,
        "capture, spending and liquidation never count as new harvests");
    Session.Type = oldSessionType;
    other.IncomeMult = 1.25f;
    Register(rival, bunker);
    Deposit(rival, dock, 0.5f, ore.HeapID);
    Deposit(rival, dock, 0.5f, gems.HeapID);
    const auto points = rival.PointTotal;
    Check(rival.StorageSupply && rival.StorageSpace && rival.Available_Money() == 65,
        "a partially filled silo retains mixed fractional loads");
    rival.Spend_Money(41);
    Check(rival.Available_Money() == 24, "fractional income multiplier preserves exact change");
    Remove(rival, bunker, true);
    Check(rival.Credits == 24 && rival.PointTotal == points,
        "selling a silo banks its inventory once without awarding harvest points again");
    owner.Spend_Money(1000);
    Check(!owner.StorageSupply && owner.Available_Money() == 0 && owner.Tiberium.Get_Total_Amount() == 0,
        "excess spending drains only available funds");
    Deposit(owner, dock, 1, ore.HeapID);
    DestroyStock(dock);
    Remove(owner, dock, false);
    Check(!refinery.TiberiumSpill && dock.Storage.First_Used_Slot() == -1 &&
        SpillBails(3, 3) == 3 && SpillBails(20, 20) == 9 && SpillBails(20, 8) == 4 &&
        SpillBails(1, 0) == 0 && SpillBails(0, 3) == 0, "stock retires before limbo and mobile spills are bounded");
    Check(!owner.StorageSupply && !owner.StorageSpace && !owner.StorageRefineries &&
        !NeedsSilos(owner) && !owner.Available_Money(), "lost storage leaves no live inventory links");
    Frame = 100;
    rules.DisplayCreditsDelay = 0.02;
    BuildingClass derrick(&rig, &owner);
    derrick.IsOn = true;
    derrick.Strength = 100;
    derrick.CurrentMission = MISSION_GUARD;
    derrick.UpgradeLevel = 2;
    derrick.Upgrades[0] = &up1;
    derrick.Upgrades[1] = &up2;
    rig.ProduceCashDisplay = true;
    rig.ProduceCashDelay = 4;
    rig.ProduceCashAmount = 5;
    up1.ProduceCashDelay = 2;
    up1.ProduceCashAmount = 7;
    up2.ProduceCashDelay = 3;
    up2.ProduceCashAmount = -2;
    derrick.CashProductionTimer = 4;
    Install(derrick, 0);
    Install(derrick, 1);
    Frame = 101;
    Check(!Tick(derrick) && !owner.Credits && derrick.Cash.Next == 102,
        "E10 no settlement before either cash clock or display is due");
    Frame = 102;
    Tick(derrick);
    Check(owner.Credits == 7 && derrick.Cash.Shown == 7, "first upgrade produces without startup cash");
    Frame = 103;
    Tick(derrick);
    Frame = 104;
    Tick(derrick);
    Check(owner.Credits == 17 && derrick.Cash.Pending == 10 && derrick.Cash.Shown == 7,
        "independent timers combine positive and negative display deltas");
    Uninstall(derrick, 0);
    derrick.Upgrades[0] = nullptr;
    Frame = 106;
    Tick(derrick);
    Check(owner.Credits == 15 && derrick.Cash.Next == 109, "uninstall cancels exactly one upgrade timer");
    faction.IsMultiplayPassive = true;
    rig.ProduceCashStartup = -100;
    up2.ProduceCashStartup = 5;
    Capture(derrick, rival);
    Check(!rival.Credits && derrick.Cash.Next == 109, "negative capture startup cannot overdraw the captor");
    other.IsMultiplayPassive = true;
    rig.ProduceCashStartup = 100;
    Capture(derrick, rival);
    Check(!rival.Credits, "passive captors never receive startup income");
    rig.ProduceCashDelay = 0;
    Uninstall(derrick, 1);
    derrick.Cash.Pending = 3;
    derrick.Cash.NextDisplay = 125;
    derrick.Cash.Shown = 0;
    Frame = 124;
    Check(!Tick(derrick) && derrick.Cash.Pending == 3,
        "E10 pending cash alone sleeps during display cooldown");
    Frame = 125;
    Check(Tick(derrick) && !derrick.Cash.Pending && derrick.Cash.Shown == 3 &&
        derrick.Cash.Since == Frame, "E10 pending cash wakes without a new payout");
    Frame = 154;
    const bool visible = Tick(derrick) && derrick.Cash.Shown == 3;
    Frame = 155;
    const bool erased = Tick(derrick) && !derrick.Cash.Shown;
    Frame = 156;
    Check(visible && erased && !Tick(derrick), "E10 display retires after its final erase turn");
    // Restore an earning house after the separate neutral-capture checks.
    faction.IsMultiplayPassive = false;
    rig.ProduceCashDelay = 4;
    derrick.IsOn = false;
    derrick.CashProductionTimer = 0;
    const int beforeOutage = owner.Credits;
    Check(Tick(derrick) && owner.Credits == beforeOutage && derrick.CashProductionTimer == 4,
        "E10 an offline producer consumes its deadline without a payment");
    derrick.IsOn = true;
    Frame = 159;
    Check(!Tick(derrick) && owner.Credits == beforeOutage, "E10 no early payment on reactivation");
    Frame = 160;
    Check(Tick(derrick) && owner.Credits == beforeOutage + 5 &&
        derrick.Cash.Shown == 5, "E10 the next payment skips the missed period and displays immediately");
    rules.DisplayCreditsDelay = savedDelay;
    Frame = savedFrame;
}
