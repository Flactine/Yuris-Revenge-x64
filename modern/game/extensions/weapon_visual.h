// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
class WeaponTypeClass;
class LaserDrawClass;
class BulletClass;
struct YR_WeaponBehaviorV1;
namespace GameExtensions::Beams {
void Reset() noexcept;
void MoveProjectile(const BulletClass&,const Coord& start) noexcept;
void StopProjectile(int id) noexcept;
void SplitLaser(const BulletClass&,const Coord& end,bool fragment=false);
void Retire(LaserDrawClass*) noexcept;
void Update(LaserDrawClass*) noexcept;
const YR_WeaponBehaviorV1* Arc(const LaserDrawClass*) noexcept;
void ArcShot(WeaponTypeClass*,const Coord&,const Coord&);
}
