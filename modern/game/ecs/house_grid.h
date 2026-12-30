// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>

namespace YR::ECS {
// One dirty-house calculation. The simulation owns callbacks, timer changes
// and credit transfers. No building references or partial sums outlive it.
class HouseGrid final {
    long long physicalLoad{};
    long long cheapestRestart=static_cast<long long>(INT_MAX)+1;
    bool canShed{};
    bool automatic;
public:
    long long output{};
    long long extraLoad{};
    bool drained{};

    explicit HouseGrid(bool canManage) noexcept : automatic(canManage) {}

    static constexpr int Signed(long long value) noexcept {
        return value > INT_MAX ? INT_MAX : value < INT_MIN ? INT_MIN : int(value);
    }

    // Power and ExtraPower each represent one signed INI field. A map
    // overlay can switch the sign as well as explicitly reset it to zero.
    static constexpr int Setting(int generation,int demand) noexcept {
        return generation>0 ? generation : Signed(-static_cast<long long>(demand));
    }
    static constexpr void ReadSetting(int value, int& generation, int& demand) noexcept {
        generation=value>0 ? value : 0;
        demand=value<0 ? Signed(-static_cast<long long>(value)) : 0;
    }

    bool CanManage() const noexcept { return automatic; }

    // Preserve the visible running prefix for a subsequent enhancer query.
    // The actual sum stays wide, including when a later contribution cancels it.
    int AddSite(int generated,int used) noexcept {
        output+=generated;
        physicalLoad+=used;
        return Signed(physicalLoad);
    }

    void Switchable(int generated,int used,int restart) noexcept {
        if (used>generated) canShed=true;
        if (restart>0 && restart<cheapestRestart) cheapestRestart=restart;
    }

    // Local or external energy theft also blocks automatic switching.
    void Divert(long long cut,int extra,bool wholeGrid=false) noexcept {
        automatic=false;
        output-=cut;
        extraLoad+=extra;
        drained|=wholeGrid;
    }

    int Demand(int auxiliary) const noexcept {
        return Signed(physicalLoad+extraLoad-(auxiliary<0 ? static_cast<long long>(auxiliary) : 0));
    }

    int Supply() const noexcept { return output>0 ? Signed(output) : 0; }

    // Repeated dirtiness must not postpone a previously scheduled decision.
    int Countdown(int power,int demand,int previous,int delay) const noexcept {
        if (!automatic || (power<demand ? !canShed :
                static_cast<long long>(power)-demand<cheapestRestart)) return -1;
        return previous<0 ? delay : previous;
    }
};
}
