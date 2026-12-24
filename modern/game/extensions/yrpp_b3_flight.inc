// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::B3 {
// Damage and child-shot callbacks may retire this registration, or even
// recycle its storage. A stale pointer must not be read after that point.
template<class Identity,class Shot>
inline void EndFlight(Shot& shot,bool forced)
{
    const Identity identity(&shot);
    shot.Bullet_Explodes(forced);
    if (identity.Matches(&shot) && shot.IsActive) shot.Delete_Me();
}
// Palette slots and the animation converter occupy distinct domains.
// Borrow only for this draw, including after a theater or palette reload.
template<class Drawer,class Lookup>
inline Drawer* ProjectileDrawer(int original,int selected,int mode,Drawer* animation,Lookup lookup)
{
    if (mode==1 && animation) return animation;
    auto* result=lookup(selected);
    return result || selected==original ? result : lookup(original);
}
}
