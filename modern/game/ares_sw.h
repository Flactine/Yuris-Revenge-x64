// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "ares_factories.h"
#include "ares_weapon_options.h"
class Cell;
class SuperClass;
class SuperWeaponTypeClass;

namespace AresSW {
enum Mode { Default, None, Nuke, Lightning, Dominator, Mutator, Iron, Shield,
    Para, Pod, Offensive, Missile, Hunter, NoTarget, Stealth, Self, Base, EnemyBase, Random, Attack, LowPower, LowPowerAttack };
enum Notice { Detected, Ready, Launch, Activate, Abort, NoFunds, CannotFire, Impatient, Select, NoticeCount };
struct Settings {
    int Group, Damage, Warhead, Deferment, Height, MaxCount, Animation, AnimationHeight, Sound;
    float Radius, MinRange, MaxRange;
    int AffectsHouse, AffectsTarget, RequiresHouse, RequiresTarget, AIHouse, AITarget;
    int Targeting, Constraints, Preference, TimerVisibility, AnimationVisibility;
    int Amount, Drain, Delay, Shots, Duration, Outage, Fade, Explosion, Sonar;
    int Radar, Eva[NoticeCount], Color, Light[5];
    bool SWExplicit, Auto, Manual, UseAI, Shroud, Show, Player, AI, Always, Initial, Virtual;
    bool IgnoreCyborg, IgnoreNotHuman, KillNatural, FirerColor;
    char Messages[NoticeCount][64], Overlay[5][64];
    AresCursorRef Cursor, NoCursor;
};
struct Config : Settings {
    TypeList<int> Required, Forbidden, Aux, Negative;
    AresFactories::Mask Designators, Inhibitors;
    bool AnyDesignator, AnyInhibitor;
    Config();
    explicit Config(NoInitClass const &x) : Required(x), Forbidden(x), Aux(x), Negative(x), Designators(x), Inhibitors(x) {}
    void Clear();
    void Read(CCINIClass &ini, SuperWeaponTypeClass &type);
    void CRC(CRCEngine &crc) const;
    HRESULT Load(IStream *stream);
    HRESULT Save(IStream *stream) const;
};
void ReadProviders(TypeList<int> &list, CCINIClass const &ini, char const *section);
bool Provides(BuildingClass const &site, int index);
bool Available(SuperClass const &sw);
bool ConstraintsMet(SuperClass const &sw);
bool Affordable(SuperClass const &sw);
bool Visible(SuperClass const &sw);
bool TimerVisible(SuperClass const &sw);
bool IronTarget(SuperWeaponTypeClass const &type);
bool InArea(Cell const &center, Cell const &point, float radius, int height);
bool Affects(SuperClass const &sw, TechnoClass const &obj);
bool Valid(SuperClass const &sw, Cell const &cell, bool ai);
bool PreviewTarget(SuperClass const &sw, Cell const &cell);
void ResetHover();
bool Fire(SuperClass &sw, Cell const &cell, bool player);
bool AutoFire(SuperClass &sw);
bool Tick(SuperClass &sw);
bool Notify(SuperClass const &sw, Notice event);
void Stop(SuperClass &sw);
void Announce(SuperClass &sw, Cell const &cell, bool on);
bool Instant(SuperWeaponTypeClass const &type);
}
