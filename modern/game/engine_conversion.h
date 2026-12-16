// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_conversion.h"

namespace YR::Common::Conversion::Engine {
inline void CommitLinks(const Change& change) {
    auto& result = change.result;
    auto& source = change.source;
    if (change.RetainsIdentity()) {
        result.Cargo.InvalidateOperator();
        if (result.Transporter) result.Transporter->Cargo.InvalidateOperator();
    } else {
        source.Transfer_Attached_Bomb(&result);
        result.Group = source.Group;
        result.Veterancy = source.Veterancy;
    }
}
}
