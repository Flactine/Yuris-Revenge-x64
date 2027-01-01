// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).


#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a_bridges.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/shroud_changes.h"
#include "game/debug_log.h"
#endif
#include "geometry.h"
#include "mouse.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "_map.h"
#include "game/ecs/cell_signals.h"
#include "_rules.h"
#include "rules.h"
#endif
#include "_mixfile.h"
#include "animtype.h"
#include "builtype.h"
#include "cell.h"
#include "data.h"
#include "hashtable.h"
#include "isotype.h"
#include "mixfile.h"
#include "msanim.h"
#include "overtype.h"
#include "rawfile.h"
#include "scenario.h"
#include "shapeset.h"
#include "smudtype.h"
#include "swizzle.h"
#include "terrtype.h"
#include "xmouse.h"
#if defined(YR_X64_DX11)
#include "game/render_planning.h"
#endif

Mouse * MouseCursor;

#define MOUSE_HOTSPOT_CENTER 12345
#define MOUSE_HOTSPOT_MAX 54321

// SYNTHETIC: GAMEMD 0x005BD7E0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x005BD810 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x005BD830 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x005BD850 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x005BD870 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x005BD890 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x005BD8B0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x005BD8F0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x005BD920 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x005BD950 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x005BD980 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x005BD990 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x005BD9B0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x005BD9D0 SYMBOL
// _$E41

ShapeSet const * MouseClass::MouseShapes;

static bool MouseShapesLoaded;

// SYNTHETIC: GAMEMD 0x005BD9F0 SYMBOL
// _$E173
// SYNTHETIC: GAMEMD 0x005BDA20 SYMBOL
// _$E170
CDTimerClass<SystemTimerClass> MouseClass::Timer = 0;

// FUNCTION: GAMEMD 0x005BDA40
MouseClass::MouseClass(void) :
	IsSmall(false),
	CurrentMouseShape(MOUSE_NORMAL),
	NormalMouseShape(MOUSE_NORMAL),
	Frame(0)
{
}

// FUNCTION: GAMEMD 0x005BDA80
void MouseClass::Set_Default_Mouse(MouseType mouse, bool size)
{
	NormalMouseShape = mouse;
	Override_Mouse_Shape(mouse, size);
}

// FUNCTION: GAMEMD 0x005BDAA0
void MouseClass::Revert_Mouse_Shape(void)
{
	Override_Mouse_Shape(NormalMouseShape, false);
}

// FUNCTION: GAMEMD 0x005BDAB0
void MouseClass::Mouse_Small(bool wsmall)
{
	if (IsSmall == wsmall) {
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (wsmall && MouseControl[CurrentMouseShape].SmallFrame < 0) return;
	Frame = 0;
#endif
	IsSmall = wsmall;

	MouseCursor->Set_Cursor(Get_Mouse_Hotspot(CurrentMouseShape), MouseShapes, Get_Mouse_Current_Frame(CurrentMouseShape, wsmall));
}

// FUNCTION: GAMEMD 0x005BDB90
int MouseClass::Get_Mouse_Start_Frame(MouseType mouse, bool wsmall) const
{
	MouseStruct const * control = &MouseControl[mouse];

	if (wsmall) {
		if (control->SmallFrame != -1) {
			return(control->SmallFrame);
		}
	}

	return(control->StartFrame);
}

// FUNCTION: GAMEMD 0x005BDBC0
int MouseClass::Get_Mouse_Current_Frame(MouseType mouse, bool wsmall) const
{
	return(Frame + Get_Mouse_Start_Frame(mouse, wsmall));
}

// FUNCTION: GAMEMD 0x005BDC00
Point2D MouseClass::Get_Mouse_Hotspot(MouseType mouse) const
{
	Point2D hotspot(0,0);

	MouseStruct const * control = &MouseControl[mouse];

	if (control->X == MOUSE_HOTSPOT_CENTER) {
		hotspot.X = MouseShapes->Get_Width() / 2;
	}
	if (control->X == MOUSE_HOTSPOT_MAX) {
		hotspot.X = MouseShapes->Get_Width();
	}

	if (control->Y == MOUSE_HOTSPOT_CENTER) {
		hotspot.Y = MouseShapes->Get_Height() / 2;
	}
	if (control->Y == MOUSE_HOTSPOT_MAX) {
		hotspot.Y = MouseShapes->Get_Height();
	}

	return(hotspot);
}

// FUNCTION: GAMEMD 0x005BDC80
bool MouseClass::Override_Mouse_Shape(MouseType mouse, bool wsmall)
{
	MouseStruct const * control = &MouseControl[mouse];
	static bool startup = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (mouse > MOUSE_NORMAL && int(mouse) < 86 && Rule && int(mouse) < Rule->MouseCursors.Count()) {
		auto const &entry = Rule->MouseCursors[int(mouse)];
		if (entry.Changed && Use_Custom(entry.Shape, wsmall, false)) return true;
	}
#endif

	if (control->SmallFrame == -1) {
		wsmall = false;
	}

	if (!startup || (MouseShapes && ((mouse != CurrentMouseShape) || (wsmall != IsSmall)))) {
		startup = true;

		Timer = control->FrameRate;
		Frame = 0;

		MouseCursor->Set_Cursor(Get_Mouse_Hotspot(mouse), MouseShapes, Get_Mouse_Current_Frame(mouse, wsmall));
		CurrentMouseShape = mouse;
		IsSmall = wsmall;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005BDDC0
void MouseClass::AI(KeyNumType &input, Point2D const & xy)
{
	MouseStruct const * control = &MouseControl[CurrentMouseShape];

	if (control->FrameRate && Timer == 0) {

		Frame++;
		if (IsSmall) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Frame %= MAX(control->SmallFrameCount, 1);
#else
			Frame %= control->SmallFrameCount;
#endif
		} else {
			Frame %= control->FrameCount;
		}
		Timer = control->FrameRate;

		MouseCursor->Set_Cursor(Get_Mouse_Hotspot(CurrentMouseShape), MouseShapes, Get_Mouse_Current_Frame(CurrentMouseShape, IsSmall));
	}

	BASECLASS::AI(input, xy);
}

#include "filesystem.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "ccfile.h"
#include "game/extensions/cursor_art.h"
#include "game/extensions/service_lookup.h"
#include <memory>

namespace {
std::unique_ptr<unsigned char[]> cursorSheet;
#if defined(YR_X64_DX11)
// Owned by the same FileSystem cache as the original MOUSE.SHA.
const ShapeSet* waypointSheet{};
#endif

// Resolve the fixed table once when a replacement is requested. Slot 86 is
// the runtime Ares cursor, validated separately by Use_Custom on selection.
int Required_Cursor_Frames()
{
	int frames = 0;
	for (int i = 0; i < 86; ++i) {
		const auto c = MouseClass::Stock_Cursor(i);
		frames = MAX(frames, c.Frame + MAX(1, c.Count));
		if (c.Mini >= 0) frames = MAX(frames, c.Mini + MAX(1, c.MiniCount));
	}
	return frames;
}

std::unique_ptr<unsigned char[]> Read_Cursor_Sheet(const char* name)
{
	CCFileClass file(name);
	if (!file.Is_Available() || !file.Open(FileClass::READ)) return {};
	const int size = file.Size();
	short header[4]{};
	if (file.Read(header, sizeof(header)) != sizeof(header) || header[0] != 0 ||
		header[1] < 1 || header[2] < 1 || header[3] < Required_Cursor_Frames()) return {};
	const int firstPixel = int(sizeof(header) + header[3] * sizeof(SHPFrame));
	if (firstPixel > size) return {};
	auto bytes = std::make_unique<unsigned char[]>(size);
	memcpy(bytes.get(), header, sizeof(header));
	const int rest = size - int(sizeof(header));
	if (file.Read(bytes.get() + sizeof(header), rest) != rest) return {};

	// The overlay consumes direct index rows. Check offsets once before the
	// sheet is visible to the mouse thread, including additional Ares frames.
	for (int i = 0; i < header[3]; ++i) {
		SHPFrame frame{};
		memcpy(&frame, bytes.get() + sizeof(header) + i * sizeof(frame), sizeof(frame));
		if (!frame.Offset && (!frame.Width || !frame.Height)) continue;
		if ((frame.Flags & 2) || frame.Left < 0 || frame.Top < 0 || frame.Width <= 0 || frame.Height <= 0 ||
			frame.Left + frame.Width > header[1] || frame.Top + frame.Height > header[2] ||
			frame.Offset < firstPixel || frame.Offset > size - frame.Width * frame.Height) return {};
	}
	return bytes;
}
}
#endif

#if defined(YR_X64_DX11)
const ShapeSet* YR::Display::WaypointArt() noexcept
{
	return cursorSheet ? waypointSheet : MouseClass::MouseShapes;
}
#endif

// FUNCTION: GAMEMD 0x005BDF30
void MouseClass::One_Time(void)
{
	BASECLASS::One_Time();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Options.Load_Settings and the expansion MIX setup both precede Map.One_Time.
	auto* service = GameExtensions::Lookup<YR_CursorArtV1>(YR_CURSOR_ART_SERVICE, 1);
	if (service && service->select_image) {
		const auto cfg = GameExtensions::ConfigView(nullptr, "");
		char name[136]{};
		if (service->select_image(service->state, &cfg, name, sizeof(name)) && *name) {
			name[sizeof(name) - 1] = 0;
			auto image = Read_Cursor_Sheet(name);
			if (image) {
				MouseShapes = reinterpret_cast<ShapeSet const*>(image.get());
				MouseShapesLoaded = false;
				if (MouseCursor) MouseCursor->Set_Cursor(Get_Mouse_Hotspot(CurrentMouseShape),
					MouseShapes, Get_Mouse_Current_Frame(CurrentMouseShape, IsSmall));
#if defined(YR_X64_DX11)
				waypointSheet = static_cast<const ShapeSet*>(FileSystem::LoadFile("MOUSE.SHA", false));
#endif
				cursorSheet = std::move(image);
				return;
			}
			YR::DebugLog::Message("Cursor artwork missing or invalid, using stock sheet.\n");
		}
	}
#endif
	MouseShapes = (ShapeSet const *)FileSystem::LoadWholeFileEx("MOUSE.SHA", MouseShapesLoaded);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace AresSW { void ResetHover(); }
#endif
// FUNCTION: GAMEMD 0x005BDF50
void MouseClass::Init_Clear(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresSW::ResetHover();
	MiniBlocked = false;
#endif
	BASECLASS::Init_Clear();
	IsSmall = false;
	NormalMouseShape = MOUSE_NORMAL;
}

static HRESULT Read_Cell(IStream * stream, Cell & cell)
{
	return stream->Read(&cell, sizeof(cell), NULL);
}

// FUNCTION: GAMEMD 0x005BDF70
HRESULT MouseClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShroudChanges::state.Invalidate();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresSW::ResetHover();
	MiniBlocked = false;
#endif
	int i;

	TaggedCells.Clear();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::CellSignals::Clear();
#endif
	PendingBridgeCells.Clear();

	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		int theater;
		result = stream->Read(&theater, sizeof(theater), NULL);
		if (FAILED(result)) {
			return(result);
		}

		LastTheater = THEATER_NONE;

		Free_Cells();

		delete CellSubzones;
		CellSubzones = NULL;
		delete CellZones;
		CellZones = NULL;
		delete ZoneAdjacency;
		ZoneAdjacency = NULL;

		for (i = 0; i < SUBZONE_COUNT; i++) {
			SubzoneTracking[i].Clear();
		}

		for (i = 0; i < MZONE_COUNT; i++) {
			delete Zones[i];
			Zones[i] = NULL;
		}

		for (i = 0; i < SUBZONE_COUNT; i++) {
			if (SubzoneConnectionHashTable[i] != NULL) {
				delete SubzoneConnectionHashTable[i];
				SubzoneConnectionHashTable[i] = NULL;
			}
		}

		Array.Clear();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Do not leave serialized vector pointers in a live object on short reads.
		std::vector<unsigned char> image(sizeof(*this));
		ULONG loadedBytes = 0;
		if (stream->Read(image.data(), sizeof(*this), &loadedBytes) != S_OK || loadedBytes != sizeof(*this))
			return STG_E_READFAULT;
		for (auto &strip : Column) {
			using Entries = decltype(strip.Buildables);
			strip.Buildables.~Entries();
		}
		memcpy(this, image.data(), sizeof(*this));
#else
		result = stream->Read(this, sizeof(*this), NULL);
		if (FAILED(result)) {
			return(result);
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// NoInit resets crate locations. Keep that behavior when the mission
		// requests the original overlay removal, so no invisible timers remain.
		CrateClass loaded_crates[ARRAY_SIZE(Crates)];
		if (Rule->FixCratesOnLoad) {
			for (int crate = 0; crate < ARRAY_SIZE(Crates); ++crate) loaded_crates[crate] = Crates[crate];
		}
#endif
		new (this) MouseClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The transient custom slot is populated on hover, never restored from another session.
		if (unsigned(CurrentMouseShape) >= 86 || unsigned(NormalMouseShape) >= 86) {
			CurrentMouseShape = NormalMouseShape = MOUSE_NORMAL;
			Frame = 0;
			IsSmall = false;
		}
		if (Rule->FixCratesOnLoad) {
			for (int crate = 0; crate < ARRAY_SIZE(Crates); ++crate) Crates[crate] = loaded_crates[crate];
		}
#endif

		for (i = 0; i < SidebarClass::STRIPS; i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto &strip = Column[i];
			// Bound corrupt save lengths before allocating. This is not a UI limit.
			if (strip.BuildableCount < 0 || strip.BuildableCount > (1 << 20)) return STG_E_READFAULT;
			if (!strip.BuildableCount) continue;
			strip.Buildables.resize(strip.BuildableCount);
			const ULONG bytes = static_cast<ULONG>(strip.Buildables.size() * sizeof(strip.Buildables[0]));
			ULONG loaded = 0;
			if (stream->Read(strip.Buildables.data(), bytes, &loaded) != S_OK || loaded != bytes)
				return STG_E_READFAULT;
			for (int j = 0; j < strip.BuildableCount; j++) {
#else
			for (int j = 0; j < SidebarClass::StripClass::MAX_BUILDABLES; j++) {
#endif
				Swizzle_Pointer(&Column[i].Buildables[j].Factory);
			}
		}

		Swizzle_Pointer(&PendingObjectPtr);
		Swizzle_Pointer(&PendingObject);
		Swizzle_Pointer(&FollowingObjectPtr);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!MapLimits::Valid(PlayRect.Width, PlayRect.Height)) return STG_E_INVALIDHEADER;
		const int stride = PlayRect.Width + PlayRect.Height + 1;
		if (CellZoneCount != stride * stride || ZoneCount < 1 || ZoneCount > 0xfffe) return STG_E_INVALIDHEADER;
#endif
		Alloc_Cells();
		Init_Cells();

		CellSubzones = NULL;
		CellZones = NULL;

		Set_Map_Dimensions(PlayRect, 1, 0, false);

		if (CellSubzones) {
			delete CellSubzones;
			CellSubzones = NULL;
		}
		if (CellZones) {
			delete CellZones;
			CellZones = NULL;
		}

		CellSubzones = new CellSubzoneStruct[CellZoneCount];
		CellZones = new CellZoneStruct[CellZoneCount];
		ZoneAdjacency = new ZONE_PAIR_HASH_SET(20, 256, SubzoneHash);

		for (i = 0; i < SUBZONE_COUNT; i++) {
			int v = (1 << (i + 1));
			SubzoneTracking[i].Clear();
			SubzoneTracking[i].Set_Growth_Step((4 * PlayRect.Width * PlayRect.Height) / (v * v));
			SUBZONE_CONNECTION_HASH_SET * connections = new SUBZONE_CONNECTION_HASH_SET(20, 256, SubzonePairHash);
			SubzoneConnectionHashTable[i] = connections;
		}

		result = stream->Read(CellZones, sizeof(*CellZones) * CellZoneCount, NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (i = 0; i < MZONE_COUNT; i++) {
			Zones[i] = new unsigned short[ZoneCount];
			result = stream->Read(Zones[i], sizeof(unsigned short) * ZoneCount, NULL);
			if (FAILED(result)) {
				return(result);
			}
		}

		int zcount = 0;
		result = stream->Read(&zcount, sizeof(zcount), NULL);
		if (FAILED(result)) {
			return(result);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (result!=S_OK || unsigned(zcount)>MAP_CELL_W*MAP_CELL_H) return STG_E_READFAULT;
		GameExtensions::Modules::bridges.Reset(&ZoneConnections);
#endif
		ZoneConnections.Clear();
		for (i = 0; i < zcount; i++) {
			ZoneConnectionClass zcon;
			result = stream->Read(&zcon, sizeof(zcon), NULL);
			if (FAILED(result)) {
				return(result);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (result!=S_OK || !ZoneConnections.Add(zcon)) {
				GameExtensions::Modules::bridges.Reset();
				return STG_E_READFAULT;
			}
			GameExtensions::Modules::bridges.Appended(ZoneConnections);
#else
			ZoneConnections.Add(zcon);
#endif
		}

		for (i = 0; i < Array.Length(); i++) {
			if (Array[i] != NULL) {
				delete Array[i];
				Array[i] = NULL;
			}
		}
		int count;
		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < count; i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			IUnknownPtr cell;
			result = OleLoadFromStream(stream, IID_IUnknown, reinterpret_cast<void **>(&cell));
			if (FAILED(result)) {
				return(result);
			}
#else
			LPVOID ptr;
			OleLoadFromStream(stream, IID_IUnknown, &ptr);
#endif
		}

		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < count; i++) {
			Cell cell;
			result = Read_Cell(stream, cell);
			if (FAILED(result)) {
				return(result);
			}
			TaggedCells.Add(cell);
		}

		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < count; i++) {
			Cell cell;
			result = Read_Cell(stream, cell);
			if (FAILED(result)) {
				return(result);
			}
			PendingBridgeCells.Add(cell);
		}

		TerrainTypeClass::Init(Scen->Theater);
		if (Scen->Theater != LastTheater) {
			IsometricTileTypeClass::Read_Control_File(Scen->Theater, true);
		} else {
			IsometricTileTypeClass::Clear_Use_Counts();
		}
		IsometricTileTypeClass::Load_Tiles(false, false);
		OverlayTypeClass::Init(Scen->Theater);
		BuildingTypeClass::Init(Scen->Theater);
		AnimTypeClass::Init(Scen->Theater);
		SmudgeTypeClass::Init(Scen->Theater);
		DraggedWaypoint = NULL;
		LastTheater = Scen->Theater;

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x005BE6D0
HRESULT MouseClass::Save(IStream * stream)
{
	int i;
	int count;
	HRESULT result = BASECLASS::Save(stream);
	if (SUCCEEDED(result)) {
		int theater = Scen->Theater;
		result = stream->Write(&theater, sizeof(theater), NULL);
		if (FAILED(result)) {
			return(result);
		}

		result = stream->Write(this, sizeof(*this), NULL);
		if (FAILED(result)) {
			return(result);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		for (const auto &strip : Column) {
			if (strip.Buildables.empty()) continue;
			const ULONG bytes = static_cast<ULONG>(strip.Buildables.size() * sizeof(strip.Buildables[0]));
			ULONG written = 0;
			if (stream->Write(strip.Buildables.data(), bytes, &written) != S_OK || written != bytes)
				return STG_E_WRITEFAULT;
		}
#endif
		result = stream->Write(CellZones, sizeof(*CellZones) * CellZoneCount, NULL);
		if (FAILED(result)) {
			return(result);
		}

		for (i = 0; i < MZONE_COUNT; i++) {
			result = stream->Write(Zones[i], sizeof(unsigned short) * ZoneCount, NULL);
			if (FAILED(result)) {
				return(result);
			}
		}

		int zcount = ZoneConnections.Count();
		result = stream->Write(&zcount, sizeof(zcount), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < zcount; i++) {
			ZoneConnectionClass zcon = ZoneConnections[i];
			result = stream->Write(&zcon, sizeof(zcon), NULL);
			if (FAILED(result)) {
				return(result);
			}
		}

		count = 0;
		Reset_Iterator();
		CellClass *cptr = Iterate();
		while (cptr != NULL) {
			Cell cell = cptr->CellID;
			if (Is_Valid(cell)) {
				count++;
			}
			cptr = Iterate();
		}
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}

		Reset_Iterator();
		cptr = Iterate();
		while (cptr != NULL) {
			Cell cell = cptr->CellID;
			if (Is_Valid(cell)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				result = OleSaveToStream(cptr, stream);
				if (FAILED(result)) {
					return(result);
				}
#else
				OleSaveToStream(cptr, stream);
#endif
				count--;
			}
			cptr = Iterate();
		}
		if (count != 0) {
			return(result);
		}

		count = TaggedCells.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < count; i++) {
			result = stream->Write(&TaggedCells[i], sizeof(TaggedCells[i]), NULL);
			if (FAILED(result)) {
				return(result);
			}
		}

		count = PendingBridgeCells.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return(result);
		}
		for (i = 0; i < count; i++) {
			result = stream->Write(&PendingBridgeCells[i], sizeof(PendingBridgeCells[0]), NULL);
			if (FAILED(result)) {
				return(result);
			}
		}

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x005BE940
void Free_Mouse_Shapes(void)
{
#if defined(YR_X64_DX11)
	waypointSheet = nullptr;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (cursorSheet) {
		if (MouseClass::MouseShapes == reinterpret_cast<ShapeSet const*>(cursorSheet.get()))
			MouseClass::MouseShapes = nullptr;
		cursorSheet.reset();
	}
#endif
	if (MouseClass::MouseShapes) {
		delete (SHPStruct *)MouseClass::MouseShapes;
		MouseShapesLoaded = false;
	}
	MouseClass::MouseShapes = NULL;
}

// FUNCTION: GAMEMD 0x005BE970
int MouseClass::Get_Mouse_Start_Frame(MouseType mouse) const
{
	return(MouseControl[mouse].StartFrame);
}

// FUNCTION: GAMEMD 0x005BE990
int MouseClass::Get_Mouse_Frame_Count(MouseType mouse) const
{
	return(MouseControl[mouse].FrameCount);
}

MouseClass::MouseClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x005BE9B0
// ??0TabClass@@QAE@ABVNoInitClass@@@Z

// SYNTHETIC: GAMEMD 0x005BE9E0
// ??_GTabClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x005BEA30
// ??0?$DynamicVectorClass@U?$HashObject@II@@@@QAE@IPBU?$HashObject@II@@@Z

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool MouseClass::MiniBlocked = false;

AresCursor MouseClass::Stock_Cursor(int index)
{
	if (unsigned(index) >= 86) return {};
	auto const &c = MouseControl[index];
	return {c.StartFrame, c.FrameCount, c.FrameRate, c.SmallFrame, c.SmallFrameCount, c.X, c.Y};
}

bool MouseClass::Use_Custom(AresCursor const &cursor, bool miniMode, bool setDefault)
{
	if (!cursor.Count || !MouseShapes || !cursor.Fits(MouseShapes->Get_Count(), false)) return false;
	if (miniMode && !cursor.Fits(MouseShapes->Get_Count(), true)) {
		MiniBlocked = true;
		Map.Set_Default_Mouse(MOUSE_NORMAL, true);
		return true;
	}
	constexpr int slot = 86;
	auto &c = MouseControl[slot];
	if (c.StartFrame != cursor.Frame || c.FrameCount != cursor.Count || c.FrameRate != cursor.Rate ||
		c.SmallFrame != cursor.Mini || c.SmallFrameCount != cursor.MiniCount || c.X != cursor.X || c.Y != cursor.Y) {
		c = { cursor.Frame, cursor.Count, cursor.Rate, cursor.Mini, cursor.MiniCount, cursor.X, cursor.Y };
		if (Map.CurrentMouseShape == MouseType(slot)) Map.CurrentMouseShape = MOUSE_NORMAL;
	}
	if (setDefault) Map.Set_Default_Mouse(MouseType(slot), miniMode);
	else Map.Override_Mouse_Shape(MouseType(slot), miniMode);
	return true;
}

MouseClass::MouseStruct MouseClass::MouseControl[87] = {
#else
MouseClass::MouseStruct MouseClass::MouseControl[86] = {
#endif
	{0, 1, 0, 1, 1, 0, 0},
	{2, 1, 0, -1, -1, 12345, 0},
	{3, 1, 0, -1, -1, 54321, 0},
	{4, 1, 0, -1, -1, 54321, 12345},
	{5, 1, 0, -1, -1, 54321, 54321},
	{6, 1, 0, -1, -1, 12345, 54321},
	{7, 1, 0, -1, -1, 0, 54321},
	{8, 1, 0, -1, -1, 0, 12345},
	{9, 1, 0, -1, -1, 0, 0},
	{10, 1, 0, -1, -1, 12345, 0},
	{11, 1, 0, -1, -1, 54321, 0},
	{12, 1, 0, -1, -1, 54321, 12345},
	{13, 1, 0, -1, -1, 54321, 54321},
	{14, 1, 0, -1, -1, 12345, 54321},
	{15, 1, 0, -1, -1, 0, 54321},
	{16, 1, 0, -1, -1, 0, 12345},
	{17, 1, 0, -1, -1, 0, 0},
	{18, 13, 4, -1, -1, 12345, 12345},
	{31, 10, 4, 42, 10, 12345, 12345},
	{41, 1, 0, 52, 1, 12345, 12345},
	{53, 5, 4, 63, 5, 12345, 12345},
	{58, 5, 4, 63, 5, 12345, 12345},
	{68, 5, 4, 73, 5, 12345, 12345},
	{78, 10, 4, -1, 10, 12345, 12345},
	{88, 1, 0, -1, 1, 12345, 12345},
	{89, 10, 4, 100, 10, 12345, 12345},
	{99, 1, 0, 63, 1, 12345, 12345},
	{110, 9, 4, -1, -1, 12345, 12345},
	{119, 1, 0, -1, -1, 12345, 12345},
	{120, 9, 4, -1, -1, 12345, 12345},
	{129, 10, 4, -1, -1, 12345, 12345},
	{139, 10, 4, -1, -1, 12345, 12345},
	{149, 1, 0, -1, -1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{170, 20, 4, -1, -1, 12345, 12345},
	{150, 20, 4, -1, -1, 12345, 12345},
#else
	{150, 20, 4, -1, -1, 12345, 12345},
	{170, 20, 4, -1, -1, 12345, 12345},
#endif
	{190, 1, 0, -1, -1, 12345, 12345},
	{191, 7, 0, -1, -1, 12345, 12345},
	{199, 5, 0, -1, -1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{204, 5, 4, -1, -1, 12345, 12345},
#else
	{204, 5, 0, -1, -1, 12345, 12345},
#endif
	{209, 5, 0, -1, -1, 12345, 12345},
	{214, 5, 0, -1, -1, 12345, 12345},
	{219, 5, 0, -1, -1, 12345, 12345},
	{224, 5, 0, -1, -1, 12345, 12345},
	{229, 5, 0, -1, -1, 12345, 12345},
	{234, 5, 0, -1, -1, 12345, 12345},
	{239, 10, 0, -1, -1, 12345, 12345},
	{249, 10, 0, -1, -1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{259, 10, 4, 516, -1, 12345, 12345},
#else
	{259, 10, 0, 516, -1, 12345, 12345},
#endif
	{269, 10, 0, -1, -1, 12345, 12345},
	{356, 1, 0, -1, -1, 12345, 12345},
	{279, 20, 4, 514, 1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{299, 10, 4, -1, -1, 12345, 12345},
#else
	{299, 10, 0, -1, -1, 12345, 12345},
#endif
	{309, 10, 4, -1, -1, 12345, 12345},
	{319, 10, 4, 513, 1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{329, 10, 4, -1, -1, 12345, 12345},
#else
	{329, 10, 0, -1, -1, 12345, 12345},
#endif
	{339, 6, 0, -1, -1, 12345, 12345},
	{345, 1, 0, -1, -1, 12345, 12345},
	{346, 5, 0, -1, -1, 12345, 12345},
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{357, 12, 4, -1, -1, 12345, 12345},
#else
	{357, 12, 0, -1, -1, 12345, 12345},
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{369, 15, 4, -1, -1, 12345, 12345},
#else
	{369, 15, 0, -1, -1, 12345, 12345},
#endif
	{384, 1, 0, -1, -1, 12345, 12345},
	{385, 1, 0, -1, -1, 12345, 12345},
	{386, 1, 0, -1, -1, 12345, 12345},
	{387, 1, 0, -1, -1, 12345, 12345},
	{388, 1, 0, -1, -1, 12345, 12345},
	{389, 1, 0, -1, -1, 12345, 12345},
	{390, 1, 0, -1, -1, 12345, 12345},
	{391, 1, 0, -1, -1, 12345, 12345},
	{392, 1, 0, -1, -1, 12345, 12345},
	{393, 1, 0, -1, -1, 12345, 12345},
	{394, 10, 4, -1, -1, 12345, 12345},
	{404, 9, 4, 63, 5, 12345, 12345},
	{413, 9, 4, -1, -1, 12345, 12345},
	{422, 9, 4, -1, -1, 12345, 12345},
	{431, 1, 0, -1, -1, 12345, 12345},
	{432, 1, 0, -1, -1, 12345, 12345},
	{433, 1, 0, -1, -1, 12345, 12345},
	{434, 1, 0, -1, -1, 12345, 12345},
	{435, 15, 4, -1, -1, 12345, 12345},
	{450, 10, 4, -1, 1, 12345, 12345},
	{460, 10, 4, -1, -1, 12345, 12345},
	{470, 10, 4, -1, -1, 12345, 12345},
	{480, 8, 4, -1, -1, 12345, 12345},
	{488, 8, 4, 516, -1, 12345, 12345},
	{496, 8, 4, 515, 1, 12345, 12345},
	{504, 8, 4, 512, 1, 12345, 12345},
};
