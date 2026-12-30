// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../map_limits.h"
#include <algorithm>
#include <cstdint>
class AbstractClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WeaponTypeClass;
class WarheadTypeClass;
class HouseClass;
struct YR_SidebarConfigV2;

namespace GameExtensions::Sea {
inline bool enabled=false;
inline bool unified=false;
struct ImpactRule {
    bool damage=false, rise=false;
    int frames=-1;
};
void Configure(const YR_SidebarConfigV2&);
void Warhead(const YR_SidebarConfigV2&,const WarheadTypeClass&);
bool Unified(const TechnoClass&);
bool CanAim(const TechnoClass& firer,const TechnoClass& target,const WeaponTypeClass* weapon);
bool CanTrack(const HouseClass* viewer,const TechnoClass& target,const WeaponTypeClass* weapon,const TechnoClass* firer);
bool PreferSecondary(const TechnoClass& target,int mode);
bool Allows(const WeaponTypeClass*,int mode,bool nativeSlot=true);
bool NeedsSurface(const WeaponTypeClass*);
bool AwaitSurface(const TechnoClass&,AbstractClass*,int,const WeaponTypeClass*);
bool PrepareShot(UnitClass&,AbstractClass*,int);
void Fired(UnitClass&,const WeaponTypeClass*);
ImpactRule Impact(const WarheadTypeClass*);
void Hold(UnitClass&,int frames);

constexpr bool PerWeaponNaval(bool submerged,int mode) {
    return submerged && (mode==0 || mode==5 || mode==7);
}
void Bind(const TechnoTypeClass&,const YR_SidebarConfigV2&,int depth);
void Weapon(const YR_SidebarConfigV2&,const char*,int);
bool Tracks(const WeaponTypeClass*);
void Reset();
void Rebuild();
void Update(const TechnoClass&);
void Remove(const TechnoClass&);
bool Submerged(const TechnoClass&);
bool Visible(const TechnoClass&,const HouseClass*);
void Sound(const UnitClass&,int direction);
using I = std::int32_t;
using L = std::int64_t;
struct Span { I lo, hi; };

constexpr bool Valid(I x, I y) {
    return x >= 0 && x < MapLimits::Pitch && y >= 0 && y < MapLimits::Pitch;
}

// Inputs are validated; radius is capped at 723 before arithmetic.
constexpr Span Row(I cx, I cy, I r, I y) {
    const I dy = y - cy;
    const I n = r * r - dy * dy;
    if (n < 0) return {1, 0};
    I lo = 0, hi = r;
    while (lo < hi) {
        const I m = lo + (hi - lo + 1) / 2;
        if (m * m <= n) lo = m;
        else hi = m - 1;
    }
    return {(std::max)(I{0}, cx - lo), (std::min)(I{(MapLimits::Pitch-1)}, cx + lo)};
}

template<class F>
void Emit(Span s, I y, F& update, L delta) {
    for (I x = s.lo; x <= s.hi; ++x) update(x, y, delta);
}

template<class F>
void Difference(Span a, Span b, I y, F& update, L delta) {
    if (a.lo > a.hi) return;
    if (b.lo > b.hi) { Emit(a, y, update, delta); return; }
    Emit({a.lo, (std::min)(a.hi, b.lo - 1)}, y, update, delta);
    Emit({(std::max)(a.lo, b.hi + 1), a.hi}, y, update, delta);
}

// Callback receives (int32_t x, int32_t y, int64_t delta).
// Caller owns counter overflow checks; exceptions propagate without rollback.
template<class F>
bool Coverage(I cx, I cy, I r, F&& update, I delta) {
    if (!Valid(cx, cy) || r < 0) return false;
    if (delta == 0) return true;
    r = (std::min)(r, I{723});
    for (I y = (std::max)(I{0}, cy - r); y <= (std::min)(I{(MapLimits::Pitch-1)}, cy + r); ++y)
        Emit(Row(cx, cy, r, y), y, update, L{delta});
    return true;
}

// Only old-minus-new and new-minus-old cells receive callbacks.
// Work is O(clipped row count * log(724) + changed cells), not circle area.
template<class F>
bool Move(I ox, I oy, I nx, I ny, I r, F&& update, I delta) {
    if (!Valid(ox, oy) || !Valid(nx, ny) || r < 0) return false;
    if (delta == 0 || (ox == nx && oy == ny) || r >= 723) return true;
    const I first = (std::max)(I{0}, (std::min)(oy, ny) - r);
    const I last = (std::min)(I{(MapLimits::Pitch-1)}, (std::max)(oy, ny) + r);
    for (I y = first; y <= last; ++y) {
        const Span a = Row(ox, oy, r, y), b = Row(nx, ny, r, y);
        Difference(a, b, y, update, -L{delta});
        Difference(b, a, y, update, L{delta});
    }
    return true;
}

template<class Surface, class Travel>
constexpr bool FindSurface(std::int32_t x, std::int32_t y,
                    std::int32_t& tx, std::int32_t& ty,
                    Surface&& canSurface, Travel&& canTravel) {
    if (x < 0 || x > (MapLimits::Pitch-1) || y < 0 || y > (MapLimits::Pitch-1)) return false;
    // Grid-step distance; cardinal directions precede diagonals, positive first.
    constexpr std::int32_t dx[8]{1, 0, -1, 0, 1, -1, -1, 1};
    constexpr std::int32_t dy[8]{0, 1, 0, -1, 1, 1, -1, -1};
    bool blocked[8]{};
    // Each call needs at most 48 local probes; no map-wide scan or cache.
    for (std::int32_t r = 1; r <= 6; ++r) {
        for (std::int32_t d = 0; d < 8; ++d) {
            if (blocked[d]) continue;
            const std::int32_t nx = x + dx[d] * r, ny = y + dy[d] * r;
            if (nx < 0 || nx > (MapLimits::Pitch-1) || ny < 0 || ny > (MapLimits::Pitch-1) ||
                !canTravel(nx, ny)) {
                blocked[d] = true;
                continue;
            }
            if (canSurface(nx, ny)) {
                tx = nx; ty = ny;
                return true;
            }
        }
    }
    return false;
}
}
