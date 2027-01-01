// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "typelist.h"

class CCINIClass;
class CRCEngine;
class TechnoTypeClass;
class TechnoClass;
class BuildingTypeClass;
class HouseTypeClass;
class BuildingClass;
class RulesClass;
class HouseClass;

namespace AresRequirements {
enum VeteranMask : unsigned { InfantryRank = 1, VehicleRank = 2, NavalRank = 4, AircraftRank = 8, BuildingRank = 16 };
struct SpyLab {
    TypeList<TechnoTypeClass const *> Boons;
    double Percentage;
    int Amount, Outage, Delay, Weapon;
    unsigned Veteran;
    bool ResetRadar, RevealRadar, KeepRadar, RevealProduction, ResetWeapons, PermanentWeapon;
    bool Fake, CustomBoons, GenerateOnCapture;
    SpyLab() : Percentage(0), Amount(0), Outage(0), Delay(0), Weapon(-1), Veteran(0),
        ResetRadar(false), RevealRadar(false), KeepRadar(false), RevealProduction(false),
        ResetWeapons(false), PermanentWeapon(false), Fake(false), CustomBoons(false), GenerateOnCapture(false) {}
    explicit SpyLab(NoInitClass const &x) : Boons(x) {}
    void Read(CCINIClass const &ini, char const *key);
    void CRC(CRCEngine &crc) const;
    int StolenMoney(int available) const;
};
TechnoTypeClass const *PickVirtualBoon(HouseClass &, BuildingTypeClass const &);
void PickBoon(BuildingClass &building, bool captured);
bool SpyVeteran(HouseClass const &owner, TechnoTypeClass const &type);
void ApplySpyTraining(HouseClass const &owner, TechnoClass &product);
struct Group {
    char Name[64];
    int Start, Count;
    bool OverrideBuildings, OverrideAlternates;
    bool operator==(const Group &) const = default;
};
struct Config {
    TypeList<int> Negative, Alternatives;
    unsigned Theaters, Stolen, Owners, Forbidden, SpyTech, LabRequired, LabForbidden;
    bool AllPlans, Permanent, CustomSpy;
    bool ReverseVictims, Reversible, UndoReverse;
    TechnoTypeClass const *ReversedAs;
    Config() : Theaters(~0u), Stolen(0), Owners(0), Forbidden(0), SpyTech(0),
        LabRequired(~0u), LabForbidden(0), AllPlans(false), Permanent(false), CustomSpy(false),
        ReverseVictims(false), Reversible(true), UndoReverse(false), ReversedAs(nullptr) {}
    explicit Config(NoInitClass const &x) : Negative(x), Alternatives(x) {}
    void Read(CCINIClass const &ini, TechnoTypeClass &type);
    void CRC(CRCEngine &crc) const;
};

struct Provider {
    int Country = -1;
    bool All = false;
    bool operator==(const Provider &) const = default;
};
struct OwnerPlans {
    unsigned Sources[9][32]{};
    unsigned Masks[9]{};
    void Adjust(Provider source, int slot, bool add);
    unsigned Countries(int slot) const { return Masks[slot] | Masks[8]; }
};
unsigned NativePlans(HouseTypeClass const *country);
bool Reversed(HouseClass const &owner, TechnoTypeClass const &type);
bool Reverse(HouseClass &owner, TechnoTypeClass const &victim);
bool Reverse(BuildingClass const &building, TechnoTypeClass const &victim);
void Undo(HouseClass &owner);
Provider Source(BuildingClass const &building, int slot);
void Capture(BuildingClass const &building, HouseClass &owner);
void ReadGroups(RulesClass &rules, CCINIClass const &ini);
bool Allowed(HouseClass const &owner, TechnoTypeClass const &type);
bool FactoryAllowed(HouseClass const &owner, TechnoTypeClass const &type);
bool Owns(HouseClass const &owner, int value);
bool Satisfied(HouseClass const &owner, TechnoTypeClass const &type,
    DynamicVectorClass<BuildingTypeClass const *> const *planned = nullptr, int count = 0);
}
