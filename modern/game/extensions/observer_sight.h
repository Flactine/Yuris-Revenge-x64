// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
struct IStream;
class HouseClass;
class CellClass;
namespace GameExtensions::ObserverCards {
// A tile is unknown, explored or covered by N sources. Removing the last
// source retains exploration without modifying the map's simulation flags.
struct Sight {
    uint16_t coverage{};
    bool Change(bool remove) {
        if (remove) {
            if (coverage<=1) return false;
            return --coverage==1;
        }
        if (coverage<=1) { coverage=2; return true; }
        if (coverage<UINT16_MAX) ++coverage;
        return false;
    }
    int Shade(bool fog) const { return !coverage ? 2 : int(fog && coverage==1); }
};
struct SharedSight {
    uint32_t explored{},live{};
    void Change(uint32_t owner,bool remove) {
        if (remove) live&=~owner;
        else { live|=owner; explored|=owner; }
    }
    int Shade(uint32_t mask,bool grey) const {
        return !(explored&mask) ? 2 : int(grey && !(live&mask));
    }
};
inline int viewed=-1;
inline bool trackSight=false;
inline uint32_t participants{};
inline SharedSight* sharedTiles{};
long Save(IStream*,int owner) noexcept;
long Load(IStream*,int owner) noexcept;
Sight* Capture(const HouseClass*);
void Changed(int offset,uint32_t mask,bool removed);
constexpr uint32_t Front(uint32_t here,uint32_t surrounded) { return here&~surrounded; }
static_assert(Front(7,3)==4 && Front(1,1)==0);
int Shade(int x,int y);
}
