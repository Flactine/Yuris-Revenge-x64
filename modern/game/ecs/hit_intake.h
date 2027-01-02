// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// One call, one recipient. Preview art can snapshot the original amount
// between admission and scaling, without making gameplay depend on visibility.
struct HitIntake {
    enum class Route { Accept, Blocked, Removed };
    bool forced;
    bool relative=false;

    template<class Runtime>
    Route Admit(Runtime& target,int& amount) const {
        const auto block=[&] {amount=0;return Route::Blocked;};
        // Forced hits still respect configured recipient exclusions.
        if (!target.Policy(amount)) return block();
        target.Preview(amount);
        if (target.PayloadImmune(amount)) return block();
        if (!forced) target.Timing(amount);
        // Spy contact is independent of damage (including zero damage).
        if (!target.Infiltrate()) return Route::Removed;
        // A receipt may change ownership. Check the new house before scaling.
        if constexpr (requires { target.Receipt(amount); })
            if (!target.Receipt(amount)) return Route::Removed;
        if (!forced && !target.AffectsHouse()) return block();
        return Route::Accept;
    }

    template<class Runtime>
    bool Receive(Runtime& target,int& amount) {
        relative=!forced && target.Relative();
        const int raw=target.Scale(amount);
        amount=relative ? target.Convert(raw) : raw;
        if constexpr (requires { target.Intercept(amount,relative); }) {
            if (!target.Intercept(amount,relative)) return false;
            if (target.rejected) { amount=0; return true; }
            if (!target.Observe(amount,target.shieldContact ? amount : raw)) return false;
        } else {
            if (!target.Observe(amount,raw)) return false;
            if (amount && !target.Critical(amount)) return false;
        }
        return target.Attach();
    }

    // Post-protection damage and direction must be frozen before the native
    // hull commit. Counter rebates quote the original unreflected projectile.
    template<class Runtime>
    double Prepare(Runtime& target,int& amount) const {
        if constexpr (requires { target.Intercept(amount,relative); }) {
            if (!target.shieldContact) target.PrepareDamage(amount);
        } else {
            amount=target.Directional(amount);
            target.Contact(amount);
            amount=target.Modify(amount);
        }
        return forced ? 0. : target.Rebate();
    }
};
}
