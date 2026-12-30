// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "swizzle.h"
#include <vector>
#include <new>
#include <cstring>

inline HRESULT Read_Exact(IStream *stream, void *buffer, ULONG size)
{
	if (!stream || (!buffer && size)) return E_POINTER;
	ULONG read = 0;
	HRESULT result = stream->Read(buffer, size, &read);
	return FAILED(result) ? result : (read == size ? S_OK : STG_E_READFAULT);
}

inline HRESULT Write_Exact(IStream *stream, const void *buffer, ULONG size)
{
	if (!stream || (!buffer && size)) return E_POINTER;
	ULONG written = 0;
	HRESULT result = stream->Write(buffer, size, &written);
	return FAILED(result) ? result : (written == size ? S_OK : STG_E_WRITEFAULT);
}

// Same on-stream contract as OleSaveToStream, with an exact CLSID write.
inline HRESULT Save_Embedded_Object(IStream *stream, IUnknown *object)
{
	if (!stream || !object) return E_POINTER;
	IPersistStreamPtr persist;
	HRESULT result = object->QueryInterface(IID_IPersistStream, (void **)&persist);
	if (FAILED(result) || !persist) return FAILED(result) ? result : E_NOINTERFACE;
	CLSID id{};
	result = persist->GetClassID(&id);
	if (result != S_OK) return FAILED(result) ? result : E_FAIL;
	if (FAILED(result = Write_Exact(stream, &id, sizeof(id)))) return result;
	result = persist->Save(stream, TRUE);
	return result == S_OK || FAILED(result) ? result : STG_E_WRITEFAULT;
}

inline HRESULT Read_Object_Count(IStream *stream, int &count)
{
	count = 0;
	HRESULT result = Read_Exact(stream, &count, sizeof(count));
	if (FAILED(result)) return result;
	return count >= 0 && count <= 1048576 ? S_OK : STG_E_INVALIDHEADER;
}

inline HRESULT Write_Native_Object(IStream *stream, const void *object, ULONG size)
{
	if (!object || !size) return E_INVALIDARG;
	SwizzleID id = reinterpret_cast<SwizzleID>(object);
	HRESULT result = Write_Exact(stream, &id, sizeof(id));
	return FAILED(result) ? result : Write_Exact(stream, object, size);
}

inline HRESULT Read_Object_Image(IStream *stream, void *object, ULONG size)
{
	if (!object || !size || size > 64 * 1024 * 1024) return E_INVALIDARG;
	try {
		std::vector<unsigned char> image(size);
		HRESULT result = Read_Exact(stream, image.data(), size);
		if (SUCCEEDED(result)) std::memcpy(object, image.data(), size);
		return result;
	} catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
}

inline HRESULT Read_Native_Object(IStream *stream, void *object, ULONG size, int type = -1)
{
	if (!object || !size || size > 64 * 1024 * 1024) return E_INVALIDARG;
	SwizzleID id = 0;
	HRESULT result = Read_Exact(stream, &id, sizeof(id));
	if (FAILED(result)) return result;
	if (!id) return STG_E_INVALIDHEADER;
	try {
		std::vector<unsigned char> image(size);
		result = Read_Exact(stream, image.data(), size);
		if (FAILED(result)) return result;
		result = Swizzler.Announce(id, object, type);
		if (FAILED(result)) return result;
		std::memcpy(object, image.data(), size);
		return S_OK;
	} catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
}

template<class T>
HRESULT Save_Object_Vector(IStream *stream, const DynamicVectorClass<T> &list)
{
	int count = list.Count();
	if (count < 0 || count > 1048576) return STG_E_INVALIDHEADER;
	HRESULT result = Write_Exact(stream, &count, sizeof(count));
	if (FAILED(result)) return result;
	for (int i = 0; i < count; ++i) {
		if (!list[i]) return E_POINTER;
		IPersistStream *persist = nullptr;
		result = list[i]->QueryInterface(IID_IPersistStream, reinterpret_cast<void **>(&persist));
		if (FAILED(result)) return result;
		if (!persist) return E_NOINTERFACE;
		result = OleSaveToStream(persist, stream);
		persist->Release();
		if (FAILED(result)) return result;
	}
	return S_OK;
}

// Native vectors use contiguous element images. A single bounded transfer
// avoids incremental growth, element copies and repeated COM calls.
template<class List>
HRESULT Save_Native_Vector(IStream *stream, const List &list)
{
	int count = list.Count();
	if (count < 0 || count > 1048576) return STG_E_INVALIDHEADER;
	HRESULT result = Write_Exact(stream, &count, sizeof(count));
	if (FAILED(result) || !count) return result;
	return Write_Exact(stream, &list[0], ULONG(count * sizeof(list[0])));
}

template<class T>
HRESULT Load_Native_Vector(IStream *stream, DynamicVectorClass<T> &list)
{
	list.Clear();
	int count;
	HRESULT result = Read_Object_Count(stream, count);
	if (FAILED(result) || !count) return result;
	try {
		if (!list.Resize(count)) return E_OUTOFMEMORY;
	} catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
	result = Read_Exact(stream, &list[0], ULONG(count * sizeof(T)));
	if (FAILED(result)) list.Clear();
	else list.Set_Active(count);
	return result;
}

template<class List>
HRESULT Save_Reference_Vector(IStream *stream, const List &list)
{
	return Save_Native_Vector(stream, list);
}

template<class T>
HRESULT Swizzle_Slots(T **slots, int count, bool required = false, int expected = -1)
{
	// Each restored pointer needs its own stable destination in the fixup table.
	for (int i = 0; i < count; ++i) {
		if (required && !slots[i]) return Swizzler.Fail(STG_E_INVALIDHEADER);
		HRESULT result = Swizzler.Request(static_cast<void **>(static_cast<void *>(slots + i)), expected);
		if (FAILED(result)) return result;
	}
	return S_OK;
}

template<class T>
HRESULT Load_Reference_Vector(IStream *stream, DynamicVectorClass<T*> &list, bool required = false, int expected = -1)
{
	HRESULT result = Load_Native_Vector(stream, list);
	if (FAILED(result) || !list.Count()) return result;
	result = Swizzle_Slots(&list[0], list.Count(), required, expected);
	if (FAILED(result)) list.Clear();
	return result;
}

class SwizzleLoadScope
{
public:
	SwizzleLoadScope() { Swizzler.Discard(); }
	~SwizzleLoadScope() { Swizzler.Discard(); }
	SwizzleLoadScope(const SwizzleLoadScope &) = delete;
	SwizzleLoadScope &operator=(const SwizzleLoadScope &) = delete;
};
