// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_prism.h"
#include "ares_operator.h"
#include "building_index.h"
#include "_rules.h"
#include "globals.h"
#include "ccini.h"
#include "house.h"
#include "building.h"
#include "bullet.h"
#include "weapon.h"
#include "warhead.h"
#include "rules.h"
#include "ebolt.h"
#include "laser.h"
#include "radbeam.h"
#include "ccrand.h"
#include "voc.h"
#include "swizzle.h"
#include "crc.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <new>
#include <vector>

namespace AresPrism {
Config::Config() : Support(nullptr), Elite(nullptr), Roles(Inherit), Feeds(-2), Size(-2),
    Length(1), Delay(1), Intensity(-2), Damage(0), Modifier(0), HasModifier(false),
    CustomTargets(false), Allies(false), BreakSupport(false), Alternate{} {}

void Config::Read(CCINIClass const &ini, const char *section, const char *graphic)
{
    char name[128];
    if (ini.Get_String(section, "PrismForwarding", "", name, sizeof(name))) {
        if (!_stricmp(name, "forward")) Roles = Forward;
        else if (!_stricmp(name, "attack")) Roles = Attack;
        else Roles = ini.Get_Bool(section, "PrismForwarding", false) ? Both : Disabled;
    }
    if (ini.Is_Present(section, "PrismForwarding.Targets")) {
        CustomTargets = true;
        Targets.Words.Clear();
        Targets.Read(ini, section, "PrismForwarding.Targets", false);
    }
    Feeds = ini.Get_Int(section, "PrismForwarding.MaxFeeds", Feeds);
    Length = ini.Get_Int(section, "PrismForwarding.MaxChainLength", Length);
    Size = ini.Get_Int(section, "PrismForwarding.MaxNetworkSize", Size);
    Delay = (std::max)(1, ini.Get_Int(section, "PrismForwarding.ChargeDelay", Delay));
    Intensity = ini.Get_Int(section, "PrismForwarding.Intensity", Intensity);
    Damage = ini.Get_Int(section, "PrismForwarding.DamageAdd", Damage);
    if (ini.Is_Present(section, "PrismForwarding.SupportModifier")) {
        HasModifier = true;
        Modifier = ini.Get_Float(section, "PrismForwarding.SupportModifier", Modifier);
        if (!std::isfinite(Modifier)) Modifier = 0;
    }
    Allies = ini.Get_Bool(section, "PrismForwarding.ToAllies", Allies);
    BreakSupport = ini.Get_Bool(section, "PrismForwarding.BreakSupport", BreakSupport);
    auto read = [&](char const *key, WeaponTypeClass *&slot) {
        if (!ini.Is_Present(section, key)) return;
        slot = ini.Get_String(section, key, "", name, sizeof(name)) && _stricmp(name, "none") &&
            _stricmp(name, "<none>") ? WeaponTypeClass::Find_Or_Make(name) : nullptr;
    };
    read("PrismForwarding.SupportWeapon", Support);
    read("PrismForwarding.EliteSupportWeapon", Elite);
    if (graphic) {
        Alternate[0] = ArtINI.Is_Present(graphic, "AlternateFLH0");
        Alternate[1] = ArtINI.Is_Present(graphic, "AlternateFLH1");
    }
}

void Config::Detach(AbstractClass const *target)
{
    if (target == Support) Support = nullptr;
    if (target == Elite) Elite = nullptr;
    if (target && target->Fetch_RTTI() == RTTI_BUILDINGTYPE)
        Targets.Detach(static_cast<BuildingTypeClass const *>(target)->HeapID);
}

HRESULT Config::Load(IStream *stream)
{
    new (&Targets) AresFactories::Mask();
    Swizzle_Pointer(&Support);
    Swizzle_Pointer(&Elite);
    return Targets.Words.Load(stream);
}

void Config::CRC(CRCEngine &crc) const
{
    Targets.CRC(crc);
    crc(Support ? Support->Fetch_ID() : -1); crc(Elite ? Elite->Fetch_ID() : -1);
    crc(Roles); crc(Feeds); crc(Size); crc(Length); crc(Delay); crc(Intensity); crc(Damage);
    crc(Modifier); crc(HasModifier); crc(CustomTargets); crc(Allies); crc(BreakSupport);
}

bool CanAttack(BuildingTypeClass const &type)
{
    return type.Prism.Roles == Inherit ? Rule && Rule->PrismType == &type : (type.Prism.Roles & Attack) != 0;
}

bool CanForward(BuildingTypeClass const &type)
{
    return type.Prism.Roles == Inherit ? Rule && Rule->PrismType == &type : (type.Prism.Roles & Forward) != 0;
}

namespace {
int Limit(int limit)
{
    if (limit == -2) limit = Rule->PrismSupportMax;
    return limit == -1 ? INT_MAX : (std::max)(0, limit);
}

bool Online(BuildingClass const &b)
{
    return b.IsActive && !b.IsInLimbo && b.Strength > 0 && b.House && b.Class &&
        b.IsPoweredOn && !b.Deactivated && b.CurrentMission != MISSION_CONSTRUCTION &&
        b.CurrentMission != MISSION_DECONSTRUCTION && b.MissionQueue != MISSION_DECONSTRUCTION &&
        b.IsPowerOnline() && !b.IsBeingDrained() && !b.IsBeingWarpedOut() && !b.IsWarpingIn() &&
        AresOperator::Operated(b);
}

WeaponTypeClass *SupportWeapon(BuildingClass const &tower)
{
    auto const &p = tower.Class->Prism;
    return p.Elite && tower.Veterancy.Is_Elite() ? p.Elite : p.Support;
}

bool Allowed(BuildingClass const &sender, BuildingClass const &receiver, BuildingClass const &root)
{
    auto const &p = sender.Class->Prism;
    if (p.CustomTargets ? !p.Targets.Contains(receiver.Class->Fetch_Heap_ID()) : sender.Class != receiver.Class)
        return false;
    if (sender.House == receiver.House && sender.House == root.House) return true;
    return p.Allies && sender.House->Is_Ally(receiver.House) && sender.House->Is_Ally(root.House);
}

int Distance(BuildingClass const &sender, Coord const &end)
{
    auto const *weapon = SupportWeapon(sender);
    auto const *primary = weapon ? nullptr : sender.Get_Primary_Weapon();
    const long long range = weapon ? weapon->Range : primary ? primary->Range + 1LL * CELL_LEPTON : 0;
    const Coord start = sender.Render_Coord();
    const double x = double(end.X) - start.X, y = double(end.Y) - start.Y, z = double(end.Z) - start.Z;
    const double distance = std::sqrt(x*x + y*y + z*z);
    if (distance >= INT_MAX || (weapon && distance < weapon->MinimumRange)) return -1;
    return range == -2 * CELL_LEPTON || int(distance) <= range ? int(distance) : -1;
}

void Unlink(BuildingClass &b)
{
    auto &p = b.Prism;
    if (p.Next) p.Next->Prism.Prev = p.Prev;
    if (p.Prev) p.Prev->Prism.Next = p.Next;
    else if (b.PrismSupportTarget) b.PrismSupportTarget->Prism.First = p.Next;
    p.Next = p.Prev = b.PrismSupportTarget = nullptr;
}

void Charge(BuildingClass &b)
{
    b.Prism.Charging = true;
    b.Begin_Prism_Charge();
}

struct Candidate {
    BuildingClass *Tower;
    int Distance, Id;
    bool operator<(Candidate const &other) const {
        return Distance != other.Distance ? Distance < other.Distance : Id < other.Id;
    }
};

// Build one breadth-first tree at attack time. Only indexed forwarders are visited.
// Claiming on insertion excludes loops and multiple use even with unlimited caps.
void Recruit(BuildingClass &root, std::vector<BuildingClass *> &tree)
{
    auto const &config = root.Class->Prism;
    int budget = Limit(config.Size);
    auto const &pool = BuildingIndex::Forwarders();
    if (pool.empty() || !budget || !config.Length || !Limit(config.Feeds)) return;
    std::vector<Candidate> candidates;
    candidates.reserve(pool.size());
    std::size_t used = 0;
    for (std::size_t i = 0; i < tree.size() && budget; ++i) {
        auto &parent = *tree[i];
        if (config.Length >= 0 && parent.Prism.Depth >= config.Length) break;
        const int cap = (std::min)(budget, Limit(parent.Class->Prism.Feeds));
        if (!cap) continue;
        const Coord end = parent.Render_Coord();
        int eligible = 0;
        auto rank = [&](BuildingClass &b) {
            const int distance = Allowed(b, parent, root) ? Distance(b, end) : -1;
            if (distance < 0) return INT_MAX;
            ++eligible;
            return distance;
        };
        if (!i) {
            // Availability does not change during recruitment. Keep unused candidates
            // in the suffix so later hops only recompute parent-dependent constraints.
            for (auto const &[id, ptr] : pool) {
                auto &b = *ptr;
                if (b.PrismStage || b.DelayBeforeFiring || b.Arm != 0 || b.CurrentMission == MISSION_ATTACK ||
                    b.MissionQueue == MISSION_ATTACK || !Online(b)) continue;
                if (b.House != root.House && (!b.Class->Prism.Allies || !b.House->Is_Ally(root.House))) continue;
                const int distance = rank(b);
                if (distance < INT_MAX || config.Length != 1) candidates.push_back({&b, distance, id});
            }
        } else {
            for (std::size_t j = used; j < candidates.size(); ++j)
                candidates[j].Distance = rank(*candidates[j].Tower);
        }
        const int take = (std::min)(cap, eligible);
        if (!take) continue;
        auto begin = candidates.begin() + used;
        std::partial_sort(begin, begin + take, candidates.end());
        for (int j = 0; j < take; ++j) {
            auto &child = *begin[j].Tower;
            Connect(child, parent);
            tree.push_back(&child);
        }
        used += take;
        if (used == candidates.size()) break;
        budget -= take;
    }
}

// A layer fires together. Compensate for different DelayedFireDelay values
// so a parent cannot shoot before a slower child, regardless of object order.
void Schedule(std::vector<BuildingClass *> const &tree)
{
    long long due = 0;
    for (std::size_t last = tree.size(); last;) {
        std::size_t first = last;
        int charge = 0, separation = 0;
        const auto depth = tree[last - 1]->Prism.Depth;
        while (first && tree[first - 1]->Prism.Depth == depth) {
            auto const &type = *tree[--first]->Class;
            charge = (std::max)(charge, int(type.DelayedFireDelay));
            separation = (std::max)(separation, type.Prism.Delay);
        }
        due = (std::max)(1LL, (std::max)(1LL * charge, due + (last == tree.size() ? 0 : separation)));
        due = (std::min)(due, 1LL * INT_MAX);
        for (std::size_t i = first; i < last; ++i) {
            auto &b = *tree[i];
            b.Prism.Start = unsigned(Frame);
            b.DelayBeforeFiring = int(due);
            b.Prism.Wait = unsigned(due - (std::max)(1, int(b.Class->DelayedFireDelay)));
            if (!b.Prism.Wait) Charge(b);
        }
        last = first;
    }
}

void Visuals(BuildingClass &b, BuildingClass &parent, WeaponTypeClass *weapon)
{
    if (weapon && !weapon->IsLaser && !weapon->IsElectricBolt && !weapon->IsRadBeam && !weapon->Sound.Count())
        return;
    const int index = b.Veterancy.Is_Elite() ? 1 : 0;
    auto const &flh = b.Class->AlternativeFLH[index];
    const bool custom = b.Class->Prism.Alternate[index] && (flh.X || flh.Y || flh.Z);
    const Coord source = b.TechnoClass::Fire_Coord(custom ? -1 - index : 0, Coord(0,0,0));
    const Coord target = parent.TechnoClass::Fire_Coord(0, Coord(0,0,0));
    if (!weapon || weapon->IsLaser) {
        const bool house = !weapon || weapon->IsHouseColor;
        RGBClass black(0,0,0);
        auto *laser = new LaserDrawClass(source, target, 0, true,
            house ? b.House->LaserColor : weapon->LaserInnerColor,
            house ? black : weapon->LaserOuterColor, house ? black : weapon->LaserOuterSpread,
            weapon ? weapon->LaserDuration : Rule->PrismSupportDuration, false, true, 1.0f, 0.0f);
        if (laser) {
            laser->IsHouseColor = house;
            StyleLaser(*laser, b, weapon);
        }
    }
    if (!weapon) return;
    if (weapon->IsElectricBolt) {
        if (auto *bolt = new EBolt()) {
            bolt->AlternateColor = weapon->IsAlternateColor;
            bolt->Fire(source, target, 0, weapon);
        }
    }
    if (weapon->IsRadBeam) {
        if (auto *beam = RadBeam::Allocate(1)) {
            auto const &e = weapon->Effects;
            const bool temporal = weapon->WarheadPtr && weapon->WarheadPtr->Temporal;
            beam->Set_Source(source);
            beam->Set_Target(target);
            beam->Set_Period(e.BeamDuration < 0 ? 15 : e.BeamDuration);
            beam->Set_Amplitude(e.BeamAmplitude < 0 ? 40.0 : e.BeamAmplitude);
            beam->Set_Color(e.BeamTint(temporal ? Rule->ChronoBeamColor : Rule->RadColor, b.House->LaserColor));
            beam->Set_Z_Adjust(0);
        }
    }
    if (weapon->Sound.Count()) VocClass::PlayAt(weapon->Sound.Pick(b.SoundRandomSeed), source);
}
}

void StyleLaser(LaserDrawClass &laser, BuildingClass const &tower, WeaponTypeClass const *weapon)
{
    const int base = weapon && weapon->Effects.LaserThickness >= 0 ? weapon->Effects.LaserThickness : 3;
    const long long intensity = tower.Class->Prism.Intensity;
    laser.IsSupported = tower.SupportingPrisms > 0;
    const auto extra = !laser.IsSupported ? 0 : intensity < 0 ? -intensity : intensity * tower.SupportingPrisms;
    laser.Thickness = int((std::min)(1LL * INT_MAX, base + extra));
}

void Connect(BuildingClass &sender, BuildingClass &receiver)
{
    if (&sender == &receiver || sender.Prism.Root) return;
    if (!receiver.Prism.Root) {
        receiver.Prism.Root = &receiver;
        ObjectLinks::Changed(&receiver);
    }
    auto &p = sender.Prism;
    p.Root = receiver.Prism.Root;
    ObjectLinks::Changed(&sender);
    p.Depth = receiver.Prism.Depth + 1;
    sender.PrismStage = 2;
    sender.PrismSupportTarget = &receiver;
    p.Next = receiver.Prism.First;
    if (p.Next) p.Next->Prism.Prev = &sender;
    receiver.Prism.First = &sender;
}

void Cancel(BuildingClass &tower)
{
    // Iterative post-order works even when chain length is unlimited.
    if (!tower.Prism.Root) return;
    auto *b = &tower;
    while (b) {
        if (b->Prism.First) {
            b = b->Prism.First;
            continue;
        }
        auto *parent = b->PrismSupportTarget;
        Unlink(*b);
        b->Prism = {};
        ObjectLinks::Changed(b);
        b->DelayBeforeFiring = b->PrismStage = b->SupportingPrisms = 0;
        if (b == &tower) break;
        b = parent;
    }
}

void Start(BuildingClass &tower)
{
    if (!Online(tower) || !tower.TarCom || !CanAttack(*tower.Class)) return;
    auto const &config = tower.Class->Prism;
    auto &p = tower.Prism;
    if (p.Root && !(tower.PrismSupportTarget && config.BreakSupport)) return;
    tower.PrismTargetCoords.X = tower.IsOverpowered && tower.Get_Secondary_Weapon() ? 1 : 0;
    tower.PrismStage = 1;
    p.Root = &tower;
    ObjectLinks::Changed(&tower);
    p.Depth = 0;
    std::vector<BuildingClass *> tree{&tower};
    if (tower.PrismSupportTarget) {
        // Break support in place: keep elapsed charge and already delivered energy.
        Unlink(tower);
        int budget = Limit(config.Size);
        for (std::size_t i = 0; i < tree.size(); ++i) {
            auto &parent = *tree[i];
            for (auto *child = parent.Prism.First; child;) {
                auto *next = child->Prism.Next;
                if (!budget || (config.Length >= 0 && parent.Prism.Depth >= config.Length) ||
                    !Allowed(*child, parent, tower)) Cancel(*child);
                else {
                    child->Prism.Root = &tower;
                    ObjectLinks::Changed(child);
                    child->Prism.Depth = parent.Prism.Depth + 1;
                    tree.push_back(child);
                    --budget;
                }
                child = next;
            }
        }
        return;
    }
    tower.SupportingPrisms = 0;
    Recruit(tower, tree);
    Schedule(tree);
}

void Tick(BuildingClass &tower)
{
    auto &p = tower.Prism;
    if (!p.Root) return;
    auto *receiver = tower.PrismSupportTarget;
    if (!Online(tower) || (!receiver && !tower.TarCom)) {
        Cancel(tower);
        return;
    }
    const unsigned age = unsigned(Frame) - p.Start;
    if (age < p.Wait) return;
    if (!p.Charging) Charge(tower);
    if (age < unsigned(tower.DelayBeforeFiring)) return;
    tower.DelayBeforeFiring = 0;
    auto const &config = tower.Class->Prism;
    const long long damage = p.Damage + config.Damage;
    if (receiver) {
        if (p.Root->TarCom && Online(*receiver) && (receiver == p.Root || Online(*p.Root)) &&
            Allowed(tower, *receiver, *p.Root)) {
            receiver->Prism.Modifier += p.Modifier + (config.HasModifier ? config.Modifier : Rule->PrismSupportModifier / 100.0);
            receiver->Prism.Damage += damage;
            receiver->SupportingPrisms = (std::max)(receiver->SupportingPrisms, tower.SupportingPrisms + 1);
            auto *weapon = SupportWeapon(tower);
            tower.Arm = weapon ? weapon->ROF : Rule->PrismSupportDelay;
            Visuals(tower, *receiver, weapon);
        }
    } else {
        const int slot = tower.PrismTargetCoords.X;
        const double factor = (1.0 + p.Modifier) * 256.0;
        if (tower.Can_Fire(tower.TarCom, slot, true) == FIRE_OK) {
            if (auto *bullet = tower.Fire_At(tower.TarCom, slot)) {
                bullet->Strength = int(std::clamp(damage + bullet->Strength, 1LL * INT_MIN, 1LL * INT_MAX));
                bullet->DamageMultiplier = int(std::clamp(factor, double(INT_MIN), double(INT_MAX)));
            }
        }
    }
    Cancel(tower);
}
}
