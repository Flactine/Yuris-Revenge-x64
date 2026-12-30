// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "swizzle.h"
#include "vector.h"
#include <new>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persistence/reference_kind.h"
#endif

SwizzleManagerClass Swizzler;

// SYNTHETIC: GAMEMD 0x006CF070 SYMBOL
// _$E4

// SYNTHETIC: GAMEMD 0x006CF0F0 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x006CF180
SwizzleManagerClass::SwizzleManagerClass(void)
{
	RequestTable.Set_Growth_Step(1000);
	PointerTable.Set_Growth_Step(1000);
}

// FUNCTION: GAMEMD 0x006CF1D0
SwizzleManagerClass::~SwizzleManagerClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Discard();
#else
	Process_Tables();
#endif
}

// FUNCTION: GAMEMD 0x006CF230
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Reset(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return ResolveChecked(nullptr);
}

HRESULT SwizzleManagerClass::ResolveChecked(bool (*validate)(), bool (*extra)(const void *),
	const void *context)
{
	HRESULT result = FAILED(Status) ? Status : Process_Tables();
	if (SUCCEEDED(result) && ((validate && !validate()) || (extra && !extra(context)))) {
		// The validator reads the fixed-up graph without modifying it. On
		// rejection every slot must be cleared before any owner is destroyed.
		for (int i = 0; i < RequestTable.Count(); ++i) {
			*static_cast<void **>(RequestTable[i].Pointer) = nullptr;
		}
		result = STG_E_INVALIDHEADER;
	}
	if (FinishObjectLinks) {
		auto finish = FinishObjectLinks;
		FinishObjectLinks = nullptr;
		finish(SUCCEEDED(result));
	}
	Discard();
	return result;
}
#else
	Process_Tables();
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void SwizzleManagerClass::Discard(void)
{
	if (FinishObjectLinks) {
		auto finish = FinishObjectLinks;
		FinishObjectLinks = nullptr;
		finish(false);
	}
	RequestTable.Clear();
	PointerTable.Clear();
	Status = S_OK;
#else
	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x006CF240
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Swizzle(void **pointer)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Request(pointer, -1);
}

HRESULT SwizzleManagerClass::Request(void **pointer, int type)
{
#endif
	if (pointer == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return(Status = E_POINTER);
#else
		return(E_POINTER);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SwizzleID id = reinterpret_cast<SwizzleID>(*pointer);
#else
	LONG id = LONG(*pointer);
#endif
	if (!id) {
		return(S_OK);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	*pointer = nullptr;
	try {
		if (!RequestTable.Add({id, pointer, type})) return Fail(E_OUTOFMEMORY);
	} catch (const std::bad_alloc &) { return Fail(E_OUTOFMEMORY); }
#else
	SwizzlePointerClass pair(id, pointer);
	RequestTable.Add(pair);
	*pointer = NULL;
#endif

	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CF2C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Here_I_Am(SwizzleID id, void *pointer)
{
	return Announce(id, pointer, -1);
}

HRESULT SwizzleManagerClass::Announce(SwizzleID id, void *pointer, int type)
#else
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Here_I_Am(LONG id, void *pointer)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (id == 0 || pointer == NULL) {
		return(Status = E_INVALIDARG);
	}
#endif
	SwizzlePointerClass pair;
	pair.Pointer = pointer;
	pair.ID = id;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	pair.Type = type;
	try {
		if (!PointerTable.Add(pair)) return Fail(E_OUTOFMEMORY);
	} catch (const std::bad_alloc &) { return Fail(E_OUTOFMEMORY); }
#else
	PointerTable.Add(pair);
#endif

	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CF320
int __cdecl ptr_compare_func(const void *ptr1, const void *ptr2)
{
	const SwizzlePointerClass *p1 = static_cast<const SwizzlePointerClass *>(ptr1);
	const SwizzlePointerClass *p2 = static_cast<const SwizzlePointerClass *>(ptr2);

	if (p1->ID == p2->ID) {
		return(0);
	}
	if (p1->ID < p2->ID) {
		return(-1);
	}
	return(1);
}

// FUNCTION: GAMEMD 0x006CF350
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT SwizzleManagerClass::Process_Tables(void)
#else
void SwizzleManagerClass::Process_Tables(void)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (PointerTable.Count() > 1) {
		qsort(&PointerTable[0], PointerTable.Count(), sizeof(SwizzlePointerClass), ptr_compare_func);
	}
	if (RequestTable.Count() > 1) {
		qsort(&RequestTable[0], RequestTable.Count(), sizeof(SwizzlePointerClass), ptr_compare_func);
	}
	for (int i = 1; i < PointerTable.Count(); ++i) {
		// The legacy untyped interface permits identical aliases. A native
		// object ID must be announced by exactly one object record.
		if (PointerTable[i - 1].ID == PointerTable[i].ID &&
			(PointerTable[i - 1].Type != -1 || PointerTable[i].Type != -1 ||
			 PointerTable[i - 1].Pointer != PointerTable[i].Pointer)) {
			return E_INVALIDARG;
#else
	if (RequestTable.Count() != 0) {
		if (PointerTable.Count() > 0) {
			qsort(&PointerTable[0], PointerTable.Count(), sizeof(SwizzlePointerClass), ptr_compare_func);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	}

	// Validate every reference before publishing any restored addresses.
	int mapping = 0;
    int claimed = -1;
	for (int i = 0; i < RequestTable.Count(); ++i) {
		while (mapping < PointerTable.Count() && PointerTable[mapping].ID < RequestTable[i].ID) {
			++mapping;
#else
		if (RequestTable.Count() > 0) {
			qsort(&RequestTable[0], RequestTable.Count(), sizeof(SwizzlePointerClass), ptr_compare_func);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (mapping == PointerTable.Count() || PointerTable[mapping].ID != RequestTable[i].ID) {
			return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
		}
        const int expected = RequestTable[i].Type;
        if (!NativeSave::AcceptsReference(expected, PointerTable[mapping].Type)) return DISP_E_TYPEMISMATCH;
        // Requests are grouped by saved ID. Ordinary aliases may interleave,
        // but two exclusive owners of the same record are never valid.
        if (NativeSave::ExclusiveReference(expected)) {
            if (mapping == claimed) return STG_E_INVALIDHEADER;
            claimed = mapping;
#else

		int pointer_count = PointerTable.Count();
		SwizzlePointerClass *pointer_entry = &PointerTable[0];

		int request_count = RequestTable.Count();
		SwizzlePointerClass *request_entry = &RequestTable[0];

		while (request_count > 0) {
			LONG req_id = request_entry->ID;
			LONG ptr_id = pointer_entry->ID;

			if (req_id == ptr_id) {
				LONG *ptr = (LONG *)request_entry->Pointer;
				*ptr = (LONG)pointer_entry->Pointer;

				request_entry++;
				request_count--;
				continue;
			}

			while (req_id > ptr_id) {
				pointer_entry++;
				pointer_count--;
				ptr_id = pointer_entry->ID;
			}

			ptr_id = pointer_entry->ID;

			if (req_id != ptr_id) {
				volatile int div_zero = 0;
				div_zero = 1 / div_zero;
			}
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#else

		RequestTable.Clear();
		PointerTable.Clear();
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	mapping = 0;
	for (int i = 0; i < RequestTable.Count(); ++i) {
		while (PointerTable[mapping].ID < RequestTable[i].ID) {
			++mapping;
		}
		*static_cast<void **>(RequestTable[i].Pointer) = PointerTable[mapping].Pointer;
	}
	return S_OK;
#endif
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#else

#endif
// FUNCTION: GAMEMD 0x006CF410
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Get_Save_Size(int *size)
{
	if (size == NULL) {
		return(E_POINTER);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	*size = sizeof(SwizzleID);
#else
	*size = sizeof(int);
#endif
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CF430
LONG STDMETHODCALLTYPE SwizzleManagerClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	if (ppvObject == NULL) {
		return(E_POINTER);
	}

	if ( riid != IID_ISwizzle && riid != IID_IUnknown) {
		return(E_NOINTERFACE);
	}

	*ppvObject = reinterpret_cast<ISwizzle *>(this);

	reinterpret_cast<IUnknown *>(*ppvObject)->AddRef();
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CF490
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Fetch_Swizzle_ID(void *pointer, SwizzleID *id)
#else
HRESULT STDMETHODCALLTYPE SwizzleManagerClass::Fetch_Swizzle_ID(void *pointer, LONG *id)
#endif
{
	if (pointer != NULL && id != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		*id = reinterpret_cast<SwizzleID>(pointer);
#else
		*id = (LONG)pointer;
#endif
		return(S_OK);
	}

	return(E_POINTER);
}

// FUNCTION: GAMEMD 0x006CF4B0
// SwizzleManagerClass::AddRef
// FUNCTION: GAMEMD 0x006CF4C0
// SwizzleManagerClass::Release
// FUNCTION: GAMEMD 0x006CF4D0
// SwizzleManagerClass::Save_Interface
// FUNCTION: GAMEMD 0x006CF4E0
// SwizzleManagerClass::Load_Interface

// TEMPLATE: GAMEMD 0x006CF4F0
// ?Clear@?$DynamicVectorClass@VSwizzlePointerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006CF520
// ?ID@?$DynamicVectorClass@VSwizzlePointerClass@@@@UAEHPBVSwizzlePointerClass@@@Z
// TEMPLATE: GAMEMD 0x006CF540
// ?GetItem@?$VectorClass@VSwizzlePointerClass@@@@UBE?AVSwizzlePointerClass@@H@Z
// TEMPLATE: GAMEMD 0x006CF720
// ?Resize@?$DynamicVectorClass@VSwizzlePointerClass@@@@UAE_NHPBVSwizzlePointerClass@@@Z
// TEMPLATE: GAMEMD 0x006CF820
// ?ID@?$DynamicVectorClass@VSwizzlePointerClass@@@@UAEHABVSwizzlePointerClass@@@Z
// SYNTHETIC: GAMEMD 0x006CF8A0
// ??_G?$DynamicVectorClass@VSwizzlePointerClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x006CF560
// ??8?$VectorClass@VSwizzlePointerClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x006CF5A0
// ?Resize@?$VectorClass@VSwizzlePointerClass@@@@UAE_NHPBVSwizzlePointerClass@@@Z
// TEMPLATE: GAMEMD 0x006CF690
// ?Clear@?$VectorClass@VSwizzlePointerClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x006CF6C0
// ?ID@?$VectorClass@VSwizzlePointerClass@@@@UAEHABVSwizzlePointerClass@@@Z
// TEMPLATE: GAMEMD 0x006CF700
// ?ID@?$VectorClass@VSwizzlePointerClass@@@@UAEHPBVSwizzlePointerClass@@@Z
// SYNTHETIC: GAMEMD 0x006CF850
// ??_G?$VectorClass@VSwizzlePointerClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x006CF8F0
// ??0?$VectorClass@VSwizzlePointerClass@@@@QAE@HPBVSwizzlePointerClass@@@Z
