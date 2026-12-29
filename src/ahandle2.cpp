// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "globals.h"
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "sun.h"
#endif
#include "ahandle.h"
#include <ctype.h>
#include <math.h>
#include "dsaudio.h"
#include "assert.h"
#include "goptions.h"

// SYNTHETIC: GAMEMD 0x00412660 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00412690 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004126B0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004126D0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004126F0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00412710 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00412730 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00412770 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004127A0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004127D0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00412800 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00412810 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00412830 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00412850 SYMBOL
// _$E49
const Rect RECT_NONE_2(0, 0, 0, 0);

#include "foot.h"

inline AircraftTrackerClass::~AircraftTrackerClass(void)
{
	Clear();
}

// SYNTHETIC: GAMEMD 0x00412870 SYMBOL
// _$E79
AircraftTrackerClass AircraftTracker;

// SYNTHETIC: GAMEMD 0x004128F0 SYMBOL
// _$E77

#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#endif
#include "cell.h"
#include "targetcell.h"
#include "_map.h"

void __cdecl FUN_004068E0(char const * text, ...);

// FUNCTION: GAMEMD 0x004129B0
void __fastcall Tracker_Debug_String(char const * text)
{
	FUN_004068E0(text);
}

// FUNCTION: GAMEMD 0x004129C0
void AircraftTrackerClass::Append_Bin(int index)
{
	DynamicVectorClass<TechnoClass *> & vec = TrackerVectors[index];
	int count = vec.Count();
	for (int i = 0; i < count; i++) {
		CurrentVector.Add(vec.GetItem(i));
	}
}

// FUNCTION: GAMEMD 0x00412A40
int AircraftTrackerClass::Shift_Bin(int index, Point2D offset)
{
	int x = index % 20;
	int y = index / 20;
	x = MIN(19, MAX(0, x + offset.X));
	y = MIN(19, MAX(0, y + offset.Y));
	return x + y * 20;
}

// FUNCTION: GAMEMD 0x00412AC0
int AircraftTrackerClass::GetVectorIndex(Cell pos)
{
	int x = (pos.X < 0) ? 0 : pos.X;
	int y = (pos.Y < 0) ? 0 : pos.Y;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int qx = x / MAX(1, Map.MapRect.Width / 20);
#else
	int qx = x / (Map.MapRect.Width / 20);
#endif
	int cx = (qx > 19) ? 19 : qx;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int qy = y / MAX(1, Map.MapRect.Height / 20);
#else
	int qy = y / (Map.MapRect.Height / 20);
#endif
	int cy = (qy > 19) ? 19 : qy;
	return cx + cy * 20;
}

// FUNCTION: GAMEMD 0x00412B40
void AircraftTrackerClass::FillCurrentVector(CellClass *cell, int radius)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CurrentVector.Set_Active(0);
	radius=MIN(radius,MAX(MAP_CELL_W,MAP_CELL_H));
#endif
	radius = MAX(radius, 1);
	Cell center = Target_Cell(cell);
	int index = GetVectorIndex(center);
	Append_Bin(index);

	int up = 0;
	int down = 0;
	int right = 0;
	int left = 0;

	Cell edge = center;
	edge.X += radius;
	for (int right_bin = GetVectorIndex(edge);
	     right_bin != index;
	     right_bin = Shift_Bin(right_bin, Point2D(-1, 0))) {
		right++;
		Append_Bin(right_bin);
	}

	edge = center;
	edge.Y -= radius;
	for (int up_bin = GetVectorIndex(edge);
	     up_bin != index;
	     up_bin = Shift_Bin(up_bin, Point2D(0, 1))) {
		up++;
		Append_Bin(up_bin);
	}

	edge = center;
	edge.Y += radius;
	for (int down_bin = GetVectorIndex(edge);
	     down_bin != index;
	     down_bin = Shift_Bin(down_bin, Point2D(0, -1))) {
		down++;
		Append_Bin(down_bin);
	}

	edge = center;
	edge.X -= radius;
	for (int left_bin = GetVectorIndex(edge);
	     left_bin != index;
	     left_bin = Shift_Bin(left_bin, Point2D(1, 0))) {
		left++;
		Append_Bin(left_bin);
	}

	if (up && left) {
		for (int i = MIN(up, left), bin = index; i > 0; i--) {
			bin = Shift_Bin(bin, Point2D(-1, -1));
			Append_Bin(bin);
		}
		if (up >= 2 && left >= 2) {
			Append_Bin(Shift_Bin(index, Point2D(-2, -1)));
			Append_Bin(Shift_Bin(index, Point2D(-1, -2)));
		}
	}

	if (down && left) {
		for (int i = MIN(down, left), bin = index; i > 0; i--) {
			bin = Shift_Bin(bin, Point2D(-1, 1));
			Append_Bin(bin);
		}
		if (down >= 2 && left >= 2) {
			int side;
			side = Shift_Bin(index, Point2D(-2, 1));
			Append_Bin(side);
			side = Shift_Bin(index, Point2D(-1, 2));
			Append_Bin(side);
		}
	}

	if (up && right) {
		for (int i = MIN(up, right), bin = index; i > 0; i--) {
			bin = Shift_Bin(bin, Point2D(1, -1));
			Append_Bin(bin);
		}
		if (up >= 2 && right >= 2) {
			int side;
			side = Shift_Bin(index, Point2D(2, -1));
			Append_Bin(side);
			side = Shift_Bin(index, Point2D(1, -2));
			Append_Bin(side);
		}
	}

	if (down && right) {
		for (int i = MIN(down, right), bin = index; i > 0; i--) {
			bin = Shift_Bin(bin, Point2D(1, 1));
			Append_Bin(bin);
		}
		if (down >= 2 && right >= 2) {
			int side;
			side = Shift_Bin(index, Point2D(2, 1));
			Append_Bin(side);
			side = Shift_Bin(index, Point2D(1, 2));
			Append_Bin(side);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Preserve the existing candidate prefix and tie order. Only larger or
	// asymmetric rectangles have bins outside the axes and diagonals above.
	auto fillCorners=[&](int width,int height,int xstep,int ystep) {
		if (!width || !height || (width==height && width<=2)) return;
		for (int y=1;y<=height;++y) {
			for (int x=1;x<=width;++x) {
				if (x==y || (width>=2 && height>=2 && x<=2 && y<=2)) continue;
				Append_Bin(index+x*xstep+y*ystep);
			}
		}
	};
	fillCorners(left,up,-1,-20);
	fillCorners(left,down,-1,20);
	fillCorners(right,up,1,-20);
	fillCorners(right,down,1,20);
#endif
}

// FUNCTION: GAMEMD 0x00413490
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AircraftTrackerClass::FUN_00413490(AbstractClass * target)
{
	if (target != NULL && (target->RTTI == RTTI_AIRCRAFT ||
		target->RTTI == RTTI_UNIT || target->RTTI == RTTI_INFANTRY)) {
		Remove(static_cast<TechnoClass *>(target));
	}
}
#else
void AircraftTrackerClass::FUN_00413490(AbstractClass *)
{
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Stable in-place removal: only a unit's recorded region and the outstanding
// query need inspection. Never scan all 400 regions or allocate a reverse index.
static void Remove_Tracked_References(DynamicVectorClass<TechnoClass *> & vector,
	TechnoClass * target)
{
	int kept = 0;
	for (int i = 0; i < vector.Count(); ++i) {
		if (vector[i] != target) vector[kept++] = vector[i];
	}
	vector.Set_Active(kept);
}
#endif

// FUNCTION: GAMEMD 0x004134A0
void AircraftTrackerClass::Add(TechnoClass * foot)
{
	Cell cell = foot->Get_Cell();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Repeated Unlimbo/locomotor registration must not leave duplicate entries.
	if (foot->GetLastFlightMapCoords() != CELL_NONE) Remove(foot);
	// Off-map coordinates near the origin truncate to (0,0). This is
	// also the unregistered marker, so never store it as a membership.
	if (cell == CELL_NONE) return;
	if (TrackerVectors[GetVectorIndex(cell)].Add(foot)) {
		foot->SetLastFlightMapCoords(cell);
	}
#else
	foot->SetLastFlightMapCoords(cell);
	TrackerVectors[GetVectorIndex(cell)].Add(foot);
#endif
}

// FUNCTION: GAMEMD 0x00413590
int FUN_00413590(void)
{
	return 0x2EE;
}

// FUNCTION: GAMEMD 0x004135A0
bool AircraftTrackerClass::IsJumpjet(TechnoClass * foot)
{
	FootClass * occupier = foot->Get_Cell_Ptr()->Jumpjet;
	if (occupier != NULL) {
		if (occupier != foot) return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x004135D0
void AircraftTrackerClass::Remove(TechnoClass * foot)
{
	Cell cell = foot->GetLastFlightMapCoords();
	foot->SetLastFlightMapCoords(CELL_NONE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (cell != CELL_NONE) {
		Remove_Tracked_References(TrackerVectors[GetVectorIndex(cell)], foot);
	}
	// Landing/removal can happen while a damage/target query is in progress.
	Remove_Tracked_References(CurrentVector, foot);
#else
	TrackerVectors[GetVectorIndex(cell)].Delete(foot);
#endif
}

// FUNCTION: GAMEMD 0x004136C0
HRESULT AircraftTrackerClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	for (int i = 0; i < 400; ++i) {
		HRESULT result = Load_Reference_Vector(stream, TrackerVectors[i]);
		if (FAILED(result)) return result;
#else
	int i;
	int j;
	int count;
	TechnoClass * techno;
	HRESULT hr;
	for (i = 0; i < 400; i++) {
		hr = stream->Read(&count, sizeof(count), NULL);
		if (hr < 0) return(hr);
		for (j = 0; j < count; j++) {
			hr = stream->Read(&techno, sizeof(techno), NULL);
			if (hr < 0) return(hr);
			TrackerVectors[i].Add(techno);
		}
		for (j = 0; j < count; j++) {
			Swizzler.Swizzle((void **)&TrackerVectors[i][j]);
		}
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return S_OK;
#else
	return(S_OK);
#endif
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#else

#endif
// FUNCTION: GAMEMD 0x004137A0
FootClass * AircraftTrackerClass::Get(void)
{
	if (CurrentVector.Count() == 0) return(NULL);
	TechnoClass * foot = CurrentVector[0];
	CurrentVector.Delete(foot);
	return((FootClass *)foot);
}

// FUNCTION: GAMEMD 0x00413800
void AircraftTrackerClass::Clear(void)
{
	for (int i = 0; i < 400; i++) {
		TrackerVectors[i].Delete_All();
	}
	CurrentVector.Delete_All();
}

// FUNCTION: GAMEMD 0x00413850
HRESULT AircraftTrackerClass::Save(IStream * stream)
{
	int i;
	int j;
	int count;
	HRESULT hr;
	for (i = 0; i < 400; i++) {
		count = TrackerVectors[i].Count();
		hr = stream->Write(&count, sizeof(count), NULL);
		if (hr < 0) return(hr);
		for (j = 0; j < count; j++) {
			hr = stream->Write(&TrackerVectors[i][j], sizeof(TechnoClass *), NULL);
			if (hr < 0) return(hr);
		}
	}
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004138C0
void AircraftTrackerClass::Update(TechnoClass * foot, Cell oldcell, Cell newcell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Use the membership marker, not an unregistered/stale caller's old cell.
	oldcell = foot->GetLastFlightMapCoords();
	if (newcell == CELL_NONE) {
		// Also discard pending query hits. A later move registers normally.
		Remove(foot);
		return;
	}
	int newindex = GetVectorIndex(newcell);
	if (oldcell == CELL_NONE || GetVectorIndex(oldcell) != newindex) {
		if (oldcell != CELL_NONE) {
			Remove_Tracked_References(TrackerVectors[GetVectorIndex(oldcell)], foot);
		}
		foot->SetLastFlightMapCoords(CELL_NONE);
		if (!TrackerVectors[newindex].Add(foot)) return;
	}
	foot->SetLastFlightMapCoords(newcell);
#else
	foot->SetLastFlightMapCoords(newcell);
	int oldindex = GetVectorIndex(oldcell);
	int newindex = GetVectorIndex(newcell);
	if (oldindex != newindex) {
		TrackerVectors[oldindex].Delete(foot);
		TrackerVectors[newindex].Add(foot);
	}
#endif
}

// FUNCTION: GAMEMD 0x00413A30
// ?As_Cell@Coord@@QBE?AVCell@@XZ

// TEMPLATE: GAMEMD 0x00413A70
// ?Add@?$DynamicVectorClass@PAVTechnoClass@@@@QAE_NABQAVTechnoClass@@@Z
