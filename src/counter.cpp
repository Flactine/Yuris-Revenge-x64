// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "counter.h"
#include <comdef.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include <utility>
#endif

// FUNCTION: GAMEMD 0x0049F9B0
CounterClass::CounterClass(void)
{
	TotalCount = 0;
}

// FUNCTION: GAMEMD 0x0049F9D0
CounterClass::~CounterClass(void)
{
}

// FUNCTION: GAMEMD 0x0049FA00
int CounterClass::Increment(int index)
{
	if (Reserve(index)) {
		++Vector[index];
		++TotalCount;
		return(Vector[index]);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0049FA70
int CounterClass::Decrement(int index)
{
	if (Reserve(index)) {
		--Vector[index];
		--TotalCount;
		return(Vector[index]);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0049FAE0
int CounterClass::Value(int index) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Peek(index);
#else
	if (const_cast<CounterClass *>(this)->Reserve(index)) {
		return(Vector[index]);
	}
	return(0);
#endif
}

// FUNCTION: GAMEMD 0x0049FB40
void CounterClass::Clear(void)
{
	for (int i = 0; i < VectorMax; ++i) {
		Vector[i] = int(0);
	}
	TotalCount = 0;
}

// FUNCTION: GAMEMD 0x0049FB60
int CounterClass::Total(void) const
{
	return(TotalCount);
}

// FUNCTION: GAMEMD 0x0049FB70
HRESULT CounterClass::Save(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (VectorMax < 0 || VectorMax > 1048576) return STG_E_INVALIDHEADER;
	HRESULT result = Write_Exact(stream, &TotalCount, sizeof(TotalCount));
	if (FAILED(result)) return result;
	result = Write_Exact(stream, &VectorMax, sizeof(VectorMax));
	if (FAILED(result) || !VectorMax) return result;
	return Write_Exact(stream, Vector, ULONG(VectorMax * sizeof(int)));
#else
	HRESULT hr = stream->Write(&TotalCount, sizeof(TotalCount), NULL);
	if (SUCCEEDED(hr)) {
		int count = VectorMax;
		hr = stream->Write(&count, sizeof(count), NULL);
		if (SUCCEEDED(hr)) {
			for (int index = 0; index < count; index++) {
				hr = stream->Write(&Vector[index], sizeof(int), NULL);
				if (FAILED(hr)) {
					return(hr);
				}
			}
			return(0);
		}
	}
	return(hr);
#endif
}

// FUNCTION: GAMEMD 0x0049FBE0
HRESULT CounterClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CounterClass staged;
	HRESULT result = Read_Exact(stream, &staged.TotalCount, sizeof(int));
	if (FAILED(result)) return result;
	int count;
	if (FAILED(result = Read_Object_Count(stream, count))) return result;
	if (count) {
		try {
			if (!staged.Resize(count)) return E_OUTOFMEMORY;
		} catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
		result = Read_Exact(stream, staged.Vector, ULONG(count * sizeof(int)));
		if (FAILED(result)) return result;
	}
	std::swap(Vector, staged.Vector);
	std::swap(VectorMax, staged.VectorMax);
	std::swap(IsAllocated, staged.IsAllocated);
	TotalCount = staged.TotalCount;
	return S_OK;
#else
	new (this) CounterClass;

	HRESULT result = stream->Read(&TotalCount, sizeof(TotalCount), NULL);
	if (SUCCEEDED(result)) {
		int count;
		result = stream->Read(&count, sizeof(count), NULL);
		if (SUCCEEDED(result)) {
			if (!Resize(count)) {
				return(8);
			}
			for (int index = 0; index < count; index++) {
				result = stream->Read(&Vector[index], sizeof(int), NULL);
				if (FAILED(result)) {
					return(result);
				}
			}
			return(S_OK);
		}
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x0049FC80
bool CounterClass::Reserve(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index < 0 || index > INT_MAX - GROWTH_STEP) return false;
#endif
	if (index < VectorMax) {
		return(true);
	}

	int oldmax = VectorMax;
	if (Resize(index + GROWTH_STEP)) {
		for (int i = oldmax; i < VectorMax; i++) {
			Vector[i] = int(0);
		}
		return(true);
	}
	return(false);
}

// SYNTHETIC: GAMEMD 0x0049FCE0
// ??_GCounterClass@@UAEPAXI@Z
