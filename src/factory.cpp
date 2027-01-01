// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "globals.h"
#include "geometry.h"
#include "factory.h"
#include "_rules.h"
#include "bound.h"
#include "building.h"
#include "crc.h"
#include "dbgprint.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_lifetime.h"
#include "game/extensions/yrpp_b_native.h"
namespace {
thread_local FactoryClass* retiringLine;
struct LineRetirement {
	FactoryClass* previous;
	explicit LineRetirement(FactoryClass* f) : previous(retiringLine) { retiringLine=f; }
	~LineRetirement() { retiringLine=previous; }
};
}
#include "game/engine_production.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/rule_views.h"
#include "base.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/control_session.h"
#include "game/extensions/site.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/airport.h"
#include "game/extensions/airport_exit.h"
#include "game/extensions/production_lines.h"
#include "airctype.h"
#include "unittype.h"
#include "game/extensions/build_limits.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/production_callbacks.h"
#include "_map.h"
#include "map.h"
#include "game/building_index.h"
#include "game/production_index.h"
#include "game/ecs/factory_schedule.h"
#include "game/ecs/factory_turn.h"
#include "game/engine_economy.h"
#include "builtype.h"
#include "game/extensions/upgrade_work.h"
namespace ProductionAPI = YR::Common::Production;
namespace FactoryTurn = YR::ECS::FactoryTurn;
#endif
#include "rules.h"
#include "sun.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#endif
#include "tracker.h"
#include "voc.h"
#include "super.hh"

// SYNTHETIC: GAMEMD 0x004C96A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004C96D0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004C96F0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004C9710 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004C9730 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004C9750 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004C9770 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004C97B0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004C97E0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004C9810 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004C9840 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004C9850 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004C9870 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004C9890 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x004C98B0
FactoryClass::FactoryClass(void) :
	BASECLASS(),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ModuleProvider(0), AITaskID(0), AITaskStarted(0),
#endif
	Production(),
	QueuedObjects(),
	YR_RAW_LINK(Object)(0),
	OnHold(false),
	IsDifferent(false),
	Balance(0),
	OriginalBalance(0),
	SpecialItem(SUPER_NONE),
	House(0),
	IsSuspended(false),
	IsOnHold(true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, LineInterval(0), LineElapsed(0), LineFrame(-1), LineProbe(-1), CoreProducerID(-1), CorePlacement(0), CoreTarget(-1)
#endif
{
	Create_ID();
	Factories.Add(this);
	Production.Set_Rate(0);
	Production.Set_Stage(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Register(this);
	ProductionIndex::Register(*this);
#else
	ObjectPtrTracker.Add(this);
#endif
}

// FUNCTION: GAMEMD 0x004C9A10
FactoryClass::~FactoryClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    FactoryTurn::Erase(this);
	GameExtensions::Battle::LineChange(*this,YR_B_FACTORY_GONE);
	LineRetirement retire(this);
	GameExtensions::Core::Forget(*this);
#endif
	Detach_This_From_All(this, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionIndex::Remove(*this);
#endif
	Factories.Delete(this);
	if (GameActive) {
		Abandon();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Unregister(this);
#else
	ObjectPtrTracker.Delete(this);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
std::optional<YR_CashOrderV1> Cash_Order(TechnoClass const* product)
{
	if (!product || !product->IsInLimbo || !GameExtensions::RulesActive()) return {};
	const auto* type = product->Techno_Type_Class();
	if (!type) return {};
	switch (type->Fetch_RTTI()) {
	case RTTI_INFANTRYTYPE: case RTTI_UNITTYPE: case RTTI_AIRCRAFTTYPE: break;
	default: return {};
	}
	const auto* api = GameExtensions::Lookup<YR_ProductionCashV1>(YR_PRODUCTION_CASH_SERVICE, 1);
	return GameExtensions::ProductionCallbacks::Cash(api,type->Name(),
        [] { return GameExtensions::GameModule().ServiceRevision(); });
}

TechnoClass* Income_Origin(FactoryClass& queue, HouseClass& owner, TechnoClass& product, const TechnoTypeClass& type)
{
	if (owner.Fetch_Factory(GameExtensions::Airport::Kind(type), type.Naval, 0) == &queue) {
		// Sidebar production chooses its exit at delivery. Never open the door.
		auto* site = product.Who_Can_Build_Me(false, true);
		if (!site && type.Fetch_RTTI() == RTTI_AIRCRAFTTYPE) site = product.Who_Can_Build_Me(true, true);
		return site;
	}
	// A building-local queue has no reverse owner pointer. Only when posting
	// local income, look among its indexed factory kind for a unique binding.
	BuildingClass* found = nullptr;
	std::uint64_t cursor = 0;
	while (auto next = BuildingIndex::NextFactory(&owner, GameExtensions::Airport::Kind(type), type.Naval, cursor)) {
		cursor = next.Token;
		if (next.Building->Factory != &queue) continue;
		if (found && found != next.Building) return nullptr;
		found = next.Building;
	}
	return found;
}
}

bool FactoryClass::Redeem_Production(TechnoClass* producer)
{
	if (!House || !Object || !Has_Completed()) return false;
    FactoryTurn::Delivery delivery(this);
    if (!delivery.Live()) return true;
    FactoryTurn::Lane lane(this);
    FactoryTurn::Payee payee(House);
	const auto* finishedType=Object->Techno_Type_Class();
    const auto* placement=finishedType ? GameExtensions::RuleViews::Type(finishedType) : nullptr;
    if (!delivery.Live()) return true;
    if (GameExtensions::RulesActive() && Object->Fetch_RTTI()==RTTI_BUILDING &&
        placement && placement->limbo_build) {
        // Complete the paid native product exactly once. No map placement,
        // fake building or later sidebar Place packet is required.
        if (!Object->IsInLimbo) return true;
        auto* owner=House;
        const int type=finishedType->Fetch_Heap_ID(),group=placement->limbo_build_id;
        const int before=GameExtensions::Counters::VirtualCount(*owner,type);
        if (!GameExtensions::Counters::GrantVirtual(*owner,type,group)) return true;
        if (!payee.Live()) return true;
        const bool granted=GameExtensions::Counters::VirtualCount(*owner,type)>before;
        int ignored=0;
        if (!delivery.Live() || !Cancel_Current(ignored,true) || !lane.Live() || !payee.Live() || Object) {
            if (granted && payee.Live()) GameExtensions::Counters::RevokeVirtual(*owner,type,group,1,true);
            return true;
        }
        if (!owner->Is_Human_Player() && GameExtensions::Counters::VirtualCount(*owner,type)>0) {
            // Completion only: find the pending node of this one type. A
            // reverse index would cost storage/maintenance for every node.
            if (auto* node=owner->Base.FUN_0042F340(static_cast<const BuildingTypeClass*>(finishedType))) {
                node->Placed=true; node->Attempts=0;
            }
        }
        if (GameExtensions::Counters::Active(YR_CT_PRODUCED))
            GameExtensions::Counters::Run(YR_CT_PRODUCED,owner,finishedType->Name(),nullptr,nullptr,1);
        if (!lane.Live() || !payee.Live() || Object) return true;
        if (!LineInterval && owner==PlayerPtr) Map.Abandon_Production(finishedType->Fetch_RTTI(),type,this);
        if (lane.Live() && payee.Live() && !Object) Resume_Queue();
        return true;
    }
	const auto order = Cash_Order(Object);
    if (!delivery.Live()) return true;
	if (!order || order->amount < 0) return false;
	const int amount = order->amount;
	const auto* type = Object->Techno_Type_Class();
	auto* owner = House;
	if (!producer && amount && owner->Is_Player_Control())
		producer = Income_Origin(*this, *owner, *Object, *type);
    if (!delivery.Live()) return true;

	// Retire the limbo product through the same native AI/index cleanup as
	// cancellation, but never refund a consumed invoice. No completed product
	// remains when the sidebar detaches or a second exit event arrives.
    const auto origin=producer && amount ? YR::Common::Reference(*producer) : YR::Common::TechnoRef{};
	int ignored = 0;
	if (!Cancel_Current(ignored, true) || !payee.Live() || (lane.Live() && Object)) return true;
	if (GameExtensions::Counters::Active(YR_CT_PRODUCED))
		GameExtensions::Counters::Run(YR_CT_PRODUCED,owner,type->Name(),nullptr,nullptr,1);
    if (payee.Live() && lane.Live() && !Object && !LineInterval && owner == PlayerPtr)
        Map.Abandon_Production(type->Fetch_RTTI(), type->Fetch_Heap_ID(), this);
    if (payee.Live() && amount) {
		// Use the same settlement as Refund_Money and its actual receipt.
		// A full treasury can accept less than the configured award. A
		// missing or capped cosmetic notice must never retry the order.
		const int posted = YR::Common::Economy::Engine::SettleCredits(*owner, amount).actual;
        if (posted>0 && payee.Live() && producer && YR::Common::Resolve(origin).object==producer &&
            producer->House==owner) GameExtensions::ShowIncome(producer,posted,true);
	}
    if (lane.Live() && payee.Live() && !Object) Resume_Queue();
	return true;
}
#endif

// FUNCTION: GAMEMD 0x004C9B20
void FactoryClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A queue with no product has no completion event to wake it. Only
	// the reserved lane wakes at its staggered 15-tick deadline.
	if (!Object && House && !LineInterval && QueuedObjects.Count() && SpecialItem==SUPER_NONE &&
		(unsigned(Frame)+unsigned(Fetch_ID()))%15==0 && House->Is_Human_Player() && GameExtensions::RulesActive()) {
		Resume_Queue();
		return;
	}
	if (LineInterval || GameExtensions::Core::Advance(*this)) return;
	if (GameExtensions::Site::Waiting(this)) {
		ProductionIndex::AwaitChange(*this);
		return;
	}
	Advance_Production(nullptr);
}

void FactoryClass::Advance_Production(TechnoClass* producer)
{
    FactoryTurn::Advance bill(this);
    if (!bill.Live()) return;
	if (!IsSuspended && (Object || SpecialItem != SUPER_NONE)) {
#else
	if (!IsSuspended && (Object != NULL || SpecialItem)) {
#endif
		if (!Is_Finished() && Production.Graphic_Logic()) {
			IsDifferent = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto cash = Cash_Order(Object);
            if (!bill.Live()) return;
			if (Object && GameExtensions::Counters::Active(YR_CT_BUY)) {
				// The receipt belongs to this product, not the queue. Only the
				// first production step debits it, even across a pause or reload.
				YR_CounterValueV1 paid{};
                const bool settled=GameExtensions::Counters::Inspect(*Object,"$Bill",paid) && paid.value;
                if (!bill.Live()) return;
                if (!settled) {
					const auto result=GameExtensions::Counters::Run(YR_CT_BUY,House,
						Object->Techno_Type_Class()->Name(),Object,nullptr,1);
                    if (!bill.Live()) return;
					if (result&YR_CT_DENY) {
						Production.Set_Stage(Production.Fetch_Stage()-1);
						OnHold=true;
						return;
					}
					if (result&YR_CT_HANDLED) Balance=OriginalBalance=Object->PurchasePrice=0;
				}
			}
			if (cash && cash->free_order) Balance = OriginalBalance = Object->PurchasePrice = 0;
#endif
			int cost = Cost_Per_Tick();
			cost = MIN(cost, Balance);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (cash && cash->free_order) {
				OnHold = false;
			} else
#endif
			if (cost > House->Available_Money()) {
				Production.Set_Stage(Production.Fetch_Stage() - 1);
				OnHold = true;
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int paid = House->Spend_Money(cost);
                if (!bill.Live()) return;
				if (paid < cost && (cash || LineInterval || (Object && !Object->IsInLimbo &&
					Object->Fetch_RTTI()==RTTI_BUILDING))) {
					// An ore withdrawal can fall short after rounding. Retain
					// the unpaid balance for retries and exact cancellation.
					if (paid > 0) Balance -= paid;
					Production.Set_Stage(Production.Fetch_Stage() - 1);
					OnHold = true;
					return;
				}
#else
				House->Spend_Money(cost);
#endif
				OnHold = false;
				Balance -= cost;
			}
			if (Production.Fetch_Stage() == STEP_COUNT) {
				IsSuspended = true;
				Production.Set_Rate(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!cash || Balance)
#endif
					House->Spend_Money(Balance);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (!bill.Live()) return;
#endif
				Balance = 0;
			}
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A physical delivery waits for its existing exit/PLACE path. A failed
	// virtual grant returns true and keeps its paid product for the next tick.
	if (Object && Has_Completed() && !Redeem_Production(producer) && bill.Live() && !LineInterval)
		ProductionIndex::AwaitChange(*this);
#endif
}

// FUNCTION: GAMEMD 0x004C9C50
bool FactoryClass::Is_On_Hold(void) const
{
	return(OnHold);
}

// FUNCTION: GAMEMD 0x004C9C60
bool FactoryClass::Has_Changed(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A blocked native airport exit consumes the sidebar PLACE event.
	// Rearm just this finished job on the normal sidebar poll, without
	// restarting its clock, paying again or creating another queue.
	if (!LineInterval && LineProbe >= 0 && (Frame < LineProbe || Frame-LineProbe >= 8)) {
		LineProbe=-1;
		if (Object && Has_Completed()) IsDifferent=true;
	}
#endif
	bool changed = IsDifferent;
	IsDifferent = false;
	return(changed);
}

// FUNCTION: GAMEMD 0x004C9C70
bool FactoryClass::Set(TechnoTypeClass const & object, HouseClass & house, bool resume)
{
	bool single = object.Fetch_RTTI() == RTTI_BUILDINGTYPE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // Hidden completion bypasses Unlimbo, as Mix CreateLimboBuilding does.
    // SecretLab boons live in the per-delivery ledger; Universal parts remain
    // independent owned buildings with no installed target or occupied slot.
	// AI yards and independent producers can reach Set without a sidebar order.
	if (single && house.DefensePluginHost>=0 && static_cast<const BuildingTypeClass&>(object).BuildCat==5 &&
		GameExtensions::UpgradeWork::DefenseReserved(house)) return false;
	// Preorders reserve only a queue entry. Never instantiate the product,
	// start its clock or displace the active order before it is buildable.
	// Independent producers apply their own explicit prerequisite waivers.
	if (!GameExtensions::Core::Admission::producer) {
		const auto action=GameExtensions::Preorder::Check(house,object);
		if (action==GameExtensions::Preorder::Decision::Reject) return false;
		if (action==GameExtensions::Preorder::Decision::Wait) {
			if (resume || (House && House!=&house)) return false;
			House=&house;
			return ProductionAPI::Engine::Orders::Enqueue(*this,object);
		}
		if (!resume && GameExtensions::Preorder::Enabled(house,object) && house.FUN_0050B370(&object)) return false;
	}
	if (single && GameExtensions::QueueBuildings()) single = false;
	// Check actual ownership again on promotion and on AI or independent starts.
	if (GameExtensions::BuildLimits::Blocked(house,object,false)) return false;
	if (GameExtensions::Core::Blocked(house,object,GameExtensions::Core::Admission::producer)) return false;
	if (!GameExtensions::Battle::LineCheck(*this,house,object,resume)) return false;
#endif
	if (single) {
		Abandon();
	}
	if (!single && (Is_Building() || QueuedObjects.Count() > 0 || Is_Suspended()) && !resume) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (ProductionAPI::Engine::Orders::Enqueue(*this, object)) return true;
#else
        if (QueuedObjects.Count() < Rule->MaximumQueuedObjects && !House->FUN_0050B370(&object)) {
			QueuedObjects.Add(&object);
			return(true);
		}
#endif
		if (house.Is_Player_Control()) {
			VocClass::PlayGlobal(Rule->ScoldSound, 1.0f, 0x2000);
		}
		return(false);
	}
	IsDifferent = true;
	IsSuspended = true;
	Production.Set_Rate(0);
	Production.Set_Stage(0);
	Object = (TechnoClass *)object.Create_One_Of(&house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LineProbe=-1;
	if (Object) AresRequirements::ApplySpyTraining(house, *Object);
	CorePlacement=0;
	CoreTarget=-1;
#endif
	if (!house.Is_Human_Player() && Object != NULL && Object->Fetch_RTTI() == RTTI_BUILDING) {
		((BuildingClass *)Object)->IsToRebuild = true;
	}
	if (Object) {
		House = Object->House;
		Balance = object.Cost_Of(House);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        FactoryTurn::Invoice invoice(this);
        const auto cash=Cash_Order(Object);
        if (!invoice.Live()) return false;
        if (cash && cash->free_order) Balance = OriginalBalance = 0;
        if (GameExtensions::Counters::Active(YR_CT_PRICE)) {
            const auto result=GameExtensions::Counters::Run(YR_CT_PRICE,House,object.Name(),Object);
            if (!invoice.Live()) return false;
            if (result&YR_CT_HANDLED) Balance=OriginalBalance=0;
        }
#endif
		Object->PurchasePrice = Balance;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionIndex::ProductChanged(*this);
	GameExtensions::Core::Bind(*this);
	if (Object) GameExtensions::Battle::LineChange(*this,YR_B_ASSIGNED);
#endif
	return(Object != NULL);
}

// FUNCTION: GAMEMD 0x004C9E10
void FactoryClass::Set(TechnoClass & object)
{
	Abandon();
	Object = &object;
	House = Object->House;
	Balance = 0;
	Production.Set_Rate(0);
	Production.Set_Stage(STEP_COUNT);
	IsDifferent = true;
	IsSuspended = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LineProbe=-1;
	CorePlacement=0;
	CoreTarget=-1;
	ProductionIndex::ProductChanged(*this);
	GameExtensions::Battle::LineChange(*this,YR_B_ASSIGNED);
#endif
}

// FUNCTION: GAMEMD 0x004C9E60
bool FactoryClass::Suspend(bool onhold)
{
	if (!IsSuspended) {
		IsOnHold = onhold;
		IsSuspended = true;
		Production.Set_Rate(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ProductionIndex::ClockChanged(*this);
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004C9EA0
bool FactoryClass::Start(bool onhold)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // Legacy callers ask if the first installment was affordable. A
    // negative answer may still leave the timer armed. New callers use TryStart.
    const auto result = ProductionAPI::Engine::Orders::TryStart(*this, onhold);
    return result == ProductionAPI::StartResult::Started || result == ProductionAPI::StartResult::Held;
#else
	if ((Object || SpecialItem) && IsSuspended && !Is_Finished()) {
		IsSuspended = false;
		Production.Set_Rate(Build_Rate());
		if (House->Available_Money() >= Cost_Per_Tick()) {
			IsOnHold = true;
			if (onhold) {
				Suspend(true);
			}
			return(true);
		}
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x004C9FB0
int FactoryClass::Build_Rate(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LineInterval) return LineInterval;
#endif
	int time = 0;
	if (Object) {
		time = Object->Time_To_Build();
	}
	time /= STEP_COUNT;
	time = Bound(time, 1, 255);
	return(time);
}

// FUNCTION: GAMEMD 0x004C9FF0
bool FactoryClass::Abandon(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    return ProductionAPI::Engine::Orders::Cancel(*this).Removed != 0;
}

bool FactoryClass::Cancel_Current(int &refund, bool consume)
{
#endif
	if (Object) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!ModuleProvider && House && (!Rule->AllowParallelAIQueues || !House->Is_Human_Player())) House->Release_AI_Production(this);
#endif
		DebugString("Abandoning production of %s\n", (char const *)Object->Class_Of()->GivenName);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        FactoryTurn::Refund cancellation(this);
        if (!cancellation.Live()) return false;
		// Yard loss consumes paid construction. The factory index may
		// already have been retired when destruction reaches Abandon.
		if (Is_AI_Site() && !Object->IsInLimbo) consume=true;
		GameExtensions::Site::Cancelling site(Is_AI_Site() ? this : GameExtensions::Site::Cancelling::current);
		if (!consume && GameExtensions::Counters::Active(YR_CT_BUY)) {
			YR_CounterValueV1 paid{};
            const bool charged=GameExtensions::Counters::Inspect(*Object,"$Bill",paid) && paid.value;
            if (!cancellation.Live()) return false;
            if (charged && unsigned(paid.extra)<unsigned(Houses.Count()) && Houses[paid.extra] &&
                int(Houses[paid.extra]->HeapID)==paid.extra) {
                GameExtensions::Counters::Run(YR_CT_BUY,Houses[paid.extra],Object->Techno_Type_Class()->Name(),Object,nullptr,-1);
                if (!cancellation.Live()) return false;
            }
		}
		// Set normally zeroes a free invoice. A restored queue may be
		// cancelled before the first AI update has refreshed that invoice.
		if (!consume && Object->PurchasePrice > Balance) {
            const auto cash = Cash_Order(Object);
            if (!cancellation.Live()) return false;
            consume = cash && cash->free_order;
		}
		refund = consume ? 0 : YR::Common::Economy::Engine::CancelPayment(*House, Object->PurchasePrice, Balance).actual;
        if (!cancellation.Live()) return true;
#else
		int money = Object->Class_Of()->Cost_Of(Object->House);
		House->Refund_Money(money - Balance);
#endif
		Balance = 0;
		if (SpecialItem) {
			SpecialItem = SUPER_NONE;
		}
		Production.Set_Rate(0);
		Production.Set_Stage(0);
		IsSuspended = true;
		IsDifferent = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!ModuleProvider && !LineInterval && !House->Is_Human_Player()) {
#else
		if (!House->Is_Human_Player()) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			House->Clear_AI_Mobile_Request(Object->Techno_Type_Class());
#else
			if (Object->Fetch_RTTI() == RTTI_INFANTRY) {
				House->BuildInfantry = INFANTRY_NONE;
			}
			if (Object->Fetch_RTTI() == RTTI_UNIT) {
				House->BuildUnit = UNIT_NONE;
			}
			if (Object->Fetch_RTTI() == RTTI_AIRCRAFT) {
				House->BuildAircraft = AIRCRAFT_NONE;
			}
#endif
			if (Object->Fetch_RTTI() == RTTI_BUILDING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((!Is_AI_Site() && !GameExtensions::Core::Yard(*this)) ||
					House->BuildStructure==Object->Techno_Type_Class()->Fetch_Heap_ID())
#endif
					House->BuildStructure = STRUCT_NONE;
			}
		}
		ScenarioInit++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (retiringLine!=this)
			GameExtensions::Battle::LineChange(*this,consume ? YR_B_CONSUMED : YR_B_CANCELLED);
        if (!cancellation.Live()) {
            --ScenarioInit;
            return true;
        }
		LineRetirement retire(this);
		YR::Common::Engine::AbandonScope abandoning(Object);
#endif
		delete Object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        // Detach may already have completed cleanup or installed a new
        // product from a callback. Do not clear the new order a second time.
        if (!cancellation.Live()) {
            --ScenarioInit;
            return true;
        }
#endif
		Object = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ProductionIndex::ProductChanged(*this);
#endif
		ScenarioInit--;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004CA120
int FactoryClass::Completion(void)
{
	return(Production.Fetch_Stage());
}

// FUNCTION: GAMEMD 0x004CA130
bool FactoryClass::Has_Completed(void)
{
	if (Object && Production.Fetch_Stage() == STEP_COUNT) {
		return(true);
	}
	if (SpecialItem != SUPER_NONE && Production.Fetch_Stage() == STEP_COUNT) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004CA160
TechnoClass * FactoryClass::Get_Object(void) const
{
	return(Object);
}

// FUNCTION: GAMEMD 0x004CA170
int FactoryClass::Get_Special_Item(void) const
{
	return(SpecialItem);
}

// FUNCTION: GAMEMD 0x004CA180
int FactoryClass::Cost_Per_Tick(void)
{
	if (Object) {
		int steps = STEP_COUNT - Production.Fetch_Stage();
		if (steps) {
			return(Balance / steps);
		}
		return(Balance);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x004CA1A0
bool FactoryClass::Completed(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    return ProductionAPI::Engine::Orders::Deliver(*this) != ProductionAPI::Delivery::Pending;
#else
	if (Object && Production.Fetch_Stage() == STEP_COUNT) {
		Object = NULL;
		IsSuspended = true;
		IsDifferent = true;
		Production.Set_Stage(0);
		Production.Set_Rate(0);
		return(true);
	}
	if (SpecialItem && Production.Fetch_Stage() == STEP_COUNT) {
		SpecialItem = SUPER_NONE;
		IsSuspended = true;
		IsDifferent = true;
		Production.Set_Stage(0);
		Production.Set_Rate(0);
		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x004CA230
HRESULT STDMETHODCALLTYPE FactoryClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_FactoryClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004CA270
HRESULT STDMETHODCALLTYPE FactoryClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionIndex::Remove(*this);
	QueuedObjects.Clear();
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::Restoring(this);
#endif
		new (this) FactoryClass(NoInitClass());

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		int index;
		int count = 0;

		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (index = 0; index < count; index++) {
			TechnoTypeClass const * obj = NULL;
			result = stream->Read(&obj, sizeof(obj), NULL);
			if (FAILED(result)) {
				return(result);
			}
			QueuedObjects.Add(obj);
		}

		for (index = 0; index < count; index++) {
			Swizzle_Pointer(&QueuedObjects[index]);
		}
#endif

		Swizzle_Pointer(&House);
		Swizzle_Pointer(&YR_RAW_LINK(Object));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = Load_Reference_Vector(stream, QueuedObjects, true);
		if (FAILED(result)) return Swizzler.Fail(result);
		// Validate the packed target without touching the map before reference restoration.
		if (unsigned(CorePlacement)>2 || (CorePlacement==1 && CoreTarget!=-1) ||
			(CorePlacement==2 && ((unsigned(CoreTarget)&0xffffu)>=MAP_CELL_W ||
				(unsigned(CoreTarget)>>16)>=MAP_CELL_H))) {
			QueuedObjects.Clear();
			CorePlacement=0;
			CoreTarget=-1;
			return Swizzler.Fail(STG_E_INVALIDHEADER);
		}
#else
		result = S_OK;
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004CA3C0
HRESULT STDMETHODCALLTYPE FactoryClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return Save_Reference_Vector(stream, QueuedObjects);
#else
		int index;

		int count = QueuedObjects.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (index = 0; index < count; index++) {
			result = stream->Write(&QueuedObjects[index], sizeof(QueuedObjects[index]), NULL);
			if (FAILED(result)) {
				return(S_OK);
			}
		}

		result = S_OK;
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004CA430
void FactoryClass::Compute_CRC(CRCEngine &crc) const
{
	DebugString("Frame == %d\n", Frame);
	DebugString("QueuedObjects.Count() == %d\n", QueuedObjects.Count());
	DebugString("Object->RTTI == %d\n", Object->RTTI);
	DebugString("Object->HeapID == %d\n", Object->Fetch_Heap_ID());
	DebugString("IsSuspended\t= %d\n", IsSuspended);
	DebugString("IsDifferent\t= %d\n", IsDifferent);
	DebugString("Balance\t= %d\n", Balance);
	DebugString("OriginalBalance = %d\n", OriginalBalance);
	DebugString("SpecialItem\t= %d\n", SpecialItem);
	DebugString("House->Fetch_ID()\t= %d\n", House->Fetch_ID());
	DebugString("ID\t= %d\n", Fetch_ID());

	BASECLASS::Compute_CRC(crc);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    crc(static_cast<int>(AITaskID));crc(static_cast<int>(AITaskID>>32));crc(AITaskStarted);
	if (ModuleProvider) {
		crc(static_cast<int>(ModuleProvider));
		crc(static_cast<int>(ModuleProvider>>32));
	}
#endif
	crc(IsSuspended);
	crc(IsDifferent);
	crc(Balance);
	crc(OriginalBalance);

	if (Object != NULL) crc(Object->Fetch_ID());
	crc(SpecialItem);

	crc(House->Fetch_ID());
}

// FUNCTION: GAMEMD 0x004CA580
void FactoryClass::Detach(AbstractClass const * target, bool all)
{
	if (target == (AbstractClass *)Object) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (retiringLine!=this) GameExtensions::Battle::LineChange(*this,YR_B_DETACHED);
		if (Object && !ModuleProvider && !LineInterval && House && !House->Is_Human_Player())
			House->Clear_AI_Mobile_Request(Object->Techno_Type_Class());
		if ((Is_AI_Site() || GameExtensions::Core::Yard(*this)) && House && Object &&
			House->BuildStructure==Object->Techno_Type_Class()->Fetch_Heap_ID())
			House->BuildStructure=STRUCT_NONE;
		// A detached product must not leave a phantom running lane. Its
		// former price is not a second cancellation or refund.
		if (Object && SpecialItem==SUPER_NONE) {
			Production.Set_Rate(0);
			Production.Set_Stage(0);
			Balance=0;
			IsDifferent=IsSuspended=true;
		}
		if (!ModuleProvider && House && (!Rule->AllowParallelAIQueues || !House->Is_Human_Player())) House->Release_AI_Production(this);
#endif
		Object = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ProductionIndex::ProductChanged(*this);
#endif
	}
}

// FUNCTION: GAMEMD 0x004CA5A0
void FactoryClass::Resume_Queue(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Object != NULL || (Production.Fetch_Rate() && !IsSuspended)) return;

	// Only this idle lane can have a blocked front. Probe in place so failed
	// probes never rotate, copy or re-reserve the FIFO. An arbitrary later
	// item may be the first eligible one, even across different factories.
	if (!House) return;
	const TechnoTypeClass* blocked=nullptr;
	for (int offset=0; offset<QueuedObjects.Count();) {
		const auto* object=ProductionAPI::Engine::Orders::Queued(*this,offset);
		if (!object) return;
		if (object==blocked) { ++offset; continue; }
		if (GameExtensions::Preorder::Enabled(*House,*object)) {
			// This order owns its reservation. Check current ownership and
			// physical docks, not queued copies (including the candidate).
			const auto* air=object->Fetch_RTTI()==RTTI_AIRCRAFTTYPE ?
				static_cast<const AircraftTypeClass*>(object) : nullptr;
			if (House->Can_Build(object,false,false)<=0 ||
				(air && air->IsAirportBound && !GameExtensions::AirportExit::Proxy(air) &&
				 ProductionIndex::Pads(*House,nullptr)+GameExtensions::Lines::ReservedPads(*House)>=House->AirportDocks)) {
				blocked=object;
				++offset;
				continue;
			}
		}
		// Keep the reservation until Begin_Production returns. Its failure
		// path may delete an empty factory.
		if (object && House && GameExtensions::Core::Blocked(*House,*object)) return;
		GameExtensions::Battle::Promotion promotion(this,House,object);
		const int id = object->Fetch_Heap_ID();
		const bool started = id >= 0
			&& House->Begin_Production(object->Fetch_RTTI(), id, object->Naval, true) == PROD_OK;
		// An extension deferral leaves the original paid/queued intent
		// intact. All native rejection paths retain their original behavior.
		if (promotion.deferred && !started) return;
		ProductionAPI::Engine::Orders::Remove(*this, offset, *object);
		if (started) return;
	}
#else
	if (QueuedObjects.Count()) {
		if (Object == NULL && (!Production.Fetch_Rate() || IsSuspended)) {
			const TechnoTypeClass *object = QueuedObjects[0];
			QueuedObjects.Delete_Index(0);
			int id = object->Fetch_Heap_ID();
			if (id >= 0) {
				House->Begin_Production(object->Fetch_RTTI(), id, object->Naval, true);
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x004CA620
bool FactoryClass::Remove_From_Queue(const TechnoTypeClass *type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    return type && ProductionAPI::Engine::Orders::RemoveMatching(*this, *type, false).Removed;
#else
    return(QueuedObjects.Delete(type));
#endif
}

// FUNCTION: GAMEMD 0x004CA670
int FactoryClass::Total(const TechnoTypeClass *type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return (Object && Object->TClass == type) + (QueuedObjects.Count() ? ProductionIndex::Waiting(*this, type) : 0);
#else
	int total = 0;
	if (Object != NULL) {
		if (Object->TClass == type) {
			total++;
		}
	}

	for (int i = 0; i < QueuedObjects.Count(); i++) {
		if (QueuedObjects[i] == type) {
			total++;
		}
	}
	return(total);
#endif
}

// FUNCTION: GAMEMD 0x004CA6B0
bool FactoryClass::Is_Queued(const TechnoTypeClass *type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return QueuedObjects.Count() && ProductionIndex::Waiting(*this, type);
#else
	for (int i = 0; i < QueuedObjects.Count(); i++) {
		if (type == QueuedObjects[i]) {
			return(true);
		}
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x004CA6E0
void Recalc_House_Factories(HouseClass *house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (house) ProductionIndex::Retime(*house);
#else
	for (int i = 0; i < Factories.Count(); i++) {
		FactoryClass *fptr = Factories[i];
		if (fptr->Get_House() == house) {
			int rate = fptr->Build_Rate();
			fptr->Production.Adjust_Rate(rate);
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x004CA750
// FactoryClass::Fetch_RTTI

// FUNCTION: GAMEMD 0x004CA760
// FactoryClass::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x004CA770
// ??_GFactoryClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004CA890
// ?Clear@?$DynamicVectorClass@PBVTechnoTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x004CA8C0
// ?ID@?$DynamicVectorClass@PBVTechnoTypeClass@@@@UAEHPBQBVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x004CA8E0
// ?GetItem@?$VectorClass@PBVTechnoTypeClass@@@@UBEPBVTechnoTypeClass@@H@Z

// TEMPLATE: GAMEMD 0x004CA8F0
// ??8?$VectorClass@PBVTechnoTypeClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x004CA930
// ?Resize@?$VectorClass@PBVTechnoTypeClass@@@@UAE_NHPBQBVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x004CA9E0
// ?Clear@?$VectorClass@PBVTechnoTypeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x004CAA10
// ?ID@?$VectorClass@PBVTechnoTypeClass@@@@UAEHABQBVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x004CAA50
// ?ID@?$VectorClass@PBVTechnoTypeClass@@@@UAEHPBQBVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x004CAA70
// ?Resize@?$DynamicVectorClass@PBVTechnoTypeClass@@@@UAE_NHPBQBVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x004CAB20
// ?ID@?$DynamicVectorClass@PBVTechnoTypeClass@@@@UAEHABQBVTechnoTypeClass@@@Z
// SYNTHETIC: GAMEMD 0x004CAB50
// ??_G?$VectorClass@PBVTechnoTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x004CABA0
// ??_G?$DynamicVectorClass@PBVTechnoTypeClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004CABF0
// ??0?$VectorClass@PBVTechnoTypeClass@@@@QAE@HPBQBVTechnoTypeClass@@@Z

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace YR::Common::Production::Engine {
// Derive deadlines from the existing native timer. OnHold can also mean
// a rejected counter invoice, and neither kind of refusal changes the
// retry interval. Core billing is frame-based. A local line bills itself.
int Orders::ClockDelay(FactoryClass const& f, bool afterTick)
{
    using Schedule = YR::ECS::FactorySchedule;
    if (!f.House || f.LineInterval) return Schedule::Sleep;
    if (!f.Object && f.SpecialItem == SUPER_NONE) {
        // A reserved preorder has no production timer. Preserve the stagger
        // used by AI() without visiting every idle factory on every frame.
        if (!f.QueuedObjects.Count() || !f.House->Is_Human_Player()) return Schedule::Sleep;
        const int phase = (unsigned(Frame) + unsigned(f.Fetch_ID())) % 15;
        return phase || afterTick ? 15 - phase : 0;
    }
    if (GameExtensions::Core::Fabricating(f))
        return f.IsSuspended || f.CorePlacement == 1 || GameExtensions::Core::AwaitingExit(f) ||
            f.Production.Fetch_Stage() == FactoryClass::STEP_COUNT ? Schedule::Sleep : 0;
    if (f.Production.Fetch_Stage() == FactoryClass::STEP_COUNT)
        return f.Object ? 0 : Schedule::Sleep; // One automatic-delivery check, including after restore.
    if (!f.Is_Building()) return Schedule::Sleep;
    const int left = f.Production.Timer.Value();
    // A stopped timer with a nonzero remainder cannot expire. Never
    // interpret a malformed saved remainder as a scheduler sentinel.
    return left < 0 || (left && !f.Production.Timer.Is_Active()) ? Schedule::Sleep : left;
}

void Orders::AdjustRate(FactoryClass& f)
{
    // Start installs a fresh rate after a pause. Active orders keep the
    // current installment's deadline, even when the grid changes mid-step.
    if (!f.Object || !f.Is_Building() || f.LineInterval || GameExtensions::Core::Fabricating(f)) return;
    FactoryTurn::Rate sample(&f);
    if (!sample.Live()) return;
    const int rate=f.Build_Rate();
    if (sample.Live()) f.Production.Adjust_Rate(rate);
}

Phase Orders::State(FactoryClass &f)
{
    if (f.Has_Completed()) return Phase::Ready;
    if (f.Is_Building()) return Phase::Running;
    if (f.Object || f.SpecialItem != SUPER_NONE) return Phase::Suspended;
    return f.QueuedObjects.Count() ? Phase::Queued : Phase::Empty;
}

TechnoTypeClass const *Orders::Queued(FactoryClass const &f, int offset)
{
    return unsigned(offset) < unsigned(f.QueuedObjects.Count()) ? f.QueuedObjects[offset] : nullptr;
}

bool Orders::Enqueue(FactoryClass &f, TechnoTypeClass const &type)
{
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE) {
        const auto& building = static_cast<const BuildingTypeClass&>(type);
        if (!f.House || f.Has_Completed() ||
            (!GameExtensions::QueueBuildings() && (f.Object || !GameExtensions::Preorder::Enabled(*f.House,type))) ||
            f.House->Fetch_Factory(RTTI_BUILDINGTYPE, type.Naval, building.BuildCat) != &f) return false;
    }
    if (!f.House ||
        f.QueuedObjects.Count() >= Rule->MaximumQueuedObjects ||
        Limit(*f.House, type) != Reason::Allowed || !f.QueuedObjects.Add(&type)) return false;
    ProductionIndex::AdjustQueue(f, type, 1);
    return true;
}

Cancellation Orders::Remove(FactoryClass &f, int offset, TechnoTypeClass const &expected)
{
    if (Queued(f, offset) != &expected) return {};
    if (!f.QueuedObjects.Delete_Index(offset)) return {};
    ProductionIndex::AdjustQueue(f, expected, -1);
    return {1, 0};
}

Cancellation Orders::RemoveMatching(FactoryClass &f, TechnoTypeClass const &type, bool all)
{
    auto &queue = f.QueuedObjects;
    if (!f.Is_Queued(&type)) return {};
    const int first = queue.ID(&type);
    if (first < 0) return {};
    if (!all) return Remove(f, first, type);
    // Only on batch cancellation. After the first match each remaining
    // waiting slot must be classified once to preserve FIFO without an
    // auxiliary index or the repeated shifts of Delete_Index.
    const int count = queue.Count();
    int kept = first;
    for (int i = first + 1; i < count; ++i)
        if (queue[i] != &type) queue[kept++] = queue[i];
    queue.Set_Active(kept);
    ProductionIndex::AdjustQueue(f, type, kept - count);
    return {count - kept, 0};
}

Cancellation Orders::Cancel(FactoryClass &f)
{
    int refund = 0;
    return f.Cancel_Current(refund) ? Cancellation{1, refund} : Cancellation{};
}

bool Orders::Pause(FactoryClass &f, bool manual)
{
    return f.Is_Building() && f.Suspend(manual);
}

StartResult Orders::TryStart(FactoryClass &f, bool onHold)
{
    if (!f.House || (!f.Object && f.SpecialItem == SUPER_NONE) || !f.IsSuspended || f.Is_Finished())
        return StartResult::Rejected;
    {
        FactoryTurn::Rate sample(&f);
        if (!sample.Live()) return StartResult::Rejected;
        f.IsSuspended = false;
        const int rate=f.Build_Rate();
        if (!sample.Live()) return StartResult::Rejected;
        f.Production.Set_Rate(rate);
    }
    ProductionIndex::ClockChanged(f);
    // Legacy Start arms production even when the first payment must wait.
    if (f.House->Available_Money() < f.Cost_Per_Tick()) {
        FactoryTurn::Invoice invoice(&f);
        const auto cash = Cash_Order(f.Object);
        if (!invoice.Live() || f.IsSuspended) return StartResult::Rejected;
        if (!cash || !cash->free_order) return StartResult::WaitingForFunds;
    }
    f.IsOnHold = true;
    return onHold && Pause(f, true) ? StartResult::Held : StartResult::Started;
}

int Orders::Exit(FactoryClass& f,TechnoClass& site,TechnoClass*& product)
{
    if (!product || f.Object!=product) return 1;
    const auto* order=product->Techno_Type_Class();
    auto* target=GameExtensions::AirportExit::Proxy(order);
    if (!target) return site.Exit_Object(product,CELL_NONE);
    if (!product->IsInLimbo || !product->House || product->House!=site.House ||
        site.Fetch_RTTI()!=RTTI_BUILDING || !f.Has_Completed()) return 1;
    // Keep the paid order intact until the jumpjet actually leaves the pad.
    // No temporary product survives a retry or enters a saved queue.
    ++ScenarioInit;
    auto* replacement=static_cast<TechnoClass*>(target->Create_One_Of(product->House));
    --ScenarioInit;
    if (!replacement) return 1;
    // ThisIsAJumpjet hands the paid aircraft order to a new UnitClass.
    // Carry its earned rank across the handoff without demoting the target.
    if (target->IsTrainable && replacement->Veterancy.Experience < product->Veterancy.Experience)
        replacement->Veterancy = product->Veterancy;
    const bool placed=GameExtensions::AirportExit::ReleaseProxy(static_cast<BuildingClass&>(site),*replacement,*order)==2;
    auto* discard=placed ? product : replacement;
    if (placed) {
        // Proxy handoff replaces the aircraft type in this order with a Unit.
        // Retire the original AI aircraft request while its identity is known.
        if (!f.ModuleProvider && !f.LineInterval && f.House && !f.House->Is_Human_Player())
            f.House->Clear_AI_Mobile_Request(order);
        f.Object=product=replacement;
        ProductionIndex::ProductChanged(f);
        GameExtensions::Battle::LineChange(f,YR_B_REPLACED);
    }
    {
        ++ScenarioInit;
        YR::Common::Engine::AbandonScope abandoned(discard);
        delete discard;
        --ScenarioInit;
    }
    return placed ? 2 : 1;
}

Delivery Orders::Deliver(FactoryClass &f)
{
    // Only the successful exit/placement path calls Completed. A blocked
    // exit retains the paid product. Clones never occupy this factory slot.
    if (!f.Has_Completed()) return Delivery::Pending;
    auto kind = Delivery::Special;
    if (f.Object) {
        kind = Delivery::Mobile;
        if (f.Object->Fetch_RTTI() == RTTI_BUILDING) {
            auto *type = static_cast<BuildingTypeClass const *>(f.Object->Class_Of());
            kind = type->PowersUpBuilding[0] || GameExtensions::Units::Universal(type->Name())
                ? Delivery::Upgrade : Delivery::Building;
        }
        if (kind==Delivery::Mobile || kind==Delivery::Building) GameExtensions::Control::Produced(*f.Object,f.House);
        if (GameExtensions::Counters::Active(YR_CT_PRODUCED) && f.Object->Techno_Type_Class())
            GameExtensions::Counters::Run(YR_CT_PRODUCED,f.House,f.Object->Techno_Type_Class()->Name(),f.Object,nullptr,1);
        if (!f.ModuleProvider && f.House && (!Rule->AllowParallelAIQueues || !f.House->Is_Human_Player())) f.House->Release_AI_Production(&f);
        GameExtensions::Battle::LineChange(f,YR_B_EXITED);
        f.Object = nullptr;
        ProductionIndex::ProductChanged(f);
    } else {
        f.SpecialItem = SUPER_NONE;
    }
    f.IsSuspended = f.IsDifferent = true;
    f.Production.Set_Stage(0);
    f.Production.Set_Rate(0);
    if (kind == Delivery::Special) ProductionIndex::ClockChanged(f);
    return kind;
}
}
#endif
