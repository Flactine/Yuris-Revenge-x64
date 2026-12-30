// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include "techtype.h"
#include <climits>
#include <cstdint>

namespace YR::ECS {
// Borrowed simulation components. Bind for one operation only. The same
// fields are observed by saves, CRCs, HUD, SDK and virtual fire methods.
// No second clock, tracker lookup or cross-frame pointer.
using WeaponClock = CDTimerClass<FrameTimerClass>;

struct WeaponTimers {
    WeaponClock& rearm;
    WeaponClock& reload;

    explicit WeaponTimers(TechnoClass& actor) noexcept
        : rearm(actor.Arm), reload(actor.ReloadTimer) {}

    bool Running() const noexcept {
        return (rearm.Is_Active() && rearm.Value()>0) ||
               (reload.Is_Active() && reload.Value()>0);
    }

    void Pause(bool holdRearm,bool holdReload) const noexcept {
        if (holdRearm) rearm.Freeze();
        if (holdReload) reload.Freeze();
    }
};

struct ReloadDelay {
    int ticks;
    bool empty;
};

struct Magazine {
    int& rounds;
    WeaponClock& timer;

    explicit Magazine(TechnoClass& actor) noexcept
        : rounds(actor.Ammo),timer(actor.ReloadTimer) {}

    bool Spend(int cost) const noexcept {
        if (cost<=0 || rounds<cost) return false;
        rounds-=cost;
        return true;
    }

    static bool Automatic(const TechnoTypeClass& type) noexcept {
        return type.MaxAmmo>0 && !type.IsManualReload;
    }

    bool Due(const TechnoTypeClass& type) const noexcept {
        return rounds>=0 && rounds<type.MaxAmmo && timer.Value()==0;
    }

    // The native caller owns authorization (manual, seated or automatic).
    // Loading an aircraft through this entry adds exactly one round.
    bool AdvanceDue(const TechnoTypeClass& type,bool aircraft) const noexcept {
        const int amount=aircraft ? 1 :
            (!rounds && type.HasEmptyReloadAmount ? type.EmptyReloadAmount : type.ReloadAmount);
        if (!amount || (!rounds && amount<0)) return false;
        const auto next=std::int64_t(rounds)+amount;
        rounds=next<=0 ? 0 : next>=type.MaxAmmo ? type.MaxAmmo : int(next);
        return true;
    }

    // Compute after sharing. Treat the legacy 32-bit delay as a bit pattern
    // so a large ReloadIncrement does not introduce signed overflow.
    ReloadDelay Delay(const TechnoTypeClass& type) const noexcept {
        if (!rounds && type.EmptyReload!=-1) return {type.EmptyReload,true};
        const auto steps=type.PipWrap ? std::uint32_t(std::int64_t(rounds)/type.PipWrap) : 1u;
        return {int(std::uint32_t(type.Reload)+std::uint32_t(type.ReloadIncrement)*steps*steps),false};
    }

    // No locomotor query for an idle clock. Preserve the native restart
    // semantics even for a stopped timer with positive remaining time.
    template<class Moving>
    bool WaitForReload(Moving moving) const {
        const int pending=timer.Value();
        if (pending<=0) return false;
        if (moving()) timer=pending==INT_MAX ? pending : pending+1;
        return true;
    }

    // One successful zero-delay seat reload may precede a second request
    // or an unload in this same tick. Full, disabled and failed loads sleep.
    bool FinishSeat(int before,int capacity) const noexcept {
        if (before==rounds) return false;
        if (rounds<capacity && !timer.Value()) timer=1;
        return true;
    }

    int ShareLimit(const Magazine& rider,int capacity) const noexcept {
        const auto room=std::int64_t(capacity)-rider.rounds;
        return rounds<=0 || room<=0 ? 0 : room<rounds ? int(room) : rounds;
    }

    void Share(const Magazine& rider,int amount) const noexcept {
        rounds-=amount;
        rider.rounds+=amount;
    }
};

// Borrow only until the next native mutation. Eligibility can be cached by
// CargoClass, but current rounds and the deadline can change independently.
const TechnoTypeClass* SeatReloadType(const TechnoClass& actor);

// UnitClass, autonomous reload and the transport's closed seats share
// this commit. Never carry the type into the next schedule after Mark.
inline bool ReloadMagazine(TechnoClass& actor,const TechnoTypeClass& type) {
    const Magazine magazine(actor);
    if (!magazine.Due(type) || !magazine.AdvanceDue(type,actor.Fetch_RTTI()==RTTI_AIRCRAFT))
        return false;
    actor.Mark(MARK_CHANGE);
    actor.StartReloading();
    return true;
}

// Local reduction over the existing radio-port visit. Each aircraft owns
// its deadline. The building owns only the next time to check its ports.
struct DockService {
    int next{};
    void WakeIn(int ticks) noexcept {
        if (ticks<1) ticks=1;
        if (!next || ticks<next) next=ticks;
    }
    bool Waiting(const Magazine& aircraft) noexcept {
        const int remaining=aircraft.timer.Value();
        if (remaining<=0) return false;
        WakeIn(remaining);
        return true;
    }
};
} // namespace YR::ECS
