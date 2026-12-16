// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "persiststream.h"
#include <memory>

namespace NativeSave {

enum class Presence { Optional, Required };

// During ResolveChecked, before ownership transfer. An ID can name any registered
// allocation, so even reading its RTTI or HeapID is unsafe. One identity
// lookup per non-null root in its own vector per load avoids a second
// address index (and per-object registration/storage) for just two roots.
template<class T>
bool ValidRoot(T *value, DynamicVectorClass<T *> &registry, Presence presence)
{
	return value ? registry.ID(value) >= 0 : presence == Presence::Optional;
}

template<class T>
HRESULT RequestReference(T *&slot, int type)
{
	return Swizzler.Request(static_cast<void **>(static_cast<void *>(&slot)), type);
}

// These records are allocated individually. The pointed-to game objects
// belong to the scenario, never to the record.
template<class Node>
void ClearOwnedNodes(DynamicVectorClass<Node *> &nodes)
{
	for (int i = nodes.Count(); i; --i) delete nodes[i - 1];
	nodes.Clear();
}

template<class Node, class Fixup>
HRESULT LoadOwnedNodes(IStream *stream, DynamicVectorClass<Node *> &nodes, Fixup fixup)
{
	int count;
	HRESULT result = Read_Object_Count(stream, count);
	try {
		if (SUCCEEDED(result) && count && !nodes.Resize(count)) result = E_OUTOFMEMORY;
		// Each node has a stable address. Register its link during the read
		// so there is no second pass and no temporary pointer vector.
		for (int i = 0; SUCCEEDED(result) && i < count; ++i) {
			auto node = std::make_unique<Node>();
			result = Read_Exact(stream, node.get(), sizeof(Node));
			if (FAILED(result)) break;
			result = fixup(*node);
			if (FAILED(result)) break;
			nodes[i] = node.release();
			nodes.Set_Active(i + 1);
		}
	} catch (const std::bad_alloc &) { result = E_OUTOFMEMORY; }
	if (FAILED(result)) {
		// The request table may already point into earlier nodes. Poison
		// the batch before releasing those slots, even if Reset is called.
		Swizzler.Fail(result);
		ClearOwnedNodes(nodes);
	}
	return result;
}

template<class Node, class Target>
HRESULT LoadOwnedNodes(IStream *stream, DynamicVectorClass<Node *> &nodes, Target *Node::*link, int type)
{
	return LoadOwnedNodes(stream, nodes, [=](Node &node) { return RequestReference(node.*link, type); });
}

template<class Node>
HRESULT SaveOwnedNodes(IStream *stream, const DynamicVectorClass<Node *> &nodes)
{
	const int count = nodes.Count();
	if (count < 0 || count > 1048576) return STG_E_INVALIDHEADER;
	HRESULT result = Write_Exact(stream, &count, sizeof(count));
	for (int i = 0; SUCCEEDED(result) && i < count; ++i) {
		if (!nodes[i]) return E_POINTER;
		result = Write_Exact(stream, nodes[i], sizeof(Node));
	}
	return result;
}

template<class T>
HRESULT ReadSwizzledReference(IStream *stream, T *&destination, int type = -1,
    Presence presence = Presence::Optional)
{
	// A failed Read can still copy a prefix. Keep it out of the live slot.
	T *saved = nullptr;
	HRESULT result = Read_Exact(stream, &saved, sizeof(saved));
	if (FAILED(result)) return result;
	if (!saved && presence == Presence::Required) return STG_E_INVALIDHEADER;

	T *const previous = destination;
	destination = saved;
	result = RequestReference(destination, type);
	if (FAILED(result)) destination = previous;
	return result;
}

}
