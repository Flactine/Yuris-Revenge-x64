// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_firestorm.h"
#include "ares_sw.h"
#include "extensions/counter_runtime.h"
#include "building_index.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "_map.h"
#include "mouse.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "ccrand.h"
#include "cell.h"
#include "foot.h"
#include "house.h"
#include "super.h"
#include "suprtype.h"
#include "warhead.h"
#include "inline.h"
#include <climits>
#include <unordered_set>

namespace AresFirestorm {
unsigned ActiveCount = 0;
namespace {
auto& Active()
{
    static std::unordered_set<HouseClass const*> owners;
    return owners;
}

bool Straight(BuildingClass const& wall)
{
    const int links = wall.FirestormWallFrame & 15;
    return links == 5 || links == 10;
}

void Update(BuildingClass& wall)
{
    const bool active = wall.House->FirestormDefenseActivated;
    wall.FirestormWallFrame = wall.Get_Firestorm_Wall_Frame() + (active ? 32 : 0);
    wall.IsToDisplay = true;
    if (!active || Straight(wall)) {
        wall.End_Anim(BANIM_SPECIAL_ONE);
        wall.End_Anim(BANIM_SPECIAL_TWO);
    } else if (Rule->FirestormActiveAnim && !wall.Anims[BANIM_SPECIAL_ONE]) {
        auto*& anim = wall.Anims[BANIM_SPECIAL_ONE];
        anim = new AnimClass(Rule->FirestormActiveAnim, wall.Get_Coord() - Coord(128, 128), 1, 0, ShapeFlags_Type(0x600), -10);
        if (anim) {
            anim->IsBuildingAnim = true;
            anim->ParentBuilding = &wall;
            anim->IsFogged = wall.IsFogged;
        }
    }
}

void Set(HouseClass& owner, bool on)
{
    if (owner.FirestormDefenseActivated == on) return;
    owner.FirestormDefenseActivated = on;
    if (on) Restore(&owner);
    else Forget(&owner);
    DynamicVectorClass<Cell> changed;
    // Damage can trigger captures, removals and new walls. Never retain an iterator
    // across callbacks or process a wall added by the same transition twice.
    const auto end = BuildingIndex::LastToken();
    std::uint64_t cursor = 0;
    while (owner.FirestormDefenseActivated == on) {
        auto candidate = BuildingIndex::NextWall(&owner, cursor);
        if (!candidate || candidate.Token > end) break;
        cursor = candidate.Token;
        auto& wall = *candidate.Building;
        if (!wall.IsActive || wall.IsInLimbo || wall.House != &owner) continue;
        const Cell cell = wall.Get_Cell();
        Update(wall);
        changed.Add(cell);
        if (on) Burn(cell, wall);
    }
    if (Map.CellSubzones && changed.Count()) Map.Recalc_Cells_In_List(changed);
}

SuperClass* Source(HouseClass& owner)
{
    const int id = owner.ActiveFirestormIndex;
    return id >= 0 && id < owner.SuperWeapon.Count() ? owner.SuperWeapon[id] : nullptr;
}

bool Provider(HouseClass const& owner, int index)
{
    if (index < 0 || index >= owner.SuperWeapon.Count()) return false;
    auto* sw = owner.SuperWeapon[index];
    return sw && sw->Class && sw->Class->Type == SUPER_FIRESTORM &&
        (owner.ActiveFirestormIndex < 0 || owner.ActiveFirestormIndex == index);
}

void Effect(Coord const& hit, bool air)
{
    if (auto* type = air ? Rule->FirestormAirAnim : Rule->FirestormGroundAnim)
        new AnimClass(type, hit, 0, 1, ShapeFlags_Type(0x600), -10);
}

bool Destroy(FootClass& foot, BuildingClass& wall)
{
    if (!foot.IsActive || foot.IsInLimbo || foot.Strength <= 0) return false;
    const bool laser = wall.Class->IsLaserFence;
    if (laser ? foot.In_Air() : foot.Techno_Type_Class()->IsIgnoresFirestorm) return false;
    auto* warhead = !laser && Rule->FirestormWarhead ? Rule->FirestormWarhead : Rule->C4Warhead;
    if (!warhead) return false;
    const Coord hit = foot.Get_Coord();
    const bool air = !laser && foot.Get_Height_AGL() >= 100;
    int damage = foot.Strength;
    const auto result = foot.Take_Damage(damage, 0, warhead, laser ? &wall : nullptr, true, true, wall.House);
    if (!laser && result == RESULT_DESTROYED) Effect(hit, air);
    return result == RESULT_DESTROYED;
}
}

void Restore(HouseClass const* owner)
{
    if (Active().insert(owner).second) ++ActiveCount;
}
void Forget(HouseClass const* owner)
{
    if (Active().erase(owner)) --ActiveCount;
}
void Clear()
{
    Active().clear();
    ActiveCount = 0;
}

int Duration(SuperClass const& sw)
{
    const int charge = sw.CustomChargeTime < 0 ? sw.Class->RechargeTime : sw.CustomChargeTime;
    const double ratio = sw.Class->SWChargeToDrainRatio > 0 ? sw.Class->SWChargeToDrainRatio :
        (Rule->ChargeToDrainRatio > 0 ? Rule->ChargeToDrainRatio : 3.0);
    const double time = charge * ratio;
    return time >= INT_MAX ? INT_MAX : time >= 1 ? int(time) : 1;
}

void Click(SuperClass& sw)
{
    if (!sw.IsPresent || sw.IsSuspended || (sw.ChargeDrainState != SuperClass::READY &&
        (sw.ChargeDrainState != SuperClass::FIRESTORM_ON || sw.Class->SWUnstoppable))) return;
    if (sw.ChargeDrainState == SuperClass::FIRESTORM_ON) {
        Stop(sw);
        return;
    }
    if (sw.House->FirestormDefenseActivated) return;
    sw.ChargeDrainState = SuperClass::FIRESTORM_ON;
    sw.Control = Duration(sw);
    sw.OldStage = -1;
    sw.House->ActiveFirestormIndex = sw.Class->Fetch_Heap_ID();
    Set(*sw.House, true);
}

void Stop(SuperClass& sw)
{
    if (sw.ChargeDrainState != SuperClass::FIRESTORM_ON) return;
    const int recharge = sw.GetRechargeTime();
    const int duration = Duration(sw);
    const int remaining = sw.Control.Value();
    const int spent = remaining < duration ? duration - remaining : 0;
    sw.Control = int((std::int64_t(spent) * recharge + duration - 1) / duration);
    sw.IsReady = false;
    sw.ChargeDrainState = SuperClass::CHARGING;
    sw.OldStage = -1;
    sw.House->ActiveFirestormIndex = -1;
    Set(*sw.House, false);
    AresSW::Announce(sw, sw.ChronoMapCoords, false);
    if (sw.IsOneTime) {
        sw.IsOneTime = false;
        sw.Lose();
    }
    GameExtensions::Counters::RestoreQueuedUse(sw);
}

void Drain(HouseClass& owner, int damage)
{
    if (damage <= 0 || !(Rule->DamageToFirestormDamageCoefficient > 0)) return;
    if (auto* sw = Source(owner)) {
        const int left = sw->Control.Value();
        const double frames = damage * Rule->DamageToFirestormDamageCoefficient;
        sw->Control = frames >= left ? 0 : left - int(frames);
        if (!sw->Control.Value()) Stop(*sw);
    }
}

void Offline(BuildingClass const& provider)
{
    auto& owner = *provider.House;
    if (!owner.FirestormDefenseActivated) return;
    auto provides = [&](BuildingTypeClass const* type) {
        return type && (Provider(owner, type->SuperWeapon) || Provider(owner, type->SuperWeapon2));
    };
    if (provides(provider.Class)) owner.Lost_Firestorm_Generator();
    else for (auto* type : provider.Upgrades) {
        if (provides(type)) {
            owner.Lost_Firestorm_Generator();
            break;
        }
    }
}

void Links(Cell cell, BuildingClass* wall)
{
    if (wall) {
        BuildingIndex::Synchronize(wall);
        const bool wasActive = (wall->FirestormWallFrame & 32) != 0;
        Update(*wall);
        if (wasActive != wall->House->FirestormDefenseActivated && Map.CellSubzones) {
            DynamicVectorClass<Cell> changed;
            changed.Add(cell);
            Map.Recalc_Cells_In_List(changed);
        }
    }
    for (int dir = FACING_N; dir < FACING_COUNT; dir += FACING_90) {
        auto* other = Map[cell].Adjacent_Cell(FacingType(dir)).Cell_Building();
        if (other && other->Class->IsFirestormWall && other->IsActive && !other->IsInLimbo) Update(*other);
    }
    if (wall && wall->House->FirestormDefenseActivated) Burn(cell, *wall);
}

void Idle(BuildingClass& wall)
{
    if (!(Frame & 7) || !Rule->FirestormIdleAnim || wall.Anims[BANIM_SPECIAL_TWO] ||
        Straight(wall) || Random_Pick(0, 15)) return;
    auto*& anim = wall.Anims[BANIM_SPECIAL_TWO];
    anim = new AnimClass(Rule->FirestormIdleAnim, wall.Get_Coord() - Coord(740, 740), 0, 1, ShapeFlags_Type(0x604), -10);
    if (anim) {
        anim->IsBuildingAnim = true;
        anim->ParentBuilding = &wall;
        anim->IsFogged = wall.IsFogged;
    }
}

void Burn(Cell cell, BuildingClass& wall)
{
    for (auto* object = Map[cell].Cell_Occupier(); object;) {
        auto* next = object->Next;
        const auto kind = object->Fetch_RTTI();
        if (kind == RTTI_UNIT || kind == RTTI_INFANTRY || kind == RTTI_AIRCRAFT) {
            Destroy(*static_cast<FootClass*>(object), wall);
        }
        object = next;
    }
}

bool Contact(FootClass& foot)
{
    auto* wall = Map[foot.Get_Cell()].Cell_Building();
    return wall && wall->Class->IsFirestormWall && wall->House->FirestormDefenseActivated && Destroy(foot, *wall);
}

bool Enter(FootClass& foot, BuildingClass& wall)
{
    if (wall.Class->IsLaserFence) return wall.LaserFenceFrame < 8 && Destroy(foot, wall);
    return wall.Class->IsFirestormWall && wall.House->FirestormDefenseActivated && Destroy(foot, wall);
}

Coord Intercept(Coord const& from, Coord const& to, HouseClass const* shooter)
{
    if (!ActiveCount) return COORD_NONE;
    Cell cell(from);
    const Cell end(to);
    const int sx = from.X < to.X ? 1 : -1, sy = from.Y < to.Y ? 1 : -1;
    const auto dx = (std::int64_t(to.X) - from.X) * sx, dy = (std::int64_t(to.Y) - from.Y) * sy;
    std::int64_t x = ((cell.X + (sx > 0)) * CELL_LEPTON_W - from.X) * sx;
    std::int64_t y = ((cell.Y + (sy > 0)) * CELL_LEPTON_H - from.Y) * sy;
    // Compare boundary parameters by cross multiplication. Include both endpoint
    // cells, and advance both axes on exact corners to avoid grazing neighbours.
    for (;;) {
        if (unsigned(cell.X) < MAP_CELL_W && unsigned(cell.Y) < MAP_CELL_H) {
            auto* wall = Map[cell].Cell_Building();
            if (wall && wall->Class->IsFirestormWall && wall->House->FirestormDefenseActivated &&
                (!shooter || (wall->House != shooter && !wall->House->Is_Ally(shooter)))) {
                return Coord(cell, from.Z);
            }
        }
        if (cell == end) return COORD_NONE;
        const bool stepX = cell.X != end.X && (cell.Y == end.Y || x * dy <= y * dx);
        const bool stepY = cell.Y != end.Y && (cell.X == end.X || y * dx <= x * dy);
        if (stepX) { cell.X += sx; x += CELL_LEPTON_W; }
        if (stepY) { cell.Y += sy; y += CELL_LEPTON_H; }
    }
}

void Impact(Coord const& hit)
{
    Effect(hit, hit.Z - Map.Get_Height_GL(hit) >= 100);
}
}

void HouseClass::Activate_Firestorm()
{
    if (FirestormDefenseActivated) return;
    ActiveFirestormIndex = -1; // Map actions hold the field without draining a super weapon.
    AresFirestorm::Set(*this, true);
}

void HouseClass::Deactivate_Firestorm()
{
    if (auto* sw = AresFirestorm::Source(*this)) AresFirestorm::Stop(*sw);
    ActiveFirestormIndex = -1;
    AresFirestorm::Set(*this, false);
}

void HouseClass::Lost_Firestorm_Generator()
{
    Deactivate_Firestorm();
}
