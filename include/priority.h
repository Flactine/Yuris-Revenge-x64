/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#pragma once

#include "assert.h"
#include "dbgprint.h"

#include <climits>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <stdint.h>
#endif
#include <objidl.h>


#define PARENT(index) (index >> 1)
#define LEFT_CHILD(index) ((index << 1))
#define RIGHT_CHILD(index) ((index << 1) + 1)
#define SWAP(left, right) \
{ \
	T * temp = Heap[left]; \
	Heap[left] = Heap[right]; \
	Heap[right] = temp; \
}


template<typename T>
class PriorityQueueClass
{
		friend class AStarClass;
	public:
		PriorityQueueClass(int size);
		~PriorityQueueClass(void);

		void Clear(void);

		bool Insert(T & node);
		T * Extract_Min(void);
		T * Replace_Root(T & node);
		bool Remove_Matching(T const & item);
		void Heapify(int index);

		int Count(void) const { return(ActiveCount); }
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Read active entries in heap order without disturbing equal priorities.
		T const & Heap_Entry(int index) const { return *Heap[index + 1]; }
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool Load(IStream *stream, T *nodes, int used = -1);
#else
		bool Load(IStream * stream, T * nodes);
#endif
		bool Save(IStream * stream, T * nodes);

	private:
		/*
		 * This is the number of nodes currently in the queue, which is also the index of the
		 * last of them.
		 */
		int ActiveCount;

		/*
		 * This is the number of slots the queue was created with. An insert that would run
		 * past the last slot is refused, since the queue never grows.
		 */
		int Size;

		/*
		 * This points to the array of node pointers that makes up the heap. Slot zero is not
		 * used -- the lowest scoring node sits at slot one, and the children of any node lie
		 * at twice its index.
		 */
		T ** Heap;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Runtime address bounds stay separate from heap and serialized node indices.
		typedef uintptr_t NodeAddress;
		void Record_Node_Address(T const * node);
		NodeAddress MaxNodePointer;
		NodeAddress MinNodePointer;
#else
		/// Unused
		unsigned MaxNodePointer;
		unsigned MinNodePointer;
#endif
};


template<typename T>
PriorityQueueClass<T>::PriorityQueueClass(int size)
{
	MaxNodePointer = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	MinNodePointer = UINTPTR_MAX;
#else
	MinNodePointer = UINT_MAX;
#endif
	ActiveCount = 0;
	Size = size;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Insert and Load initialize each slot before it becomes active.
	Heap = new T * [size + 1];
#else
	Heap = new T * [size + 1]();
	for (int index = 0; index <= Size; index++) {
		Heap[index] = NULL;
	}
#endif
}


template<typename T>
PriorityQueueClass<T>::~PriorityQueueClass(void)
{
	delete[] Heap;
}


template<typename T>
void PriorityQueueClass<T>::Clear(void)
{
	for (int index = 0; index <= ActiveCount; index++) {
		Heap[index] = NULL;
	}
	ActiveCount = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	MaxNodePointer = 0;
	MinNodePointer = UINTPTR_MAX;
#endif
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
template<typename T>
inline void PriorityQueueClass<T>::Record_Node_Address(T const * node)
{
	NodeAddress address = reinterpret_cast<NodeAddress>(node);
	if (address > MaxNodePointer) MaxNodePointer = address;
	if (address < MinNodePointer) MinNodePointer = address;
}
#endif

template<typename T>
inline bool PriorityQueueClass<T>::Insert(T & node)
{
	unsigned index = ActiveCount + 1;
	unsigned parent_index = PARENT(index);
	float score = node.Score;

	if (index >= (unsigned)Size) {
		return(false);
	}

	while (index > 1) {
		if (Heap[parent_index]->Score <= score) {
			break;
		}
		Heap[index] = Heap[parent_index];
		index = parent_index;
		parent_index = PARENT(index);
	}

	Heap[index] = &node;
	ActiveCount++;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Record_Node_Address(&node);
#else
	if ((unsigned)&node > MaxNodePointer) {
		MaxNodePointer = (unsigned)&node;
	}

	if ((unsigned)&node < MinNodePointer) {
		MinNodePointer = (unsigned)&node;
	}
#endif

	return(true);
}


template <typename T>
inline T * PriorityQueueClass <T>::Extract_Min(void)
{
	if (ActiveCount == 0) {
		return(NULL);
	}

	T * min = Heap[1];
	Heap[1] = Heap[ActiveCount];
	Heap[ActiveCount] = NULL;
	ActiveCount--;

	Heapify(1);

	return(min);
}


template <typename T>
inline T * PriorityQueueClass<T>::Replace_Root(T & node)
{
	if (ActiveCount == 0) {
		return(&node);
	}

	T * old_root = Heap[1];

	if (node < *old_root) {
		return(&node);
	}

	Heap[1] = &node;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Record_Node_Address(&node);
#endif

	Heapify(1);

	return(old_root);
}


template <typename T>
inline bool PriorityQueueClass <T>::Remove_Matching(T const & item)
{
	for (int index = 1; index <= ActiveCount; index++) {
		if (Heap[index]->Element == item.Element) {
			if (index == ActiveCount) {
				ActiveCount--;
			} else {
				T * last = Heap[ActiveCount];
				float last_score = last->Score;
				int parent = PARENT(index);
				ActiveCount--;
				if (index != 1 && Heap[parent]->Score >= last_score) {
					while ((unsigned)index > 1) {
						if (Heap[parent]->Score <= last_score) break;
						Heap[index] = Heap[parent];
						index = parent;
						parent = PARENT(index);
					}
					Heap[index] = last;
				} else {
					Heap[index] = last;
					Heapify(index);
				}
			}

			DebugString("Exiting Remove_Matching\n");
			return(true);
		}
	}

	DebugString("Exiting Remove_Matching\n");
	return(false);
}


template <typename T>
inline void PriorityQueueClass<T>::Heapify(int index)
{
	int smallest = index;

	int left = LEFT_CHILD(index);
	int right = RIGHT_CHILD(index);

	smallest = left <= Count() && *Heap[left] < *Heap[index] ? left : index;
	smallest = right <= Count() && *Heap[right] < *Heap[smallest] ? right : smallest;

	while (smallest != index) {

		SWAP(index, smallest)

		index = smallest;

		left = LEFT_CHILD(index);
		right = RIGHT_CHILD(index);

		smallest = left <= Count() && *Heap[left] < *Heap[index] ? left : index;
		smallest = right <= Count() && *Heap[right] < *Heap[smallest] ? right : smallest;
	}
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Only live slots have node addresses. Keep the heap order, including ties,
// and never replace the allocated capacity with a count from the stream.
template<typename T>
bool PriorityQueueClass<T>::Load(IStream *stream, T *nodes, int used)
{
	Clear();
	if (used == -1) used = Size;
	int header[2];
	ULONG bytes = 0;
	if (!stream || !nodes || used < 0 || used > Size ||
		stream->Read(header, sizeof(header), &bytes) != S_OK || bytes != sizeof(header) ||
		header[1] != Size || header[0] < 0 || header[0] >= Size || header[0] > used) return false;
	int indices[128];
	for (int first = 0; first < header[0];) {
		const int count = (header[0] - first < 128) ? header[0] - first : 128;
		const ULONG size = count * sizeof(int);
		if (stream->Read(indices, size, &bytes) != S_OK || bytes != size) return false;
		for (int i = 0; i < count; ++i) {
			if (unsigned(indices[i]) >= unsigned(used)) return false;
			Heap[++first] = &nodes[indices[i]];
			Record_Node_Address(Heap[first]);
		}
	}
	ActiveCount = header[0];
	return true;
}

template<typename T>
bool PriorityQueueClass<T>::Save(IStream *stream, T *nodes)
{
	const int header[] = {ActiveCount, Size};
	ULONG bytes = 0;
	if (!stream || !nodes || stream->Write(header, sizeof(header), &bytes) != S_OK ||
		bytes != sizeof(header)) return false;
	int indices[128];
	for (int first = 0; first < ActiveCount;) {
		const int count = ActiveCount - first < 128 ? ActiveCount - first : 128;
		for (int i = 0; i < count; ++i) {
			const auto offset = reinterpret_cast<uintptr_t>(Heap[++first]) - reinterpret_cast<uintptr_t>(nodes);
			if (offset % sizeof(T) || offset / sizeof(T) >= unsigned(Size)) return false;
			indices[i] = int(offset / sizeof(T));
		}
		const ULONG size = count * sizeof(int);
		if (stream->Write(indices, size, &bytes) != S_OK || bytes != size) return false;
	}
	return true;
}
#else
template<typename T>
bool PriorityQueueClass<T>::Load(IStream * stream, T * nodes)
{
	if (FAILED(stream->Read(&ActiveCount, sizeof(ActiveCount), NULL))) {
		return(false);
	}

	if (FAILED(stream->Read(&Size, sizeof(Size), NULL))) {
		return(false);
	}

	for (int slot = 0; slot < Size; slot++) {
		int index;
		if (FAILED(stream->Read(&index, sizeof(index), NULL))) {
			return(false);
		}

		Heap[slot] = &nodes[index];

		if ((unsigned &)Heap[slot] > MaxNodePointer) {
			MaxNodePointer = (unsigned &)Heap[slot];
		}
		if ((unsigned &)Heap[slot] < MinNodePointer) {
			MinNodePointer = (unsigned &)Heap[slot];
		}
	}

	return(true);
}


template<typename T>
bool PriorityQueueClass<T>::Save(IStream * stream, T * nodes)
{
	if (FAILED(stream->Write(&ActiveCount, sizeof(ActiveCount), NULL))) {
		return(false);
	}

	if (FAILED(stream->Write(&Size, sizeof(Size), NULL))) {
		return(false);
	}

	for (int slot = 0; slot < Size; slot++) {
		int index = (int)(Heap[slot] - nodes);
		if (FAILED(stream->Write(&index, sizeof(index), NULL))) {
			return(false);
		}
	}

	return(true);
}

#endif

#undef PARENT
#undef LEFT_CHILD
#undef RIGHT_CHILD
#undef SWAP
