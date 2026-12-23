// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include <cstring>

namespace AresLayer {

// Preserve the game's single, stable pass. The right-hand slot of each
// comparison is the left-hand slot of the next, even when we swapped it.
template<class T, class Swapped>
void Reorder(T** items, int count, Swapped swapped)
{
    if (count < 2) return;
    T* left = items[0];
    int key = left->Sort_Y();
    for (int i = 1; i < count; ++i) {
        T* right = items[i];
        const int next = right->Sort_Y();
        if (next < key) {
            items[i - 1] = right;
            items[i] = left;
            swapped(i - 1);
        } else {
            left = right;
            key = next;
        }
    }
}

template<class T>
void Reorder(T** items, int count)
{
    Reorder(items, count, [](int) {});
}

// Movement can leave inversions between passes. A binary search would
// change which objects are drawn in front. The caller reserved one slot.
template<class T>
int Insert(T** items, int count, T* object)
{
    int i = 0;
    if (count) {
        const int key = object->Sort_Y();
        while (i < count && items[i]->Sort_Y() <= key) ++i;
        if (i < count)
            std::memmove(items + i + 1, items + i, (count - i) * sizeof(T*));
    }
    items[i] = object;
    return i;
}

}
