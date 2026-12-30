// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// Draw-time values only. Keep the temporal and ordinary contributions separate:
// the caller must OR both mapped shape flags into its existing flags.
struct AnimationOpacity {
    bool underTemporal{}, doubleThick{}, detailEnabled{}, translucent{};
    int stage{}, end{}, drawCount{}, fixedTranslucency{}, translucencyLevel{};

    struct Result {
        bool skip{};
        int temporalPercent{}, percent{};
    };

    Result Evaluate() const noexcept
    {
        Result result{false, underTemporal ? (doubleThick ? 75 : 50) : 0, 0};
        if (!detailEnabled) return result;
        if (translucent) {
            if (translucencyLevel >= 15) result.skip = true;
            else if (stage > end * 0.6) result.percent = 75;
            else if (stage > end * 0.4) result.percent = 50;
            else if (stage > end * 0.2) result.percent = 25;
        } else if (drawCount) {
            if (translucencyLevel >= 15) result.skip = true;
            else if (drawCount == 2) result.percent = 25;
            else if (drawCount == 3) result.percent = 50;
            else if (drawCount == 4) result.percent = 75;
        } else if (fixedTranslucency > 0) {
            if (translucencyLevel >= 15) result.skip = true;
            else if (fixedTranslucency == 25 || fixedTranslucency == 50 || fixedTranslucency == 75)
                result.percent = fixedTranslucency;
        } else if (translucencyLevel != 0) {
            if (translucencyLevel > 15) result.skip = true;
            else result.percent = translucencyLevel > 5 ? 50 : 25;
        }
        return result;
    }
};
}
