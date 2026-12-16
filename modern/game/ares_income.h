// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class TechnoClass;

namespace AresIncome {
// These fields are part of the object stream. Initialization belongs to normal
// construction only, never the placement construction that restores a save.
struct Link {
    BuildingClass *Prev, *Next;
};
struct Stock {
    Link Space, Supply;
    bool Registered;
};
struct Cash {
    int Due[3];
    int Next;
    int Pending;
    int Shown;
    int Since;
    int NextDisplay;
};
int AdjustCredits(HouseClass &owner, long long delta);
bool CanStore(BuildingTypeClass const &type);
bool NeedsSilos(HouseClass const &owner);
void Register(HouseClass &owner, BuildingClass &building);
void Remove(HouseClass &owner, BuildingClass &building, bool liquidate);
void Deposit(HouseClass &owner, TechnoClass const &destination, float amount, int slot, float bonus = 0);
int Withdraw(HouseClass &owner, int amount);
int SpillBails(int capacity, float load);
void DestroyStock(BuildingClass &building);
void Install(BuildingClass &building, int index);
void Uninstall(BuildingClass &building, int index);
void Capture(BuildingClass &building, HouseClass &newOwner);
void Tick(BuildingClass &building);
}
