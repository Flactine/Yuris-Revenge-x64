// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_production.h"

class TechnoClass;
namespace YR::Common::Production::Engine {
// Engine transitions only. UI input must go through EventClass.
struct Orders {
    static Phase State(FactoryClass &);
    static int ClockDelay(FactoryClass const &, bool afterTick = false);
    static void AdjustRate(FactoryClass &);
    static TechnoTypeClass const *Queued(FactoryClass const &, int offset);
    static bool Enqueue(FactoryClass &, TechnoTypeClass const &);
    static Cancellation Remove(FactoryClass &, int offset, TechnoTypeClass const &expected);
    static Cancellation RemoveMatching(FactoryClass &, TechnoTypeClass const &, bool all);
    static Cancellation Cancel(FactoryClass &);
    static bool Pause(FactoryClass &, bool manual);
    [[nodiscard]] static StartResult TryStart(FactoryClass &, bool onHold);
    // Reports acceptance, including an armed timer waiting for funds.
    static bool Start(FactoryClass &factory, bool onHold) {
        return TryStart(factory, onHold) != StartResult::Rejected;
    }
    static int Exit(FactoryClass&,TechnoClass& site,TechnoClass*& product);
    static Delivery Deliver(FactoryClass &);
};
}
