// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "assert.h"
#include "bsearch.h"
#if defined(YR_X64_DX11) || (defined(YR_MODERN_BUILD) && defined(_WIN64))
#include <type_traits>
#endif
#if defined(YR_X64_DX11)
#include "stbuffer.h"
namespace YR::Display { void Invalidate_Voxel_Shadow_Index(const void* index); }
#endif

#ifndef _USERENTRY
#define _USERENTRY __cdecl
#endif

template<class INDEX, class T>
class IndexClass
{
	public:
		IndexClass(void);
		~IndexClass(void);

		bool Add_Index(INDEX const & id, T const & data);

		bool Remove_Index(INDEX const & id);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Multiple frozen objects can share a sort key. Restrict the
		// identity search to that key's sorted run, then use normal removal.
		bool Remove_Exact(INDEX const & id, T const & data) {
			auto hit = Search_For_Node(id);
			if (!hit) return false;
			while (hit != IndexTable && hit[-1].ID == id) --hit;
			while (hit != IndexTable + IndexCount && hit->ID == id) {
				if (hit->Data == data) {
					Set_Archive(hit);
					return Remove_Index(id);
				}
				++hit;
			}
			return false;
		}
#endif

		bool Is_Present(INDEX const & id) const;

		int Count(void) const;

		T const & operator [] (INDEX const & id) const;

		T const & Fetch_By_Position(int id) const;
		INDEX const Fetch_ID_By_Position(int pos) const {return(IndexTable[pos].ID);}

		void Clear(void);

		struct NodeElement {
			NodeElement(void) {}
			NodeElement(INDEX const & id, T & data) : ID(id), Data(data) {}

			INDEX ID;
			T Data;

			bool operator == (NodeElement const & rvalue) const {return(ID == rvalue.ID);}
			bool operator < (NodeElement const & rvalue) const {return(ID < rvalue.ID);}
		};

		NodeElement const * Find_Index(INDEX const & id) const {
			// Construction notices normally refer to the just-appended entry.
			if (IndexCount && IndexTable[IndexCount-1].ID == id)
				return &IndexTable[IndexCount-1];
			return Is_Present(id) ? Archive : nullptr;
		}

	private:

		NodeElement * IndexTable;

		int IndexCount;

		int IndexSize;

		mutable bool IsSorted;

		mutable NodeElement const * Archive;

		bool Increase_Table_Size(int amount);

		bool Is_Archive_Same(INDEX const & id) const;

		void Invalidate_Archive(void) const;

		void Set_Archive(NodeElement const * node) const;

		NodeElement const * Search_For_Node(INDEX const & id) const;

		static int _USERENTRY search_compfunc(void const * ptr, void const * ptr2);
};

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "targetindex.h"
#endif

template<class INDEX, class T>
IndexClass<INDEX, T>::IndexClass(void) :
	IndexTable(0),
	IndexCount(0),
	IndexSize(0),
	IsSorted(false),
	Archive(0)
{
	Invalidate_Archive();
}

template<class INDEX, class T>
IndexClass<INDEX, T>::~IndexClass(void)
{
	Clear();
}

template<class INDEX, class T>
void IndexClass<INDEX, T>::Clear(void)
{
#if defined(YR_X64_DX11)
	// GPU-only shadows do not put dummy RLE entries in the index.
	if constexpr (std::is_same_v<T, StaticBufferClass::Entry*>) {
		YR::Display::Invalidate_Voxel_Shadow_Index(this);
	}
#endif
	delete [] IndexTable;
	IndexTable = 0;
	IndexCount = 0;
	IndexSize = 0;
	IsSorted = false;
	Invalidate_Archive();
}

template<class INDEX, class T>
bool IndexClass<INDEX, T>::Increase_Table_Size(int amount)
{

	if (amount < 0) return(false);

	NodeElement * table = new NodeElement[IndexSize + amount];
	if (table != NULL) {

		for (int index = 0; index < IndexCount; index++) {
			table[index] = IndexTable[index];
		}

		delete [] IndexTable;
		IndexTable = table;
		IndexSize += amount;
		Invalidate_Archive();

		return(true);
	}

	return(false);
}

template<class INDEX, class T>
int IndexClass<INDEX, T>::Count(void) const
{
	return(IndexCount);
}

template<class INDEX, class T>
bool IndexClass<INDEX, T>::Is_Present(INDEX const & id) const
{

	if (IndexCount == 0) {
		return(false);
	}

	if (Is_Archive_Same(id)) {
		return(true);
	}

	NodeElement const * nodeptr = Search_For_Node(id);

	if (nodeptr != 0) {
		Set_Archive(nodeptr);
		return(true);
	}

	return(false);
}

template<class INDEX, class T>
T const & IndexClass<INDEX, T>::operator [] (INDEX const & id) const
{
	if (Is_Present(id)) {

		return(Archive->Data);
	}
	static T x;
	return(x);
}

template<class INDEX, class T>
T const & IndexClass<INDEX, T>::Fetch_By_Position(int pos) const
{
	assert(pos < IndexCount);

	if (!IsSorted) {
		qsort(&IndexTable[0], IndexCount, sizeof(IndexTable[0]), search_compfunc);
		Invalidate_Archive();
		IsSorted = true;
	}

	return(IndexTable[pos].Data);
}

template<class INDEX, class T>
bool IndexClass<INDEX, T>::Is_Archive_Same(INDEX const & id) const
{
	if (Archive != 0 && Archive->ID == id) {
		return(true);
	}
	return(false);
}

template<class INDEX, class T>
void IndexClass<INDEX, T>::Invalidate_Archive(void) const
{
	Archive = 0;
}

template<class INDEX, class T>
void IndexClass<INDEX, T>::Set_Archive(NodeElement const * node) const
{
	Archive = node;
}

template<class INDEX, class T>
bool IndexClass<INDEX, T>::Add_Index(INDEX const & id, T const & data)
{
#ifdef _DEBUG
	for (int index = 0; index < IndexCount; index++) {
		assert(IndexTable[index].ID != id);
	}
#endif

	if (IndexCount + 1 > IndexSize) {
		if (!Increase_Table_Size(IndexSize == 0 ? 10 : IndexSize)) {

			return(false);
		}
	}

	IndexTable[IndexCount].ID = id;
	IndexTable[IndexCount].Data = data;
	IsSorted = false;
	IndexCount++;

	return(true);
}

template<class INDEX, class T>
bool IndexClass<INDEX, T>::Remove_Index(INDEX const & id)
{

#if 0

#else

	NodeElement const * nodeptr = IsSorted && Is_Archive_Same(id) ? Archive : Search_For_Node(id);
	if (nodeptr == NULL) {
		return(false);
	}

	int found_index = nodeptr - IndexTable;
#endif

	if (found_index != -1) {

		for (int index = found_index+1; index < IndexCount; index++) {
			IndexTable[index-1] = IndexTable[index];
		}
		IndexCount--;

		NodeElement fake{};
		fake.ID = 0;
		fake.Data = T();
		IndexTable[IndexCount] = fake;

		Invalidate_Archive();
		return(true);
	}

	return(false);
}

template<class INDEX, class T>
int _USERENTRY IndexClass<INDEX, T>::search_compfunc(void const * ptr1, void const * ptr2)
{
	if (*(int const *)ptr1 == *(int const *)ptr2) {
		return(0);
	}
	if (*(int const *)ptr1 < *(int const *)ptr2) {
		return(-1);
	}
	return(1);
}

template<class INDEX, class T>
typename IndexClass<INDEX, T>::NodeElement const * IndexClass<INDEX, T>::Search_For_Node(INDEX const & id) const
{

	if (IndexCount == 0) {
		return(0);
	}

	if (!IsSorted) {
		qsort(&IndexTable[0], IndexCount, sizeof(IndexTable[0]), search_compfunc);
		Invalidate_Archive();
		IsSorted = true;
	}

	NodeElement node;
	node.ID = id;
	return(Binary_Search(IndexTable, IndexCount, node));

}
