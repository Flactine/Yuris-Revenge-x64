// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "win.h"
#include <vector>
struct IStream;
#endif

class NoInitClass;

class UnitTrackerClass
{
	public:
		UnitTrackerClass(void);
		UnitTrackerClass(NoInitClass const &) {}
		~UnitTrackerClass(void);

		void Increment_Unit_Total(int unit_type);
		void Decrement_Unit_Total(int unit_type);
		void Clear_Unit_Total(void);
		void Populate_Unit_Count(int count);

		int Get_Unit_Total(void);
		int * Get_All_Totals(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int Get_Unit_Count() const { return static_cast<int>(UnitTotals.size()); }
		void ReleaseStorage() { std::vector<int>().swap(UnitTotals); InNetworkFormat = 0; }
		HRESULT Save(IStream* stream) const;
		HRESULT Load(IStream* stream);
#else
		int Get_Unit_Count(void) { return(UnitCount); };
#endif

		void To_Network_Format(void);
		void To_PC_Format(void);

	private:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Owned by the house. NoInit reconstructs empty storage over a native image.
		std::vector<int> UnitTotals;
		int InNetworkFormat{};
#else
		int UnitTotals[512];
		int UnitCount;
		int InNetworkFormat;
#endif
};
