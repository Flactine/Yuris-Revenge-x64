// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "extensions/achievement_combat.h"
#include "geometry.h"
#include "ares_sw.h"
#include "extensions/yrpp_b_native.h"
#include "extensions/yrpp_b2_followup_access.h"
#include "extensions/rules_session.h"
#include "extensions/counter_runtime.h"
#include "extensions/phase3_rules.h"
#include "extensions/environment_runtime.h"
#include "extensions/mission_actions.h"
#include "game/engine_super.h"
namespace SWAPI = YR::Common::SuperWeapons;
#include "ares_triggers.h"
#include "ares_firestorm.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "suprtype.h"
#include "super.h"
#include "ccini.h"
#include "crc.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "cell.h"
#include "scenario.h"
#include "anim.h"
#include "animtype.h"
#include "warhead.h"
#include "game/common_counts.h"
#include "_warhead.h"
#include "combat.h"
#include "lightstorm.h"
#include "revent.h"
#include "session.h"
#include "stringtable.h"
#include "vox.h"
#include "voc.h"
#include "_map.h"
#include "inline.h"
#include <climits>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>

namespace AresSW {
Config::Config() : Settings{}, AnyDesignator(false), AnyInhibitor(false)
{
    Damage = INT_MIN;
    Deferment = Warhead = Shots = Explosion = Duration = Outage = Fade = Radar = Color = -1;
    AIHouse = AITarget = Constraints = Preference = -1;
    MaxCount = 1;
    Animation = Sound = -2;
    AnimationHeight = 5;
    Sonar = 60;
    Radius = -2;
    MinRange = MaxRange = -1;
    AffectsHouse = TimerVisibility = AnimationVisibility = 7;
    Manual = Player = AI = Show = Shroud = KillNatural = true;
    for (int &v : Eva) v = -2;
    for (int &v : Light) v = -1;
}

void Config::Clear()
{
    ResetHover();
    Required.Clear(); Forbidden.Clear(); Aux.Clear(); Negative.Clear();
    Designators.Words.Clear(); Inhibitors.Words.Clear();
}
HRESULT Config::Load(IStream *stream)
{
    for (auto list : { &Required, &Forbidden, &Aux, &Negative }) {
        auto result = list->Load(stream);
        if (FAILED(result)) return result;
    }
    auto result = Designators.Words.Load(stream);
    return FAILED(result) ? result : Inhibitors.Words.Load(stream);
}
HRESULT Config::Save(IStream *stream) const
{
    for (auto list : { &Required, &Forbidden, &Aux, &Negative }) {
        auto result = list->Save(stream);
        if (FAILED(result)) return result;
    }
    auto result = Designators.Words.Save(stream);
    return FAILED(result) ? result : Inhibitors.Words.Save(stream);
}
void Config::CRC(CRCEngine &crc) const
{
    for (auto list : { &Required, &Forbidden, &Aux, &Negative }) {
        crc(list->Count());
        for (int i = 0; i < list->Count(); ++i) crc((*list)[i]);
    }
    Designators.CRC(crc); Inhibitors.CRC(crc);
    crc(AnyDesignator); crc(AnyInhibitor);
    for (int v : {Group,Damage,Warhead,Deferment,Height,MaxCount,Animation,AnimationHeight,
        AffectsHouse,AffectsTarget,RequiresHouse,RequiresTarget,AIHouse,AITarget,Targeting,
        Constraints,Preference,Amount,Drain,Delay,Shots,Duration,Outage,Fade,Explosion,Sonar}) crc(v);
    crc(Radius); crc(MinRange); crc(MaxRange);
    crc(Auto); crc(Manual); crc(UseAI); crc(Shroud); crc(Player); crc(AI); crc(Always);
    crc(Initial); crc(Virtual); crc(IgnoreCyborg); crc(IgnoreNotHuman); crc(KillNatural);
}

namespace {
template<class Add> void Tokens(CCINIClass const &ini, char const *section, char const *key, Add add)
{
    char value[4096], *ctx = nullptr;
    if (!ini.Get_String(section, key, "", value, sizeof(value))) return;
    for (char *p = strtok_s(value, ", \t", &ctx); p; p = strtok_s(nullptr, ", \t", &ctx)) add(p);
}

struct Bit { char const *Name; int Value; };
constexpr Bit houses[] = {{"owner",1},{"allies",2},{"team",3},{"enemies",4},{"others",6},{"all",7}};
constexpr Bit targets[] = {{"land",1},{"water",2},{"empty",4},{"infantry",8},{"units",16},{"buildings",32},{"all",63}};
constexpr Bit conditions[] = {{"Enemy",1},{"Offensive_Cell_Set",2},{"Offensive_Cell_Clear",4},
    {"Defensive_Cell_Set",8},{"Defensive_Cell_Clear",16},{"LightningStorm_Inactive",32},
    {"Dominator_Inactive",64},{"Attacked",128},{"LowPower",256}};
constexpr char const *modes[] = {"Default","None","Nuke","LightningStorm","PsychicDominator","GeneticMutator",
    "IronCurtain","ForceShield","ParaDrop","DropPod","Offensive","MultiMissile","HunterSeeker","NoTarget",
    "Stealth","Self","Base","EnemyBase","LightningRandom","Attack","LowPower","LowPowerAttack"};

template<class Resolve>
void ReadList(TypeList<int> &list, CCINIClass const &ini, char const *section, char const *key, Resolve resolve)
{
    if (!ini.Is_Present(section,key)) return;
    list.Reset_Active();
    Tokens(ini, section, key, [&](char const *p) {
        int id = resolve(p);
        if (id >= 0 && !list.Is_In_List(id)) list.Add(id);
    });
}
}
void ReadProviders(TypeList<int> &list, CCINIClass const &ini, char const *section)
{
    ReadList(list,ini,section,"SuperWeapons",SuperWeaponTypeClass::From_Name);
}

void Config::Read(CCINIClass &ini, SuperWeaponTypeClass &type)
{
    ResetHover();
    auto s = type.Name();
    char value[128];
    auto flags = [&](char const *key, int &out, auto const &bits) {
        if (!ini.Is_Present(s,key)) return;
        out = 0;
        Tokens(ini,s,key,[&](char const *p) {
            for (auto bit : bits) if (!stricmp(bit.Name,p)) { out |= bit.Value; break; }
        });
    };
    if (ini.Is_Present(s,"Type") && !SWExplicit) {
        if (type.Type == SUPER_FORCE_SHIELD) {
            AffectsHouse = RequiresHouse = 3;
            AffectsTarget = RequiresTarget = 32;
        } else if (type.Type == SUPER_SONAR_PULSE) {
            AffectsHouse = 4;
            AffectsTarget = RequiresTarget = AITarget = 2;
        } else if (type.Type == SUPER_PSYCHIC_DOMINATOR || type.Type == SUPER_CHRONO_SPHERE) AffectsTarget = 8 | 16;
        else if (type.Type == SUPER_HUNTER_SEEKER) AffectsHouse = 4;
        else if (type.Type == SUPER_EMPULSE) MinRange = 0;
        SWExplicit = true;
    }
    flags("SW.AffectsHouse",AffectsHouse,houses); flags("SW.AffectsTarget",AffectsTarget,targets);
    flags("SW.RequiresHouse",RequiresHouse,houses); flags("SW.RequiresTarget",RequiresTarget,targets);
    flags("SW.AIRequiresHouse",AIHouse,houses); flags("SW.AIRequiresTarget",AITarget,targets);
    flags("SW.TimerVisibility",TimerVisibility,houses); flags("SW.AnimationVisibility",AnimationVisibility,houses);
    flags("SW.AITargeting.Constraints",Constraints,conditions);
    if (ini.Get_String(s,"SW.AITargeting","",value,sizeof(value))) {
        for (int i = 0; i < int(ARRAY_SIZE(modes)); ++i)
            if (!stricmp(value,modes[i])) { Targeting = i; break; }
    }
    if (ini.Get_String(s,"SW.AITargeting.Preference","",value,sizeof(value)))
        Preference = !stricmp(value,"Offensive") ? 1 : !stricmp(value,"Defensive") ? 2 : 0;
    if (ini.Get_String(s,"SW.Range","",value,sizeof(value))) {
        float radius = 0;
        int height = 0;
        if (std::sscanf(value,"%f ,%d",&radius,&height) >= 1 && std::isfinite(radius) && radius >= -1) {
            Radius = radius;
            Height = height > 0 ? height : 0;
        }
    }
    MinRange = ini.Get_Float(s,"SW.RangeMinimum",MinRange);
    MaxRange = ini.Get_Float(s,"SW.RangeMaximum",MaxRange);
    ReadList(Required,ini,s,"SW.RequiredHouses",HouseTypeClass::From_Name);
    ReadList(Forbidden,ini,s,"SW.ForbiddenHouses",HouseTypeClass::From_Name);
    ReadList(Aux,ini,s,"SW.AuxBuildings",BuildingTypeClass::From_Name);
    ReadList(Negative,ini,s,"SW.NegBuildings",BuildingTypeClass::From_Name);
    if (ini.Is_Present(s,"SW.Designators")) {
        Designators.Words.Clear(); Designators.Read(ini,s,"SW.Designators",true);
    }
    if (ini.Is_Present(s,"SW.Inhibitors")) {
        Inhibitors.Words.Clear(); Inhibitors.Read(ini,s,"SW.Inhibitors",true);
    }
    if (ini.Is_Present(s,"SW.Warhead")) {
        ini.Get_String(s,"SW.Warhead","",value,sizeof(value));
        Warhead = Warheads.ID(WarheadTypeClass::From_Name(value));
    }
    if (ini.Is_Present(s,"SW.Animation")) {
        ini.Get_String(s,"SW.Animation","",value,sizeof(value));
        Animation = AnimTypeClass::From_Name(value);
    }
    if (ini.Is_Present(s,"SW.Sound")) Sound = ini.Get_VocType(s,"SW.Sound",VOC_NONE);
    if (ini.Is_Present(s,"Mutate.Explosion")) Explosion = ini.Get_Bool(s,"Mutate.Explosion",false);
    if (ini.Is_Present(s,"SW.CreateRadarEvent")) Radar = ini.Get_Bool(s,"SW.CreateRadarEvent",true);
    if (ini.Is_Present(s,"Light.Enabled")) Light[0] = ini.Get_Bool(s,"Light.Enabled",true);
    Light[1] = ini.Get_Int(s,"Light.Ambient",Light[1]);
    Light[2] = ini.Get_Int(s,"Light.Red",Light[2]);
    Light[3] = ini.Get_Int(s,"Light.Green",Light[3]);
    Light[4] = ini.Get_Int(s,"Light.Blue",Light[4]);
    static constexpr char const *names[] = {"Detected","Ready","Launch","Activate","Abort",
        "InsufficientFunds","CannotFire","Impatient","SelectTarget"};
    for (int i = 0; i < NoticeCount; ++i) {
        std::snprintf(value,sizeof(value),"Message.%s",names[i]);
        if (ini.Is_Present(s,value)) ini.Get_String(s,value,"",Messages[i],sizeof(Messages[i]));
        std::snprintf(value,sizeof(value),"EVA.%s",i == Launch ? "Activated" : names[i]);
        if (ini.Is_Present(s,value)) Eva[i] = ini.Get_VoxType(s,value,VOX_NONE);
    }
    static constexpr char const *labels[] = {"Text.Hold","Text.Ready","Text.Charging","Text.Active","Text.Preparing"};
    for (int i = 0; i < int(ARRAY_SIZE(labels)); ++i)
        if (ini.Is_Present(s,labels[i])) ini.Get_String(s,labels[i],"",Overlay[i],sizeof(Overlay[i]));
    Color = ini.Get_Scheme_Index(s,"Message.Color",Color);
    if (ini.Get_String(s,"Cursor","",value,sizeof(value))) Cursor.Read(ini,value);
    if (ini.Get_String(s,"NoCursor","",value,sizeof(value))) NoCursor.Read(ini,value);
    Group = ini.Get_Int(s,"SW.Group",Group);
    Damage = ini.Get_Int(s,"SW.Damage",Damage);
    Deferment = ini.Get_Int(s,"SW.Deferment",Deferment);
    MaxCount = ini.Get_Int(s,"SW.MaxCount",MaxCount);
    AnimationHeight = ini.Get_Int(s,"SW.AnimationHeight",AnimationHeight);
    Amount = ini.Get_Int(s,"Money.Amount",Amount);
    Drain = ini.Get_Int(s,"Money.DrainAmount",Drain);
    Delay = ini.Get_Int(s,"Money.DrainDelay",Delay);
    Shots = ini.Get_Int(s,"SW.Shots",Shots);
    Duration = ini.Get_Int(s,"Protect.Duration",Duration);
    Outage = ini.Get_Int(s,"Protect.PowerOutage",Outage);
    Fade = ini.Get_Int(s,"Protect.PlayFadeSoundTime",Fade);
    Sonar = ini.Get_Int(s,"SonarPulse.Delay",Sonar);
    Auto = ini.Get_Bool(s,"SW.AutoFire",Auto);
    Manual = ini.Get_Bool(s,"SW.ManualFire",Manual);
    UseAI = ini.Get_Bool(s,"SW.UseAITargeting",UseAI);
    Shroud = ini.Get_Bool(s,"SW.FireIntoShroud",Shroud);
    Show = ini.Get_Bool(s,"SW.ShowCameo",Show);
    Player = ini.Get_Bool(s,"SW.AllowPlayer",Player);
    AI = ini.Get_Bool(s,"SW.AllowAI",AI);
    Always = ini.Get_Bool(s,"SW.AlwaysGranted",Always);
    Initial = ini.Get_Bool(s,"SW.InitialReady",Initial);
    Virtual = ini.Get_Bool(s,"SW.VirtualCharge",Virtual);
    AnyDesignator = ini.Get_Bool(s,"SW.AnyDesignator",AnyDesignator);
    AnyInhibitor = ini.Get_Bool(s,"SW.AnyInhibitor",AnyInhibitor);
    IgnoreCyborg = ini.Get_Bool(s,"Mutate.IgnoreCyborg",IgnoreCyborg);
    IgnoreNotHuman = ini.Get_Bool(s,"Mutate.IgnoreNotHuman",IgnoreNotHuman);
    KillNatural = ini.Get_Bool(s,"Mutate.KillNatural",KillNatural);
    FirerColor = ini.Get_Bool(s,"Message.FirerColor",FirerColor);

}


bool Provides(BuildingClass const &site, int index)
{
    auto supplies = [index](BuildingTypeClass const *t) {
        return t && (t->SuperWeapon == index || t->SuperWeapon2 == index || t->ExtraSupers.Is_In_List(index));
    };
    return supplies(site.Class) || supplies(site.Upgrades[0]) || supplies(site.Upgrades[1]) || supplies(site.Upgrades[2]);
}

bool Available(SuperClass const &sw)
{
    auto &cfg = sw.Class->SW;
    auto &owner = *sw.House;
    if (owner.IsDefeated || (!sw.Class->UseChargeDrain && cfg.Shots >= 0 && sw.ShotsFired >= cfg.Shots) ||
        !(owner.Is_Human_Player() ? cfg.Player : cfg.AI)) return false;
    if (GameExtensions::Battle::Enabled(YR_B_SW_ELIGIBLE) &&
        !GameExtensions::Battle::Launch(sw,0,0,false,YR_B_SW_ELIGIBLE,1)) return false;
    int country = owner.Class->HeapID;
    if ((cfg.Required.Count() && !cfg.Required.Is_In_List(country)) || cfg.Forbidden.Is_In_List(country)) return false;
    if (auto aux = sw.Class->AuxBuilding; aux && !owner.Has_Building_Prerequisite(aux->HeapID)) return false;
    for (int i = 0; i < cfg.Negative.Count(); ++i) if (YR::Common::Active(owner, {RTTI_BUILDINGTYPE, cfg.Negative[i]}) > 0 ||
        GameExtensions::Counters::VirtualCount(owner,cfg.Negative[i])>0) return false;
    for (int i = 0; i < cfg.Aux.Count(); ++i) if (YR::Common::Active(owner, {RTTI_BUILDINGTYPE, cfg.Aux[i]}) > 0 ||
        GameExtensions::Counters::VirtualCount(owner,cfg.Aux[i])>0) return true;
    return !cfg.Aux.Count();
}

bool Affordable(SuperClass const &sw)
{
    return sw.ChargeDrainState == SuperClass::FIRESTORM_ON || sw.Class->SW.Amount >= 0 ||
        sw.House->Available_Money() >= -static_cast<long long>(sw.Class->SW.Amount);
}
bool Visible(SuperClass const &sw) { return !sw.Class->SW.Auto || sw.Class->SW.Show; }

static int Relation(HouseClass const &owner, HouseClass const *other)
{
    return other == &owner ? 1 : owner.Is_Ally(other) ? 2 : 4;
}
bool TimerVisible(SuperClass const &sw)
{
    return (sw.Class->SW.TimerVisibility & (Session.MultiplayerObserver ? 2 : Relation(*sw.House, PlayerPtr))) != 0;
}

bool Notify(SuperClass const &sw, Notice event)
{
    auto &cfg = sw.Class->SW;
    if (event != Detected && event != Launch && event != Activate && sw.House != PlayerPtr) return false;
    if (cfg.Eva[event] >= 0) VoxClass::PlayIndex(cfg.Eva[event]);
    else if (cfg.Eva[event] == -2 && event <= Launch) {
        static constexpr char const *pods[] = {"EVA_DropPodDetected","EVA_DropPodReady","EVA_DropPodActivated"};
        static constexpr char const *seekers[] = {"EVA_HunterSeekerDetected","EVA_HunterSeekerReady","EVA_HunterSeekerLaunched"};
        if (sw.Class->Type == SUPER_DROP_POD) VoxClass::Play(pods[event]);
        if (sw.Class->Type == SUPER_HUNTER_SEEKER) VoxClass::Play(seekers[event]);
    }
    if (cfg.Messages[event][0] && PlayerPtr) {
        int color = cfg.FirerColor ? sw.House->Scheme : cfg.Color >= 0 ? cfg.Color : PlayerPtr->Scheme;
        Session.Messages.Add_Message(nullptr,0,StringTable::LoadString(cfg.Messages[event],nullptr,__FILE__,__LINE__),
            color,TextPrintType(0x4046),int(Rule->MessageDelay * TICKS_PER_MINUTE),false);
    }
    return cfg.Eva[event] != -2;
}

bool InArea(Cell const &center, Cell const &point, float radius, int height)
{
    int dx = point.X - center.X, dy = point.Y - center.Y;
    if (radius < 0) return true;
    if (!height) return dx * dx + dy * dy <= radius * radius;
    int width = int((std::min)(radius,1024.f));
    return dx >= -width / 2 && dx < width - width / 2 && dy >= -height / 2 && dy < height - height / 2;
}

static bool Terrain(int mask, Cell const &cell)
{
    if (!(mask & 3)) return true;
    auto &tile = Map[cell];
    return (mask & (tile.Land_Type() == LAND_WATER && !tile.IsUnderBridge ? 2 : 1)) != 0;
}
static int Kind(TechnoClass const &obj)
{
    switch (obj.Fetch_RTTI()) {
        case RTTI_INFANTRY: return 8;
        case RTTI_BUILDING: return 32;
        default: return 16;
    }
}
static bool Live(TechnoClass const *obj)
{
    return obj && obj->IsActive && !obj->IsInLimbo && obj->Strength > 0 && obj->House && !obj->IsBeingWarpedOut();
}
bool Affects(SuperClass const &sw, TechnoClass const &obj)
{
    auto &cfg = sw.Class->SW;
    int mask = cfg.AffectsTarget;
    if (sw.Class->Type == SUPER_GENETIC_CONVERTER) mask &= 3;
    return (cfg.AffectsHouse & Relation(*sw.House,obj.House)) &&
        (!(mask & 60) || (mask & Kind(obj))) && Terrain(mask,obj.Get_Cell());
}
static int ModeOf(SuperWeaponTypeClass const &type)
{
    if (type.SW.Targeting) return type.SW.Targeting;
    switch (type.Type) {
        case SUPER_GENERIC_WARHEAD: return Offensive;
        case SUPER_SONAR_PULSE: return Stealth;
        case SUPER_IRON_CURTAIN: return Iron;
        case SUPER_FORCE_SHIELD: return Shield;
        case SUPER_PSYCHIC_DOMINATOR: return Dominator;
        case SUPER_LIGHTNING_STORM: return Lightning;
        case SUPER_GENETIC_CONVERTER: return Mutator;
        case SUPER_MULTI_MISSILE: return Nuke;
        case SUPER_HUNTER_SEEKER: return Hunter;
        case SUPER_DROP_POD: return Pod;
        case SUPER_BATTERY: return LowPower;
        case SUPER_EMPULSE: return None;
        case SUPER_PARA_DROP: case SUPER_AMER_PARA_DROP: case SUPER_SPY_PLANE:
        case SUPER_PSYCHIC_REVEAL: case SUPER_UNIT_DELIVERY: return Para;
        default: return None;
    }
}
bool IronTarget(SuperWeaponTypeClass const &type) { return ModeOf(type) == Iron; }
static bool CustomEffect(SuperWeaponTypeClass const &type)
{
    // Custom INI types such as Mission have no built-in Special_From_Name
    // value. Only explicitly configured offline providers claim these IDs.
    return (type.Type==SUPER_GENERIC_WARHEAD || type.Type==SUPER_NONE) && !type.UseChargeDrain && !type.SW.Amount &&
        GameExtensions::Counters::Instant(type.Name());
}
bool Instant(SuperWeaponTypeClass const &type)
{
    return CustomEffect(type) || GameExtensions::IsSaveAction(type) || type.SW.UseAI || type.Type == SUPER_HUNTER_SEEKER || type.Type == SUPER_BATTERY ||
        ((type.Type == SUPER_SONAR_PULSE || type.Type == SUPER_PSYCHIC_REVEAL) && type.SW.Radius == -1);
}

static bool Online(BuildingClass const &b)
{
    return Live(&b) && b.IsOn && !b.EMPLockRemaining && b.IsPowerOnline() &&
        b.CurrentMission != MISSION_CONSTRUCTION && b.CurrentMission != MISSION_DECONSTRUCTION;
}
// An AI selection can probe many locations. Keep only numeric ranges
// for that decision, never object references across commands or frames.
struct Coverage {
    struct Disk { Cell Center; float Radius; bool Enemy; };
    std::vector<Disk> Sources;
    int Next = 0;
    void Clear() { Sources.clear(); Next = 0; }
};
// Only for cursor feedback. An index is stable while Technos appends.
// Removal, conversion, rule edits and scenario teardown invalidate it.
// Keep inactive and airborne candidates. Recheck all mutable eligibility
// and geometry when the pointer moves, even within a single frame.
struct CursorSources {
    int Slot = -1, Next = 0;
    std::vector<int> Candidates;
    Coverage Broad;
    std::uint64_t Input = 0;
    int Owner = -1;
    void Reset() {
        Slot = -1;
        Next = 0;
        Input = 0;
        Owner = -1;
        Candidates.clear();
        Broad.Clear();
    }
    int Candidate(int offset, Config const &cfg) {
        if (offset < int(Candidates.size())) return Candidates[offset];
        // Extend only as far as the next possible witness. A nearby hit
        // need not classify the remainder. Appends cost one new test each.
        while (Next < Technos.Count()) {
            const int index = Next++;
            auto *obj = Technos[index];
            auto *type = obj ? obj->Techno_Type_Class() : nullptr;
            if (type && (cfg.Designators.ContainsType(*type) || cfg.Inhibitors.ContainsType(*type))) {
                Candidates.push_back(index);
                return index;
            }
        }
        return -1;
    }
};
static CursorSources cursor;
void ResetHover() { cursor.Reset(); }

static bool Ranged(SuperClass const &sw, Cell const &cell, Coverage *coverage = nullptr, bool preview = false, unsigned skip=0)
{
    auto &cfg = sw.Class->SW;
    if (sw.Class->Type != SUPER_EMPULSE && (cfg.MinRange > 0 || cfg.MaxRange >= 0)) {
        bool found = false;
        auto &list = sw.House->Buildings;
        for (int i = 0; i < list.Count(); ++i) {
            auto b = list[i];
            if (!Provides(*b,sw.Class->HeapID) || !Online(*b)) continue;
            Cell pos = b->Center_Coord().As_Cell();
            double dx = pos.X - cell.X, dy = pos.Y - cell.Y, d = dx*dx + dy*dy;
            if ((cfg.MinRange <= 0 || d >= cfg.MinRange * cfg.MinRange) &&
                (cfg.MaxRange < 0 || d <= cfg.MaxRange * cfg.MaxRange)) { found = true; break; }
        }
        if (!found) return false;
    }
    if (sw.Class->Type == SUPER_EMPULSE && !AresPowers::CanPulse(sw,cell)) return false;
    bool need = !(skip&YR_B_IGNORE_DESIGNATORS) && (cfg.AnyDesignator || cfg.Designators.Any());
    bool blocked = !(skip&YR_B_IGNORE_INHIBITORS) && (cfg.AnyInhibitor || cfg.Inhibitors.Any());
    if (!need && !blocked) return true;
    const bool filtered = preview && !cfg.AnyDesignator && !cfg.AnyInhibitor;
    if (preview) {
        if (cursor.Slot != sw.Class->HeapID || cursor.Next > Technos.Count()) {
            cursor.Reset();
            cursor.Slot = sw.Class->HeapID;
        }
        // Wildcards can include every type. Reuse numeric disks only
        // inside one read-only input pass. Never feed them to execution.
        using namespace YR::Common::Detail;
        if (!filtered && (localAccess & Input)) {
            if (cursor.Input != inputPass || cursor.Owner != sw.House->ID) {
                cursor.Input = inputPass;
                cursor.Owner = sw.House->ID;
                cursor.Broad.Clear();
            } else {
                // A single hover probe cannot amortize collecting ranges.
                // Begin collecting only on repeat probes in this pass.
                coverage = &cursor.Broad;
            }
        }
    }
    // Reuse the examined prefix. A nearby witness should not force an
    // all-map collection just because a later probe might need more.
    const bool collectFriendly = coverage && need;
    if (coverage) {
        for (const auto &disk : coverage->Sources) {
            if (!InArea(cell, disk.Center, disk.Radius, 0)) continue;
            if (disk.Enemy) return false;
            if (!blocked) return true;
            need = false;
        }
    }
    // Only configured shots require this query. Include airborne units, which
    // are not necessarily on the map cell's ground occupancy chain.
    for (int i = coverage ? coverage->Next : 0; i < Technos.Count(); ++i) {
        const int index = filtered ? cursor.Candidate(i, cfg) : i;
        if (index < 0) break;
        auto obj = Technos[index];
        if (!Live(obj)) continue;
        bool own = obj->House == sw.House;
        if (own ? !(need || collectFriendly) : (!blocked || sw.House->Is_Ally(obj))) continue;
        auto *source = obj->Techno_Type_Class();
        if (!source) continue;
        auto &type = *source;
        if (own ? !cfg.AnyDesignator && !cfg.Designators.ContainsType(type) :
                  !cfg.AnyInhibitor && !cfg.Inhibitors.ContainsType(type)) continue;
        if (!own && obj->Fetch_RTTI() == RTTI_BUILDING && !Online(*static_cast<BuildingClass *>(obj))) continue;
        int range = own ? type.DesignatorRange : type.InhibitorRange;
        float radius = float(range < 0 ? type.SightRange : range);
        // A zero range disables this source, including its own cell. In
        // particular an aircraft over a hostile base must not qualify as a
        // zero-radius SW.AnyDesignator for a defensive UnitDelivery.
        if (radius <= 0 || obj->Deactivated || obj->IsUnderEMP()) continue;
        Cell center = obj->Center_Coord().As_Cell();
        if (coverage) {
            coverage->Sources.push_back({center,radius,!own});
            coverage->Next = i + 1;
        }
        if (InArea(cell,center,radius,0)) {
            if (!own) return false;
            need = false;
            if (!blocked) return true;
        }
    }
    if (coverage) coverage->Next = Technos.Count();
    return !need;
}

static bool Eligible(SuperClass const &sw, Cell const &cell, bool ai, TechnoClass const *candidate)
{
    auto &cfg = sw.Class->SW;
    auto mode = ModeOf(*sw.Class);
    int target = ai ? cfg.AITarget : cfg.RequiresTarget;
    int house = ai ? cfg.AIHouse : cfg.RequiresHouse;
    bool enemy = mode == Offensive || mode == Stealth || mode == Nuke || mode == Lightning;
    if (target < 0) target = enemy ? 56 : mode == Mutator ? 8 : mode == Dominator ? 24 : mode == Missile ? 32 : 0;
    if (house < 0) house = enemy ? 4 : 0;
    if (!Terrain(target,cell)) return false;
    if (sw.Class->Type == SUPER_FORCE_SHIELD) {
        auto building = Map[cell].Cell_Building();
        if (building && !(building->Class->ShieldModifier > 0)) return false;
    }
    if (!(target & 60) && !house) return true;
    auto matches = [&](TechnoClass const &obj) {
        return (!(target & 60) || (target & Kind(obj))) && (!house || (house & Relation(*sw.House,obj.House)));
    };
    if (candidate) return matches(*candidate);
    auto &tile = Map[cell];
    bool empty = true;
    for (auto obj = tile.IsUnderBridge ? tile.BridgeOccupierPtr : tile.OccupierPtr; obj; obj = obj->Next) {
        if (!obj->Is_Techno()) continue;
        empty = false;
        if (matches(*static_cast<TechnoClass *>(obj))) return true;
    }
    return empty && (target & 4);
}

bool Valid(SuperClass const &sw, Cell const &cell, bool ai)
{
    if (!Map.In_Radar(cell)) return false;
    return Eligible(sw,cell,ai,nullptr) && Ranged(sw,cell);
}

bool PreviewTarget(SuperClass const &sw, Cell const &cell)
{
    return Map.In_Radar(cell) && Eligible(sw, cell, false, nullptr) && Ranged(sw, cell, nullptr, true);
}

static int Conditions(int mode)
{
    switch (mode) {
        case Nuke: case Offensive: case Pod: case Missile: case Hunter: case EnemyBase: return 1;
        case Lightning: return 33;
        case Dominator: return 69;
        case Mutator: return 4;
        case Attack: return 128;
        case LowPower: return 256;
        case LowPowerAttack: return 384;
        default: return 0;
    }
}
bool ConstraintsMet(SuperClass const &sw)
{
    auto &owner = *sw.House;
    int c = sw.Class->SW.Constraints;
    if (c < 0) c = Conditions(ModeOf(*sw.Class));
    return (!(c & 1) || unsigned(owner.Enemy) < unsigned(Houses.Count())) &&
        (!(c & 2) || owner.PreferredTargetCell != CELL_NONE) && (!(c & 4) || owner.PreferredTargetCell == CELL_NONE) &&
        (!(c & 8) || owner.PreferredDefensiveCell2 != CELL_NONE) && (!(c & 16) || owner.PreferredDefensiveCell2 == CELL_NONE) &&
        (!(c & 32) || (!LightningStorm::Active && !LightningStorm::HasDeferment())) &&
        (!(c & 64) || (!PsyDom::Active() && !AresPowers::DominatorDelay)) && (!(c & 128) || (owner.LastSWAttack >= 0 && Frame - owner.LastSWAttack <= Rule->AISuperDefenseFrames)) &&
        (!(c & 256) || owner.Power_Fraction() < 1.0);
}


static bool Pick(SuperClass &sw, Cell &target)
{
    if (!ConstraintsMet(sw)) return false;
    target = CELL_NONE;
    Coverage coverage;
    auto valid = [&](Cell const &point) {
        return Map.In_Radar(point) && Eligible(sw,point,true,nullptr) && Ranged(sw,point,&coverage);
    };
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (GameExtensions::Battle::Enabled(YR_B_SW_PICK)) {
        int x=-1,y=-1;
        // Reuse this selection's coverage and its exact predicate. EMPulse
        // can require a nested weapon-policy dispatch, forbidden in SW_PICK.
        auto probe=[](void* context,int cx,int cy) {
            const Cell point(cx,cy);
            return Map.Is_Valid(point) && (*static_cast<decltype(valid)*>(context))(point);
        };
        const int choice=sw.Class->Type==SUPER_EMPULSE
            ? GameExtensions::Battle::PickSuper(sw,x,y)
            : GameExtensions::Battle::PickSuper(sw,x,y,&valid,probe);
        if (choice<0) return false;
        if (choice>0) {
            const Cell proposal(x,y);
            if (!Map.Is_Valid(proposal) || !valid(proposal)) return false;
            target=proposal;
            return true;
        }
    }
#endif
    auto &owner = *sw.House;
    auto &cfg = sw.Class->SW;
    int mode = ModeOf(*sw.Class);
    if (mode == None || mode == Iron) return false;
    if (mode == NoTarget || mode == Hunter || mode == Attack || mode == LowPower || mode == LowPowerAttack)
        return true;
    int pref = cfg.Preference;
    if (pref < 0) pref = mode == Shield ? 2 : (mode == Para || mode == Lightning || mode == Nuke || mode == Missile);
    if (pref == 1 && owner.PreferredTargetCell != CELL_NONE) target = owner.PreferredTargetCell;
    else if (pref == 2 && owner.PreferredDefensiveCell2 != CELL_NONE) target = owner.PreferredDefensiveCell2;
    if (target != CELL_NONE) return valid(target);
    auto enemy = unsigned(owner.Enemy) < unsigned(Houses.Count()) ? Houses[owner.Enemy] : nullptr;
    switch (mode) {
    case Shield:
        if (owner.PreferredDefensiveCellStartTime + Rule->AISuperDefenseFrames <= Frame) return false;
        target = owner.PreferredDefensiveCell;
        break;
    case Base: target = owner.Get_Base_Center(); break;
    case EnemyBase: if (!enemy) return false; target = enemy->Get_Base_Center(); break;
    case Self:
        for (int i = 0; i < owner.Buildings.Count(); ++i) {
            auto site = owner.Buildings[i];
            if (!Provides(*site, sw.Class->HeapID) || !Online(*site)) continue;
            target = site->Center_Coord().As_Cell();
            if (valid(target)) return true;
        }
        // A limbo-delivered provider grants the super but has no map position.
        // Keep real sites first and apply the same range and target checks.
        if (!GameExtensions::Counters::VirtualProvider(owner,sw.Class->HeapID)) return false;
        target = owner.Get_Base_Center();
        return target != CELL_NONE && valid(target);
    case Para:
        target = (enemy ? enemy : &owner)->Get_Base_Center();
        if (target == CELL_NONE) return false;
        target = Map.Nearby_Location(target,SPEED_FOOT,-1,MZONE_NORMAL,false,Point2D(5,5),false,false,false,true,Cell(0,0),false,false);
        if (target == CELL_NONE) return false;
        target += Cell(2,2);
        break;
    case Random: case Pod:
        if (Map.PlayRect.Width <= 0 || Map.PlayRect.Height <= 0) return false;
        for (int attempt = 0; attempt < 16; ++attempt) {
            if (mode == Pod) {
                target = owner.Get_Base_Center();
                int dx = Scen->RandomNumber(5,10), dy = Scen->RandomNumber(5,10);
                if (Scen->RandomNumber(0,1)) dx = -dx;
                if (Scen->RandomNumber(0,1)) dy = -dy;
                target += Cell(dx,dy);
            } else {
                int x = Scen->RandomNumber(0,Map.PlayRect.Width - 1);
                int y = Scen->RandomNumber(0,Map.PlayRect.Height - 1);
                target = Cell(x+y+1,Map.PlayRect.Width-x+y);
            }
            if (Map.In_Radar(target) && (mode != Pod || Terrain(1,target)) && valid(target)) return true;
        }
        return false;
    default: {
        if (enemy && (mode == Nuke || mode == Lightning || mode == Offensive)) {
            target = owner.PreferredTarget == QUARRY_ANYTHING ? owner.PickIonCannonTarget() : owner.PickTargetByType(owner.PreferredTarget);
            if (target != CELL_NONE && valid(target)) return true;
        }
        // Score eligible candidates once. Expensive range checks are only
        // necessary when a candidate would improve upon the current best.
        int best = -1;
        for (int i = 0; i < Technos.Count(); ++i) {
            auto obj = Technos[i];
            if (!Live(obj) || (mode != Missile && (mode == Stealth) != (obj->Cloak == CLOAKED))) continue;
            Cell point = obj->Center_Coord().As_Cell();
            if (!Map.In_Radar(point) || !Eligible(sw,point,true,obj)) continue;
            int score = obj->Value();
            if (mode == Dominator || mode == Mutator || mode == Missile) {
                score = 0;
                int radius = mode == Mutator ? 1 : 3;
                for (int x = -radius; x <= radius; ++x) for (int y = -radius; y <= radius; ++y) {
                    Cell c = point + Cell(x,y);
                    if (!Map.In_Radar(c) || x*x+y*y > radius*radius) continue;
                    for (auto p = Map[c].Cell_Occupier(); p; p = p->Next) {
                        if (!p->Is_Techno() || owner.Is_Ally(p)) continue;
                        auto t = static_cast<TechnoClass *>(p);
                        if (mode == Missile) score += t->Cloak == CLOAKED ? Scen->RandomNumber(0,100) : int(t->ThreatPosed);
                        else if (t->Cloak != CLOAKED && (t->Fetch_RTTI() == RTTI_INFANTRY ||
                            (mode == Dominator && t->Fetch_RTTI() == RTTI_UNIT))) ++score;
                    }
                }
                if (!score) continue;
            }
            if (score > best && Ranged(sw,point,&coverage)) { target = point; best = score; }
        }
        return best >= 0;
    }
    }
    return target != CELL_NONE && valid(target);
}

static bool AreaEffect(SuperClass &sw, Cell const &cell)
{
    auto type = sw.Class->Type;
    auto &cfg = sw.Class->SW;
    bool force = type == SUPER_FORCE_SHIELD, mutate = type == SUPER_GENETIC_CONVERTER;
    bool sonar = type == SUPER_SONAR_PULSE, reveal = type == SUPER_PSYCHIC_REVEAL;
    float radius = cfg.Radius;
    int height = cfg.Height;
    if (radius < -1) {
        if (sonar) radius = 10;
        else if (reveal) radius = float((std::min)(10,int(Rule->PsychicRevealRadius)));
        else if (force) radius = float(Rule->ForceShieldRadius);
        else { radius = 3; height = 3; }
    }
    if (reveal) {
        if (radius == -1) Map.Reveal_The_Map(sw.House);
        else if (!height && radius <= 10 && radius == int(radius)) {
            Coord pos = Map[cell].Center_Coord();
            Map.RevealArea2(&pos,int(radius),sw.House,false,false,false,false,false);
            Map.RevealArea2(&pos,int(radius),sw.House,false,false,false,false,true);
        } else if (PlayerPtr == sw.House || (Rule->IsAllyReveal && sw.House->Is_Ally(PlayerPtr))) {
            int w = int((std::min)(512.f,radius)), h = height ? (std::min)(512,height) : w;
            for (int x = -w; x <= w; ++x) for (int y = -h; y <= h; ++y) {
                Cell point = cell + Cell(x,y);
                if (!Map.In_Radar(point) || !InArea(cell,point,radius,height)) continue;
                Map[point].Unshroud();
                Map.RevealFogShroud(point,PlayerPtr,false);
            }
        }
        return true;
    }
    bool explosion = cfg.Explosion < 0 ? Rule->MutateExplosion : cfg.Explosion != 0;
    auto wh = unsigned(cfg.Warhead) < unsigned(Warheads.Count()) ? Warheads[cfg.Warhead] :
        mutate ? (explosion ? Rule->MutateExplosionWarhead : Rule->MutateWarhead) : nullptr;
    if ((mutate || type == SUPER_GENERIC_WARHEAD) && !wh) return false;
    if (type == SUPER_GENERIC_WARHEAD || (mutate && explosion)) {
        auto pos = Map[cell].Center_Coord();
        if (Map[cell].IsUnderBridge) pos.Z += BRIDGE_LEPTON_HEIGHT;
        const int damage=cfg.Damage != INT_MIN ? cfg.Damage : mutate ? 10000 : 0;
        auto* owner=sw.House;
        const int result=Explosion_Damage(pos,damage,nullptr,wh,false,owner);
        if (type==SUPER_GENERIC_WARHEAD && result!=2)
            GameExtensions::Battle::WarheadImpact(*wh,owner,{pos.X,pos.Y,pos.Z},damage);
        return true;
    }
    const int duration = cfg.Duration < 0 ? (force ? Rule->ForceShieldDuration : Rule->IronCurtainDuration) : cfg.Duration;
    if (!mutate && !sonar) {
        int outage = cfg.Outage < 0 ? (force ? Rule->ForceShieldBlackoutDuration : 0) : cfg.Outage;
        if (outage > 0) sw.House->CreatePowerOutage(outage);
        int fade = cfg.Fade < 0 ? (force ? Rule->ForceShieldPlayFadeSoundTime : 0) : cfg.Fade;
        if (fade > 0 && fade < duration && sw.Class->SpecialSound >= 0) {
            sw.SpecialSoundDuration = duration - fade;
            auto pos = Map[cell].Center_Coord();
            sw.SpecialSoundLocation[0] = pos.X; sw.SpecialSoundLocation[1] = pos.Y; sw.SpecialSoundLocation[2] = pos.Z;
        }
    }
    const GameExtensions::AchievementCombat::Curtain achievementCurtain(
        type==SUPER_IRON_CURTAIN && GameExtensions::AchievementCombat::Local(sw.House));
    // Airborne objects aren't on ground chains. Iterating the unique registry
    // on actual launch also prevents multi-cell buildings taking several hits.
    for (int i = Technos.Count() - 1; i >= 0; --i) {
        if (i >= Technos.Count()) continue;
        auto obj = Technos[i];
        if (!Live(obj) || !InArea(cell,obj->Center_Coord().As_Cell(),radius,height) || !Affects(sw,*obj)) continue;
        if (sonar) {
            if (cfg.Sonar > int(obj->SonarLock)) obj->SonarLock = cfg.Sonar;
            if (obj->Cloak == CLOAKED || obj->Cloak == CLOAKING) obj->Do_Uncloak();
        } else if (mutate) {
            if (obj->Fetch_RTTI() != RTTI_INFANTRY) continue;
            auto inf = static_cast<InfantryClass *>(obj);
            if ((cfg.IgnoreCyborg && inf->Class->IsCyborg) || (cfg.IgnoreNotHuman && inf->Class->NotHuman)) continue;
            bool natural = cfg.KillNatural && inf->Class->Natural;
            int amount = natural ? inf->Strength : cfg.Damage == INT_MIN ? inf->Class->MaxStrength : cfg.Damage;
            inf->Take_Damage(amount,0,natural ? Rule->C4Warhead : wh,nullptr,natural,false,sw.House);
        } else if (!obj->Is_Foot() || !static_cast<FootClass *>(obj)->IsImmobilized)
            obj->IronCurtain(duration,sw.House,force && obj->Fetch_RTTI() == RTTI_BUILDING);
    }
    return true;
}

static void Visual(SuperClass &sw, Cell const &cell)
{
    if (!Map.In_Radar(cell)) return;
    auto type = sw.Class->Type;
    auto &cfg = sw.Class->SW;
    bool protect = type == SUPER_IRON_CURTAIN || type == SUPER_FORCE_SHIELD;
    bool mutant = type == SUPER_GENETIC_CONVERTER;
    bool chrono = type == SUPER_CHRONO_SPHERE || type == SUPER_CHRONO_WARP;
    auto pos = Map[cell].Center_Coord();
    if (Map[cell].IsUnderBridge) pos.Z += BRIDGE_LEPTON_HEIGHT;
    auto anim = unsigned(cfg.Animation) < unsigned(AnimTypes.Count()) ? AnimTypes[cfg.Animation] :
        cfg.Animation != -2 ? nullptr : mutant ? Rule->IonBlast :
        type == SUPER_FORCE_SHIELD ? Rule->ForceShieldInvokeAnim :
        type == SUPER_IRON_CURTAIN ? Rule->IronCurtainInvokeAnim : nullptr;
    if (anim && !chrono) {
        auto effect = new AnimClass(anim,pos+Coord(0,0,cfg.AnimationHeight),0,1,ShapeFlags_Type(0x600),0,false);
        if (effect) effect->Invisible = !(cfg.AnimationVisibility & (Session.MultiplayerObserver ? 2 : Relation(*sw.House,PlayerPtr)));
    }
    int sound = cfg.Sound != -2 ? cfg.Sound : mutant ? Rule->GeneticMutatorActivateSound :
        type == SUPER_PSYCHIC_REVEAL ? Rule->PsychicRevealActivateSound : -1;
    if (sound >= 0) VocClass::PlayIndexAtPos(sound,pos,0);
    if (protect && sw.Class->StartSound >= 0) VocClass::PlayIndexAtPos(sw.Class->StartSound,pos,0);
    if (cfg.Radar > 0 || (cfg.Radar < 0 && (protect || mutant))) RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED,cell);
}

static void Money(HouseClass &house, int delta)
{
    if (delta > 0) house.Refund_Money(delta);
    else if (delta < 0 && delta != INT_MIN) house.Spend_Money(-delta);
}
void Announce(SuperClass &sw, Cell const &cell, bool on)
{
    AresTriggers::Super(*sw.House,sw.Class->HeapID,cell,on);
}

void Stop(SuperClass &sw)
{
    SWAPI::Engine::End(sw);
}
}

namespace YR::Common::SuperWeapons {
bool Held(SuperClass const &sw) { return YR::Common::OnSimulationThread() && sw.IsPresent; }
bool Available(SuperClass const &sw) {
    return YR::Common::OnSimulationThread() && (sw.IsOneTime || AresSW::Available(sw));
}
bool Ready(SuperClass const &sw)
{
    if (!YR::Common::OnSimulationThread()) return false;
    return sw.IsReady && sw.Control.Is_Active() && sw.DeliveryFrame < 0 &&
        (sw.Class->UseChargeDrain || sw.Class->SW.Shots < 0 || sw.ShotsFired < sw.Class->SW.Shots);
}
bool Target(SuperClass const &sw, Cell const &cell, bool ai) {
    return YR::Common::OnSimulationThread() && AresSW::Valid(sw, cell, ai);
}

bool Engine::CancelSelection(SuperClass &sw)
{
    if (!sw.Class || sw.Class->Type != SUPER_CHRONO_SPHERE || !sw.House || sw.Class->HeapID < 0 ||
        sw.House->ChronoSourceIndex != sw.Class->HeapID) return false;
    sw.House->ChronoSourceIndex = -1;
    sw.DetachAnimation();
    return true;
}

bool Engine::End(SuperClass &sw)
{
    if (sw.ChargeDrainState != SuperClass::FIRESTORM_ON) return false;
    if (sw.Class->Type == SUPER_FIRESTORM) { AresFirestorm::Stop(sw); return true; }
    int duration = AresFirestorm::Duration(sw);
    int spent = (std::max)(0,duration-int(sw.Control));
    sw.Control = int((static_cast<long long>(spent)*sw.GetRechargeTime()+duration-1)/duration);
    sw.ChargeDrainState = SuperClass::CHARGING;
    sw.IsReady = false;
    sw.OldStage = -1;
    if (sw.Class->Type == SUPER_BATTERY) AresPowers::Battery(sw,false);
    AresSW::Announce(sw,sw.ChronoMapCoords,false);
    if (sw.IsOneTime) { sw.IsOneTime = false; sw.Lose(true); }
    GameExtensions::Counters::RestoreQueuedUse(sw);
    return true;
}

}
namespace AresSW {
struct Payload {
    bool deferred{}, detonated{}, stored{};
    void Finish(const SuperClass& sw,int x,int y,bool direct) const {
        if (stored) GameExtensions::Battle::SuperDetonation(sw,x,y,direct);
        else GameExtensions::Battle::SuperPlan(sw,x,y,direct,false,detonated);
    }
};

static bool Execute(SuperClass &sw, Cell const &cell, bool player, bool direct, Payload &payload)
{
    if (sw.Class->Type == SUPER_UNIT_DELIVERY) {
        if (!sw.Class->Delivery.Delivery.Count()) {
            // LimboDelivery.Types can be the entire payload. Commit it once,
            // before charging the player, with no phantom physical delivery.
            // A missing provider, empty plan or rejected grant cannot spend a shot.
            payload.stored=GameExtensions::Battle::SuperPlan(sw,cell.X,cell.Y,direct,false,true);
            return payload.stored;
        }
        if (sw.Class->SW.Deferment != 0) {
            const int delay = sw.Class->SW.Deferment < 0 ? 20 : sw.Class->SW.Deferment;
            if (Frame > INT_MAX - delay) return false;
            sw.DeliveryFrame = Frame + delay;
            sw.DeliveryX = cell.X;
            sw.DeliveryY = cell.Y;
            payload.deferred=true;
            return true;
        }
    }
    if (AresDelivery::Handles(*sw.Class)) return AresDelivery::Launch(sw,cell,player);
    if (AresPowers::Handles(*sw.Class)) return AresPowers::Launch(sw,cell,player);
    switch (sw.Class->Type) {
        case SUPER_GENERIC_WARHEAD:
            // Detonate.Weapon / Detonate.Warhead may be the entire payload.
            // Preserve rejection of an empty super and do not dispatch it twice.
            if (sw.Class->SW.Warhead < 0) {
                payload.detonated=GameExtensions::Battle::SuperDetonation(sw,cell.X,cell.Y,direct);
                return payload.detonated;
            }
            [[fallthrough]];
        case SUPER_SONAR_PULSE: case SUPER_PSYCHIC_REVEAL:
        case SUPER_IRON_CURTAIN: case SUPER_FORCE_SHIELD: case SUPER_GENETIC_CONVERTER:
            return AreaEffect(sw,cell);
        default: return false;
    }
}

static void Activated(SuperClass &sw, Cell const &cell)
{
    int sound = sw.Class->ActivationSound;
    if (sound == -2 && sw.Class->Type == SUPER_MULTI_MISSILE) sound = Rule->DigSound;
    if (sound >= 0 && Map.In_Radar(cell)) VocClass::PlayIndexAtPos(sound,Map[cell].Center_Coord(),0);
    Notify(sw,Activate);
}

}
namespace YR::Common::SuperWeapons {
// Trigger actions 505/506 can use a configured but ungranted weapon. Never
// grant it temporarily or send an order through the player/AI purchase path.
static Result ApplyStrike(SuperClass &action, Cell const &cell, SuperClass*& committed)
{
    using namespace AresSW;
    if (!YR::Common::OnSimulationThread() || !action.Class || !action.House ||
        !Map.In_Radar(cell) || !Map.Is_Valid(cell) || action.Firing) return Result::Rejected;

    const auto kind = action.Class->Type;
    // A toggle has no standalone effect independent of its running drain.
    if (action.Class->UseChargeDrain || kind == SUPER_BATTERY || kind == SUPER_FIRESTORM)
        return Result::Rejected;
    const bool warp = kind == SUPER_CHRONO_WARP;
    auto* source = warp ? AresPowers::ChronoSource(action) : &action;
    if (!source || source->Firing || source->DeliveryFrame >= 0 ||
        GameExtensions::Battle::SuperBlocked(*source)) return Result::Rejected;
    auto& sw = *source;
    struct Guard {
        SuperClass& source;
        ~Guard() { source.Firing = false; }
    } guard{sw};
    sw.Firing = true;
    Payload payload;
    if (kind == SUPER_CHRONO_SPHERE) {
        if (sw.House->ChronoSourceIndex >= 0) return Result::Rejected;
        return Execute(sw, cell, false, true, payload) ? Result::Selected : Result::Rejected;
    }
    if (!Execute(action, cell, false, true, payload)) return Result::Rejected;
    if (warp) sw.House->ChronoSourceIndex = -1;
    GameExtensions::Counters::ApplySuperLinks(sw);
    committed=&sw;
    payload.Finish(sw,cell.X,cell.Y,true);
    GameExtensions::Phase3Rules::ApplyLimboKill(*sw.House,*sw.Class);
    Visual(sw, cell);
    Notify(sw, AresSW::Launch);
    if (!payload.deferred && kind != SUPER_LIGHTNING_STORM && kind != SUPER_PSYCHIC_DOMINATOR)
        Activated(sw, cell);
    Announce(sw, cell, true);
    return payload.deferred ? Result::Deferred : Result::Activated;
}

namespace Engine {
static Result CheckedStrike(SuperClass& action,Cell const& cell,bool follow) {
    SuperClass* committed=nullptr;
    const auto result=ApplyStrike(action,cell,committed);
    if (committed) {
        if (follow) GameExtensions::Battle::Successors(action,cell.X,cell.Y,true);
        GameExtensions::Battle::SuperPlan(*committed,cell.X,cell.Y,true,true);
    }
    return result;
}
Result ExecuteMapStrike(SuperClass& action,Cell const& cell) {
    return CheckedStrike(action,cell,false);
}
static Result CheckedOrder(SuperClass &action, Cell const &target, bool player, bool automatic,
                           unsigned skip,int* reason)
{
    using namespace AresSW;
    Cell cell = target;
    SuperClass* committed=nullptr;
    Cell planCell=CELL_NONE;
    auto execute=[&]() -> Result {
    const bool save = GameExtensions::IsSaveAction(*action.Class);
    bool warp = !save && action.Class->Type == SUPER_CHRONO_WARP;
    auto source = warp ? AresPowers::ChronoSource(action) : &action;
    if (!source || source->Firing || !Held(*source) || source->Is_Suspended() ||
        GameExtensions::Battle::SuperBlocked(*source)) return Result::Rejected;
    auto &sw = *source;
    auto &cfg = sw.Class->SW;
    if (!automatic && cfg.Auto && !cfg.Manual) return Result::Rejected;
    if (!save && sw.ChargeDrainState == SuperClass::FIRESTORM_ON) {
        if (automatic || sw.Class->SWUnstoppable) return Result::Rejected;
        return End(sw) ? Result::Ended : Result::Rejected;
    }
    const bool manualSave = save && sw.House->Is_Human_Player() && !automatic;
    const bool ready=Ready(sw);
    const int saveFlags=manualSave ? (GameExtensions::B2::Choose(YR_B2_MANUAL_SAVE,
        sw.Class->HeapID,ready,sw.IsOneTime,sw.House->HeapID,sw.IsOneTime ? 1 : 3,0,3)
        & (sw.IsOneTime ? 1 : 3)) : 0;
    if ((!(saveFlags&1) && !ready) || !SWAPI::Available(sw)) return Result::Rejected;
    if (!Affordable(sw)) {
        if (player) Notify(sw,NoFunds);
        return Result::Rejected;
    }
    if (GameExtensions::Counters::Active(YR_CT_SUPER_CHECK) &&
        (GameExtensions::Counters::Run(YR_CT_SUPER_CHECK,sw.House,sw.Class->Name())&YR_CT_DENY))
        return Result::Rejected;
    if (save) {
        if ((!sw.House->Is_Human_Player() && !cfg.AI) ||
            !GameExtensions::MissionActions::RequestSuperSave()) return Result::Rejected;
        if (saveFlags&2) {
            struct SaveGuard {
                SuperClass& source;
                ~SaveGuard() { source.Firing=false; }
            } guard{sw};
            sw.Firing=true;
            if (GameExtensions::Counters::Active(YR_CT_SUPER))
                GameExtensions::Counters::Run(YR_CT_SUPER,sw.House,sw.Class->Name(),nullptr,nullptr,1);
            GameExtensions::Counters::ApplySuperLinks(sw);
            committed=&sw;
            GameExtensions::Battle::SuperPlan(sw,-1,-1,false,false);
            GameExtensions::Phase3Rules::ApplyLimboKill(*sw.House,*sw.Class);
            return Result::Activated;
        }
    }
    const bool custom = !save && !warp && CustomEffect(*sw.Class);
    bool pick = !custom && !save && !warp && (automatic || (cfg.UseAI && sw.House->Is_Human_Player()));
    // A two-step target requires a paired warp command. Never generate
    // repeated source selections in the automatic update loop.
    if (!save && automatic && sw.Class->Type == SUPER_CHRONO_SPHERE) return Result::Rejected;
    if (pick && !Pick(sw,cell)) {
        if (player) Notify(sw,CannotFire);
        return Result::Rejected;
    }
    bool firestorm = sw.Class->Type == SUPER_FIRESTORM;
    bool battery = sw.Class->Type == SUPER_BATTERY;
    bool noCell = custom || save || battery || firestorm || sw.Class->Type == SUPER_HUNTER_SEEKER ||
        (sw.Class->Type == SUPER_EMPULSE && sw.Class->Powers.Self) ||
        ((sw.Class->Type == SUPER_PSYCHIC_REVEAL || sw.Class->Type == SUPER_SONAR_PULSE) && cfg.Radius == -1);
    if (!save && !GameExtensions::Battle::Launch(action,cell.X,cell.Y,automatic,YR_B_LAUNCH_CHECK,1)) {
        if (reason) *reason=YR_B_SW_VETO;
        return Result::Rejected;
    }
    if (!noCell && (!Map.In_Radar(cell) || (!pick && (skip ?
        !Eligible(action,cell,!sw.House->Is_Human_Player(),nullptr) || !Ranged(action,cell,nullptr,false,skip) :
        !Target(action,cell,!sw.House->Is_Human_Player()))))) {
        if (reason) *reason=YR_B_SW_TARGET;
        return Result::Rejected;
    }
    struct Guard {
        SuperClass &Source;
        ~Guard() { Source.Firing = false; }
    } guard{sw};
    sw.Firing = true;
    Payload payload;
    if (!save && !warp && sw.Class->Type == SUPER_CHRONO_SPHERE) return Execute(sw,cell,player,false,payload) ? Result::Selected : Result::Rejected;

    // Capture the recipient before Execute can remove or convert the target.
    HouseClass* counterRecipient=nullptr;
    if (!noCell && GameExtensions::Counters::Active(YR_CT_SUPER)) {
        auto& square=Map[cell];
        if (auto* target=square.Cell_Techno(Point2D(0,0),square.IsUnderBridge))
            counterRecipient=target->House;
    }
    if (save) {
        // Already queued at the main-loop save point. One-shot grants and
        // AI orders still consume the normal cost and reset their charge.
    } else if (firestorm) {
        AresFirestorm::Click(sw);
        if (sw.ChargeDrainState != SuperClass::FIRESTORM_ON) return Result::Rejected;
    } else if (custom) {
        if (!(GameExtensions::Counters::Run(YR_CT_SUPER,sw.House,sw.Class->Name(),nullptr,nullptr,1)&YR_CT_HANDLED))
            return Result::Rejected;
    } else if (!battery && !Execute(action,cell,player,false,payload)) {
        if (player) Notify(sw,Abort);
        return Result::Rejected;
    }
    if (warp) sw.House->ChronoSourceIndex = -1;
    Money(*sw.House,cfg.Amount);
    if (GameExtensions::Environment::bound && cell!=CELL_NONE && Map.In_Radar(cell))
        GameExtensions::Environment::Impact(cell.As_Coord(),sw.Class->Name(),int(sw.Class->Type),0,0);
    if (!custom && GameExtensions::Counters::Active(YR_CT_SUPER))
        GameExtensions::Counters::Run(YR_CT_SUPER,sw.House,sw.Class->Name(),nullptr,nullptr,1,counterRecipient);
    ++sw.ShotsFired;
    if (!save && sw.Class->UseChargeDrain) {
        sw.ChronoMapCoords = cell;
        sw.NextDrain = Frame + (std::max)(1,cfg.Delay);
        if (!firestorm) {
            sw.ChargeDrainState = SuperClass::FIRESTORM_ON;
            sw.Control = AresFirestorm::Duration(sw);
            sw.OldStage = -1;
            if (battery) AresPowers::Battery(sw,true);
        }
    } else {
        sw.IsReady = false;
        sw.StopPreclickAnim(player);
        if (sw.Class->IsManualControl) sw.Control.Stop();
        if (sw.IsOneTime || (cfg.Shots >= 0 && sw.ShotsFired >= cfg.Shots)) {
            sw.IsOneTime = false;
            sw.Lose();
            sw.House->IsRecalcNeeded = true;
        }
        if (!save) GameExtensions::Counters::RestoreQueuedUse(sw);
    }
    GameExtensions::Counters::ApplySuperLinks(sw);
    committed=&sw;
    if (!noCell && cell!=CELL_NONE) planCell=cell;
    payload.Finish(sw,planCell==CELL_NONE ? -1 : planCell.X,
        planCell==CELL_NONE ? -1 : planCell.Y,false);
    GameExtensions::Phase3Rules::ApplyLimboKill(*sw.House,*sw.Class);
    if (save) return Result::Activated;
    Visual(sw,cell);
    Notify(sw,AresSW::Launch);
    if (!payload.deferred && sw.Class->Type != SUPER_LIGHTNING_STORM && sw.Class->Type != SUPER_PSYCHIC_DOMINATOR)
        Activated(sw,cell);
    if (sw.Class->AIDefendAgainst && Map.In_Radar(cell))
        for (int i = Houses.Count()-1; i >= 0; --i)
            if (Houses[i]) Houses[i]->FUN_004FAF00(&sw,&cell);
    Announce(sw,cell,true);
    return payload.deferred ? Result::Deferred : Result::Activated;
    };
    const auto result=execute();
    GameExtensions::Battle::Launch(action,cell.X,cell.Y,automatic,YR_B_LAUNCH_RESULT,int(result));
    if (result==Result::Activated || result==Result::Deferred) {
        GameExtensions::Battle::Launch(action,cell.X,cell.Y,automatic,YR_B_LAUNCH,1);
        GameExtensions::Battle::Successors(action,cell.X,cell.Y,false);
        if (committed) GameExtensions::Battle::SuperPlan(*committed,planCell==CELL_NONE ? -1 : planCell.X,
            planCell==CELL_NONE ? -1 : planCell.Y,false,true);
    }
    return result;
}
Result ExecuteOrder(SuperClass &sw,Cell const& cell,bool player,bool automatic) {
    return CheckedOrder(sw,cell,player,automatic,0,nullptr);
}
}
}
int GameExtensions::Battle::SubmitSuper(SuperClass& sw,int x,int y,unsigned flags,bool effectOnly) noexcept {
    const Cell cell(x,y);
    if (effectOnly) {
        if (!Map.In_Radar(cell) || !Map.Is_Valid(cell) ||
            !AresSW::Ranged(sw,cell,nullptr,false,flags)) return YR_B_SW_TARGET;
        const auto result=SWAPI::Engine::CheckedStrike(sw,cell,true);
        return result!=SWAPI::Result::Rejected ? 1 : YR_B_SW_REJECT;
    }
    int reason=YR_B_SW_REJECT;
    return SWAPI::Engine::CheckedOrder(sw,cell,false,false,flags,&reason)!=SWAPI::Result::Rejected ? 1 : reason;
}
namespace AresSW {
bool Fire(SuperClass &sw, Cell const &cell, bool player)
{
    return SWAPI::Engine::ExecuteOrder(sw,cell,player,false) != SWAPI::Result::Rejected;
}
bool AutoFire(SuperClass &sw)
{
    if (Frame < sw.NextAuto || GameExtensions::Battle::SuperBlocked(sw)) return false;
    if (SWAPI::Engine::ExecuteOrder(sw,CELL_NONE,false,true) != SWAPI::Result::Rejected) return true;
    sw.NextAuto = Frame + 15;
    return false;
}
bool Tick(SuperClass &sw)
{
    if (sw.DeliveryFrame >= 0 && Frame >= sw.DeliveryFrame) {
        sw.DeliveryFrame = -1;
        Cell cell(sw.DeliveryX,sw.DeliveryY);
        if (!sw.House->IsDefeated && AresDelivery::Launch(sw,cell,sw.House == PlayerPtr)) Activated(sw,cell);
    }
    if (!sw.IsPresent || sw.Is_Suspended() || !sw.Class) return false;
    auto &cfg = sw.Class->SW;
    if (sw.ChargeDrainState == SuperClass::FIRESTORM_ON) {
        if (cfg.Drain && Frame >= sw.NextDrain && sw.Control.Value()) {
            if (cfg.Drain < 0 && sw.House->Available_Money() < -static_cast<long long>(cfg.Drain)) {
                Stop(sw);
                return true;
            }
            sw.NextDrain = Frame + (std::max)(1,cfg.Delay);
            Money(*sw.House,cfg.Drain);
        }
        return false;
    }
    return cfg.Auto && sw.IsReady && AutoFire(sw);
}

}
