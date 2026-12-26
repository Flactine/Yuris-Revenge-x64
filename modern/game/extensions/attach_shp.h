// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
class TechnoClass;
namespace GameExtensions {
// Host-owned scalar state, no borrowed rule/image pointers. Store with the AE
// book so disconnect, failed load, capture cleanup and destruction share its
// lifetime. Save all five fields with the enclosing strict-version stream.
struct AttachSHPTween {
    double from=1.,target=1.;
    int64_t started{};
    int32_t frames{},activeTransition{};
    bool Valid() const noexcept {
        return std::isfinite(from) && from>0. && std::isfinite(target) && target>0. &&
            frames>=0 && activeTransition>=0 && started>=(std::numeric_limits<int32_t>::min)() &&
            started<=(std::numeric_limits<int32_t>::max)();
    }
    double Value(int64_t now) const noexcept {
        if (!Valid()) return 1.;
        if (frames<=0 || now>=started+int64_t(frames)) return target;
        const double t=std::clamp(double(now-started)/double(frames),0.,1.);
        return from+(target-from)*(t*t*(3.-2.*t));
    }
    bool Animating(int64_t now) const noexcept {
        // Include the completion frame so a one-tick transition receives
        // its final redraw even when no other unit state changed.
        return Valid() && frames>0 && from!=target && now<=started+int64_t(frames);
    }
    // Match Mix: retarget from the value already displayed; removal uses
    // the larger incoming/outgoing transition instead of snapping to one.
    bool Set(double product,int transition,int64_t now) noexcept {
        if (!Valid()) *this={};
        transition=(std::max)(0,transition);
        const bool changed=product!=target;
        if (changed) {
            from=Value(now);target=product;started=now;
            frames=(std::max)(transition,activeTransition);
            if (!frames) from=target;
        }
        activeTransition=transition;
        return changed;
    }
};
// Pure draw queries. These never tick leases, consume RNG, mutate simulation,
// retain provider data or scan effects. Only non-VXL Unit SHPs are eligible.
double PhobosSHPScale(const TechnoClass&) noexcept;
bool PhobosSHPAnimating(const TechnoClass&) noexcept;
// Conservative old/new extent through the completion frame, for dirty-region
// cleanup when an enlarged unit smoothly returns to its native size.
double PhobosSHPBoundsScale(const TechnoClass&) noexcept;
// The existing native indexed sampler supports 1..8000 thousandths. Bounds
// above that range saturate visually; simulation, FLH and VXL stay unchanged.
inline int ComposePhobosSHPScale(int native,double factor) noexcept {
    if (factor==1. || !std::isfinite(factor) || factor<=0.) return native;
    if (native<1 || native>8000) return native;
    const double scaled=double(native)*factor;
    return int(std::clamp(scaled,1.,8000.)+.5);
}
}
