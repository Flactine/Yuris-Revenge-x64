// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"

#include "utracker.h"

#include <math.h>
#include <winsock.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include <new>
#endif

// FUNCTION: GAMEMD 0x00748FD0
UnitTrackerClass::UnitTrackerClass(void)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	UnitCount = 512;
	Clear_Unit_Total();
	InNetworkFormat = 0;
#endif
}

// FUNCTION: GAMEMD 0x00749010
UnitTrackerClass::~UnitTrackerClass(void)
{
}

// FUNCTION: GAMEMD 0x00749020
void UnitTrackerClass::Increment_Unit_Total(int unit_type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(unit_type) < unsigned(Get_Unit_Count())) {
#else
	if (unit_type < UnitCount) {
#endif
		UnitTotals[unit_type]++;
	}
}

// FUNCTION: GAMEMD 0x00749040
void UnitTrackerClass::Decrement_Unit_Total(int unit_type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(unit_type) < unsigned(Get_Unit_Count())) {
#else
	if (unit_type < UnitCount) {
#endif
		UnitTotals[unit_type]--;
	}
}

// FUNCTION: GAMEMD 0x00749060
void UnitTrackerClass::Populate_Unit_Count(int count)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	UnitTotals.assign(count > 0 ? count : 0, 0);
	InNetworkFormat = 0;
#else
	UnitCount = 512;
	Clear_Unit_Total();
	UnitCount = count;
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Same serialized element bound as the house's quantity vectors. Never
// deserialize the allocation or length held in the raw native image.
HRESULT UnitTrackerClass::Save(IStream* stream) const
{
	if (UnitTotals.size() > 1048576 || InNetworkFormat) return STG_E_INVALIDHEADER;
	const int count = Get_Unit_Count();
	HRESULT hr = Write_Exact(stream, &count, sizeof(count));
	if (FAILED(hr) || !count) return hr;
	return Write_Exact(stream, UnitTotals.data(), ULONG(count * sizeof(int)));
}

HRESULT UnitTrackerClass::Load(IStream* stream)
{
	int count = 0;
	HRESULT hr = Read_Exact(stream, &count, sizeof(count));
	if (FAILED(hr)) return hr;
	if (unsigned(count) > 1048576u) return STG_E_INVALIDHEADER;
	try {
		std::vector<int> restored(count);
		if (count && FAILED(hr = Read_Exact(stream, restored.data(), ULONG(count * sizeof(int))))) return hr;
		UnitTotals.swap(restored);
		InNetworkFormat = 0;
		return S_OK;
	} catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
}
#endif

// FUNCTION: GAMEMD 0x007490A0
int UnitTrackerClass::Get_Unit_Total(void)
{
	int total = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	for (int i = 0, count = Get_Unit_Count(); i < count; i++) {
#else
	for (int i = 0; i < UnitCount; i++) {
#endif
		total += UnitTotals[i];
	}
	return total;
}

// FUNCTION: GAMEMD 0x007490C0
int * UnitTrackerClass::Get_All_Totals(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return UnitTotals.data();
#else
	return UnitTotals;
#endif
}

// FUNCTION: GAMEMD 0x007490D0
void UnitTrackerClass::Clear_Unit_Total(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	for (int i = 0, count = Get_Unit_Count(); i < count; i++) {
#else
	for (int i = 0; i < UnitCount; i++) {
#endif
		UnitTotals[i] = 0;
	}
}

// FUNCTION: GAMEMD 0x00749100
void UnitTrackerClass::To_Network_Format(void)
{
	if (!InNetworkFormat) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		for (int i = 0, count = Get_Unit_Count(); i < count; i++) {
#else
		for (int i = 0; i < UnitCount; i++) {
#endif
			UnitTotals[i] = htonl(UnitTotals[i]);
		}
	}
	InNetworkFormat = 1;
}

// FUNCTION: GAMEMD 0x00749150
void UnitTrackerClass::To_PC_Format(void)
{
	if (InNetworkFormat) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		for (int i = 0, count = Get_Unit_Count(); i < count; i++) {
#else
		for (int i = 0; i < UnitCount; i++) {
#endif
			UnitTotals[i] = ntohl(UnitTotals[i]);
		}
	}
	InNetworkFormat = 0;
}
