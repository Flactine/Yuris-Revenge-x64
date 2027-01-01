// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "fog.h"
#if defined(YR_X64_DX11)
#include "game/building_shadow.h"
#include "game/seasonal_art.h"
#include <map>
#endif
#include "geometry.h"
#include "_convert.h"
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_tactica.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "cell.h"
#include "convert.h"
#include "coord.h"
#include "crc.h"
#include "draw.h"
#include "globals.h"
#include "goptions.h"
#include "house.h"
#include "inline.h"
#include "lightcon.h"
#include "objtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include "game/spawn_playback.h"
#include "game/ground_redraw.h"
#include "game/animation_submit.h"
#include "game/ecs/building_parts.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/terrain_art.h"
#include "game/ecs/frozen_fog.h"
#include "game/ecs/parallel.h"
#include "scenario.h"
#include "overtype.h"
#endif
#include "rect.h"
#include "scheme.h"
#include "shapeset.h"
#include "smudtype.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "terrain.h"
#if defined(YR_X64_DX11)
#include "game/frozen_turret.h"
#include "bsurface.h"
#include "voxdrsys.h"
#endif
#include "vector.h"
#include <math.h>

// SYNTHETIC: GAMEMD 0x004D0540 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004D0560 SYMBOL
// _$E7
// SYNTHETIC: GAMEMD 0x004D0590 SYMBOL
// _$E10
// SYNTHETIC: GAMEMD 0x004D05B0 SYMBOL
// _$E13
// SYNTHETIC: GAMEMD 0x004D05D0 SYMBOL
// _$E16
// SYNTHETIC: GAMEMD 0x004D05F0 SYMBOL
// _$E19
// SYNTHETIC: GAMEMD 0x004D0610 SYMBOL
// _$E22
// SYNTHETIC: GAMEMD 0x004D0630 SYMBOL
// _$E25
// SYNTHETIC: GAMEMD 0x004D0670 SYMBOL
// _$E28
// SYNTHETIC: GAMEMD 0x004D06A0 SYMBOL
// _$E31
// SYNTHETIC: GAMEMD 0x004D06D0 SYMBOL
// _$E34
// SYNTHETIC: GAMEMD 0x004D0700 SYMBOL
// _$E37
// SYNTHETIC: GAMEMD 0x004D0710 SYMBOL
// _$E40
// SYNTHETIC: GAMEMD 0x004D0730 SYMBOL
// _$E43
// SYNTHETIC: GAMEMD 0x004D0750 SYMBOL
// _$E129
// SYNTHETIC: GAMEMD 0x004D0790 SYMBOL
// _$E126
DynamicVectorClass<FoggedObjectClass *> FoggedObjectClass::FoggyObjects;

// SYNTHETIC: GAMEMD 0x004D07F0 SYMBOL
// _$E135
// SYNTHETIC: GAMEMD 0x004D0820 SYMBOL
// _$E132
IndexClass<int, FoggedObjectClass *> FoggedObjectClass::FoggedObjectIndex;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool restoreFogCoverage = false;
#endif

static void Register_Fogged_Object(FoggedObjectClass* object)
{
	auto& objects = FoggedObjectClass::FoggyObjects;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::FogRecordsChanged();
	// Preserve insertion and save order. Large minefields otherwise copy
	// every existing pointer once per ten new snapshots.
	const int capacity = objects.Length();
	if (objects.Count() == capacity && capacity >= 20 && capacity <= INT_MAX / 2)
		objects.Resize(capacity + capacity / 2);
#endif
	objects.Add(object);
}

static int Fog_Sort_Key(Cell cell, int kind)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Preserve the legacy 32-bit ordering without signed overflow.
	return int(unsigned(cell.As_Int()) - unsigned(kind) + unsigned(INT_MAX));
#else
	return cell.As_Int() - kind + INT_MAX;
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Coord Frozen_Anchor(const FoggedObjectClass& data)
{
	return data.Position - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0);
}

#endif

#if defined(YR_X64_DX11)
namespace {
// Key by the immutable projected anchor, independent of the current camera.
// A narrow viewport must not visit every fogged mine, tree and foundation.
using CasterKey = std::pair<int, std::uintptr_t>;
struct FrozenBuilding {
	FoggedObjectClass* snapshot;
	YR::Display::FrozenTurret turret;
};
std::map<CasterKey, FrozenBuilding> frozenCasters;

CasterKey Frozen_Key(const FoggedObjectClass& data)
{
	const auto p = Frozen_Anchor(data);
	const int y = Tactical::Rectangular_To_Isometric(Point2D(p.X,p.Y)).Y / CELL_LEPTON;
	return {y - Tactical::Z_Lepton_To_Pixel(p.Z), reinterpret_cast<std::uintptr_t>(&data)};
}

bool Valid_Part(const Rect& r, int z, int brightness)
{
	return r.Width > 0 && r.Width <= VOXEL_BITMAP_WIDTH && r.Height > 0 && r.Height <= VOXEL_BITMAP_HEIGHT &&
		r.X >= -32768 && r.X <= 32767 && r.Y >= -32768 && r.Y <= 32767 &&
		z >= -32768 && z <= 32767 && brightness >= 0 && brightness <= 65535;
}
}

void YR::Display::FrozenTurret::Capture(const BuildingClass& building, const VoxelDataStruct& data,
	int frame, Point2D offset, const Matrix3D& matrix, int brightness, unsigned short tint)
{
	if (parts.size() >= 2 || !data.VoxLib || !data.MotLib || !data.MotLib->Get_Frame_Count() ||
		!data.VoxLib->Get_Layer_Count() || data.VoxLib->Get_Layer_Count() > 64 ||
		data.MotLib->Get_Layer_Count() < int(data.VoxLib->Get_Layer_Count())) return;
	const auto oldZ = VoxelDrawSystem::EnableZBuffer;
	VoxelDrawSystem::EnableZBuffer = building.Class->UseBuffer;
	const auto region = VoxelDrawSystem::Project_Object(data, matrix, frame);
	VoxelDrawSystem::EnableZBuffer = oldZ;
	const auto& src = region.Bounds;
	Rect bounds(offset + region.Point, src.Width, src.Height);
	const int z = building.Get_Z_Adjust();
	brightness = building.Apparent_Brightness(brightness);
	if (!Valid_Part(bounds, z, brightness) || src.X < 0 || src.Y < 0 ||
		src.X > VOXEL_BITMAP_WIDTH - src.Width || src.Y > VOXEL_BITMAP_HEIGHT - src.Height) return;
	Part part{bounds, z, brightness, tint, {}};
	part.pixels.resize(src.Width * src.Height);
	auto* pixels = VoxelDrawSystem::Get_Surface_Buffer() + src.Y * VOXEL_BITMAP_WIDTH + src.X;
	for (int row = 0; row < src.Height; ++row)
		memcpy(part.pixels.data() + row * src.Width, pixels + row * VOXEL_BITMAP_WIDTH, src.Width);
	parts.push_back(std::move(part));
}

void YR::Display::FrozenTurret::Paint(ConvertClass& converter, Point2D anchor, const Rect& clip) const
{
	const auto flags = ShapeFlags_Type(SHAPE_ALPHA | SHAPE_ZGRAD);
	for (const auto& part : parts) {
		const auto& r = part.bounds;
		const auto at = anchor + r.Top_Left();
		if (!Rect(at, r.Width, r.Height).Is_Overlapping(clip)) continue;
		BSurface source(r.Width, r.Height, 1, const_cast<unsigned char*>(part.pixels.data()));
		Blit_Block(*LogicalSurface, converter, source, source.Get_Rect(), at - clip.Top_Left(), clip,
			nullptr, converter.Blitter_From_Flags(flags), part.z, ZGRAD_90DEG, part.brightness, part.tint, 0);
	}
}

// Save only owned bytes. No raw SHP header, renderer handles or live-building
// references enter the stream. A building emits at most a turret and a barrel.
HRESULT YR::Display::FrozenTurret::Save(IStream* stream) const
{
	const unsigned char count = static_cast<unsigned char>(parts.size());
	if (parts.size() > 2) return STG_E_INVALIDHEADER;
	HRESULT hr = Write_Exact(stream, &count, sizeof count);
	if (FAILED(hr)) return hr;
	for (const auto& part : parts) {
		const auto& r = part.bounds;
		if (!Valid_Part(r, part.z, part.brightness) || part.pixels.size() != size_t(r.Width * r.Height))
			return STG_E_INVALIDHEADER;
		const int fields[] = {r.X, r.Y, r.Width, r.Height, part.z, part.brightness, part.tint};
		if (FAILED(hr = Write_Exact(stream, fields, sizeof fields)) ||
			FAILED(hr = Write_Exact(stream, part.pixels.data(), ULONG(part.pixels.size())))) return hr;
	}
	return S_OK;
}

HRESULT YR::Display::FrozenTurret::Load(IStream* stream)
{
	parts.clear();
	unsigned char count;
	HRESULT hr = Read_Exact(stream, &count, sizeof count);
	if (FAILED(hr)) return hr;
	if (count > 2) return STG_E_INVALIDHEADER;
	std::vector<Part> restored;
	restored.reserve(count);
	for (int i = 0; i < count; ++i) {
		int fields[7];
		if (FAILED(hr = Read_Exact(stream, fields, sizeof fields))) return hr;
		Rect r(fields[0], fields[1], fields[2], fields[3]);
		if (!Valid_Part(r, fields[4], fields[5]) || unsigned(fields[6]) > 65535) return STG_E_INVALIDHEADER;
		Part part{r, fields[4], fields[5], static_cast<unsigned short>(fields[6]), {}};
		part.pixels.resize(r.Width * r.Height);
		if (FAILED(hr = Read_Exact(stream, part.pixels.data(), ULONG(part.pixels.size())))) return hr;
		restored.push_back(std::move(part));
	}
	parts.swap(restored);
	return S_OK;
}

void YR::Display::Draw_Fogged_Shadows(Surface& surface)
{
	if (!Scen || !Scen->Special.IsFogOfWar || Debug_Map || YR::Spawn::Replay::drawingFullMap ||
		!DrawShapeShadows || frozenCasters.empty()) return;
	const int top = TacticalMap->TacPixelY;
	for (auto it = frozenCasters.lower_bound({top - 400, 0}); it != frozenCasters.end() &&
		it->first.first <= top + TacticalRect.Height + 400; ++it) {
		const auto& data = *it->second.snapshot;
		if (!data.CanDraw || !Map.Is_Valid(data.Position.As_Cell())) continue;
		const auto& tile = Map[data.Position.As_Cell()];
		if (!tile.IsFogged || tile.Is_Shrouded()) continue;
		Point2D point;
		TacticalMap->Coord_To_Pixel(Frozen_Anchor(data), point);
		if (point.X >= -544 && point.X <= TacticalRect.Width + 544)
			Draw_Frozen_Shadow(data, surface, point);
	}
}
#endif

// FUNCTION: GAMEMD 0x004D0860
FoggedObjectClass::FoggedObjectClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x004D08B0
FoggedObjectClass::FoggedObjectClass(void) :
	BASECLASS(),
	Overlay(OVERLAY_NONE),
	House(NULL),
	OverlayData(0),
	RTTI(RTTI_NONE),
	Position(0,0,0),
	BoundingRect(0,0,0,0),
	CellHeight(0),
	Smudge(SMUDGE_NONE),
	SmudgeData(0),
	Records(),
	CanDraw(true)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ArtCompletion = {};
#endif
	Register_Fogged_Object(this);
}

// FUNCTION: GAMEMD 0x004D0980
FoggedObjectClass::FoggedObjectClass(Coord const & coord, OverlayType type, int data) :
	BASECLASS(),
	Overlay(type),
	House(NULL),
	OverlayData(data),
	RTTI(RTTI_OVERLAY),
	Position(coord),
	CellHeight(Map[coord].Height),
	Smudge(SMUDGE_NONE),
	SmudgeData(0),
	Records(),
	CanDraw(true)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ArtCompletion = {};
#endif
	CellClass * cellptr = &Map[coord];
	BoundingRect = Union(cellptr->Overlay_Render_Rect(), cellptr->Overlay_Shadow_Render_Rect());
	BoundingRect.X += TacticalMap->TacPixelX;
	BoundingRect.Y += TacticalMap->TacPixelY;
	BoundingRect -= TacticalRect.Top_Left();

	Register_Fogged_Object(this);

	Cell cell = Position.As_Cell();
	int id = Fog_Sort_Key(cell, RTTI);
	FoggedObjectIndex.Add_Index(id, this);
}

// FUNCTION: GAMEMD 0x004D0C40
FoggedObjectClass::FoggedObjectClass(Coord const & coord, SmudgeType type, int data) :
	BASECLASS(),
	Overlay(OVERLAY_NONE),
	House(NULL),
	OverlayData(0),
	RTTI(RTTI_SMUDGE),
	CellHeight(Map[coord].Height),
	Smudge(type),
	SmudgeData(data),
	Records(),
	CanDraw(true)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ArtCompletion = {};
#endif
	Coord crd;
	Point2D point;
	CellClass * cellptr = &Map[coord];
	crd = Coord(coord);
	crd.Z = LEVEL_LEPTON_H * cellptr->Height;
	Position = crd;

	TacticalMap->Coord_To_Pixel(crd, point);
	point += Point2D(ISO_TILE_PIXEL_W / -2, ISO_TILE_PIXEL_H / -2);
	BoundingRect = Rect(point.X, point.Y, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H);
	BoundingRect.X += TacticalMap->TacPixelX;
	BoundingRect.Y += TacticalMap->TacPixelY;

	Register_Fogged_Object(this);

	Cell cell = Position.As_Cell();
	int id = Fog_Sort_Key(cell, RTTI);
	FoggedObjectIndex.Add_Index(id, this);
}

// FUNCTION: GAMEMD 0x004D0EF0
FoggedObjectClass::FoggedObjectClass(BuildingClass * object, bool fade) :
	BASECLASS(),
	Overlay(OVERLAY_NONE),
	House(object->House),
	OverlayData(0),
	RTTI(RTTI_BUILDING),
	Position(object->PositionCoord),
	CellHeight(Map[(Coord const &)object->PositionCoord].Height),
	Smudge(SMUDGE_NONE),
	SmudgeData(0),
	Records(),
	CanDraw(fade)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the last visible building's clock, without consulting a live object.
	ArtCompletion = object->ArtCompletion;
#endif
	BoundingRect = object->Get_Render_Rect();

	Register_Fogged_Object(this);

	Cell cell = Position.As_Cell();
	int id = Fog_Sort_Key(cell, RTTI);
	FoggedObjectIndex.Add_Index(id, this);

#if defined(YR_X64_DX11)
	if (CanDraw) {
		auto& frozen = frozenCasters.emplace(Frozen_Key(*this), FrozenBuilding{this, {}}).first->second;
		const auto& type = *object->Class;
		if ((type.IsTurretAnimAVoxel || type.IsBarrelAnimAVoxel) && !type.IsInvisibleInGame &&
			object->House && object->Visual_Character() != VISUAL_HIDDEN) {
			object->Draw_Voxel_Turret(Point2D(0, 0), RECT_NONE, object->Extras_Tint(), &frozen.turret);
			Point2D origin;
			TacticalMap->Coord_To_Pixel(Frozen_Anchor(*this), origin);
			for (const auto& part : frozen.turret.parts)
				BoundingRect = Union(BoundingRect, part.bounds + origin);
		}
	}
#endif
	object->IsFogged = true;
	int shapenum = object->Shape_Number();

	DrawRecord record(object->Class, shapenum, 0, 0);
#if defined(YR_X64_DX11)
	record.SurfaceState = YR::Display::Building_Surface(*object);
	if (record.SurfaceState.Gate()) {
		record.FrameNumber = YR::Display::Gate_Frame(*object);
	}
#endif
	if (object->Class->IsLaserFence && (object->LaserFenceFrame == 12 || object->LaserFenceFrame == 8)) {
		record.HeightAdjust = 1;
	} else {
		record.HeightAdjust = 0;
		if (object->Class->IsFirestormWall) {
			record.HeightAdjust = 1;
		}
	}
	Records.Add(record);
#if defined(YR_X64_DX11)
	// The body and each attached animation have independent sheets. A
	// sale hides the attachments even before the next ground repaint.
	record.SurfaceState = {};
	const bool selling = object->BState == BSTATE_CONSTRUCTION && object->Mission == MISSION_DECONSTRUCTION;
#endif
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (object->Anims[i] != NULL) {
			object->Anims[i]->IsFogged = true;
#if defined(YR_X64_DX11)
			if (selling || object->Anims[i]->Invisible || !object->Anims[i]->Type) continue;
#endif
			AnimTypeClass *atype = object->Anims[i]->Type;
			BoundingRect = Union(BoundingRect, object->Anims[i]->Get_Visual_Rect());
			record.TypeClass = atype;
			record.FrameNumber = atype->Start + object->Anims[i]->Animation.Fetch_Stage();
			record.HeightAdjust = 0;
			record.ZAdjust = object->Anims[i]->ZAdjust;
			Records.Add(record);
		}
	}

	TacticalMap->Register_Dirty_Area(BoundingRect);
	BoundingRect.X += TacticalMap->TacPixelX;
	BoundingRect.Y += TacticalMap->TacPixelY;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Visual callbacks could draw while this entry was already indexed
	// but its turret, animation bounds and absolute origin were unfinished.
	YR::ECS::FogRecordsChanged();
#endif
}

// FUNCTION: GAMEMD 0x004D1370
FoggedObjectClass::FoggedObjectClass(TerrainClass * object) :
	BASECLASS(),
	Overlay(OVERLAY_NONE),
	House(NULL),
	OverlayData(0),
	RTTI(RTTI_TERRAIN),
	Position(object->PositionCoord),
	CellHeight(Map[(Coord const &)object->PositionCoord].Height),
	Smudge(SMUDGE_NONE),
	SmudgeData(0),
	Records(),
	CanDraw(true)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ArtCompletion = {};
#endif
	BoundingRect = object->Get_Render_Rect();
	BoundingRect.X += TacticalMap->TacPixelX;
	BoundingRect.Y += TacticalMap->TacPixelY;

	Register_Fogged_Object(this);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	House = YR::Display::Terrain_Owner(Map[object->Get_Cell()]);
	const int frame = object->Is_Animating() ? object->Fetch_Stage() + !object->Class->IsAnimated : int(object->Strength < 2);
	Records.Add(DrawRecord(object->Class, frame, 0, 0));
#else
	Records.Add(DrawRecord(object->Class, 0, 0, 0));
#endif

	Cell cell = Position.As_Cell();
	int id = Fog_Sort_Key(cell, RTTI);
	FoggedObjectIndex.Add_Index(id, this);
}

static Rect Fog_Render_Bounds(const FoggedObjectClass& snapshot)
{
	Rect bounds = snapshot.BoundingRect;
#if defined(YR_X64_DX11)
	// Existing saves store the unshifted frame bounds. Cover both anchors
	// for clipping and invalidation, even during teardown after type unload.
	if (snapshot.RTTI == RTTI_TERRAIN && bounds.Is_Valid()) {
		bounds.Y -= YR::Display::OreDrillLift;
		bounds.Height += YR::Display::OreDrillLift;
	}
#endif
	return bounds;
}

// FUNCTION: GAMEMD 0x004D1650
FoggedObjectClass::~FoggedObjectClass(void)
{
#if defined(YR_X64_DX11)
	if (RTTI == RTTI_BUILDING) frozenCasters.erase(Frozen_Key(*this));
#endif
	FoggyObjects.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!FoggyObjects.Count()) restoreFogCoverage = false;
#endif

	Cell cell = Position.As_Cell();
	int id = Fog_Sort_Key(cell, RTTI);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A failed load can already contain the position and RTTI of a
	// live snapshot. It never acquired coverage and cannot reveal it.
	if (!FoggedObjectIndex.Remove_Exact(id, this)) return;
	YR::ECS::FogRecordsChanged();
#else
	FoggedObjectIndex.Remove_Index(id);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI == RTTI_BUILDING && Map.Is_Valid(cell)) {
#else
	if (RTTI == RTTI_BUILDING) {
#endif
		BuildingClass *bptr = Map[cell].Cell_Building();
		if (bptr != NULL) {
			bptr->IsFogged = false;
			for (int i = 0; i < BANIM_COUNT; i++) {
				if (bptr->Anims[i] != NULL) {
					bptr->Anims[i]->IsFogged = false;
				}
			}
		}
	}

	if (TacticalMap != NULL) {
		Rect rect = Fog_Render_Bounds(*this);
		Point2D offset(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
		rect.X -= offset.X;
		rect.Y -= offset.Y;
		TacticalMap->Register_Dirty_Area(rect);
	}
}

static void Paint_Fogged_Snapshot(FoggedObjectClass* data, const Rect& rect)
{
	switch (data->RTTI) {

		case RTTI_OVERLAY: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unsigned(data->Overlay) >= unsigned(OverlayTypes.Count()) || !OverlayTypes[data->Overlay]) return;
#endif
			CellClass * cellptr = &Map[(Coord)data->Position];

			OverlayType saveoverlay = cellptr->Overlay;
			int saveoverlaydata = cellptr->OverlayData;
			cellptr->Overlay = data->Overlay;
			cellptr->OverlayData = data->OverlayData;

			Point2D point;
			TacticalMap->Coord_To_Pixel(Coord_Whole(cellptr->CellID), point);
			point.X += ISO_TILE_PIXEL_W / -2;

			cellptr->Draw_Overlay(point, rect);
			cellptr->Draw_Overlay_Shadow(point, rect);

			cellptr->Overlay = saveoverlay;
			cellptr->OverlayData = saveoverlaydata;
			break;
		}

		case RTTI_TERRAIN: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* head = data->Get_Head_Record_Object_Type();
			if (!head || head->Fetch_RTTI() != RTTI_TERRAINTYPE) return;
#endif
			Coord * position = &data->Position;
			ObjectTypeClass * type = data->Records[0].TypeClass;
			CellClass * cellptr = &Map[(Coord)*position];
			int shapenum = data->Records[0].FrameNumber;
			ShapeSet const * shape = (ShapeSet const *)type->Get_Image_Data();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!shape || unsigned(shapenum) >= unsigned(shape->Get_Count())) return;
#endif
			Point2D xy;
			TacticalMap->Coord_To_Pixel((Coord)*position, xy);
			xy += TacticalRect.Top_Left() - rect.Top_Left();

			int zadjust = -TacticalMap->Z_Lepton_To_Pixel(((Coord)*position).Z);

			if (cellptr->Drawer == NULL) {
				cellptr->Init_Drawer(NULL, 0x10000, 0, NORMAL_LIGHT, NORMAL_LIGHT, NORMAL_LIGHT);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!cellptr->Drawer) return;
#endif
#if defined(YR_X64_DX11)
			const auto& terrain = *static_cast<const TerrainTypeClass*>(type);
			auto art = YR::Display::Terrain_Art(terrain, *cellptr);
			xy.Y -= art.lift;
			if (GameExtensions::Battle::Enabled(YR_B_SPRITE)) {
				// Ask for the palette of the remembered type and owner only.
				// No live terrain, health or frame updates may cross the fog.
				const auto reply = GameExtensions::Battle::Sprite(YR_B_GROUND, -1,
					terrain.Fetch_Heap_ID(), shapenum, xy.X, xy.Y, art.brightness, data->House);
				art.drawer = GameExtensions::Battle::SpritePalette(reply, art.drawer);
			}
			const int shadowZ = zadjust - 3;
			Draw_Shape(*LogicalSurface, *art.drawer, shape, shapenum, xy, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zadjust - 12, ZGRAD_90DEG, art.brightness);
#else
			const int shadowZ = zadjust - 2;
			Draw_Shape(*LogicalSurface, *cellptr->Drawer, shape, shapenum, xy, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zadjust - 4, ZGRAD_90DEG, cellptr->TileBrightness);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (DrawShapeShadows && shapenum < shape->Get_Count() / 2) {
#else
			if (DrawShapeShadows) {
#endif
				Draw_Shape(*LogicalSurface, *cellptr->Drawer, shape, shapenum + shape->Get_Count() / 2, xy, rect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZWRITE), NULL, shadowZ, ZGRAD_GROUND, NORMAL_LIGHT);
			}
			break;
		}

		case RTTI_BUILDING: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto* head = data->Get_Head_Record_Object_Type();
			if (!data->House || !head || head->Fetch_RTTI() != RTTI_BUILDINGTYPE) return;
			const auto* building = static_cast<const BuildingTypeClass*>(head);
			const int scheme = data->House->Scheme;
			// Mirror GetRemapColour using only the last-seen type and owner.
			// A building's custom palette contains its own set of house remaps.
			const auto* palette = building->Palette;
			auto* colors = palette && unsigned(scheme) < unsigned(palette->Count()) ? (*palette)[scheme] : nullptr;
			if ((!colors || !colors->Converter) && unsigned(scheme) < unsigned(ColorSchemes.Count()))
				colors = ColorSchemes[scheme];
			if (!colors || !colors->Converter) return;
			if (building->IsInvisibleInGame) return;
			auto* converter = colors->Converter;
			// Resolve the saved base once. No live building, current owner,
			// attachment or turret lookup is needed while replaying parts.
			Point2D projected;
			TacticalMap->Coord_To_Pixel(Frozen_Anchor(*data), projected);
			const auto pose = YR::ECS::FrozenBuildingOrigin::Read(projected, TacticalRect, rect,
				TacticalMap->Z_Lepton_To_Pixel(data->Position.Z));
			const Point2D local(pose.localX, pose.localY);
			auto* cellptr = &Map[data->Position];
			const int terrainLight = cellptr->Brightness;
#endif
			for (int record = 0; record < data->Records.Count(); record++) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto* recordType = data->Records[record].TypeClass;
				if (!recordType || recordType->Fetch_RTTI() != (record ? RTTI_ANIMTYPE : RTTI_BUILDINGTYPE)) continue;
#else
				BuildingTypeClass * type = (BuildingTypeClass *)data->Records[record].TypeClass;
				auto* recordType = type;
#endif
				int shapenum = data->Records[record].FrameNumber;
#if defined(YR_X64_DX11)
				const auto surface = data->Records[record].SurfaceState;
				const auto* shape = static_cast<const ShapeSet*>(record ? recordType->Get_Image_Data() :
					YR::Display::Frozen_Base_Image(*building, surface));
#else
				ShapeSet const * shape = (ShapeSet const *)recordType->Get_Image_Data();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!shape || unsigned(shapenum) >= unsigned(shape->Get_Count())) continue;
#endif
#if defined(YR_X64_DX11)
				YR::Display::SeasonalScope season(building, data->ArtCompletion,
					record ? static_cast<const AnimTypeClass*>(recordType) : nullptr, surface.Making());
#endif
				unsigned char heightadjust = data->Records[record].HeightAdjust;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				LightConvertClass * converter = ColorSchemes[data->House->Scheme]->Converter;
#endif

				if (record == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto* type = building;
					const auto drawpoint = local;
#else

					Coord * position = &data->Position;
					Point2D drawpoint;
					TacticalMap->Coord_To_Pixel((Coord)*position - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0), drawpoint);
					CellClass * cellptr = &Map[(Coord)*position];
					drawpoint += TacticalRect.Top_Left() - rect.Top_Left();

					if (type->IsInvisibleInGame) {
						break;
					}
#endif

					int zadjust = type->NormalZAdjust;

					Point2D shapepoint = drawpoint;
#if defined(YR_X64_DX11)
					const Rect& cliprect = rect;
					Point2D zdrawpoint(0, 0);
					// Moving gates return immediately after their sprite. They have
					// neither the solid footprint Z shape nor the normal bib.
					const auto* zshapefile = surface.Gate() ? nullptr :
						YR::Display::Building_Depth_Shape(*type, zdrawpoint, surface.Shifted());
					const bool drawStatic = DrawShapeShadows && shapenum < shape->Get_Count() / 2 &&
						!YR::Display::Replaces_Frozen_Shadow(*type, shape, shapenum, surface.Making());
#else
					int height = drawpoint.Y + shape->Get_Height() / 2;
					Rect cliprect = rect;
					if (cliprect.Height > height) {
						cliprect.Height = height;
					}

					Point2D zdrawpoint(144, 172);
					zdrawpoint += type->ZShapePointMove;
					Point2D zsizeoffset(type->Width() * CELL_LEPTON - CELL_LEPTON, type->Height() * CELL_LEPTON - CELL_LEPTON);
					zdrawpoint -= TacticalMap->Coord_To_Pixel_Absolute(zsizeoffset);

					ShapeSet const * zshapefile = (ShapeSet const *)BuildingTypeClass::BuildingZShape;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const int zlepton = -pose.heightPixels;
					int brightness = terrainLight + (data->Records[record].SurfaceState.Gate() ? 0 : type->ExtraLight);
#else
					int zlepton = -TacticalMap->Z_Lepton_To_Pixel(((Coord)*position).Z);
					int brightness = Map[(Coord)*position].Brightness + type->ExtraLight;
#endif

					if (cellptr->Drawer == NULL) {
						cellptr->Init_Drawer(NULL, 0x10000, 0, NORMAL_LIGHT, NORMAL_LIGHT, NORMAL_LIGHT);
					}
					ConvertClass * drawconvert = type->IsTerrainPalette ? (ConvertClass *)cellptr->Drawer : (ConvertClass *)converter;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!drawconvert) continue;
					if (type->IsTerrainPalette) brightness = cellptr->TileBrightness;
#endif
					if (cliprect.Height > 0) {
						if (heightadjust) {
							Draw_Shape(*LogicalSurface, *drawconvert, shape, shapenum, shapepoint, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zlepton - 2, ZGRAD_GROUND, brightness);
#if defined(YR_X64_DX11)
							if (drawStatic)
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (DrawShapeShadows && shapenum < shape->Get_Count() / 2)
#endif
							Draw_Shape(*LogicalSurface, *drawconvert, shape, shapenum + shape->Get_Count() / 2, shapepoint, cliprect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zlepton - 2, ZGRAD_GROUND, NORMAL_LIGHT);
						} else {
							Draw_Shape(*LogicalSurface, *drawconvert, shape, shapenum, shapepoint, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zlepton + zadjust - 2, ZGRAD_90DEG, brightness, 0, zshapefile, 0, zdrawpoint);
#if defined(YR_X64_DX11)
							if (drawStatic)
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (DrawShapeShadows && shapenum < shape->Get_Count() / 2)
#endif
							Draw_Shape(*LogicalSurface, *drawconvert, shape, shapenum + shape->Get_Count() / 2, shapepoint, cliprect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zlepton - 2, ZGRAD_GROUND, NORMAL_LIGHT);
						}
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (data->Records[record].SurfaceState.Bib() && type->BibShape && shapenum < type->BibShape->Get_Count()) {
#else
					if (type->BibShape != NULL) {
#endif
						Draw_Shape(*LogicalSurface, *drawconvert, type->BibShape, shapenum, drawpoint, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZWRITE), NULL, zlepton - 3, ZGRAD_GROUND, brightness);
					}

				} else {

					AnimTypeClass * anim = (AnimTypeClass *)recordType;

					if (anim != NULL && anim->Fetch_RTTI() == RTTI_ANIMTYPE && anim->DetailLevel <= Options.DetailLevel && shape != NULL) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const int brightness = anim->UseNormalLight ? NORMAL_LIGHT : terrainLight;
#else
						Point3D * position = &data->Position;
						Point2D drawpoint;
						TacticalMap->Coord_To_Pixel((Coord)*position - Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0), drawpoint);
						drawpoint += TacticalRect.Top_Left() - rect.Top_Left();

						int brightness = NORMAL_LIGHT;
						if (!anim->UseNormalLight) {
							brightness = Map[(Coord)*position].Brightness;
						}
#endif

						ConvertClass * animconvert;
						if (converter != NULL && anim->ShouldUseCellDrawer) {
							animconvert = (ConvertClass *)converter;
						} else {
							animconvert = AnimDrawer;
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!anim->ShouldUseCellDrawer && anim->AltPalette && ColorSchemes.Count() &&
							ColorSchemes[0] && ColorSchemes[0]->Converter) animconvert = ColorSchemes[0]->Converter;
						if (anim->CustomPalette[0]) animconvert = AresUI::Palette(anim->CustomPalette, animconvert);
						if (!animconvert) continue;
						const auto draw = YR::Display::CaptureAnimationDraw(rect, local, shapenum,
							SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA, brightness);
						draw.FrozenBody(anim->Flat, anim->YDrawOffset, data->Records[record].ZAdjust,
							pose.heightPixels, YR::Display::AnimationSubmit{*LogicalSurface, *animconvert, shape});
#else
						int zadjust = data->Records[record].ZAdjust;

						if (anim->Flat) {
							Draw_Shape(*LogicalSurface, *animconvert, shape, shapenum, drawpoint, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZGRAD), NULL, zadjust - TacticalMap->Z_Lepton_To_Pixel(((Coord)*position).Z) - 2, ZGRAD_GROUND, brightness);
						} else {
							Draw_Shape(*LogicalSurface, *animconvert, shape, shapenum, drawpoint, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZGRAD), NULL, zadjust - TacticalMap->Z_Lepton_To_Pixel(((Coord)*position).Z) - 2, ZGRAD_90DEG, brightness);
						}
#endif
					}
				}
			}
#if defined(YR_X64_DX11)
			if (building->IsTurretAnimAVoxel || building->IsBarrelAnimAVoxel) {
				const auto it = frozenCasters.find(Frozen_Key(*data));
				if (it != frozenCasters.end() && !it->second.turret.parts.empty()) {
					it->second.turret.Paint(*converter, Point2D(pose.screenX, pose.screenY), rect);
				}
			}
#endif
			break;
		}

		case RTTI_SMUDGE: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unsigned(data->Smudge) >= unsigned(SmudgeTypes.Count()) || !SmudgeTypes[data->Smudge]) return;
#endif
			Point2D point = data->BoundingRect.Top_Left() - Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY) + (TacticalRect.Top_Left() + Point2D(ISO_TILE_PIXEL_W / 2, 0)) - rect.Top_Left();

			ShapeSet const * shape = (ShapeSet const *)SmudgeTypes[data->Smudge]->Get_Image_Data();
			if (shape != NULL) {
				Point3D * position = &data->Position;
				CellClass * cellptr = &Map[(Coord)*position];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (unsigned(data->SmudgeData) >= unsigned(shape->Get_Count())) return;
				if (!cellptr->Drawer) cellptr->Init_Drawer();
				if (!cellptr->Drawer) return;
#endif
				int brightness = cellptr->TileBrightness;
				Draw_Shape(*LogicalSurface, *cellptr->Drawer, shape, data->SmudgeData, point, rect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA), NULL, -TacticalMap->Z_Lepton_To_Pixel(((Coord)*position).Z), ZGRAD_90DEG, brightness);
			}
			break;
		}

		default:
			break;
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// The tactical pass owns a stable sorted index. Check the extent before
// touching the map, and keep only slot numbers until the last clip.
void YR::Display::Draw_Fogged_Batch(GroundRedraw<Rect>& batch)
{
	if (!batch.Active()) return;
	auto& objects = FoggedObjectClass::FoggedObjectIndex;
	const int count = objects.Count();
	auto* view = count >= ECS::LayerMask::Bits && ECS::SimulationConfigured() ? ECS::OpenFrozenFog(count) : nullptr;
	ECS::FrozenFogView::Pass pass(view, count, TacticalMap->TacPixelX, TacticalMap->TacPixelY,
		TacticalRect.Width, TacticalRect.Height);
	batch.Replay<false>(count, [&](int slot, Rect& box) {
		auto* data = objects.Fetch_By_Position(slot);
		if (!data || !data->CanDraw) return false;
		box = Fog_Render_Bounds(*data);
		pass.Observe(slot, box.X, box.Y, box.Width, box.Height);
		box.X += TacticalRect.X - TacticalMap->TacPixelX;
		box.Y += TacticalRect.Y - TacticalMap->TacPixelY;
		return box.Is_Valid();
	}, [&](int slot, const Rect& clip) {
		if (!pass.Current()) return;
		auto* data = objects.Fetch_By_Position(slot);
		if (!data || !data->CanDraw) return;
		const auto cell = data->Get_Cell();
		if (Map.Is_Valid(cell) && Map[cell].IsFogged) Paint_Fogged_Snapshot(data, clip);
	}, [&](int first) { return pass.Next(first); });
	pass.Complete();
}
#endif

// FUNCTION: GAMEMD 0x004D1890
void Draw_Fogged_Objects(Rect const & requested)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!LogicalSurface || !Scen || !Scen->Special.IsFogOfWar || Debug_Map ||
		YR::Spawn::Replay::drawingFullMap) return;
	const auto bounds = Intersect(TacticalRect, LogicalSurface->Get_Rect());
	const auto rect = Intersect(bounds, requested);
	if (!rect.Is_Valid()) return;
#else
	const auto& rect = requested;
#endif
	if (MainWindow == NULL) {
		return;
	}

	for (int index = 0; index < FoggedObjectClass::FoggedObjectIndex.Count(); index++) {

		FoggedObjectClass * data = FoggedObjectClass::FoggedObjectIndex.Fetch_By_Position(index);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!data || !Map.Is_Valid(data->Get_Cell()) || !Map[data->Get_Cell()].IsFogged) continue;
#endif
		if (!data->CanDraw) {
			continue;
		}

		Rect rectangle = Fog_Render_Bounds(*data);
		rectangle.X -= TacticalMap->TacPixelX;
		rectangle.Y -= TacticalMap->TacPixelY;
		rectangle += TacticalRect.Top_Left();

		Rect clipped = Intersect(rect, rectangle);
		if (!clipped.Is_Valid()) {
			continue;
		}

		Paint_Fogged_Snapshot(data, rect);
	}
}

// FUNCTION: GAMEMD 0x004D2370
void Update_Fogged_Objects(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Live cells are marked before creating a snapshot (all foundation
	// cells for buildings). Unfog removes their references synchronously.
	// Only a save restore constructs snapshots outside that transition.
	if (!restoreFogCoverage) return;
	restoreFogCoverage = false;
#endif
	for (int i = 0; i < FoggedObjectClass::FoggyObjects.Count(); i++) {
		FoggedObjectClass *fptr = FoggedObjectClass::FoggyObjects[i];
		if (const Cell * list = fptr->Get_Head_Record_Occupy_List()) {
			Cell cell = fptr->Get_Cell();
			while (*list != REFRESH_EOL) {
				Cell ncell = *list + cell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Map.Is_Valid(ncell) && Map[ncell].FogFrame != -1) Map[ncell].IsFogged = true;
#else
				Map[ncell].IsFogged = true;
#endif
				list++;
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto cell = fptr->Get_Cell();
			if (Map.Is_Valid(cell) && Map[cell].FogFrame != -1) Map[cell].IsFogged = true;
#else
			Map[(Coord)fptr->Position].IsFogged = true;
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x004D24A0
HRESULT STDMETHODCALLTYPE FoggedObjectClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int count = Records.Count();
	if (count < 0 || count > 1048576) return STG_E_INVALIDHEADER;

	HRESULT result = BASECLASS::Save(stream, FALSE);
	if (FAILED(result)) return result;

	result = Write_Exact(stream, &count, sizeof(count));
	if (FAILED(result)) return result;

	for (int i = 0; i < count; ++i) {
		if (!Records[i].SurfaceState.Valid(!i && RTTI == RTTI_BUILDING)) return STG_E_INVALIDHEADER;
		result = Write_Exact(stream, &Records[i], sizeof(Records[i]));
		if (FAILED(result)) return result;
	}
#if defined(YR_X64_DX11)
	if (RTTI == RTTI_BUILDING && CanDraw) {
		const auto it = frozenCasters.find(Frozen_Key(*this));
		result = it == frozenCasters.end() ? YR::Display::FrozenTurret{}.Save(stream) : it->second.turret.Save(stream);
		if (FAILED(result)) return result;
	}
#endif
	if (cleardirty) Dirty = false;
	return S_OK;
#else
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		int index;

		int count = Records.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (index = 0; index < count; index++) {
			result = stream->Write(&Records[index], sizeof(Records[index]), NULL);
			if (FAILED(result)) {
				return(S_OK);
			}
		}

		result = S_OK;
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x004D2510
HRESULT STDMETHODCALLTYPE FoggedObjectClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Includes a failed restore, before any saved bounds replace this entry.
	YR::ECS::FogRecordsChanged();
#if defined(YR_X64_DX11)
	if (RTTI == RTTI_BUILDING) frozenCasters.erase(Frozen_Key(*this));
#endif
	Records.Clear();
	HRESULT result = BASECLASS::Load(stream);
	if (FAILED(result)) return result;

	// Reconstruct Records to replace the saved vector's metadata and address.
	new (this) FoggedObjectClass(NoInitClass());

	int count;
	result = Read_Object_Count(stream, count);
	if (FAILED(result)) return result;

	try {
		if (!Records.Resize(count)) return E_OUTOFMEMORY;
		for (int i = 0; i < count; ++i) {
			result = Read_Exact(stream, &Records[i], sizeof(Records[i]));
			if (SUCCEEDED(result) && !Records[i].SurfaceState.Valid(!i && RTTI == RTTI_BUILDING))
				result = STG_E_INVALIDHEADER;
			if (FAILED(result)) {
				Records.Clear();
				return result;
			}
		}
		Records.Set_Active(count);
#if defined(YR_X64_DX11)
		YR::Display::FrozenTurret turret;
		if (RTTI == RTTI_BUILDING && CanDraw && FAILED(result = turret.Load(stream))) {
			Records.Clear();
			return result;
		}
#endif

		// The swizzler retains slot addresses until the whole scenario is loaded.
		result = Swizzler.Swizzle(static_cast<void **>(static_cast<void *>(&House)));
		if (FAILED(result)) return result;
		for (int i = 0; i < count; ++i) {
			result = Swizzler.Swizzle(static_cast<void **>(static_cast<void *>(&Records[i].TypeClass)));
			if (FAILED(result)) return result;
		}

		Cell cell = Get_Cell();
		int id = Fog_Sort_Key(cell, RTTI);
		if (!FoggedObjectIndex.Add_Index(id, this)) return E_OUTOFMEMORY;
		YR::ECS::FogRecordsChanged();
		// Wait until the object type pointers have been swizzled.
		restoreFogCoverage = true;
#if defined(YR_X64_DX11)
		if (RTTI == RTTI_BUILDING && CanDraw)
			frozenCasters.emplace(Frozen_Key(*this), FrozenBuilding{this, std::move(turret)});
#endif
		return S_OK;
	} catch (const std::bad_alloc &) {
		return E_OUTOFMEMORY;
	}
#else
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) FoggedObjectClass(NoInitClass());

		Swizzle_Pointer(&House);

		int count = 0;
		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (int i = 0; i < count; i++) {
			DrawRecord record;

			result = stream->Read(&record, sizeof(record), NULL);
			if (FAILED(result)) {
				return(result);
			}

			Records.Add(record);
			Swizzle_Pointer(&Records[Records.Count()-1].TypeClass);
		}

		Cell cell = Get_Cell();
		int id = Fog_Sort_Key(cell, RTTI);
		FoggedObjectIndex.Add_Index(id, this);
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x004D2790
Cell const * FoggedObjectClass::Get_Head_Record_Occupy_List(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RTTI == RTTI_BUILDING && Get_Head_Record_Object_Type()) {
#else
	if (RTTI == RTTI_BUILDING) {
#endif
		return(Records[0].TypeClass->Occupy_List());
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x004D27B0
RTTIType FoggedObjectClass::Fetch_RTTI(void) const
{
	return(RTTI_FOGGEDOBJECT);
}

// FUNCTION: GAMEMD 0x004D27C0
int FoggedObjectClass::Fetch_Object_Size(void) const
{
	return(sizeof((*this)));
}

// FUNCTION: GAMEMD 0x004D27D0
HRESULT STDMETHODCALLTYPE FoggedObjectClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_FoggedObjectClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004D2810
void FoggedObjectClass::Compute_CRC(CRCEngine &crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(Overlay);
	crc(OverlayData);
	crc(RTTI);
	crc(Position.X);
	crc(Position.Y);
	crc(Position.Z);
	crc(BoundingRect.X);
	crc(BoundingRect.Y);
	crc(BoundingRect.Width);
	crc(BoundingRect.Height);
	crc(CellHeight);
	crc(Smudge);
	crc(SmudgeData);
	crc(Records.Count());
}

// FUNCTION: GAMEMD 0x004D28C0
ObjectTypeClass * FoggedObjectClass::Get_Head_Record_Object_Type(void)
{
	if (Records.Count() > 0) {
		return(Records[0].TypeClass);
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x004D28D0
Cell FoggedObjectClass::Get_Cell(void)
{
	return(Position.As_Cell());
}

// SYNTHETIC: GAMEMD 0x004D2910
// ??_GFoggedObjectClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004D2930
// ?Clear@?$DynamicVectorClass@UDrawRecord@FoggedObjectClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x004D2960
// ?ID@?$DynamicVectorClass@UDrawRecord@FoggedObjectClass@@@@UAEHPBUDrawRecord@FoggedObjectClass@@@Z

// TEMPLATE: GAMEMD 0x004D2980
// ?GetItem@?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UBE?AUDrawRecord@FoggedObjectClass@@H@Z
// TEMPLATE: GAMEMD 0x004D29B0
// ??8?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x004D2A10
// ?Resize@?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UAE_NHPBUDrawRecord@FoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x004D2B20
// ?Clear@?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x004D2B50
// ?ID@?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UAEHABUDrawRecord@FoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x004D2BA0
// ?ID@?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UAEHPBUDrawRecord@FoggedObjectClass@@@Z

// TEMPLATE: GAMEMD 0x004D2BC0
// ?Resize@?$DynamicVectorClass@UDrawRecord@FoggedObjectClass@@@@UAE_NHPBUDrawRecord@FoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x004D2CD0
// ?ID@?$DynamicVectorClass@UDrawRecord@FoggedObjectClass@@@@UAEHABUDrawRecord@FoggedObjectClass@@@Z

// SYNTHETIC: GAMEMD 0x004D2D10
// ??_G?$VectorClass@UDrawRecord@FoggedObjectClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x004D2D60
// ??_G?$DynamicVectorClass@UDrawRecord@FoggedObjectClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x004D2DB0
// ??0?$VectorClass@UDrawRecord@FoggedObjectClass@@@@QAE@HPBUDrawRecord@FoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x004D2E40
// ?Increase_Table_Size@?$IndexClass@HPAVFoggedObjectClass@@@@AAE_NH@Z

// TEMPLATE: GAMEMD 0x004D2ED0
// ?search_compfunc@?$IndexClass@HPAVFoggedObjectClass@@@@CAHPBX0@Z

// TEMPLATE: GAMEMD 0x004D2F00
// ?Binary_Search@@YIPAUNodeElement@?$IndexClass@HPAVFoggedObjectClass@@@@PAU12@HABU12@@Z
template IndexClass<int, FoggedObjectClass *>::NodeElement * Binary_Search(IndexClass<int, FoggedObjectClass *>::NodeElement *, int, IndexClass<int, FoggedObjectClass *>::NodeElement const &);
