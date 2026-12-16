// SPDX-License-Identifier: GPL-3.0-or-later
// Build against the x64 game objects with check_factory_production.ps1.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "globals.h"
#include "_rules.h"
#include "builtype.h"
#include "building.h"
#include "factory.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "unittype.h"
#include <cstdio>

namespace {
struct Product final : TechnoClass {
    Product(UnitTypeClass const& type, HouseClass& house) : TechnoClass(&house), type_(&type)
    {
            House = &house;
        }
    UnitTypeClass const* type_;
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const* Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const*) const override {}
    bool ForceCreate(Coord&, unsigned) override { return false; }
};

struct Order final : UnitTypeClass {
    BuildingClass* builder = nullptr;
    bool rejected = false;
    mutable unsigned attempts = 0;
    Order(const char* name, int price) : UnitTypeClass(name)
    {
        Cost = price;
        BuildLimit = 20;
        Naval = false;
    }
    int Time_To_Build() const override { return FactoryClass::STEP_COUNT; }
    BuildingClass* Who_Can_Build_Me(bool, bool, bool, HouseClass*) const override { return builder; }
    ObjectClass* Create_One_Of(HouseClass* house) const override
    {
        ++attempts;
        return rejected ? nullptr : new Product(*this, *house);
    }
};

bool Check(bool condition, const char* label)
{
    if (!condition) std::printf("FAIL: %s\n", label);
    return condition;
}

FactoryClass* Factory(HouseClass& house) { return house.Fetch_Factory(RTTI_UNITTYPE, false, 0); }
bool Begin(HouseClass& house, Order const& order)
{
    return house.Begin_Production(RTTI_UNITTYPE, order.HeapID, false, false) == PROD_OK;
}
bool Cancel(HouseClass& house)
{
    return house.Abandon_Production(RTTI_UNITTYPE, -1, false, false) == PROD_OK;
}
void Tick(FactoryClass& factory, int frames)
{
    for (int i = 0; i < frames; ++i) {
        ++Frame;
        factory.AI();
    }
}
bool Queue_Test(HouseClass& house, Order& first, Order& invalid, Order& broken, Order& next, Order& last)
{
    const int credits = house.Available_Money();
    if (!Check(Begin(house, first) && Begin(house, invalid) && Begin(house, broken)
        && Begin(house, next) && Begin(house, last), "enqueue and start")) return false;

    auto* factory = Factory(house);
    if (!Check(factory && factory->Get_Object() && factory->Get_Object()->Techno_Type_Class() == &first,
                "start first order")) return false;
    Tick(*factory, 12);
    if (!Check(house.Available_Money() < credits, "partial credits charged")) return false;

    auto* builder = invalid.builder;
    invalid.builder = nullptr;
    broken.rejected = true;
    if (!Check(Cancel(house) && house.Available_Money() == credits, "refund exactly the amount paid")) return false;
    factory = Factory(house);
    if (!Check(factory && factory->Get_Object() && factory->Get_Object()->Techno_Type_Class() == &next
        && next.attempts == 1 && broken.attempts == 1 && last.attempts == 0 && factory->Is_Queued(&last),
        "skip two failed orders, continue with next and preserve last")) return false;

    Tick(*factory, 1000);
    if (!Check(factory->Has_Completed() && house.Available_Money() == credits - next.Cost_Of(&house),
        "complete the next order and pay exactly its price")) return false;
    auto* completed = factory->Get_Object();
    const bool completion = factory->Completed() && Cancel(house);
    delete completed;
    factory = Factory(house);
    if (!Check(completion && factory && factory->Get_Object()
        && factory->Get_Object()->Techno_Type_Class() == &last && last.attempts == 1,
        "advance to final order after completion")) return false;
    if (!Check(Cancel(house) && !Factory(house), "clear final uncharged order")) return false;

    invalid.builder = builder;
    broken.rejected = false;
    if (!Check(Begin(house, first) && Begin(house, invalid) && Begin(house, broken), "prepare all-failure case"))
        return false;
    invalid.builder = nullptr;
    broken.rejected = true;
    if (!Check(Cancel(house) && !Factory(house), "clear ownership after final creation fails")) return false;
    if (!Check(Begin(house, first) && Cancel(house) && !Factory(house), "start and clean new production")) return false;
    std::puts("PASS: game House/Factory queue, spending, completion, cancellation and failed orders");
    return true;
}

bool Batch_Cancel(HouseClass& house, Order& paid, Order& next, Order& last)
{
    const int before = house.Credits;
    if (!Check(Begin(house, paid) && Begin(house, next) && Begin(house, paid)
        && Begin(house, last) && Begin(house, paid), "mixed duplicate orders")) return false;
    auto* factory = Factory(house);
    if (!factory) return false;
    Tick(*factory, 12);
    auto cancelPaid = [&] { return house.Abandon_Production(RTTI_UNITTYPE, paid.HeapID, false, true) == PROD_OK; };
    if (!Check(house.Credits < before && cancelPaid() && house.Credits == before &&
        Factory(house) == factory && factory->Get_Object() && factory->Get_Object()->Class_Of() == &next &&
        !factory->Is_Queued(&paid) && factory->Is_Queued(&last), "refund only the current order and preserve FIFO"))
        return false;
    if (!Check(cancelPaid() && house.Credits == before && Cancel(house) && Factory(house) == factory &&
        factory->Get_Object() && factory->Get_Object()->Class_Of() == &last &&
        Cancel(house) && !Factory(house) && house.Credits == before, "repeated batch cancellation cannot refund twice"))
        return false;
    std::puts("PASS: mixed batch cancellation refunds once and preserves unrelated orders");
    return true;
}

bool Refund_After_Cost_Change(HouseClass& house, Order& order)
{
    for (float startMultiplier : {1.0f, 0.75f}) {
        house.CostUnitsMult = startMultiplier;
        const int before = house.Available_Money();
        if (!Check(Begin(house, order), "start production before a price change")) return false;
        auto* factory = Factory(house);
        if (!Check(factory && factory->Get_Object(), "create an order with a fixed purchase price")) return false;
        Tick(*factory, 12);
        if (!Check(house.Available_Money() < before, "charge a partial amount before a price change")) return false;

        const float newMultiplier = startMultiplier == 1.0f ? 0.75f : 1.0f;
        house.CostUnitsMult = newMultiplier;
        const bool cancelled = Cancel(house);
        const int after = house.Available_Money();
        house.CostUnitsMult = 1.0f;
        if (!Check(cancelled && !Factory(house) && after == before,
            "refund the amount paid when the production cost changes")) {
            std::printf("  multiplier %.2f to %.2f, credits before %d, credits after %d\n",
                startMultiplier, newMultiplier, before, after);
            return false;
        }
    }
    std::puts("PASS: production refunds the credits paid before a discount or price increase");
    return true;
}
} // namespace

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    RulesClass rules;
    Rule = &rules;
    rules.MaximumQueuedObjects = 20;
    ScenarioClass scenario;
    Scen = &scenario;
    HouseTypeClass country("TESTHOUSE");
    BuildingTypeClass buildingType("TESTFACTORY");
    Order first("ORDER1", 540), invalid("ORDER2", 540), broken("ORDER3", 540);
    Order next("ORDER4", 432), last("ORDER5", 378);
    HouseClass house(&country);
    house.Credits = 5000;
    BuildingClass builder(&buildingType, &house);
    first.builder = invalid.builder = broken.builder = next.builder = last.builder = &builder;
    Session.Type = GAME_NORMAL;
    Frame = 0;
    const bool passed = Queue_Test(house, first, invalid, broken, next, last) &&
        Batch_Cancel(house, first, next, last) && Refund_After_Cost_Change(house, first);
    if (auto* factory = Factory(house)) {
        factory->Abandon();
        delete factory;
    }
    return passed ? 0 : 1;
}
