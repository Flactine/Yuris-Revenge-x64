// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
namespace PathEdges {
// Only membership matters. Keep a unique sorted list for the current path
// so expanding A* nodes can probe a failed edge without a full scan.
template<class Edges, class Key>
int LowerBound(Edges const& edges, Key edge) {
    int first = 0, end = edges.Count();
    while (first < end) {
        int mid = first + (end - first) / 2;
        if (edges[mid] < edge) first = mid + 1;
        else end = mid;
    }
    return first;
}
template<class Edges, class Key>
bool Contains(Edges const& edges, Key edge) {
    int i = LowerBound(edges, edge);
    return i < edges.Count() && edges[i] == edge;
}
template<class Edges, class Key>
void Ban(Edges& edges, Key edge) {
    int i = LowerBound(edges, edge);
    if (i == edges.Count() || edges[i] != edge) edges.Insert(i, edge);
}
}
