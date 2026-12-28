// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "rect.h"
#include "geometry.h"
#include "terrtype.h"
#include "_map.h"
#include "_mixfile.h"
#include "_rules.h"
#include "_theater.h"
#include "ccfile.h"
#include "ccini.h"
#include "data.h"
#include "findmake.h"
#include "globals.h"
#include "incdec.h"
#include "mixfile.h"
#include "rules.h"
#include "shapeset.h"
#include "sun.h"
#include "terrain.h"
#include "terrtype.h"
#include "tracker.h"

#include <math.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <algorithm>
#include <memory>
#include <vector>
#endif

// SYNTHETIC: GAMEMD 0x0071D370 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0071D390 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0071D3C0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0071D3E0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0071D400 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0071D420 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0071D440 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0071D460 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0071D4A0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0071D4D0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0071D500 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0071D530 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0071D540 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0071D560 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x0071D580 SYMBOL
// _$E109
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Cell const _OccupyLists[][10] = {
#else
static Cell const _OccupyLists[BSIZE_COUNT][10] = {
#endif
	{ Cell(0, 0), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), REFRESH_EOL },
	{ Cell(0, 0), Cell(0, 1), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), Cell(0, 1), Cell(1, 1), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), Cell(0, 1), Cell(1, 1), Cell(0, 2), Cell(1, 2), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), Cell(2, 0), Cell(0, 1), Cell(1, 1), Cell(2, 1), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), Cell(2, 0), Cell(0, 1), Cell(1, 1), Cell(2, 1), Cell(0, 2), Cell(1, 2), Cell(2, 2), REFRESH_EOL },
	{ Cell(0, 0), Cell(1, 0), Cell(2, 0), Cell(3, 0), Cell(0, 1), Cell(1, 1), Cell(2, 1), Cell(3, 1), REFRESH_EOL },
};


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Cell const * Terrain_Footprint(BSizeType size)
{
	// Only the explicit terrain rows have REFRESH_EOL. A zero-filled row
	// repeats the anchor indefinitely. Occupy_List maps null to an empty list.
	if (size == BSIZE_00) return nullptr;
	return static_cast<unsigned>(size) < ARRAY_SIZE(_OccupyLists) ? _OccupyLists[size] : _OccupyLists[BSIZE_11];
}

static bool Earlier_Terrain_Cell(const Cell& a,const Cell& b)
{
	return a.Y != b.Y ? a.Y < b.Y : a.X < b.X;
}

void TerrainTypeClass::Read_Footprint()
{
	if (CustomCells) delete[] Occupy;
	CustomCells = 0;
	const auto* section = Graphic_Name();
	char value[INIClass::MAX_LINE_LENGTH];
	ArtINI.Get_String(section,"Foundation","",value,sizeof(value));
	if (_stricmp(value,"Custom")) {
		Foundation = ArtINI.Get_BSizeType(section,"Foundation",Foundation);
		Occupy = Terrain_Footprint(Foundation);
		return;
	}
	Foundation = BSIZE_11;
	Occupy = Terrain_Footprint(Foundation);
	const int w = ArtINI.Get_Int(section,"Foundation.X",0);
	const int h = ArtINI.Get_Int(section,"Foundation.Y",0);
	if (w<1 || h<1 || w>MAP_CELL_W || h>MAP_CELL_H) return;
	std::vector<Cell> cells;
	for (int i=0;i<w*h;++i) {
		char key[32];
		sprintf_s(key,"Foundation.%d",i);
		if (!ArtINI.Get_String(section,key,"",value,sizeof(value))) break;
		int x,y;
		char tail;
		if (sscanf_s(value," %d , %d %c",&x,&y,&tail,1u)!=2 ||
			x<0 || y<0 || x>=w || y>=h) return;
		cells.emplace_back(x,y);
	}
	// Canonicalize once per art binding. No occupancy-time sorting or per-cell allocation.
	std::sort(cells.begin(),cells.end(),Earlier_Terrain_Cell);
	if (cells.empty() || !(cells.front()==Cell(0,0))) return;
	cells.erase(std::unique(cells.begin(),cells.end()),cells.end());
	auto* list = new Cell[cells.size()+1];
	std::copy(cells.begin(),cells.end(),list);
	list[cells.size()] = REFRESH_EOL;
	Occupy = list;
	CustomCells = unsigned(cells.size());
}

HRESULT TerrainTypeClass::Save_Footprint(IStream* stream) const
{
	if (!CustomCells) return S_OK;
	ULONG done = 0;
	const ULONG bytes = CustomCells*sizeof(Cell);
	return stream && stream->Write(Occupy,bytes,&done)==S_OK && done==bytes ? S_OK : STG_E_WRITEFAULT;
}

HRESULT TerrainTypeClass::Load_Footprint(IStream* stream,unsigned count)
{
	static_assert(sizeof(Cell)==4);
	if (count>MAP_CELL_TOTAL || (count && Foundation!=BSIZE_11)) return E_FAIL;
	std::unique_ptr<Cell[]> list;
	if (count) {
		list.reset(new(std::nothrow) Cell[count+1]);
		if (!list) return E_OUTOFMEMORY;
		ULONG done = 0;
		const ULONG bytes = count*sizeof(Cell);
		if (!stream || stream->Read(list.get(),bytes,&done)!=S_OK || done!=bytes ||
			!(list[0]==Cell(0,0))) return STG_E_READFAULT;
		for (unsigned i=1;i<count;++i)
			if (unsigned(list[i].X)>=MAP_CELL_W || unsigned(list[i].Y)>=MAP_CELL_H ||
				!Earlier_Terrain_Cell(list[i-1],list[i])) return E_FAIL;
		list[count] = REFRESH_EOL;
	}
	if (CustomCells) delete[] Occupy;
	CustomCells = count;
	Occupy = count ? list.release() : Terrain_Footprint(Foundation);
	return S_OK;
}
#endif

// FUNCTION: GAMEMD 0x0071DA80
TerrainTypeClass::TerrainTypeClass(char const * ininame) :
	BASECLASS(ininame),
	HeapID(TERRAIN_NONE),
	Foundation(BSIZE_FIRST),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CustomCells(0),
#endif
	RadarColor(0, 0, 0),
	TemperateOccupationBits(7),
	SnowOccupationBits(7),
	AnimationRate(0),
	AnimationProbability(0),
	IsWaterBased(false),
	IsTiberiumSpawn(false),
	IsFlammable(false),
	IsAnimated(false),
	IsVeinhole(false),
	Occupy(NULL)
{
	Create_ID();
	IsSentient = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Terrain was visible on radar by default. Honor an explicit RadarInvisible below.
	IsStealthy = false;
#else
	IsStealthy = true;
#endif
	IsSelectable = false;
	IsLegalTarget = false;
	IsInsignificant = true;

	TerrainTypes.Add(this);

	HeapID = (TerrainType)TerrainTypes.ID(this);

	MaxStrength = -1;
	Armor = ARMOR_WOOD;
}

// FUNCTION: GAMEMD 0x0071DBD0
TerrainTypeClass::TerrainTypeClass(NoInitClass const & x) :
	BASECLASS(x),
	RadarColor(x)
{
}

// FUNCTION: GAMEMD 0x0071DC00
TerrainTypeClass::~TerrainTypeClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (CustomCells) delete[] Occupy;
    // FileSystem owns cached SHP references. Theater bytes are this type's array.
    if (ImageAllocated) delete [] static_cast<char const *>(ImageData);
    ImageData = nullptr;
    ImageAllocated = false;
#else
	if (ImageData != NULL) {
		delete (ShapeSet *)ImageData;
		ImageData = NULL;
	}
#endif
	Detach_This_From_All(this, true);
	TerrainTypes.Delete(this);
}

// FUNCTION: GAMEMD 0x0071DCA0
void TerrainTypeClass::Init(TheaterType theater)
{
	for (TerrainType index = TERRAIN_FIRST; index < TerrainTypes.Count(); index++) {
		TerrainTypeClass * terrain = TerrainTypes[index];
		char fullname[_MAX_FNAME + _MAX_EXT];

		if (terrain->IsTheater) {
			_makepath(fullname, NULL, NULL, terrain->Name(), Theaters[theater].Suffix);
			if (terrain->ImageAllocated && terrain->ImageData != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                delete [] static_cast<char const *>(terrain->ImageData);
#else
				delete (ShapeSet *)terrain->ImageData;
#endif
			}
			terrain->ImageData = NULL;
			terrain->ImageAllocated = false;
			CCFileClass file(fullname);
			terrain->ImageData = Load_Alloc_Data(file);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            terrain->ImageAllocated = terrain->ImageData != nullptr;
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x0071DD80
TerrainType TerrainTypeClass::From_Name(char const * name)
{
	TerrainType index;

	if (name != NULL) {
		for (index = TERRAIN_FIRST; index < TerrainTypes.Count(); index++) {
			if (stricmp(name, TerrainTypes[index]->Name()) == 0) {
				return(index);
			}
		}
	}
	return(TERRAIN_NONE);
}

// FUNCTION: GAMEMD 0x0071DDD0
bool TerrainTypeClass::Create_And_Place(Cell const & cell, HouseClass *) const
{
	if (new TerrainClass(this, cell)) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0071DE10
ObjectClass * TerrainTypeClass::Create_One_Of(HouseClass *) const
{
	return(new TerrainClass(this, CELL_NONE));
}

// FUNCTION: GAMEMD 0x0071DE40
Cell const * TerrainTypeClass::Occupy_List(bool) const
{
	if (Occupy != NULL) return(Occupy);

	static Cell const _simple[1] = {
		REFRESH_EOL
	};
	return(&_simple[0]);
}

// SYNTHETIC: GAMEMD 0x0071DE90 SYMBOL
// _$E112
#include "msanim.h"

#include "filesystem.h"

// FUNCTION: GAMEMD 0x0071DEA0
bool TerrainTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
	if (BASECLASS::Read_INI(ini)) {

		if (MaxStrength == -1) {
			MaxStrength = Rule->TreeStrength;
		}

		IsVeinhole = ini.Get_Bool(Name(), "IsVeinhole", IsVeinhole);
		if (IsVeinhole) {
			IsSentient = false;
			IsLegalTarget = true;
		}

		IsWaterBased = ini.Get_Bool(Name(), "WaterBound", IsWaterBased);
		IsTiberiumSpawn = ini.Get_Bool(Name(), "SpawnsTiberium", IsTiberiumSpawn);
		IsFlammable = ini.Get_Bool(Name(), "IsFlammable", IsFlammable);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Read_Footprint();
#else
		Foundation = ArtINI.Get_BSizeType(Graphic_Name(), "Foundation", Foundation);
		Occupy = _OccupyLists[Foundation];
#endif

		if (!IsTheater) {
			char filename[512];
			_makepath(filename, 0, 0, Graphic_Name(), ".SHP");
			ImageData = FileSystem::LoadFile(filename, false);
		}

		SHPStruct const * image = (SHPStruct const *)Get_Image_Data();
		if (image) {
			RadarColor = image->GetColor(0);
		}

		RadarColor = ini.Get_RGBClass(Name(), "RadarColor", RadarColor);
		IsAnimated = ini.Get_Bool(Name(), "IsAnimated", IsAnimated);
		AnimationRate = ini.Get_Int(Name(), "AnimationRate", AnimationRate);
		AnimationProbability = ini.Get_Float(Name(), "AnimationProbability", AnimationProbability);
		TemperateOccupationBits = ini.Get_Int(Name(), "TemperateOccupationBits", TemperateOccupationBits);
		SnowOccupationBits = ini.Get_Int(Name(), "SnowOccupationBits", SnowOccupationBits);

		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0071E0D0
Coord const TerrainTypeClass::Coord_Fixup(Coord const & coord) const
{
	Coord tmp = coord;
	if (tmp.Z < Map.Get_Height_GL(tmp)) {
		tmp.Z = Map.Get_Height_GL(tmp);
	}
	return(tmp);
}

// FUNCTION: GAMEMD 0x0071E140
void TerrainTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(HeapID);
	crc(IsWaterBased);
	crc(IsTiberiumSpawn);
	crc(IsFlammable);
	crc(Foundation);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(int(CustomCells));
	for (unsigned i=0;i<CustomCells;++i) {
		crc(int(Occupy[i].X));
		crc(int(Occupy[i].Y));
	}
#endif
	crc(IsAnimated);
	crc(AnimationRate);
	crc(AnimationProbability);
}

// FUNCTION: GAMEMD 0x0071E1D0
HRESULT STDMETHODCALLTYPE TerrainTypeClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CustomCells) delete[] Occupy;
#endif
	HRESULT result = BASECLASS::Load(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const unsigned count = CustomCells;
	CustomCells = 0;
	Occupy = nullptr;
#endif
	if (SUCCEEDED(result)) {
		new (this) TerrainTypeClass(NoInitClass());

		Fetch_Voxel_Image();
		Fetch_Normal_Image();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result=Load_Footprint(stream,count))) return result;
#else
		Occupy = _OccupyLists[Foundation];
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0071E240
HRESULT STDMETHODCALLTYPE TerrainTypeClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The native image must not contain a process address, including stock lists.
	const auto* list = Occupy;
	Occupy = nullptr;
	const HRESULT result = BASECLASS::Save(stream, cleardirty);
	Occupy = list;
	return FAILED(result) ? result : Save_Footprint(stream);
#else
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x0071E260
HRESULT STDMETHODCALLTYPE TerrainTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TerrainTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0071E2A0
TerrainTypeClass * TerrainTypeClass::Find_Or_Make(const char * name)
{
	return(TFind_Or_Make<TerrainTypeClass>(name, TerrainTypes));
}

// FUNCTION: GAMEMD 0x0071E330
RTTIType TerrainTypeClass::Fetch_RTTI(void) const
{
	return(RTTI_TERRAINTYPE);
}

// FUNCTION: GAMEMD 0x0071E340
int TerrainTypeClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0071E350
int TerrainTypeClass::Fetch_Heap_ID(void) const
{
	return(HeapID);
}

// SYNTHETIC: GAMEMD 0x0071E360
// ??_GTerrainTypeClass@@UAEPAXI@Z
