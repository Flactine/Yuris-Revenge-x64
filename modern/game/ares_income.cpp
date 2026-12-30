// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "extensions/counter_runtime.h"
#include "extensions/control_session.h"
#include "extensions/yrpp_b2_economy.inc"
#include "extensions/yrpp_b2_settled.inc"
#include "geometry.h"
#include "ares_income.h"
#include "engine_economy.h"
#include "_rules.h"
#include "rules.h"
#include "building.h"
#include "builtype.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "tiberium.h"
#include "session.h"
#include "scenario.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "ccrand.h"
#include "ecs/income_turn.h"
#include <climits>
#include <cmath>

namespace AresIncome {
namespace {
bool Refinery(BuildingTypeClass const &type)
{
    return type.IsRefinery || type.ResourceDestination;
}

bool AcceptsOre(BuildingTypeClass const &type)
{
    return type.UseStorage && !type.UndeploysInto && !type.IsWeeder;
}

// The two independent heads allow a partially filled silo to be available for
// both receiving and spending. Do not reorder a node until membership changes.
void LinkIf(BuildingClass *&head, BuildingClass &b, Link Stock::*field, bool included)
{
    auto &node = b.Stock.*field;
    if (included == (&b == head || node.Prev != nullptr)) return;
    if (included) {
        node.Next = head;
        if (head) (head->Stock.*field).Prev = &b;
        head = &b;
    } else {
        if (node.Next) (node.Next->Stock.*field).Prev = node.Prev;
        if (node.Prev) (node.Prev->Stock.*field).Next = node.Next;
        else head = node.Next;
        node = {};
    }
}

float Stored(StorageClass const &storage)
{
    // The legacy amount query truncates every slot. Keep fractional deposits
    // reachable for spending and account for them when testing free capacity.
    return storage.Get_Amount(0) + storage.Get_Amount(1) +
           storage.Get_Amount(2) + storage.Get_Amount(3);
}

void Update(HouseClass &owner, BuildingClass &b)
{
    const float amount = Stored(b.Storage);
    LinkIf(owner.StorageSpace, b, &Stock::Space, b.Stock.Registered && amount < b.Class->Capacity);
    LinkIf(owner.StorageSupply, b, &Stock::Supply, b.Stock.Registered && amount > 0);
}

void Changed(HouseClass &owner, BuildingClass &b)
{
    Update(owner, b);
    if (GameActive && b.IsDown && !b.IsInLimbo) b.Mark(MARK_CHANGE);
}

int Clamp(long long x)
{
    return x < INT_MIN ? INT_MIN : x > INT_MAX ? INT_MAX : int(x);
}

int Date(int delay)
{
    return Clamp(static_cast<long long>(Frame) + delay);
}

void Adjust(HouseClass &owner, BuildingClass &b, long long delta)
{
    const int actual = AdjustCredits(owner, delta);
    if(actual>0 && GameExtensions::Control::EventTypeInGroup("OilTypes",b.Class->Name()))
        GameExtensions::Control::EventIncome(owner,"OilIncome",actual);
    if (b.Class->ProduceCashDisplay)
        b.Cash.Pending = Clamp(static_cast<long long>(b.Cash.Pending) + actual);
}

void Schedule(Cash &cash)
{
    cash.Next = 0;
    for (int due : cash.Due)
        if (due && (!cash.Next || due < cash.Next)) cash.Next = due;
}
}

}

namespace YR::Common::Economy::Engine {
// The legacy balance uses single precision. This is the last float below 2^31.
static constexpr int MaxAvailableCredits = 0x7fffff80;
static float StockValue(const HouseClass& owner)
{
    return owner.Tiberium.Get_Total_Value() * float(owner.Class->IncomeMult);
}

int AvailableCredits(const HouseClass& owner)
{
    const float total = StockValue(owner) + owner.Credits;
    return total > MaxAvailableCredits ? MaxAvailableCredits : static_cast<int>(total);
}

// Compute headroom before rounding the combined balance. StorageSupply
// skips the fixed four ore slots for a house without spendable stock.
static int PostCredits(HouseClass &owner, int amount)
{
    long long room = static_cast<long long>(MaxAvailableCredits) - owner.Credits;
    if (room <= 0) return 0;
    if (owner.StorageSupply && owner.Class) {
        const float stock = StockValue(owner);
        if (stock >= double(room)) return 0;
        if (stock > 0) room -= static_cast<long long>(std::ceil(stock));
    }
    const int actual = amount > room ? int(room) : amount;
    owner.Credits += actual;
    if (actual>0 && GameExtensions::Counters::Active(YR_CT_MONEY))
        GameExtensions::Counters::Run(YR_CT_MONEY,&owner,"",nullptr,nullptr,double(actual));
    return actual;
}

Change SettleCredits(HouseClass &owner, int amount)
{
    const long long result = static_cast<long long>(owner.Credits) + amount;
    if (result > INT_MAX || result < INT_MIN) return {Reason::Refund, 0};
    if (amount > 0) return {Reason::Refund, PostCredits(owner, amount)};
    owner.Credits = int(result);
    return {Reason::Refund, amount};
}

// Cancellation owns the order, settlement owns the amount actually posted.
// A damaged balance must not turn a refund into a debit or overpayment.
Change CancelPayment(HouseClass& owner, int purchasePrice, int outstanding)
{
    if (outstanding < 0 || purchasePrice <= outstanding) return {Reason::Refund, 0};
    return SettleCredits(owner, purchasePrice - outstanding);
}

static Change AdjustCredits(HouseClass &owner, long long delta)
{
    const Change none{delta < 0 ? Reason::Expense : Reason::Income, 0};
    if (!delta || !owner.Class || owner.Class->IsMultiplayPassive) return none;
    if (delta > 0) return {Reason::Income, PostCredits(owner, AresIncome::Clamp(delta))};
    const int before = Economy::Available(owner);
    if (before <= 0) return none;
    // Keep the game's affordability rounding. Only the debit path knows how
    // much was actually paid, including ore sold and change returned.
    const int charge = delta <= -static_cast<long long>(before) ? before : int(-delta);
    return {Reason::Expense, -owner.Spend_Money(charge)};
}
}

namespace YR::Common::Economy {
Change Adjust(HouseClass& owner, long long delta)
{
    if (!DirectWritesAllowed() || !CommandsAllowed())
        return {delta < 0 ? Reason::Expense : Reason::Income, 0};
    return Engine::AdjustCredits(owner, delta);
}
Change Refund(HouseClass& owner, int amount)
{
    if (amount <= 0 || !DirectWritesAllowed() || !CommandsAllowed()) return {Reason::Refund, 0};
    return Engine::SettleCredits(owner, amount);
}
}

namespace AresIncome {
int AdjustCredits(HouseClass& owner, long long delta)
{
    return YR::Common::Economy::Engine::AdjustCredits(owner, delta).actual;
}

bool CanStore(BuildingTypeClass const &type)
{
    return type.Capacity > 0 && !type.IsWeeder && !type.UndeploysInto &&
        (!Refinery(type) || type.UseStorage);
}

bool NeedsSilos(HouseClass const &owner)
{
    if (!owner.StorageRefineries) return false;
    const auto stock = YR::Common::Economy::Stock(owner);
    return stock.capacity > 50 ? stock.Free() < 30 : stock.used >= stock.capacity;
}

void Register(HouseClass &owner, BuildingClass &b)
{
    if (b.Stock.Registered || (!CanStore(*b.Class) && !AcceptsOre(*b.Class))) return;
    b.Stock.Registered = true;
    if (AcceptsOre(*b.Class)) ++owner.StorageRefineries;
    if (!CanStore(*b.Class)) return;
    owner.Capacity += b.Class->Capacity;
    owner.Tiberium += b.Storage;
    Update(owner, b);
}

void Remove(HouseClass &owner, BuildingClass &b, bool liquidate)
{
    if (!b.Stock.Registered) return;
    b.Stock.Registered = false;
    if (AcceptsOre(*b.Class)) --owner.StorageRefineries;
    if (!CanStore(*b.Class)) return;
    const int before = liquidate ? owner.Available_Money() : 0;
    owner.Capacity -= b.Class->Capacity;
    owner.Tiberium -= b.Storage;
    Update(owner, b);
    if (liquidate) {
        // This stock was already scored on deposit. Convert only its value
        // and preserve the rounding of the combined house inventory.
        owner.Refund_Money(before - owner.Available_Money());
        b.Storage = StorageClass();
    }
}

static void StoreOre(HouseClass &owner, TechnoClass const &destination, float amount, int slot)
{
    if (GameExtensions::Battle::Enabled(YR_B_ECONOMY) && destination.Fetch_RTTI()==RTTI_BUILDING) {
        const auto* type=static_cast<BuildingClass const&>(destination).Class;
        if (type && Tiberiums[slot]) {
            const int target=GameExtensions::Battle::Economy::Query(YR_B_ECON_STORAGE,
                type->Fetch_Heap_ID(),type->Fetch_RTTI(),slot,&owner,&destination);
            if (target!=slot && unsigned(target)<unsigned(Tiberiums.Count()) && Tiberiums[target])
                GameExtensions::Battle::Economy::Convert(slot,amount,target,
                    Tiberiums[slot]->CreditValue,Tiberiums[target]->CreditValue,owner.Class->IncomeMult);
        }
    }
    if ((Session.Type != GAME_NORMAL && !owner.IsHuman) || destination.Fetch_RTTI() != RTTI_BUILDING ||
        !AcceptsOre(*static_cast<BuildingClass const &>(destination).Class)) {
        owner.Give_Tiberium(amount, slot);
        return;
    }
    // Ore exceeding the available capacity is discarded. Purifier cash still
    // follows the direct credit path of the caller, never the physical silo.
    while (amount > 0 && owner.StorageSpace) {
        auto &b = *owner.StorageSpace;
        const float free = b.Class->Capacity - Stored(b.Storage);
        if (!(free > 0)) { Update(owner, b); break; }
        const float accepted = amount < free ? amount : free;
        b.Storage.Increase_Amount(accepted, slot);
        owner.Tiberium.Increase_Amount(accepted, slot);
        owner.PointTotal += accepted * 5.0f;
        amount -= accepted;
        Changed(owner, b);
        if (owner.StorageSpace == &b) break;
    }
}

void Deposit(HouseClass &owner, TechnoClass const &destination, float amount, int slot, float bonus)
{
    if (slot < 0 || slot >= 4 || slot >= Tiberiums.Count() || !(amount > 0)) return;
    // Track only an actual unload, never a stock transfer, sale or refund.
    // Keep this value identical on peers regardless of local logging options.
    const bool track = Session.Type == GAME_SKIRMISH || Session.Type == GAME_IPX;
    const bool useStock = track && owner.StorageSpace && owner.IsHuman;
    const auto balance = [&] { return useStock ? owner.Available_Money() : owner.Credits; };
    const int before = track ? balance() : 0;
    const bool notify=GameExtensions::Battle::Enabled(YR_B_SETTLED);
    const int initial=notify ? (useStock ? before : owner.Available_Money()) : 0;
    StoreOre(owner, destination, amount, slot);
    if (bonus > 0) owner.Give_Tiberium(bonus, slot);
    if (notify) GameExtensions::Battle::Settled::Change(YR_B_SETTLED_ORE,
        owner.Available_Money(),initial,slot,&owner,destination);
    if (track) {
        const int after = balance();
        if (after > before) {
            const unsigned gain = unsigned(after) - unsigned(before);
            if (GameExtensions::Counters::Active(YR_CT_HARVEST))
                GameExtensions::Counters::Run(YR_CT_HARVEST,&owner,nullptr,nullptr,nullptr,gain);
            GameExtensions::Control::EventIncome(owner,"MiningIncome",gain);
            owner.HarvestedCredits += gain < UINT_MAX - owner.HarvestedCredits
                ? gain : UINT_MAX - owner.HarvestedCredits;
        }
    }
}

int Withdraw(HouseClass &owner, int amount)
{
    // The caller has used all liquid credits. Sell whole bails in batches
    // and return change to the bank, preserving fractional income multipliers.
    const int before = owner.Available_Money();
    if (amount <= 0 || before <= 0) return 0;
    const int target = amount < before ? before - amount : 0;
    int remaining = before;
    while (owner.StorageSupply && remaining > target) {
        auto &b = *owner.StorageSupply;
        const int slot = b.Storage.First_Used_Slot();
        if (slot < 0 || slot >= Tiberiums.Count()) break;
        const double rate = Tiberiums[slot]->CreditValue * double(owner.Class->IncomeMult);
        const float take = rate > 0 ? float(std::ceil((remaining - target) / rate))
            : b.Storage.Get_Amount(slot);
        const float removed = b.Storage.Decrease_Amount(take, slot);
        if (!(removed > 0)) break;
        owner.Tiberium.Decrease_Amount(removed, slot);
        Changed(owner, b);
        // Storage valuation rounds by resource. Refresh once per actual change.
        remaining = owner.Available_Money();
    }
    const int change = remaining < target
        ? YR::Common::Economy::Engine::SettleCredits(owner, target - remaining).actual : 0;
    return before - remaining - change;
}

int SpillBails(int capacity, float load)
{
    if (capacity <= 0 || !(load > 0)) return 0;
    const int limit = capacity < 9 ? capacity : 9;
    if (load >= capacity) return limit;
    return int(double(load) * limit / capacity + 0.5);
}

void DestroyStock(BuildingClass &b)
{
    // A building may remain visible during its death sequence. Retire its
    // capacity before scattering, so future deposits cannot refill the wreck.
    if (b.Stock.Registered) Remove(*b.House, b, false);
    while (true) {
        const int slot = b.Storage.First_Used_Slot();
        if (slot < 0) break;
        const float load = b.Storage.Decrease_Amount(b.Storage.Get_Amount(slot), slot);
        if (!b.Class->TiberiumSpill || b.Class->Capacity <= 0 || slot >= Tiberiums.Count() ||
            !Tiberiums[slot] || !Tiberiums[slot]->Overlay) continue;
        for (int i = int(load); i > 0; --i) {
            const Coord coord = Coord_Scatter(b.PositionCoord, Random_Pick(CELL_LEPTON, 3 * CELL_LEPTON), true);
            if (Map.In_Local_Radar(coord)) Map[coord].Place_Tiberium(static_cast<TiberiumType>(slot), 1);
        }
    }
}

void Install(BuildingClass &b, int index)
{
    if (index < 0 || index >= BUILDING_UPGRADE_MAX || !b.Upgrades[index]) return;
    auto &type = *b.Upgrades[index];
    b.Cash.Due[index] = type.ProduceCashDelay > 0 ? Date(type.ProduceCashDelay) : 0;
    Schedule(b.Cash);
    Adjust(*b.House, b, type.ProduceCashStartup);
}

void Uninstall(BuildingClass &b, int index)
{
    if (index < 0 || index >= BUILDING_UPGRADE_MAX) return;
    b.Cash.Due[index] = 0;
    Schedule(b.Cash);
}

void Capture(BuildingClass &b, HouseClass &newOwner)
{
    b.Cash = {};
    long long startup = b.Class->ProduceCashStartup;
    b.CashProductionTimer = b.Class->ProduceCashDelay;
    for (int i = 0; i < b.UpgradeLevel && i < BUILDING_UPGRADE_MAX; ++i) {
        if (auto *type = b.Upgrades[i]) {
            startup += type->ProduceCashStartup;
            if (type->ProduceCashDelay > 0) b.Cash.Due[i] = Date(type->ProduceCashDelay);
        }
    }
    Schedule(b.Cash);
    Adjust(newOwner, b, startup);
}

void Settle(BuildingClass& b, bool baseDue, bool upgradesDue)
{
    auto &cash = b.Cash;
    long long total = 0;
    if (baseDue) {
        total = b.Class->ProduceCashAmount;
        b.CashProductionTimer = b.Class->ProduceCashDelay;
    }
    if (upgradesDue) {
        for (int i = 0; i < BUILDING_UPGRADE_MAX; ++i) {
            auto &due = cash.Due[i];
            if (due && Frame >= due) {
                auto *type = i < b.UpgradeLevel ? b.Upgrades[i] : nullptr;
                due = 0;
                if (type && type->ProduceCashDelay > 0) {
                    total += type->ProduceCashAmount;
                    due = Date(type->ProduceCashDelay);
                }
            }
        }
        Schedule(cash);
    }
    if (total && b.IsPowerOnline()) Adjust(*b.House, b, total);
    if (cash.Pending && Frame >= cash.NextDisplay) {
        cash.Shown = cash.Pending;
        cash.Pending = 0;
        cash.Since = Frame;
        const double interval = Rule->DisplayCreditsDelay * TICKS_PER_MINUTE;
        cash.NextDisplay = Date(interval >= INT_MAX ? INT_MAX : interval > 0 ? int(interval) : 0);
    }
    if (cash.Shown) {
        if (Frame - cash.Since >= 30) cash.Shown = 0;
        if (GameActive && b.IsDown && !b.IsInLimbo) b.Mark(MARK_CHANGE);
    }
}
}
