// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>

namespace YR::ECS {
// Snapshot only the values used by this hit, after any synchronized overrides.
// Custom Verses share the same math as built-in armor.
struct ArmorProfile {
    float spread;
    float percentAtMax;
    double versus;
    int maximum;
};

struct ArmorHit {
    int amount;
    int distance;
    bool signedScale=false;

    // Only actual hits enter these two simulation stages. Local predictions
    // construct an ArmorHit directly and cannot dispatch either callback.
    template<class Override,class SignedPolicy>
    static ArmorHit Adjust(int raw,int distance,Override adjust,SignedPolicy scale) {
        const int amount=adjust(raw);
        return {amount,distance,amount<0 && scale(amount)};
    }

    template<class ReadProfile>
    int Resolve(ReadProfile read) const {
        // The original repair path bypasses both Verses and MaxDamage.
        if (amount<0 && !signedScale) return distance<8 ? amount : 0;
        const ArmorProfile profile=read();
        const float start=float(amount);
        const float edge=start*profile.percentAtMax;
        const float radius=profile.spread*256.f;
        const int span=signedScale ? SignedTruncate(radius) : int(radius);
        int damage=amount;
        if (span && edge!=start) {
            // Keep single precision and the native order of operations. The
            // distance term must truncate before multiplying by double Verses.
            const float remaining=float(std::int64_t(span)-distance);
            const float interpolated=(start-edge)*remaining/span+edge;
            damage=signedScale ? SignedTruncate(interpolated) : int(interpolated);
        }
        if (!signedScale && damage<0) damage=0;
        const double scaled=damage*profile.versus;
        const int result=signedScale ? SignedTruncate(scaled) : int(scaled);
        return result<profile.maximum ? result : profile.maximum;
    }

private:
    // The opt-in signed path uses symmetric bounds, including for INT_MIN.
    static int SignedTruncate(double value) {
        if (value!=value) return 0;
        return value>=INT_MAX ? INT_MAX : value<=-INT_MAX ? -INT_MAX : int(value);
    }
};
}
