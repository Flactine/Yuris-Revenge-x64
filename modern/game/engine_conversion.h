// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_conversion.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/shields.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"

namespace YR::Common::Conversion::Engine {
void TransferDeploymentControl(TechnoClass& source,TechnoClass& result);

inline void CommitLinks(const Change& change) {
    auto& result = change.result;
    auto& source = change.source;
    if (change.RetainsIdentity()) {
        result.Cargo.InvalidatePassengerTypes();
        if (result.Transporter) result.Transporter->Cargo.InvalidatePassengerTypes();
        if (result.Techno_Type_Class()!=&change.previous) {
            GameExtensions::ConvertedObservations(result,change.previous);
            GameExtensions::Counters::Converted(result,change.previous);
            GameExtensions::Counters::Slots::Converted(result,change.previous);
        }
    } else {
        if ((source.MindControlledBy || source.MindControlledByHouse || source.MindControlledByAUnit) &&
            ((source.RTTI==RTTI_UNIT && result.RTTI==RTTI_BUILDING) ||
             (source.RTTI==RTTI_BUILDING && result.RTTI==RTTI_UNIT)))
            TransferDeploymentControl(source,result);
        source.Transfer_Attached_Bomb(&result);
        GameExtensions::CommandTransfer(source,result);
        if (source.IsIronCurtained() &&
            GameExtensions::RuleViews::KeepProtection(&change.previous, source.ForceShielded!=0)) {
            result.IronCurtainTimer=source.IronCurtainTimer;
            result.IronTintStage=source.IronTintStage;
            result.ForceShielded=source.ForceShielded;
        }
        result.Group = source.Group;
        result.Veterancy = source.Veterancy;
    }
    if (GameExtensions::Shield::enabled)
        GameExtensions::Shield::Convert(source,result,change.previous);
}
}
