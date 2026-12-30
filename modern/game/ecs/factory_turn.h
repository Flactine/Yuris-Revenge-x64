// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "effect_turn.h"

class HouseClass;
class FactoryClass;
namespace YR::ECS::FactoryTurn {
// Borrow only on the simulation stack. Changing a timer invalidates the
// sampled rate, but need not invalidate an iterator to its owner's lane.
using Retime = EffectTurn<HouseClass,true,struct PowerPass>;
using Cancel = EffectTurn<HouseClass,true,struct CancelPass>;
using Payee = EffectTurn<HouseClass,false,struct PayeeVisit>;
using Lane = EffectTurn<FactoryClass,false,struct LaneEntry>;
using Rate = EffectTurn<FactoryClass,true,struct RateSample>;
using Invoice = EffectTurn<FactoryClass,false,struct ProductSample>;
using Advance = EffectTurn<FactoryClass,true,struct BillStep>;
using Delivery = EffectTurn<FactoryClass,true,struct Redemption>;
using Refund = EffectTurn<FactoryClass,true,struct CancelOrder>;

inline void Changed(const FactoryClass* f) {
    Rate::Retire(f);
    Invoice::Retire(f);
    Advance::Retire(f);
    Delivery::Retire(f);
    Refund::Retire(f);
}

inline void Erase(const FactoryClass* f) {
    Lane::Retire(f);
    Changed(f);
}
inline void Forget(const HouseClass* h) {
    Retime::Retire(h);
    Cancel::Retire(h);
    Payee::Retire(h);
}
inline void Clear() {
    Retime::Clear();
    Cancel::Clear();
    Payee::Clear();
    Lane::Clear();
    Rate::Clear();
    Invoice::Clear();
    Advance::Clear();
    Delivery::Clear();
    Refund::Clear();
}
}
