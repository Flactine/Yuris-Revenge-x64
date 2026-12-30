// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "ilocos.h"
#include "rect.h"
#include "geometry.h"
#include "ares_powers.h"
#include "extensions/yrpp_b_native.h"
#include "game/extensions/team_chrono.h"
#include "ares_sw.h"
#include "ares_triggers.h"
#include "super.h"
#include "_map.h"
#include "_rules.h"
#include "_weapon.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "globals.h"
#include "house.h"
#include "game/control_replacement.h"
#include "houstype.h"
#include "inline.h"
#include "anim.h"
#include "animtype.h"
#include "rules.h"
#include "side.h"
#include "sun.h"
#include "suprtype.h"
#include "unit.h"
#include "unittype.h"
#include "weapon.h"
#include "lightstorm.h"
#include "cast.h"
#include "combat.h"
#include "capmgr.h"
#include "ionblast.h"
#include <unordered_set>
#include "ion.h"
#include "loco.h"
#include "parasite.h"
#include "piggyback.h"
#include "revent.h"
#include "velocity.h"
#include "voc.h"
#include "session.h"
#include "scenario.h"
#include "warhead.h"
#include "_warhead.h"
#include "tracker.h"
#include <algorithm>
#include <new>
#include <vector>

void __fastcall FUN_0053AE50(HouseClass *owner, Cell cell);
namespace AresPowers {
int StormIndex = -1, DominatorIndex = -1, DominatorDelay = 0, FlashIndex = -1;
Config::Config() :
    Power(0), PulseBall(-2), Delay(32), HunterType(-1), Payload(-2), TakeOff(-2), Warning(-2),
    Source(-2), Destination(-2), Warp(-1), Self(false), Linked(false), SuspendOthers(false), RandomOnly(false),
    Silo(true), Vehicle(true), KillOrganic(true), KillTeleporters(false), Iron(false),
    Unwarpable(true), Deploy(false), Blow(true), KillCargo(false), Duration(-2), Outage(-1),
    OutageHouse(4), HitDelay(INT_MIN), ScatterDelay(INT_MIN), ScatterCount(1), Separation(INT_MIN),
    PrintText(-1), DebrisMin(2), DebrisMax(4), CloudHeight(-1), Explosion(-2), CustomLists(0),
    IgnoreRod(false), First(-2), Second(-2), FirstHeight(750), SecondHeight(0), Percentage(-1),
    Control(-2), Capture(true), Ripple(true), Mind(true), PermanentMind(true), Immune(false), Permanent(true) {}

void ReadDefaults(CCINIClass const &ini)
{
    if (!ini.Is_Present("SpecialWeapons", "HSBuilding")) return;
    AresFactories::Mask sites;
    sites.Read(ini, "SpecialWeapons", "HSBuilding", false);
    for (int i = 0; i < BuildingTypes.Count(); ++i) BuildingTypes[i]->HSBuilding = sites.Contains(i);
}

void Config::Read(CCINIClass &ini, SuperWeaponTypeClass &type)
{
    const char *s = type.Name();
    char buffer[INIClass::MAX_LINE_LENGTH];
    auto mask = [&](char const *key, AresFactories::Mask &out) {
        if (!ini.Is_Present(s, key)) return;
        out.Words.Clear();
        out.Read(ini, s, key, false);
    };
    auto value = [&](char const *key, int &out) { out = ini.Get_Int(s, key, out); };
    auto flag = [&](char const *key, bool &out) { out = ini.Get_Bool(s, key, out); };
    auto ref = [&](char const *key, int &out, auto from) {
        if (!ini.Is_Present(s, key)) return;
        out = ini.Get_String(s, key, "", buffer, sizeof(buffer)) && _stricmp(buffer, "none") &&
            _stricmp(buffer, "<none>") ? int(from(buffer)) : -1;
    };
    auto anim = [&](char const *key, int &out) { ref(key, out, AnimTypeClass::From_Name); };
    auto list = [&](char const *key, unsigned bit, TypeList<int> &out) {
        if (!ini.Is_Present(s, key)) return;
        CustomLists |= bit;
        out.Clear();
        ini.Get_String(s, key, "", buffer, sizeof(buffer));
        char *ctx = nullptr;
        for (char *item = strtok_s(buffer, ", \t", &ctx); item; item = strtok_s(nullptr, ", \t", &ctx)) {
            if (!_stricmp(item, "none") || !_stricmp(item, "<none>")) continue;
            const int id = bit == 1 ? int(VocClass::FindIndex(item)) : int(AnimTypeClass::From_Name(item));
            if (id >= 0) out.Add(id);
        }
    };
    mask("Battery.Overpower", Overpower);
    mask("Battery.KeepOnline", Online);
    value("Battery.Power", Power);
    mask("EMPulse.Cannons", Cannons);
    flag("EMPulse.TargetSelf", Self);
    flag("EMPulse.Linked", Linked);
    flag("EMPulse.SuspendOthers", SuspendOthers);
    anim("EMPulse.PulseBall", PulseBall);
    value("EMPulse.PulseDelay", Delay);
    if (type.Type == SUPER_EMPULSE && Self) type.Action = ACTION_NONE;
    mask("HunterSeeker.Buildings", Launchers);
    ref("HunterSeeker.Type", HunterType, UnitTypeClass::From_Name);
    flag("HunterSeeker.RandomOnly", RandomOnly);
    ref("Nuke.Payload", Payload, WeaponTypeClass::From_Name);
    anim("Nuke.TakeOff", TakeOff);
    anim("Nuke.PsiWarning", Warning);
    flag("Nuke.SiloLaunch", Silo);
    ref("SW.PostDependent", Warp, SuperWeaponTypeClass::From_Name);
    anim("Chronosphere.BlastSrc", Source);
    anim("Chronosphere.BlastDest", Destination);
    flag("Chronosphere.ReconsiderBuildings", Vehicle);
    flag("Chronosphere.KillOrganic", KillOrganic);
    flag("Chronosphere.KillTeleporters", KillTeleporters);
    flag("Chronosphere.AffectsIronCurtain", Iron);
    flag("Chronosphere.AffectsUnwarpable", Unwarpable);
    flag("Chronosphere.AffectsUndeployable", Deploy);
    flag("Chronosphere.BlowUnplaceable", Blow);
    flag("Chronosphere.KillCargo", KillCargo);
    value("Lightning.Duration", Duration);
    value("Lightning.RadarOutage", Outage);
    if (ini.Get_String(s, "Lightning.RadarOutageAffects", "", buffer, sizeof(buffer))) {
        OutageHouse = 0;
        char *ctx = nullptr;
        for (auto word = strtok_s(buffer, ", \t", &ctx); word; word = strtok_s(nullptr, ", \t", &ctx)) {
            if (!_stricmp(word, "all")) OutageHouse = 7;
            if (!_stricmp(word, "owner")) OutageHouse |= 1;
            if (!_stricmp(word, "allies")) OutageHouse |= 2;
            if (!_stricmp(word, "enemies")) OutageHouse |= 4;
            if (!_stricmp(word, "team")) OutageHouse |= 3;
            if (!_stricmp(word, "others")) OutageHouse |= 6;
        }
    }
    value("Lightning.HitDelay", HitDelay);
    value("Lightning.ScatterDelay", ScatterDelay);
    value("Lightning.ScatterCount", ScatterCount);
    value("Lightning.Separation", Separation);
    if (ini.Is_Present(s, "Lightning.PrintText")) PrintText = ini.Get_Bool(s, "Lightning.PrintText", PrintText > 0);
    flag("Lightning.IgnoreLightningRod", IgnoreRod);
    value("Lightning.DebrisMin", DebrisMin);
    value("Lightning.DebrisMax", DebrisMax);
    value("Lightning.CloudHeight", CloudHeight);
    anim("Lightning.BoltExplosion", Explosion);
    list("Lightning.Sounds", 1, Sounds);
    list("Lightning.Clouds", 2, Clouds);
    list("Lightning.Bolts", 4, Bolts);
    list("Lightning.Debris", 8, Debris);
    anim("Dominator.FirstAnim", First);
    anim("Dominator.SecondAnim", Second);
    anim("Dominator.ControlAnim", Control);
    value("Dominator.FirstAnimHeight", FirstHeight);
    value("Dominator.SecondAnimHeight", SecondHeight);
    value("Dominator.FireAtPercentage", Percentage);
    flag("Dominator.Capture", Capture);
    flag("Dominator.Ripple", Ripple);
    flag("Dominator.CaptureMindControlled", Mind);
    flag("Dominator.CapturePermaMindControlled", PermanentMind);
    flag("Dominator.CaptureImmuneToPsionics", Immune);
    flag("Dominator.PermanentCapture", Permanent);
}

void Config::Clear()
{
    for (auto m : {&Overpower, &Online, &Cannons, &Launchers}) m->Words.Clear();
    for (auto l : {&Sounds, &Clouds, &Bolts, &Debris}) l->Clear();
}
void Config::Detach(AbstractClass const *target)
{
    if (!target) return;
    int id = target->Fetch_Heap_ID();
    if (target->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
        for (auto m : {&Overpower, &Online, &Cannons, &Launchers}) m->Detach(id);
    } else if (target->Fetch_RTTI() == RTTI_ANIMTYPE) {
        for (auto p : {&PulseBall, &TakeOff, &Warning, &Source, &Destination, &Explosion, &First, &Second, &Control})
            if (*p == id) *p = -1;
        for (auto l : {&Clouds, &Bolts, &Debris}) while (l->Delete(id)) {}
    } else if (target->Fetch_RTTI() == RTTI_UNITTYPE && HunterType == id) HunterType = -1;
    else if (target->Fetch_RTTI() == RTTI_WEAPONTYPE && Payload == id) Payload = -1;
    else if (target->Fetch_RTTI() == RTTI_SUPERWEAPONTYPE && Warp == id) Warp = -1;
}
HRESULT Config::Load(IStream *stream)
{
    for (auto m : {&Overpower, &Online, &Cannons, &Launchers}) new (m) AresFactories::Mask();
    for (auto l : {&Sounds, &Clouds, &Bolts, &Debris}) new (l) TypeList<int>();
    for (auto m : {&Overpower, &Online, &Cannons, &Launchers})
        if (FAILED(m->Words.Load(stream))) return E_FAIL;
    for (auto l : {&Sounds, &Clouds, &Bolts, &Debris})
        if (FAILED(l->Load(stream))) return E_FAIL;
    return S_OK;
}
HRESULT Config::Save(IStream *stream) const
{
    for (auto m : {&Overpower, &Online, &Cannons, &Launchers})
        if (FAILED(m->Words.Save(stream))) return E_FAIL;
    for (auto l : {&Sounds, &Clouds, &Bolts, &Debris})
        if (FAILED(l->Save(stream))) return E_FAIL;
    return S_OK;
}
void Config::CRC(CRCEngine &crc) const
{
    for (auto m : {&Overpower, &Online, &Cannons, &Launchers}) m->CRC(crc);
    for (auto l : {&Sounds, &Clouds, &Bolts, &Debris}) {
        crc(l->Count());
        for (int i = 0; i < l->Count(); ++i) crc((*l)[i]);
    }
    crc(Power); crc(PulseBall); crc(Delay); crc(HunterType); crc(Payload); crc(TakeOff); crc(Warning);
    crc(Source); crc(Destination); crc(Warp); crc(Self); crc(Linked); crc(SuspendOthers); crc(RandomOnly); crc(Silo);
    crc(Vehicle); crc(KillOrganic); crc(KillTeleporters); crc(Iron); crc(Unwarpable); crc(Deploy);
    crc(Blow); crc(KillCargo); crc(Duration); crc(Outage); crc(OutageHouse); crc(HitDelay);
    crc(ScatterDelay); crc(ScatterCount); crc(Separation); crc(PrintText); crc(DebrisMin); crc(DebrisMax);
    crc(CloudHeight); crc(Explosion); crc(int(CustomLists)); crc(IgnoreRod); crc(First); crc(Second);
    crc(FirstHeight); crc(SecondHeight); crc(Percentage); crc(Control); crc(Capture); crc(Ripple);
    crc(Mind); crc(PermanentMind); crc(Immune); crc(Permanent);
}

AnimTypeClass const *Animation(int id, AnimTypeClass const *fallback)
{
    return id == -2 ? fallback : id >= 0 && id < AnimTypes.Count() ? AnimTypes[id] : nullptr;
}

bool Energized(BuildingClass const &site, bool overpower)
{
    if (!site.House || !site.House->ActiveBatteryCount) return false;
    for (int i = 0; i < site.House->SuperWeapon.Count(); ++i) {
        auto sw = site.House->SuperWeapon[i];
        if (!sw || sw->Class->Type != SUPER_BATTERY || sw->ChargeDrainState != SuperClass::FIRESTORM_ON) continue;
        auto &p = sw->Class->Powers;
        if ((overpower ? p.Overpower : p.Online).Contains(site.Class->HeapID)) return true;
    }
    return false;
}
void Refresh(BuildingClass &site)
{
    const bool was = site.BatteryOverpower;
    site.BatteryOverpower = Energized(site, true);
    site.BatteryOnline = Energized(site, false);
    if (site.BatteryOverpower) site.IsOverpowered = true;
    else if (was) site.Update_Overpowerers();
}

void Battery(SuperClass &sw, bool on)
{
    auto &house = *sw.House;
    auto &p = sw.Class->Powers;
    if (on) ++house.ActiveBatteryCount;
    else if (house.ActiveBatteryCount > 0) --house.ActiveBatteryCount;
    else return;
    AresTriggers::AddPower(house, on ? p.Power : int(-std::max(p.Power, -INT_MAX)));
    house.RecalcRadar = true;
    if (!p.Online.Any() && !p.Overpower.Any()) return;
    for (int i = 0; i < house.Buildings.Count(); ++i) {
        auto b = house.Buildings[i];
        if (!b || !b->Class || b->IsInLimbo) continue;
        if (p.Online.Contains(b->Class->HeapID) || p.Overpower.Contains(b->Class->HeapID)) Refresh(*b);
    }
}

static bool Usable(BuildingClass const *b)
{
    return b && b->IsActive && b->Strength > 0 && !b->IsInLimbo && !b->Deactivated &&
        b->CurrentMission != MISSION_CONSTRUCTION && b->CurrentMission != MISSION_DECONSTRUCTION &&
        b->CurrentMission != MISSION_MISSILE && !b->IsBeingWarpedOut() && b->IsPowerOnline();
}
static WeaponTypeClass const *Cannon(SuperClass const &sw, BuildingClass *b, Cell const &cell, int phase, int& index)
{
    auto &p = sw.Class->Powers;
    if (!b || !b->Class || b->House!=sw.House || b->PulseIndex>=0 || b->MissionQueue==MISSION_MISSILE ||
        (p.Cannons.Any() ? !p.Cannons.Contains(b->Class->HeapID) : !b->Class->IsEMPulseCannon) || !Usable(b))
        return nullptr;
    if (!p.Self && b->Class->IsNukeSilo && b->Class->IsEMPulseCannon) return nullptr;
    return GameExtensions::Battle::PulseWeapon(*b,*sw.Class,cell,phase,index);
}
bool CanPulse(SuperClass const &sw, Cell const &cell)
{
    if (!sw.House || !sw.Class || !sw.Class->SW.MaxCount || GameExtensions::Battle::SuperBlocked(sw)) return false;
    int slot;
    auto &buildings = sw.House->Buildings;
    for (int i = 0; i < buildings.Count(); ++i)
        if (Cannon(sw, buildings[i], cell, YR_B_PULSE_CANDIDATE, slot)) return true;
    return false;
}
#include "ares_pulse_suspend.inc"
static bool Pulse(SuperClass &sw, Cell const &cell)
{
    const auto &p = sw.Class->Powers;
    if (!sw.House || !sw.Class->SW.MaxCount ||
        (p.Linked ? !CanPulse(sw,cell) : GameExtensions::Battle::SuperBlocked(sw))) return false;
    auto &buildings = sw.House->Buildings;
    int fired = 0;
    // Backwards iteration permits self-targeting shots to remove the firing site.
    for (int i = buildings.Count(); i > 0 && fired != sw.Class->SW.MaxCount;) {
        if (--i >= buildings.Count()) continue;
        auto b = buildings[i];
        int slot;
        auto weapon = Cannon(sw, b, cell, YR_B_PULSE_FIRE, slot);
        if (!weapon) continue;
        // Snapshot identity before firing. A self detonation can destroy its launcher.
        auto receipt=GameExtensions::Battle::PulseReceipt(*b,*sw.Class,cell,slot,weapon);
        int status=YR_B_PULSE_FIRED;
        if (p.Self) {
            auto shot = Create_Bullet(weapon->Bullet, b, b, weapon->Attack, weapon->WarheadPtr, weapon->MaxSpeed, false);
            if (!shot) {
                GameExtensions::Battle::PulseResult(receipt,YR_B_PULSE_CANCELLED);
                continue;
            }
            // This synthetic shot never enters Unlimbo. Impact callbacks and
            // the water/land selector also read its own origin and destination.
            const auto point=b->Center_Coord();
            shot->Set_Weapon_Type(const_cast<WeaponTypeClass *>(weapon));
            shot->FiringOwnerSlot=sw.House->HeapID;
            shot->FiringOwnerID=sw.House->Fetch_ID();
            shot->SourceCoords=point;
            shot->PositionCoord=point;
            shot->TargetCoords=point;
            shot->Detonate(point);
            shot->Release();
        } else if (b->Class->IsEMPulseCannon) {
            b->PulseIndex = sw.Class->HeapID;
            b->PulseTarget = cell;
            BeginPulse(sw);
            b->QueueMission(MISSION_MISSILE, false);
            if (b->MissionQueue!=MISSION_MISSILE || !b->Commence() || b->CurrentMission!=MISSION_MISSILE) {
                GameExtensions::Battle::EndPulse(*b);
                continue;
            }
            status=YR_B_PULSE_QUEUED;
        } else if (!b->Fire_At(&Map[cell], slot)) {
            GameExtensions::Battle::PulseResult(receipt,YR_B_PULSE_CANCELLED);
            continue;
        }
        GameExtensions::Battle::PulseResult(receipt,status);
        ++fired;
    }
    return fired != 0;
}

static bool ValidTarget(UnitClass const &unit, TechnoClass const *target, SuperClass const *sw)
{
    return target && target->House && target->House->Class && target != &unit && target->IsActive && target->Strength > 0 && !target->IsInLimbo &&
        !target->IsIronCurtained() && !target->IsBeingWarpedOut() &&
        target->TClass && target->TClass->IsLegalTarget && !target->TClass->IsInvisible && !target->TClass->SeekerIgnore &&
        !(Scen->Special.IsHarvesterImmune && target->Fetch_RTTI() == RTTI_UNIT && static_cast<UnitClass const *>(target)->Class->Harvester) &&
        (sw ? AresSW::Affects(*sw, *target) : !unit.House->Is_Ally(target));
}
bool SeekerAI(UnitClass &unit)
{
    if (!unit.House || unit.IsInLimbo || unit.Deactivated || unit.Strength <= 0 || !unit.IsActive || unit.Class->Harvester) return false;
    auto sw = unit.SeekerIndex >= 0 && unit.SeekerIndex < unit.House->SuperWeapon.Count() ?
        unit.House->SuperWeapon[unit.SeekerIndex] : nullptr;
    auto target = As_Techno(unit.TarCom);
    if (!ValidTarget(unit, target, sw)) {
        if (unit.TarCom) unit.Assign_Target(nullptr);
        if (unit.SeekerRetry > 0) { --unit.SeekerRetry; return false; }
        const bool prefer = Session.Type != GAME_NORMAL && unit.House->Is_Human_Player() && !(sw && sw->Class->Powers.RandomOnly);
        std::vector<TechnoClass *> candidates;
        bool preferred = false;
        for (int i = Technos.Count() - 1; i >= 0; --i) {
            auto t = Technos[i];
            if (!ValidTarget(unit, t, sw)) continue;
            if (prefer && !t->House->Class->IsMultiplayPassive) {
                if (!preferred) candidates.clear();
                preferred = true;
            } else if (preferred) continue;
            candidates.push_back(t);
        }
        if (candidates.empty()) { unit.SeekerRetry = TICKS_PER_SECOND; return false; }
        target = candidates[Scen->RandomNumber(0, int(candidates.size()) - 1)];
        unit.Assign_Target(target);
        unit.Assign_Destination(target, true);
    }
    auto &stats = unit.Class->SeekerStats;
    const int proximity = stats[0] < 0 ? Rule->SeekerStats[0] : stats[0];
    if (unit.Distance(target) <= proximity) {
        auto slot = unit.Get_Class_Weapon_Data(0);
        if (slot && slot->Weapon && slot->Weapon->WarheadPtr)
            Explosion_Damage(target->Center_Coord(), slot->Weapon->Attack, &unit, slot->Weapon->WarheadPtr, true, unit.House);
        if (unit.IsActive && unit.Strength > 0) unit.Delete_Me();
        return true;
    }
    if (unit.Locomotion) {
        auto aim = target->Center_Coord();
        auto dest = Coord(unit.Locomotion->Destination());
        if (dest.X != aim.X || dest.Y != aim.Y) unit.Locomotion->Move_To(aim);
    }
    return false;
}
static bool Seek(SuperClass &sw)
{
    auto &p = sw.Class->Powers;
    int id = p.HunterType;
    if (id < 0) {
        auto side = sw.House->Side_Defaults();
        if (side) id = side->HunterSeeker;
    }
    if (id < 0 || id >= UnitTypes.Count()) return false;
    int count = 0;
    for (int i = 0; i < sw.House->Buildings.Count() && count != sw.Class->SW.MaxCount; ++i) {
        auto b = sw.House->Buildings[i];
        if (!b || !(p.Launchers.Any() ? p.Launchers.Contains(b->Class->HeapID) : b->Class->HSBuilding) || !Usable(b)) continue;
        auto unit = new UnitClass(UnitTypes[id], sw.House);
        unit->SeekerIndex = sw.Class->HeapID;
        Coord start = b->Center_Coord();
        ++ScenarioInit;
        bool placed = unit->Unlimbo(start, DIR_N);
        --ScenarioInit;
        if (!placed) { unit->Delete_Me(); continue; }
        if (unit->Class->Harvester) unit->QueueMission(MISSION_HARVEST, true);
        else SeekerAI(*unit);
        ++count;
    }
    return true;
}

static bool Missile(SuperClass &sw, Cell const &cell)
{
    auto &p = sw.Class->Powers;
    auto &s = sw.Class->SW;
    const int id = p.Payload == -2 ? int(WeaponTypeClass::From_Name("NukePayload")) : p.Payload;
    if (id < 0 || id >= Weapons.Count()) return false;
    auto weapon = Weapons[id];
    if (!weapon->Bullet || !weapon->WarheadPtr) return false;
    if (p.Silo && !sw.Is_One_Time()) {
        if (!sw.Class->Weapon || !sw.Class->Weapon->Bullet || !sw.Class->Weapon->WarheadPtr) return false;
        for (int i = 0; i < sw.House->Buildings.Count(); ++i) {
            auto b = sw.House->Buildings[i];
            if (!b || !b->Class->IsNukeSilo || !Usable(b) || !AresSW::Provides(*b, sw.Class->HeapID)) continue;
            b->MissileTarget = sw.House->NukeDest = cell;
            b->LastSuperWeaponIndex = sw.Class->HeapID;
            b->QueueMission(MISSION_MISSILE, false);
            b->Commence();
            return true;
        }
        return false;
    }
    auto &target = Map[cell];
    auto warhead = s.Warhead >= 0 && s.Warhead < Warheads.Count() ? Warheads[s.Warhead] : weapon->WarheadPtr;
    auto shot = Create_Bullet(weapon->Bullet, &target, nullptr, s.Damage == INT_MIN ? weapon->Attack : s.Damage, warhead, weapon->MaxSpeed, weapon->IsBright);
    if (!shot) return false;
    shot->MissileIndex = sw.Class->HeapID;
    shot->Set_Weapon_Type(weapon);
    if (p.Warning == -2 || (p.Warning >= 0 && p.Warning < AnimTypes.Count()))
        HouseClass::PsiWarn(sw.House, &target, shot, p.Warning == -2 ? "PSIWARN" : AnimTypes[p.Warning]->Name());
    auto start = target.Center_Coord();
    start.Z += 20000;
    if (shot->Unlimbo(start, TVelocity3D<double>(0., 0., -100.))) return true;
    shot->Delete_Me();
    return false;
}

int WarpIndex(SuperWeaponTypeClass const &type)
{
    const int index = type.Powers.Warp;
    if (index >= 0 && index < SuperWeaponTypes.Count() && SuperWeaponTypes[index]->Type == SUPER_CHRONO_WARP)
        return index;
    for (int i = 0; i < SuperWeaponTypes.Count(); ++i)
        if (SuperWeaponTypes[i]->Type == SUPER_CHRONO_WARP) return i;
    return -1;
}
SuperClass *ChronoSource(SuperClass const &warp)
{
    auto &owner = *warp.House;
    int index = owner.ChronoSourceIndex;
    if (index < 0 || index >= owner.SuperWeapon.Count()) return nullptr;
    auto sw = owner.SuperWeapon[index];
    if (sw && sw == GameExtensions::TeamChrono::Detail::source &&
        &warp == GameExtensions::TeamChrono::Detail::destination) return sw;
    return sw && sw->Class->Type == SUPER_CHRONO_SPHERE && WarpIndex(*sw->Class) == warp.Class->HeapID ? sw : nullptr;
}
static bool Select(SuperClass &sw, Cell const &cell, bool player)
{
    int next = WarpIndex(*sw.Class);
    if (next < 0) return false;
    sw.House->ChronoSourceIndex = sw.Class->HeapID;
    sw.ChronoMapCoords = cell;
    sw.DetachAnimation();
    if (player && &sw != GameExtensions::TeamChrono::Detail::source) {
        auto anim = Animation(sw.Class->SW.Animation, Rule->ChronoPlacement);
        if (anim) {
            auto where = Map[cell].Center_Coord();
            where.Z += (Map[cell].IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0) + sw.Class->SW.AnimationHeight;
            sw.Animation = new AnimClass(anim, where, 0, 1, ShapeFlags_Type(0x600), 0, false);
            if (sw.Animation) AnimPtrTracker.Add(&sw);
        }
        Map.IsTargettingMode = SuperWeaponType(next);
    }
    return true;
}

static void Shift(SuperClass &sw, TechnoClass &object, Cell const &where)
{
    auto &p = sw.Class->Powers;
    auto type = object.Techno_Type_Class();
    if (!object.IsActive || object.IsInLimbo || !object.House || !type || !type->ShiftAllowed || object.Strength <= 0 ||
        object.IsBeingWarpedOut() || object.IsWarpingIn() || object.IsImmobilized || object.In_Air() ||
        (!p.Iron && object.IsIronCurtained()) || (!p.Unwarpable && !type->Warpable)) return;
    auto building = As_Building(&object);
    bool deployed = building && building->Class->UndeploysInto && p.Deploy;
    bool vehicle = deployed || (building && type->ShiftVehicle && p.Vehicle);
    if (vehicle) {
        const int relation = object.House == sw.House ? 1 : sw.House->Is_Ally(object.House) ? 2 : 4;
        if (!(sw.Class->SW.AffectsHouse & relation) || (!deployed && !(sw.Class->SW.AffectsTarget & 16))) return;
    } else if (!AresSW::Affects(sw, object)) return;
    if (building) {
        if (building->CurrentMission == MISSION_CONSTRUCTION || building->CurrentMission == MISSION_DECONSTRUCTION ||
            building->Class->IsBridgeRepairHut || building->Class->ToTile) return;
        Coord old = building->PositionCoord;
        Cell to = old.As_Cell() + (where - sw.ChronoMapCoords);
        bool allowed = Map.In_Radar(to) && building->Class->Legal_Placement(to, building->House);
        if (!allowed && vehicle) {
            for (int r = 1; r <= 3 && !allowed; ++r) {
                for (int dy = -r; dy <= r && !allowed; ++dy) {
                    for (int dx = -r; dx <= r; ++dx) {
                        if (abs(dx) != r && abs(dy) != r) continue;
                        auto candidate = to + Cell(dx, dy);
                        if (Map.In_Radar(candidate) && building->Class->Legal_Placement(candidate, building->House)) {
                            allowed = true;
                            to = candidate;
                            break;
                        }
                    }
                }
            }
        }
        if (allowed) {
            if (p.KillCargo) { building->KillOccupants(nullptr); building->Kill_Cargo(nullptr); }
            if (building->Limbo()) {
                ++ScenarioInit;
                if (!building->Unlimbo(Map[to].Center_Coord(), DIR_N)) building->Unlimbo(old, DIR_N);
                --ScenarioInit;
            }
        } else if (p.Blow || vehicle) {
            int amount = building->Strength;
            building->Take_Damage(amount, 0, Rule->C4Warhead, nullptr, true, false, sw.House);
        }
        return;
    }
    if (!object.Is_Foot()) return;
    auto foot = static_cast<FootClass *>(&object);
    Cell target = foot->Get_Cell() + (where - sw.ChronoMapCoords);
    if (!Map.In_Radar(target)) return;
    if (foot->ParasiteEatingMe && foot->ParasiteEatingMe->Techno_Type_Class()->Naval && foot->ParasiteEatingMe->ParasiteImUsing) {
        foot->ParasiteEatingMe->ParasiteImUsing->SuppressionTimer = 500;
        foot->ParasiteEatingMe->ParasiteImUsing->ExitUnit();
    }
    if ((type->Organic && p.KillOrganic && !type->Teleporter) || (type->Teleporter && p.KillTeleporters)) {
        int amount = object.Strength;
        object.Take_Damage(amount, 0, Rule->C4Warhead, nullptr, true, false, sw.House);
        return;
    }
    auto contact = foot->Contact_With_Whom();
    if (contact && contact->Fetch_RTTI() == RTTI_BUILDING && As_Building(contact)->Class->IsWeaponsFactory &&
        foot->Get_Cell_Ptr()->Cell_Building() == contact) return;
    if (p.KillCargo) foot->Kill_Cargo(nullptr);
    if (foot->BunkerLinkedItem && foot->BunkerLinkedItem->Fetch_RTTI() == RTTI_BUILDING)
        As_Building(foot->BunkerLinkedItem)->ClearBunker();
    Coord dest = Map[target].Center_Coord();
    if (foot->Fetch_RTTI() != RTTI_UNIT)
        dest = Map[where].Center_Coord() + (foot->Center_Coord() - Map[sw.ChronoMapCoords].Center_Coord());
    if (Map[target].IsUnderBridge) dest.Z += BRIDGE_LEPTON_HEIGHT;
    ILocomotionPtr teleport(CLSID_TeleportLocomotion);
    IPiggybackPtr piggy(teleport);
    if (!piggy || !foot->Locomotion) return;
    if (foot->Fetch_RTTI() == RTTI_UNIT) {
        foot->Locomotion->Mark_All_Occupation_Bits(0);
        foot->Locomotion->Force_Track(-1, dest);
        foot->Clear_Occupy_Bit(foot->PositionCoord);
        foot->IsOccupyingCell = true;
    }
    teleport->Link_To_Object(foot);
    piggy->Begin_Piggyback(foot->Locomotion);
    foot->Locomotion = teleport;
    foot->IsImmobilized = true;
    foot->ChronoDestCoords = dest;
    foot->SendToEachLink(RADIO_OVER_OUT);
    foot->ChronoWarpedByHouse = sw.House;
    foot->Assign_Destination(&Map[target], true);
}

// Snapshot locally before moving or capturing objects. Buildings can occupy
// multiple cells. Keep map traversal order, never the hash table's order.
static std::vector<TechnoClass *> InRange(Cell center, float radius, int height)
{
    std::vector<TechnoClass *> targets;
    std::unordered_set<TechnoClass *> buildings;
    if (radius < 0) {
        for (int i = 0; i < Technos.Count(); ++i) targets.push_back(Technos[i]);
    } else {
        const int w = int(std::min(radius + 1, float(MAP_CELL_W)));
        const int h = height > 0 ? std::min(height, int(MAP_CELL_H)) : w;
        for (int y = -h; y <= h; ++y) for (int x = -w; x <= w; ++x) {
            Cell c = center + Cell(x, y);
            if (!Map.In_Radar(c) || !AresSW::InArea(center, c, radius, height)) continue;
            auto &tile = Map[c];
            for (auto o = tile.IsUnderBridge ? tile.Cell_Bridge_Occupier() : tile.Cell_Occupier(); o; o = o->Next) {
                auto t = As_Techno(o);
                if (t && (t->Fetch_RTTI() != RTTI_BUILDING || buildings.insert(t).second))
                    targets.push_back(t);
            }
        }
    }
    return targets;
}

void Dominate(SuperClass &sw, Cell const &cell)
{
    auto &p = sw.Class->Powers;
    auto &s = sw.Class->SW;
    auto coord = Map[cell].Center_Coord();
    if (p.Ripple) (new IonBlastClass(coord))->DisableIonBeam = 1;
    auto second = Animation(p.Second, Rule->DominatorSecondAnim);
    PsyDom::Anim = second ? new AnimClass(second, coord + Coord(0, 0, p.SecondHeight), 0, 1,
        ShapeFlags_Type(0x600), 0, false) : nullptr;
    auto wh = s.Warhead >= 0 && s.Warhead < Warheads.Count() ? Warheads[s.Warhead] : Rule->DominatorWarhead;
    int damage = s.Damage != INT_MIN ? s.Damage : Rule->DominatorDamage;
    if (damage > 0 && wh) Explosion_Damage(coord, damage, nullptr, wh, true, sw.House);
    if (!p.Capture) return;
    auto control = Animation(p.Control, Rule->PermaControlledAnimationType);
    for (auto victim : InRange(cell, s.Radius < -1 ? float(Rule->DominatorCaptureRange) : s.Radius, s.Height)) {
        if (!victim || !victim->IsActive || victim->IsInLimbo || victim->Strength <= 0 ||
            !victim->TClass || victim->IsIronCurtained() || victim->In_Air() || victim->TClass->BalloonHover ||
            (!p.Immune && victim->TClass->ImmuneToPsionics) || (!p.Mind && victim->MindControlledBy) ||
            (!p.PermanentMind && victim->MindControlledByAUnit) || !AresSW::Affects(sw, *victim)) continue;
        YR::Common::Engine::ControlReplacement replacement(*victim);
        if (!replacement.Release()) continue;
        YR::Common::Engine::OwnerTransfer transfer(*victim, sw.House, p.Permanent ? YR::Common::OwnerReason::PermanentControl : YR::Common::OwnerReason::Control);
        if (!replacement.Capture(sw.House)) continue;
        if (victim->MindControlRingAnim) {
            victim->MindControlRingAnim->Delete_Me();
            victim->MindControlRingAnim = nullptr;
        }
        victim->MindControlledByAUnit = p.Permanent;
        if (p.Permanent && control) {
            Coord pos = victim->Center_Coord() + Coord(0, 0, victim->TClass->MindControlRingOffset);
            auto ring = new AnimClass(control, pos, 0, 1, ShapeFlags_Type(0x600), 0, false);
            victim->MindControlRingAnim = ring;
            ring->Attach_To(victim);
        }
        if (!sw.House->Is_Human_Player() && victim->Is_Foot()) victim->QueueMission(MISSION_HUNT, false);
        transfer.Commit();
    }
}

bool Warp(SuperClass &sw, Cell const &cell)
{
    auto src = ChronoSource(sw);
    if (!src || !Map.In_Radar(cell) || !Map.In_Radar(src->ChronoMapCoords) || cell == src->ChronoMapCoords) return false;
    auto &p = src->Class->Powers;
    auto &s = src->Class->SW;
    src->DetachAnimation();
    const Cell center = src->ChronoMapCoords;
    auto blast = [](Cell pos, AnimTypeClass const *anim) {
        RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, pos);
        if (anim) new AnimClass(anim, Map[pos].Center_Coord() + Coord(0, 0, 5), 0, 1, ShapeFlags_Type(0x600), 0, false);
    };
    blast(center, Animation(p.Source, Rule->ChronoBlast));
    blast(cell, Animation(p.Destination, Rule->ChronoBlastDest));
    auto targets = InRange(center, s.Radius < -1 ? 3 : s.Radius, s.Radius < -1 ? 3 : s.Height);
    for (auto t : targets) if (t && t->IsActive) Shift(*src, *t, cell);
    return true;
}

bool Handles(SuperWeaponTypeClass const &type)
{
    switch (type.Type) {
        case SUPER_EMPULSE: case SUPER_HUNTER_SEEKER: case SUPER_BATTERY:
        case SUPER_MULTI_MISSILE: case SUPER_CHRONO_SPHERE: case SUPER_CHRONO_WARP:
        case SUPER_LIGHTNING_STORM: case SUPER_PSYCHIC_DOMINATOR: return true;
        default: return false;
    }
}
bool Launch(SuperClass &sw, Cell const &cell, bool player)
{
    auto &p = sw.Class->Powers;
    switch (sw.Class->Type) {
    case SUPER_BATTERY: return true; // caller manages charge/drain transitions
    case SUPER_EMPULSE: return Pulse(sw, cell);
    case SUPER_HUNTER_SEEKER: return Seek(sw);
    case SUPER_MULTI_MISSILE: return Missile(sw, cell);
    case SUPER_CHRONO_SPHERE: return Select(sw, cell, player);
    case SUPER_CHRONO_WARP: return Warp(sw, cell);
    case SUPER_LIGHTNING_STORM:
        if (LightningStorm::Active || LightningStorm::HasDeferment() || !(p.CustomLists & 2 ? p.Clouds.Count() : Rule->WeatherConClouds.Count())) return false;
        StormIndex = sw.Class->HeapID;
        IonStormClass::Ion_Storm_Begin(p.Duration < -1 ? Rule->LightningStormDuration : p.Duration,
            sw.Class->SW.Deferment < 0 ? Rule->LightningDeferment : sw.Class->SW.Deferment, cell, sw.House);
        return true;
    case SUPER_PSYCHIC_DOMINATOR:
        if (PsyDom::Active() || DominatorDelay) return false;
        DominatorIndex = sw.Class->HeapID;
        DominatorDelay = std::max(0, sw.Class->SW.Deferment);
        PsyDom::Owner = sw.House;
        PsyDom::Coords = cell;
        if (!DominatorDelay) FUN_0053AE50(sw.House, cell);
        return true;
    default: return false;
    }
}
}
