// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
class WeaponTypeClass;
class LaserDrawClass;
class BulletClass;
namespace GameExtensions::Beams {
namespace Aurora { struct State; }

// Direct Fire_At already supplied the muzzle and original target. Only
// suppress its own projectile, not children launched during its placement.
struct DirectShot {
    inline static thread_local const BulletClass* current{};
    const BulletClass* previous;
    explicit DirectShot(const BulletClass* shot) : previous(current) { current=shot; }
    ~DirectShot() { current=previous; }
    DirectShot(const DirectShot&)=delete;
    DirectShot& operator=(const DirectShot&)=delete;
};
void Reset() noexcept;
void MoveProjectile(const BulletClass&,const Coord& start) noexcept;
void StopProjectile(int id) noexcept;
void SplitLaser(const BulletClass&,const Coord& end,bool fragment=false);
void Retire(LaserDrawClass*) noexcept;
void Update(LaserDrawClass*) noexcept;
Aurora::State* Arc(const LaserDrawClass*) noexcept;
void SecondaryArc(const BulletClass&,const Coord& target) noexcept;
}
