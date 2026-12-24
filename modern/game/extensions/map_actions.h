// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class TActionClass;
class TriggerClass;

namespace GameExtensions::MapActions {
bool Available();
bool Execute(const TActionClass& entry, TriggerClass* trigger);

// MISSION_DECONSTRUCTION saves Status and ArchiveTarget. Distinguish an
// accepted scripted pack order from sales and manual orders, even after load.
// Native phases are 0..2 and the prepaid sale path owns 3..4.
enum PackPhase : int { PackInitial = 5, PackHolding, PackDuring };
inline bool Packing(int status) { return status >= PackInitial && status <= PackDuring; }
// Explicit sale of a deployable building. Only meaningful in the
// current deconstruction mission. Keep payment in the saved phase.
enum SalePhase : int { SaleInitial = 8, SaleHolding, SaleDuring, SaleHoldingPaid, SaleDuringPaid };
inline bool Selling(int status) { return status >= SaleInitial && status <= SaleDuringPaid; }
inline bool PaidSale(int status) { return status == SaleHoldingPaid || status == SaleDuringPaid; }
}
