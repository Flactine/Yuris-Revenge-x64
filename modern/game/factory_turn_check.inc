// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the native production harness (VehicleOrder and Queue).
static void CheckFactoryTurn(HouseClass& owner)
{
    const auto registrations = [] {
        return std::array{Factories.Count(), Technos.Count(), Houses.Count(),
            UnitTypes.Count(), HouseTypes.Count()};
    };
    const auto before = registrations();
    Check(!Factories.Count(),"E10 global factory turn runs in an isolated native roster");
    if (Factories.Count()) return;
    const int savedFrame = Frame;
    const int ownerCredits = owner.Credits;
    const auto ownerSpent = owner.CreditsSpent;
    auto* const ownerFactory = owner.Fetch_Factory(RTTI_UNITTYPE, false, 0);
    {
        struct RestoreFrame {
            int value;
            ~RestoreFrame() { Frame = value; }
        } restore{savedFrame};
        // Use the live production pass, including its inactive/ready exclusions.
        // A skipped call is observable independently of unchanged money or stage.
        bool cadence = true;
        const auto tick = [&](int expected) { cadence &= ProductionIndex::Advance() == expected; };
        Frame = 1000;
        HouseTypeClass faction("E10TURNCOUNTRY");
        faction.CostUnitsMult = faction.BuildtimeUnitsMult = 1;
        HouseClass local(&faction);
        local.IsHuman = true;
        local.CostUnitsMult = 1;
        local.Power = local.Drain = 100;
        local.UnitFactories = 1;
        VehicleOrder type("E10TURNPRODUCT");
        type.BuildLimit = INT_MAX;
        type.BuildTime.Cost = 600;
        type.BuildTime.Speed = 1;
        type.BuildTime.MultipleFactory = 1;
        type.BuildTimeMultiplier = 1;

        type.Cost = 108;
        local.Credits = 1000;
        {
            Queue queue(local, type);
            auto& f = queue.factory;
            auto* const product = f.Get_Object();
            const int rate = f.Build_Rate();
            const auto spent = local.CreditsSpent;
            Check(product && product->PurchasePrice == 108 && f.Outstanding() == 108 &&
                f.Is_Suspended() && !f.Is_Building() && !f.Completion() && rate > 1 &&
                f.Has_Changed() && !f.Has_Changed(),
                "E10 factory turn native assignment retains the unpaid suspended product");
            Check(f.Start(false) && !f.Start(false) && f.Is_Building() &&
                !f.Is_Suspended() && local.Credits == 1000 && local.CreditsSpent == spent,
                "E10 factory turn start arms once without paying before the first deadline");
            tick(0);
            Frame += rate - 1;
            tick(0);
            Check(!f.Completion() && f.Outstanding() == 108 && !f.Has_Changed() &&
                local.Credits == 1000 && local.CreditsSpent == spent,
                "E10 factory turn does not advance or debit before the Stage deadline");
            ++Frame;
            tick(1);
            Check(f.Completion() == 1 && f.Outstanding() == 106 && local.Credits == 998 &&
                local.CreditsSpent == spent + 2 && !f.Is_On_Hold() &&
                f.Has_Changed() && !f.Has_Changed(),
                "E10 factory turn first due tick advances and pays exactly one native installment");
            tick(0);
            Check(f.Completion() == 1 && f.Outstanding() == 106 && local.Credits == 998 &&
                !f.Has_Changed(), "E10 factory turn repeated calls in the same frame do not pay twice");
            Frame += rate / 2;
            Check(f.Suspend(true) && !f.Suspend(true), "E10 factory turn native pause is accepted once");
            Frame += rate * 4;
            tick(0);
            Check(f.Is_Suspended() && f.Completion() == 1 && f.Outstanding() == 106 &&
                local.Credits == 998 && local.CreditsSpent == spent + 2 && !f.Has_Changed(),
                "E10 factory turn suspended time does not advance the product or charge money");
            Check(f.Start(false), "E10 factory turn native resume rearms the existing product");
            tick(0);
            Frame += rate - 1;
            tick(0);
            Check(f.Completion() == 1 && local.Credits == 998 && !f.Has_Changed(),
                "E10 factory turn resume starts a fresh full Stage interval");
            ++Frame;
            tick(1);
            Check(f.Completion() == 2 && f.Get_Object() == product && f.Outstanding() == 104 &&
                local.Credits == 996 && local.CreditsSpent == spent + 4,
                "E10 factory turn resumed deadline continues the same invoice and product");
            Check(f.Suspend(true) && f.Start(true) && f.Is_Suspended(),
                "E10 factory turn explicit held start remains suspended");
            Frame += rate * 2;
            tick(0);
            Check(f.Completion() == 2 && local.Credits == 996 && f.Outstanding() == 104 &&
                f.Abandon() && local.Credits == 1000 && !f.Get_Object() && !f.Completion() &&
                !f.Outstanding() && !f.Abandon(),
                "E10 factory turn held order is idle and cancellation refunds its installments once");
        }
        local.Credits = 0;
        {
            Queue queue(local, type);
            auto& f = queue.factory;
            auto* const product = f.Get_Object();
            const int rate = f.Build_Rate();
            const auto spent = local.CreditsSpent;
            Check(!f.Start(false) && f.Is_Building() && !f.Is_Suspended() && !f.Completion(),
                "E10 factory turn legacy unaffordable start still arms the native clock");
            Frame += rate;
            tick(1);
            Check(!f.Completion() && f.Outstanding() == 108 && f.Is_On_Hold() &&
                !local.Credits && local.CreditsSpent == spent && f.Is_Building(),
                "E10 factory turn unpaid deadline rolls back Stage and retains a running retry clock");
            local.Refund_Money(1);
            Frame += rate;
            tick(1);
            Check(!f.Completion() && local.Credits == 1 && f.Outstanding() == 108 &&
                local.CreditsSpent == spent && f.Is_On_Hold(),
                "E10 factory turn an insufficient partial deposit cannot pay a fractional installment");
            local.Refund_Money(1);
            tick(0);
            Check(!f.Completion() && local.Credits == 2 && f.Outstanding() == 108,
                "E10 factory turn money arrival does not bypass the existing Stage retry deadline");
            Frame += rate;
            tick(1);
            Check(f.Completion() == 1 && !f.Is_On_Hold() && !local.Credits &&
                f.Outstanding() == 106 && local.CreditsSpent == spent + 2 && f.Get_Object() == product,
                "E10 factory turn exact funds recover one stalled installment without recreating the product");
            Frame += rate;
            tick(1);
            Check(f.Completion() == 1 && f.Is_On_Hold() && f.Outstanding() == 106 &&
                !local.Credits && local.CreditsSpent == spent + 2,
                "E10 factory turn funds exhausted after progress stall at the already paid Stage");
            local.Refund_Money(4);
            Frame += rate * 7;
            tick(1);
            tick(0);
            Check(f.Completion() == 2 && !f.Is_On_Hold() && local.Credits == 2 &&
                f.Outstanding() == 104 && local.CreditsSpent == spent + 4,
                "E10 factory turn overdue recovery advances once and rearms instead of catching up");
            Frame += rate;
            tick(1);
            Check(f.Completion() == 3 && !local.Credits && f.Outstanding() == 102 &&
                local.CreditsSpent == spent + 6 && f.Abandon() && local.Credits == 6,
                "E10 factory turn later funded deadline and cancellation preserve the exact paid total");
        }

        struct Invoice { int price, first, tail; };
        // Native Stage increments before dividing the balance. The invoice
        // therefore settles at STEP_COUNT-1; completion itself costs zero.
        for (const auto invoice : {Invoice{0,0,0}, Invoice{1,0,1}, Invoice{53,1,1},
                Invoice{54,1,2}, Invoice{55,1,2}, Invoice{108,2,3}, Invoice{1000,18,19}}) {
            type.Cost = invoice.price;
            local.Credits = invoice.price;
            {
                Queue queue(local, type);
                auto& f = queue.factory;
                auto* const product = f.Get_Object();
                const auto spent = local.CreditsSpent;
                const int rate = f.Build_Rate();
                bool valid = product && product->PurchasePrice == invoice.price && f.Start(false);
                for (int step = 1; step <= FactoryClass::STEP_COUNT; ++step) {
                    Frame += rate;
                    tick(1);
                    valid &= f.Completion() == step && f.Get_Object() == product &&
                        f.Outstanding() >= 0 && !f.Is_On_Hold() &&
                        local.Credits == f.Outstanding() &&
                        local.CreditsSpent - spent + f.Outstanding() == invoice.price;
                    if (step == 1) valid &= invoice.price - local.Credits == invoice.first;
                    if (step == FactoryClass::STEP_COUNT - 2) valid &= f.Outstanding() == invoice.tail;
                    if (step == FactoryClass::STEP_COUNT - 1)
                        valid &= !f.Outstanding() && !f.Has_Completed() && f.Is_Building();
                }
                Check(valid && f.Has_Completed() && f.Is_Suspended() && !f.Is_Building() &&
                    !local.Credits && local.CreditsSpent == spent + invoice.price &&
                    product && product->PurchasePrice == invoice.price,
                    "E10 factory turn zero, small and large invoices retain exact installments and tail payment");
                f.Has_Changed();
                Frame += rate * 4;
                tick(0);
                tick(0);
                Check(f.Has_Completed() && f.Get_Object() == product && !f.Outstanding() &&
                    !local.Credits && local.CreditsSpent == spent + invoice.price &&
                    !f.Has_Changed() && !f.Start(false) && !f.Start(true),
                    "E10 factory turn finished product waiting for exit remains paid and cannot restart");
            }
            Check(local.Credits == invoice.price,
                "E10 factory turn cancelling an undelivered paid product returns its full invoice once");
        }
        Check(cadence,"E10 factory turn dispatches only due installments and parks paid physical products");
    }
    Check(registrations() == before && Frame == savedFrame && owner.Credits == ownerCredits &&
        owner.CreditsSpent == ownerSpent && owner.Fetch_Factory(RTTI_UNITTYPE, false, 0) == ownerFactory,
        "E10 factory turn fixtures retire local registrations and preserve the surrounding world state");
}
