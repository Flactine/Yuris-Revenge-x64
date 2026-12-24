// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../map_limits.h"
#include <cstdint>
namespace GameExtensions::Transport {
constexpr bool PayloadFlag(int own,int carrier) noexcept {
    return (own<0 ? carrier : own)>0;
}
constexpr bool PayloadDamageBlocked(int damage,int own,int carrier) noexcept {
    return damage>0 && PayloadFlag(own,carrier);
}
constexpr bool CabinRules(bool open,bool external) noexcept { return open && !external; }
constexpr bool ExternalPayload(int payload,int lifted,bool unit,bool host,bool active) noexcept {
    return active && unit && host && payload>=0 && lifted==payload;
}
constexpr bool ClaimPayloadDeath(int payload,int& lifted) noexcept {
    if (payload<0 || lifted!=payload) return false;
    lifted=-1;
    return true;
}
constexpr bool ValidLiftReferences(int owner,int request,int lifted) noexcept {
    return request>=-1 && lifted>=-1 && !(request>=0 && lifted>=0) &&
        request!=owner && lifted!=owner;
}
static_assert(PayloadFlag(0,1)==false && PayloadFlag(1,0) && PayloadFlag(-1,1) &&
    !PayloadFlag(-1,-1) && !CabinRules(true,true) && CabinRules(true,false));
constexpr int InitialRider=128;
constexpr bool CanSucceed(int slot,bool limbo,bool carried) {
    return slot>=0 && !(slot&InitialRider) && !limbo && !carried;
}
constexpr int CellTarget(int x,int y,int width) { return -1-x-width*y; }
constexpr bool MayCommand(int owner,int issuer,bool allied,int occupant) {
    return owner>=0 && issuer>=0 && (owner==issuer || allied) && issuer==occupant;
}
namespace flh_release_detail {

constexpr bool IsSpace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' ||
           c == '\r' || c == '\f' || c == '\v';
}

constexpr void SkipSpace(const char*& s) noexcept {
    while (IsSpace(*s)) {
        ++s;
    }
}

constexpr bool ReadInteger(const char*& s, std::int32_t& result) noexcept {
    SkipSpace(s);

    bool negative = false;
    if (*s == '+' || *s == '-') {
        negative = (*s == '-');
        ++s;
    }

    if (*s < '0' || *s > '9') {
        return false;
    }

    std::int32_t magnitude = 0;
    while (*s >= '0' && *s <= '9') {
        const std::int32_t digit = *s - '0';
        if (magnitude > (32767 - digit) / 10) {
            return false;
        }
        magnitude = magnitude * 10 + digit;
        ++s;
    }

    SkipSpace(s);
    result = negative ? -magnitude : magnitude;
    return true;
}

} // namespace flh_release_detail

// Input must be null or a readable null-terminated string.
// ASCII whitespace is allowed around integers and commas, not inside integers.
inline constexpr bool ParseFLH(const char* s, int& f, int& l, int& h) noexcept {
    if (s == nullptr) {
        return false;
    }

    std::int32_t values[3]{};
    for (std::int32_t i = 0; i < 3; ++i) {
        if (!flh_release_detail::ReadInteger(s, values[i])) {
            return false;
        }
        if (i < 2) {
            if (*s != ',') {
                return false;
            }
            ++s;
        }
    }

    if (*s != '\0') {
        return false;
    }

    // Aliased outputs can represent only equal component values.
    if ((&f == &l && values[0] != values[1]) ||
        (&f == &h && values[0] != values[2]) ||
        (&l == &h && values[1] != values[2])) {
        return false;
    }

    f = static_cast<int>(values[0]);
    l = static_cast<int>(values[1]);
    h = static_cast<int>(values[2]);
    return true;
}

// Legal must be a pure, non-allocating predicate; only in-map cells are queried.
// Invalid origins fail; all failures leave outputs unchanged.
template <typename Legal>
constexpr bool PickRelease(int originX, int originY, Legal legal, int& x, int& y) {
    if (originX < 0 || originX > (MapLimits::Pitch-1) || originY < 0 || originY > (MapLimits::Pitch-1)) {
        return false;
    }

    const std::int32_t ox = static_cast<std::int32_t>(originX);
    const std::int32_t oy = static_cast<std::int32_t>(originY);

    // At most 49 cells are queried per release request, with no map-wide scan.
    // Rings prioritize distance; ties use increasing y, then increasing x.
    for (std::int32_t radius = 0; radius <= 3; ++radius) {
        bool found = false;
        std::int32_t bestDistance = 19;
        std::int32_t bestX = 0;
        std::int32_t bestY = 0;

        for (std::int32_t dy = -radius; dy <= radius; ++dy) {
            const std::int32_t cy = oy + dy;
            if (cy < 0 || cy > (MapLimits::Pitch-1)) {
                continue;
            }

            const bool horizontalEdge = dy == -radius || dy == radius;
            const std::int32_t step = horizontalEdge ? 1 : 2 * radius;

            for (std::int32_t dx = -radius; dx <= radius; dx += step) {
                const std::int32_t cx = ox + dx;
                if (cx < 0 || cx > (MapLimits::Pitch-1)) {
                    continue;
                }

                const std::int32_t distance = dx * dx + dy * dy;
                if (legal(static_cast<int>(cx), static_cast<int>(cy)) &&
                    (!found || distance < bestDistance)) {
                    found = true;
                    bestDistance = distance;
                    bestX = cx;
                    bestY = cy;
                }
            }
        }

        if (found) {
            if (&x == &y && bestX != bestY) {
                return false;
            }
            x = static_cast<int>(bestX);
            y = static_cast<int>(bestY);
            return true;
        }
    }

    return false;
}
// A lifted vehicle released by the carrier's death gets a larger search.
// Leave ordinary unloads and the established inner-ring ranking untouched.
template <typename Legal>
constexpr bool PickCarrierDeathRelease(int ox,int oy,Legal legal,int& x,int& y) {
    if (unsigned(ox)>511 || unsigned(oy)>511) return false;
    int innerX=0,innerY=0;
    if (PickRelease(ox,oy,legal,innerX,innerY)) {
        if (&x==&y && innerX!=innerY) return false;
        x=innerX;
        y=innerY;
        return true;
    }
    // Only when all 49 inner cells fail. Enumerate each of the at most
    // 240 additional cells once, in ring, increasing x, increasing y order.
    for (int radius=4;radius<=8;++radius) {
        for (int dx=-radius;dx<=radius;++dx) {
            const int cx=ox+dx;
            if (unsigned(cx)>511) continue;
            const int step=(dx==-radius || dx==radius) ? 1 : 2*radius;
            for (int dy=-radius;dy<=radius;dy+=step) {
                const int cy=oy+dy;
                if (unsigned(cy)>511 || !legal(cx,cy)) continue;
                if (&x==&y && cx!=cy) return false;
                x=cx;
                y=cy;
                return true;
            }
        }
    }
    return false;
}
static_assert([] {
    int x=-1,y=-1,probes=0;
    auto none=[&](int,int){++probes;return false;};
    if (PickRelease(20,20,none,x,y) || probes!=49 || x!=-1 || y!=-1) return false;
    probes=0;
    if (PickCarrierDeathRelease(20,20,none,x,y) || probes!=289 || x!=-1 || y!=-1) return false;
    probes=0;
    if (PickCarrierDeathRelease(0,0,none,x,y) || probes!=81 ||
        PickCarrierDeathRelease(512,0,none,x,y) || probes!=81) return false;
    if (!PickCarrierDeathRelease(20,20,[](int a,int b){return a==24 && b==20;},x,y) || x!=24 || y!=20) return false;
    if (!PickCarrierDeathRelease(20,20,[](int a,int b){return (a==16 && b==22) || (a==17 && b==17);},x,y) ||
        x!=17 || y!=17) return false;
    return PickCarrierDeathRelease(20,20,[](int a,int b){return (a==12 && b==28) || (a==13 && b==12);},x,y) &&
        x==12 && y==28;
}());
static_assert([] {
    int f=3,l=0,h=7;
    if (ParseFLH("1,2,32768",f,l,h) || f!=3 || l!=0 || h!=7) return false;
    if (!ParseFLH(" -12, +4,20 ",f,l,h) || f!=-12 || l!=4 || h!=20) return false;
    int x=-1,y=-1;
    return PickRelease(0,0,[](int a,int b){return a==1 && b==0;},x,y) && x==1 && y==0;
}());
}
