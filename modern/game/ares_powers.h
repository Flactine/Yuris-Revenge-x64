// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "ares_factories.h"

class Cell;
class SuperClass;
class SuperWeaponTypeClass;
class UnitClass;
class AnimTypeClass;
class BulletClass;

namespace AresPowers {
struct Config {
    AresFactories::Mask Overpower, Online, Cannons, Launchers;
    TypeList<int> Sounds, Clouds, Bolts, Debris;
    int Power, PulseBall, Delay, HunterType, Payload, TakeOff, Warning, Source, Destination, Warp;
    bool Self, Linked, SuspendOthers, RandomOnly, Silo, Vehicle, KillOrganic, KillTeleporters, Iron, Unwarpable, Deploy, Blow, KillCargo;
    int Duration, Outage, OutageHouse, HitDelay, ScatterDelay, ScatterCount, Separation, PrintText;
    int DebrisMin, DebrisMax, CloudHeight, Explosion;
    unsigned CustomLists;
    bool IgnoreRod;
    int First, Second, FirstHeight, SecondHeight, Percentage, Control;
    bool Capture, Ripple, Mind, PermanentMind, Immune, Permanent;
    Config();
    explicit Config(NoInitClass const &x) : Overpower(x), Online(x), Cannons(x), Launchers(x),
        Sounds(x), Clouds(x), Bolts(x), Debris(x) {}
    void Read(CCINIClass &ini, SuperWeaponTypeClass &type);
    void Clear();
    void Detach(AbstractClass const *target);
    void CRC(CRCEngine &crc) const;
    HRESULT Load(IStream *stream);
    HRESULT Save(IStream *stream) const;
};
bool Handles(SuperWeaponTypeClass const &type);
bool Launch(SuperClass &sw, Cell const &cell, bool player);
bool CanPulse(SuperClass const &sw, Cell const &cell);
void BeginPulse(SuperClass&);
void FinishPulse(BuildingClass&,int index);
void CancelPulses(SuperClass&);
void Battery(SuperClass &sw, bool on);
int WarpIndex(SuperWeaponTypeClass const &type);
SuperClass *ChronoSource(SuperClass const &warp);
bool Energized(BuildingClass const &site, bool overpower);
bool SeekerAI(UnitClass &unit);
void Refresh(BuildingClass &site);
AnimTypeClass const *Animation(int id, AnimTypeClass const *fallback);
void ReadDefaults(CCINIClass const &ini);
bool Warp(SuperClass &sw, Cell const &cell);
void Dominate(SuperClass &sw, Cell const &cell);
extern int DominatorDelay, FlashIndex;
extern int StormIndex, DominatorIndex;
}
