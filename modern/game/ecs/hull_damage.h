// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// Positive hull damage only, after armor, shield effects and evasion.
// Requested damage remains distinct from the final health delta (cyborgs).
struct HullDamage {
    enum class Severity { Light, Half, Major };
    int amount;
    int remaining;
    Severity severity;

    template<class Policy>
    static HullDamage Resolve(Policy& target,int amount,int before,int maximum,double red,bool forced) {
        if (!forced) {
            if (amount<before && target.Cull()) amount=before;
            if (amount>=before && target.PreventKill()) amount=before-1;
        }
        if (amount>before) amount=before;
        const int remaining=before-amount;
        const int half=maximum>>1;
        const double threshold=maximum*red;
        Severity severity=Severity::Light;
        if (remaining>0 && before>=half && remaining<half) severity=Severity::Half;
        // A hit crossing both thresholds reports red only. Landing exactly
        // on red, or starting there, does not count as crossing it.
        if (before>threshold && remaining<threshold) severity=Severity::Major;
        return {amount,remaining,severity};
    }

    template<class Runtime>
    Severity Commit(Runtime& target,bool forced) const {
        target.Set(remaining);
        if (!remaining && !forced && target.CanCrawl()) {
            target.Explode();
            const int quarter=target.Maximum()/4;
            target.Set(quarter>0 ? quarter : 1);
            target.Crawl();
            return Severity::Major;
        }
        return severity;
    }
};
}
