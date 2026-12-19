// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cell.h"
#include "foot.h"
#include "map.h"
#include "_map.h"
#include <algorithm>

namespace GameExtensions::Units {
// Only opted-in units request this query. Ground cells and airborne
// bins are the live native indices. Avoid the shared tracker cursor, which
// can already be in use by another query. A positive match stops the search.
template<class Match>
bool Nearby(TechnoClass& site, Cell center, int radius, Match match)
{
	const int left = (std::max)(0, center.X - radius), top = (std::max)(0, center.Y - radius);
	const int right = (std::min)(int(MAP_CELL_W)-1, center.X + radius);
	const int bottom = (std::min)(int(MAP_CELL_H)-1, center.Y + radius);
	if (left > right || top > bottom) return false;
	auto test = [&](TechnoClass* t) {
		return t && t != &site && t->IsActive && !t->IsInLimbo && t->Strength > 0 &&
			t->House && match(*t);
	};
	auto occupants = [&](ObjectClass* obj) {
		for (; obj; obj = obj->Next)
			if (obj->Is_Techno() && test(static_cast<TechnoClass*>(obj))) return true;
		return false;
	};
	const int first = AircraftTracker.GetVectorIndex(Cell(left,top));
	const int last = AircraftTracker.GetVectorIndex(Cell(right,bottom));
	for (int y=first/20; y<=last/20; ++y) {
		for (int x=first%20; x<=last%20; ++x) {
			const auto& bin = AircraftTracker.TrackerVectors[y*20+x];
			for (int i=0; i<bin.Count(); ++i) if (test(bin[i])) return true;
		}
	}
	for (int y=top; y<=bottom; ++y) {
		for (int x=left; x<=right; ++x) {
			const int index = y*MAP_CELL_W+x;
			auto* cell = index < Map.Array.Length() ? Map.Array[index] : nullptr;
			if (cell && (occupants(cell->Cell_Occupier()) || occupants(cell->Cell_Bridge_Occupier()) ||
					test(cell->Jumpjet))) return true;
		}
	}
	return false;
}
}
