// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rtti.hh"
#include <array>
#include <climits>
#include <cstdint>
#include <vector>

namespace GameExtensions::HiddenDelivery {
// Derived from delivered type counts; never owns a producer or an exit cell.
struct Production {
    std::array<int64_t,8> factories{};
    std::array<int64_t,8> excluded{};
    int64_t allPlans{},aiSupply{},aiLoad{},independentSatellites{};
    int64_t purifiers{},poweredPurifiers{},radars{},satellites{},infantryHeal{},unitHeal{};
    struct Discounts {
        double infantry=1,units=1,aircraft=1,buildings=1,defenses=1;
    };
    Discounts standard, powered;
    struct Pair { Discounts standard, powered; };
    std::vector<Pair> specific;
    bool hasPoweredPlant=false, includesPhysical=false;
    int Healing(bool infantry,int deployed) const noexcept {
        const int64_t count=(infantry?infantryHeal:unitHeal)+deployed;
        return count<=0 ? 0 : count>INT_MAX ? INT_MAX : int(count);
    }
    static int Slot(RTTIType type,bool naval) noexcept {
        switch (type) {
        case RTTI_UNIT: case RTTI_UNITTYPE: return naval ? 1 : 0;
        case RTTI_INFANTRY: case RTTI_INFANTRYTYPE: return naval ? 3 : 2;
        case RTTI_AIRCRAFT: case RTTI_AIRCRAFTTYPE: return naval ? 5 : 4;
        case RTTI_BUILDING: case RTTI_BUILDINGTYPE: return naval ? 7 : 6;
        default: return -1;
        }
    }
    void Change(RTTIType type,bool naval,bool plans,int amount,bool purifier=false) noexcept {
        if (const int slot=Slot(type,naval); slot>=0) factories[slot]+=amount;
        if (plans) allPlans+=amount;
        if (purifier) purifiers+=amount;
    }
    int Purifiers(int deployed,bool online=true) const noexcept {
        const auto count=int64_t(deployed)+purifiers-(online?0:poweredPurifiers);
        return count>INT_MAX ? INT_MAX : int(count);
    }
    int Count(RTTIType type,bool naval) const noexcept {
        const int slot=Slot(type,naval);
        if (slot<0) return 0;
        // Native active counts distinguish naval only for vehicle factories.
        const auto n=slot<2 ? factories[slot] : factories[slot&~1]+factories[slot|1];
        return n>INT_MAX ? INT_MAX : int(n);
    }
    bool Plans(RTTIType type,bool naval) const noexcept {
        const int slot=Slot(type,naval);
        return allPlans>0 || (slot>=0 && factories[slot]>0);
    }
};
}
