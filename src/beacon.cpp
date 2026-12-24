// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "ftimer.h"
#include "rect.h"
#include "globals.h"
#include "geometry.h"

// SYNTHETIC: GAMEMD 0x0042FF80 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0042FFA0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0042FFD0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0042FFF0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00430010 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00430030 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00430050 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00430070 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004300B0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004300E0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00430110 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00430140 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00430150 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00430170 SYMBOL
// _$E41

#include "_convert.h"
#include "mouse.h"
#include <windows.h>
#include <mmsystem.h>
#include <wchar.h>
#include "beacon.h"
#include "bitfont.h"
#include "convert.h"
#include "draw.h"
#include "dsurface.h"
#include "house.h"
#include "scheme.h"
#include "session.h"
#include "shapeset.h"
#include "surface.h"
#include "tactical.h"
#if defined(YR_X64_DX11)
#include "game/gpu_radar_overlays.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/spawn_playback.h"
#include "game/spawn_replay.h"
#include "game/spawn_replay_side.h"
#include "game/extensions/battle_scene.h"
#include <algorithm>
#include "game/extensions/yrpp_b_commands.h"
namespace {
// Native beacon slots outlive module connections. Keep a compact insertion
// order attached to the live singleton only, never to extension pointers.
struct SlotOrder {
	unsigned char first=0,second=0,last=0; // slot+1, zero means empty
	void remove(int value) noexcept {
		if (first==value) { first=second; second=last; last=0; }
		else if (second==value) { second=last; last=0; }
		else if (last==value) last=0;
	}
	void placed(int slot) noexcept {
		remove(slot+1);
		(!first ? first : !second ? second : last)=static_cast<unsigned char>(slot+1);
	}
};
SlotOrder sequence[8];
}
#endif

extern template Rect const Intersect<int>(Rect const &, Rect const &, int *, int *);
extern Tactical * TacticalMap;
extern MouseClass Map;
ShapeSet * BeaconArt;
ShapeSet * RadarBeaconArt;

// SYNTHETIC: GAMEMD 0x00430190 SYMBOL
// _$E134
// SYNTHETIC: GAMEMD 0x004301C0 SYMBOL
// _$E132
BeaconManagerClass BeaconManager;

// FUNCTION: GAMEMD 0x00430210
BeaconClass::BeaconClass(void)
{
	BeaconCoord = COORD_NONE;
	IsActive = 0;
	IsFlashing = 0;
	memset(Text, 0, sizeof(Text));
}

// FUNCTION: GAMEMD 0x00430250
void BeaconClass::Draw(Surface * surface, Rect bounds)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!BeaconArt || BeaconManager.BeaconFrameCount < 2) return;
#endif
	ColorScheme * scheme = ColorSchemes[Houses[HouseID]->Scheme];
	Point2D pt;
	if (!TacticalMap->Coord_To_Pixel(BeaconCoord, pt)) {
		return;
	}

	int half = BeaconManager.BeaconFrameCount / 2;
	Draw_Shape(*surface, *(ConvertClass *)scheme->Converter, BeaconArt, ::Frame % half + (IsFlashing ? half : 0), pt, bounds, (ShapeFlags_Type)0x600, 0, 0, ZGRAD_GROUND, 1000, 0, 0, 0, Point2D(0, 0));

	if (wcslen(Text) == 0) {
		return;
	}
	wchar_t text[128];
	memcpy(text, Text, sizeof(text));

	if (IsFlashing) {
		if (Session.Messages.Is_Edit() && timeGetTime() % 500 < 250) {
			wchar_t * cursor = wcsrchr(text, L'_');
			if (cursor && wcslen(cursor) == 1) {
				*cursor = L' ';
			}
		}
	}
	if (!IsFlashing || !Session.Messages.Is_Edit()) {
		wchar_t * cursor = wcsrchr(text, L'_');
		if (!cursor || wcslen(cursor) != 1) {
			cursor = wcsrchr(text, L' ');
			if (cursor && wcslen(cursor) == 1) {
				*cursor = 0;
			}
		} else {
			*cursor = 0;
		}
	}

	BitFont * font = BitFont::Instance;
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height, 200);
	Rect box(pt.X - width / 2 - 4, pt.Y + 32, width + 8, height + 8);
	RGBClass rgb = scheme->HSV;
	Rect clip = Intersect<int>(box, bounds, 0, 0);
	int color = DSurface::Build_Hicolor_Pixel(rgb);
	surface->Fill_Rect(clip, 0);
	surface->Draw_Rect(clip, color);
	font->SetClipMode(true);
	LTRBStruct ltrb = { bounds.X, bounds.Y, bounds.X + bounds.Width - 1, bounds.Y + bounds.Height - 1 };
	font->SetBounds(&ltrb);
	font->SetColor(color);
	BitText::Instance->DrawText(font, surface, text, box.X + 4, box.Y + 4, 200, box.Height, false, 0, 0);
}

// FUNCTION: GAMEMD 0x00430580
void __stdcall FUN_00430580(int, int, int, int, int, int, int)
{
}

// FUNCTION: GAMEMD 0x00430590
void BeaconClass::SetCoordAndHouse(Coord coord, int house)
{
	if (!(coord == COORD_NONE)) {
		BeaconCoord = coord;
	}
	if (house < 8) {
		HouseID = house;
		IsActive = 1;
	}
}

// FUNCTION: GAMEMD 0x004305E0
void BeaconClass::SetFlashing(bool flashing)
{
	IsFlashing = flashing;
}

// FUNCTION: GAMEMD 0x00430600
void FUN_00430600(void)
{
}

// FUNCTION: GAMEMD 0x00430610
void BeaconClass::ClearActive(void)
{
	IsActive = 0;
}

// FUNCTION: GAMEMD 0x00430620
void BeaconClass::SetText(wchar_t const * text)
{
	memset(Text, 0, sizeof(Text));
	if (text) {
		wcsncpy(Text, text, 127);
	}
}

// FUNCTION: GAMEMD 0x00430650
void BeaconClass::DrawRadar(Surface * surface, Rect bounds, bool toclear)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!RadarBeaconArt || BeaconManager.RadarBeaconAnimPeriod <= 0) return;
#endif
	int frame = ::Frame % BeaconManager.RadarBeaconAnimPeriod;
	if (frame >= BeaconManager.RadarBeaconFrameCount + 1 && !toclear) {
		return;
	}

	Point2D pt = Map.Coord_To_Radar_Pixel(BeaconCoord, true);
	if (frame < BeaconManager.RadarBeaconFrameCount && !toclear) {
#if defined(YR_X64_DX11)
		auto& drawer = *(ConvertClass *)ColorSchemes[Houses[HouseID]->Scheme]->Converter;
		if (!YR::Display::RadarOverlayScope::Beacon(*surface, drawer, RadarBeaconArt, frame, pt, bounds))
#endif
		Draw_Shape(*surface, *(ConvertClass *)ColorSchemes[Houses[HouseID]->Scheme]->Converter, RadarBeaconArt, frame, pt, bounds, (ShapeFlags_Type)0x600, 0, 0, ZGRAD_GROUND, 1000, 0, 0, 0, Point2D(0, 0));
	}

	int w = BeaconManager.RadarBeaconSize.X;
	int h = BeaconManager.RadarBeaconSize.Y;
	Rect box(pt.X - w / 2, pt.Y - h / 2, w, h);
	Map.LastDrawRect = Intersect<int>(Union(Map.LastDrawRect, box.Bias_To(Map.RadarRect)), Map.RadarRect, 0, 0);

	for (int y = box.Y; y < box.Y + h; y++) {
		for (int x = box.X; x < box.X + w; x++) {
			Map.Radar_Pixel(Point2D(x, y));
		}
	}
}

// FUNCTION: GAMEMD 0x004308B0
bool BeaconClass::VisibleToPlayer(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!PlayerPtr || HouseID < 0 || HouseID >= 8 || HouseID >= Houses.Count() || !Houses[HouseID]) return false;
	if (Session.MultiplayerObserver || YR::Spawn::Replay::Spectating()) return IsActive && !Houses[HouseID]->IsDefeated;
#endif
	if (IsActive && PlayerPtr->Is_Ally((HousesType)HouseID) && Houses[HouseID]->Is_Ally(PlayerPtr) && !Houses[HouseID]->IsDefeated) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00430910
BeaconManagerClass::BeaconManagerClass(void)
{
	memset(Beacons, 0, sizeof(Beacons));
	AllocatedCount = 0;
	RadarBeaconAnimPeriod = 0;
}

// FUNCTION: GAMEMD 0x00430930
BeaconManagerClass::~BeaconManagerClass(void)
{
	Reset();
}

// FUNCTION: GAMEMD 0x00430980
void BeaconManagerClass::Reset(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (this==&BeaconManager) std::fill_n(sequence,8,SlotOrder{});
#endif
	if (AllocatedCount) {
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				if (Beacons[i][j]) {
					delete Beacons[i][j];
					Beacons[i][j] = 0;
				}
			}
		}
		AllocatedCount = 0;
	}
}

#include "rawfile.h"
#include "filesystem.h"
void * Load_Alloc_Data(FileClass & file);
void __cdecl FUN_004068E0(char const * format, ...);
void __fastcall Unselect_All(void);

// FUNCTION: GAMEMD 0x004309D0
void BeaconManagerClass::LoadArt(void)
{
	RawFileClass file("PBEACON.SHP");
	BeaconArt = (ShapeSet *)Load_Alloc_Data(file);
	if (!BeaconArt) {
		BeaconArt = (ShapeSet *)FileSystem::LoadFile("PBEACON.SHP", false);
	}
	if (BeaconArt) {
		BeaconSize.X = BeaconArt->Get_Width();
		BeaconSize.Y = BeaconArt->Get_Height();
		BeaconFrameCount = BeaconArt->Get_Count();
	} else {
		FUN_004068E0("Failed to load BeaconArt");
	}

	RawFileClass radarfile("RDRBEACN.SHP");
	RadarBeaconArt = (ShapeSet *)Load_Alloc_Data(radarfile);
	if (!RadarBeaconArt) {
		RadarBeaconArt = (ShapeSet *)FileSystem::LoadFile("RDRBEACN.SHP", false);
	}
	if (RadarBeaconArt) {
		RadarBeaconSize.X = RadarBeaconArt->Get_Width();
		RadarBeaconSize.Y = RadarBeaconArt->Get_Height();
		RadarBeaconFrameCount = RadarBeaconArt->Get_Count();
		RadarBeaconAnimPeriod = RadarBeaconFrameCount * 4;
	} else {
		FUN_004068E0("Failed to load RadarBeaconArt");
	}
}

// FUNCTION: GAMEMD 0x00430AC0
void BeaconManagerClass::Draw(Surface * surface, Rect bounds)
{
	if (AllocatedCount) {
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				BeaconClass * beacon = Beacons[i][j];
				if (beacon && beacon->VisibleToPlayer()) {
					beacon->Draw(surface, bounds);
				}
			}
		}
	}
}

#include "ipxmgr.h"
#include "revent.h"
#include "rules.h"
#include "stringtable.h"
#include "voc.h"
#include "vox.h"
char * __fastcall FUN_007350C0(wchar_t const * text);
extern IPXManagerClass Ipx;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
bool ValidBeaconHouse(int house)
{
	return house >= 0 && house < 8 && house < Houses.Count() && Houses[house];
}

void RecordBeacon(YR::Spawn::Replay::SideType type, int house, int slot,
	Coord coord = COORD_NONE, const wchar_t* text = nullptr)
{
	if (!YR::Spawn::Replay::Active()) return;
	YR::Spawn::Replay::SideRecord record{};
	record.type = type;
	record.house = house;
	record.aux = slot;
	if (type == YR::Spawn::Replay::SideType::Place) {
		record.x = coord.X;
		record.y = coord.Y;
		record.z = coord.Z;
	}
	if (text) {
		wchar_t alignedText[128]{};
		wcsncpy(alignedText, text, 127);
		memcpy(record.text, alignedText, sizeof alignedText);
	}
	YR::Spawn::Replay::RecordSide(record);
}

// Only selected delete/committed edit needs this bounded three-slot lookup.
// The selection API returns a pointer, not a slot; maintaining another index
// would add lifecycle work to every beacon for these infrequent user actions.
int BeaconSlot(const BeaconManagerClass& manager, const BeaconClass* beacon)
{
	for (int slot = 0; slot < 3; ++slot) {
		if (manager.Beacons[beacon->HouseID][slot] == beacon) return slot;
	}
	return -1;
}
}

bool GameExtensions::Battle::BeaconKey(bool nativeAllowed) noexcept
{
	if (!PlayerPtr || Session.MultiplayerObserver || Session.Play || YR::Spawn::Replay::Playing()) return false;
	if (!Enabled(YR_B_BEACON_KEY)) return nativeAllowed;
	auto event=Native(YR_B_BEACON_KEY,int(nativeAllowed),PlayerPtr);
	event.kind=int(Session.Type);
	return Reduce(event,0,1)!=0;
}

bool GameExtensions::Battle::OpenBeaconSlot(int house) noexcept
{
	if (!Enabled(YR_B_BEACON_SLOT) || !PlayerPtr || !ValidBeaconHouse(house) || Houses[house]!=PlayerPtr ||
		PlayerPtr->HeapID!=house || Session.MultiplayerObserver || Session.Play || YR::Spawn::Replay::Playing())
		return false;
	const auto order=sequence[house];
	if (!order.last || BeaconManager.CanPlaceBeacon(house)) return false;
	auto event=Native(YR_B_BEACON_SLOT,0,PlayerPtr);
	event.position={order.first-1,order.second-1,order.last-1};
	const int slot=Reduce(event,0,3)-1;
	if (unsigned(slot)>=3) return false;
	auto* victim=BeaconManager.Beacons[house][slot];
	if (!victim || victim->HouseID!=house) return false;
	// Only a selected delete is broadcast. Keep the native recorder, radar
	// erase and transmission together, without generating our own packets.
	BeaconManager.ClearSelection();
	victim->SetFlashing(true);
	BeaconManager.DeleteBeacon(-1,-1);
	return !BeaconManager.Beacons[house][slot];
}

namespace YR::Spawn::Replay {
void PlayBeacon(const SideRecord& record)
{
	if (!ValidBeaconHouse(record.house) || !SideDetail::Valid(record)) return;
	if (record.type != SideType::Place && record.type != SideType::Delete && record.type != SideType::Text) return;
	const int scheme = Houses[record.house]->Scheme;
	if (scheme < 0 || scheme >= ColorSchemes.Count() || !ColorSchemes[scheme]) return;

	int slot = record.aux;
	if (slot == -1) {
		// Only placement accepts automatic assignment.
		for (slot = 0; slot < 3 && BeaconManager.Beacons[record.house][slot]; ++slot) {}
		if (slot == 3) return;
	}

	auto*& beacon = BeaconManager.Beacons[record.house][slot];
	if (record.type == SideType::Text) {
		if (beacon) {
			wchar_t text[128];
			memcpy(text, record.text, sizeof text);
			text[127] = 0;
			beacon->SetText(text);
		}
		return;
	}
	if (beacon) {
		// Clear the old minimap pixels, without invoking the live network, EVA,
		// sound or radar-event paths (which can consume simulation RNG).
		if (PlayerPtr && Map.RadarSurface && BeaconManager.RadarBeaconAnimPeriod > 0) {
			beacon->DrawRadar(Map.RadarSurface, Map.RadarSurface->Get_Rect(), true);
		}
		delete beacon;
		beacon = nullptr;
		--BeaconManager.AllocatedCount;
	}
	if (record.type == SideType::Place) {
		beacon = new BeaconClass;
		beacon->SetCoordAndHouse(Coord(record.x, record.y, record.z), record.house);
		++BeaconManager.AllocatedCount;
	}
}
}
#endif

// FUNCTION: GAMEMD 0x00430BA0
void BeaconManagerClass::PlaceBeacon(int house, Coord coord, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!ValidBeaconHouse(house) || id < -1 || id >= 3) return;
#endif
	if (!CanPlaceBeacon(house) && id == -1) {
		return;
	}
	BeaconClass * beacon = new BeaconClass;
	bool full = false;
	if (id == -1) {
		full = true;
		int j;
		for (j = 0; j < 3; j++) {
			if (!Beacons[house][j]) {
				full = false;
				break;
			}
		}
		if (!full) {
			id = j;
			Beacons[house][id] = beacon;
		}
	} else {
		if (Beacons[house][id]) {
			delete Beacons[house][id];
			AllocatedCount--;
		}
		Beacons[house][id] = beacon;
	}
	if (full) {
		delete beacon;
		return;
	}
	beacon->SetCoordAndHouse(coord, house);
	AllocatedCount++;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (this==&BeaconManager) sequence[house].placed(id);
	RecordBeacon(YR::Spawn::Replay::SideType::Place, house, id, coord);
#endif

	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		if (house == PlayerPtr->HeapID) {
			Session.Messages.Add_Message(NULL, 0, StringTable::LoadString("TXT_BEACON_HELP1", NULL, "D:\\ra2mdpost\\Beacon.CPP", 0x32b), PlayerPtr->Scheme, TextPrintType(0x4046), 0xe1, false);
			Session.Messages.Add_Message(NULL, 0, StringTable::LoadString("TXT_BEACON_HELP2", NULL, "D:\\ra2mdpost\\Beacon.CPP", 0x32c), PlayerPtr->Scheme, TextPrintType(0x4046), 0xe1, false);
			VoxClass::Play("EVA_BeaconPlaced", -1, -1);
			VocClass::PlayGlobal(Rule->PlaceBeaconSound, 1.0f, 0x2000);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GlobalPacketType packet{};
#else
			GlobalPacketType packet;
#endif
			packet.Command = (NetCommandType)0x20;
			strcpy(packet.Name, FUN_007350C0(Session.Players[0]->Name));
			packet.Beacon.X = coord.X;
			packet.Beacon.Y = coord.Y;
			packet.Beacon.Z = coord.Z;
			packet.Beacon.ID = id;
			packet.Beacon.House = house;
			for (int p = 1; p < Session.Players.Count(); p++) {
				FUN_004068E0("Sending beacon placement to %s\n", Session.Players[p]);
				Ipx.Send_Global_Message(&packet, 0x3d, 1, &Session.Players[p]->Address, 0, 0);
			}
		} else if (beacon->VisibleToPlayer()) {
			if (RadarEventClass::Create((RadarEventType)0xb, coord.As_Cell())) {
				VoxClass::Play("EVA_BeaconDetected", -1, -1);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00430F30
bool BeaconManagerClass::CanPlaceBeacon(int house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!ValidBeaconHouse(house)) return false;
#endif
	for (int i = 0; i < 3; i++) {
		if (!Beacons[house][i]) {
			return true;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x00430F60
Point2D __stdcall FUN_00430F60(void)
{
	return Point2D(0, 0);
}

static inline int Coord_Dist3(Coord a, Coord b)
{
	return (a - b).Length();
}

// FUNCTION: GAMEMD 0x00430F70
bool BeaconManagerClass::SelectBeacon(Coord coord)
{
	int i;
	int j;
	if (AllocatedCount) {
		for (i = 0; i < 8; i++) {
			for (j = 0; j < 3; j++) {
				if (Beacons[i][j] && Coord_Dist3(coord, Beacons[i][j]->BeaconCoord) < 128) {
					goto found;
				}
			}
		}
	}
	return false;
found:
	BeaconClass * beacon = Beacons[i][j];
	if (!beacon) {
		return false;
	}
	Unselect_All();
	beacon->IsFlashing = 1;
	return true;
}

// FUNCTION: GAMEMD 0x00431060
void BeaconManagerClass::ClearSelection(void)
{
	if (AllocatedCount) {
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				if (Beacons[i][j]) {
					Beacons[i][j]->IsFlashing = 0;
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00431090
BeaconClass * BeaconManagerClass::FindBeaconAt(Coord coord)
{
	if (AllocatedCount) {
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				if (Beacons[i][j] && Coord_Dist3(coord, Beacons[i][j]->BeaconCoord) < 128) {
					return Beacons[i][j];
				}
			}
		}
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00431170
BeaconClass * BeaconManagerClass::FindSelected(int house)
{
	if (AllocatedCount) {
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				BeaconClass * beacon = Beacons[i][j];
				if (beacon && beacon->IsFlashing) {
					if (house == -1 || house == beacon->HouseID) {
						return beacon;
					}
				}
			}
		}
	}
	return 0;
}

wchar_t * __fastcall Narrow_To_Wide(char const * text);
extern char DAT_00889F64[];

#pragma pack(push, 1)
struct BeaconPacket {
	int Command;
	char Name[55];
	unsigned char ID;
	unsigned char House;
	char Rest[456 - 0x3d];
};
#pragma pack(pop)

// FUNCTION: GAMEMD 0x004311C0
void BeaconManagerClass::DeleteBeacon(int house, int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!(house == -1 && id == -1) && (!ValidBeaconHouse(house) || id < 0 || id >= 3)) return;
#endif
	if (!AllocatedCount) {
		goto end;
	}
	bool selected;
	BeaconClass * beacon;
	BeaconPacket packet;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	memset(&packet, 0, sizeof packet);
#endif
	int beaconhouse;
	int k;
	selected = house == -1 && id == -1;
	if (selected) {
		beacon = FindSelected(-1);
	} else {
		beacon = Beacons[house][id];
	}
	if (!beacon) {
		return;
	}
	beaconhouse = beacon->HouseID;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Spawn::Replay::Active() && ValidBeaconHouse(beaconhouse)) {
		const int slot = selected ? BeaconSlot(*this, beacon) : id;
		if (slot >= 0) RecordBeacon(YR::Spawn::Replay::SideType::Delete, beaconhouse, slot);
	}
#endif
	if (beaconhouse != PlayerPtr->HeapID && selected) {
		beacon->IsActive = 0;
		beacon->IsFlashing = 0;
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (beacon->VisibleToPlayer() && Map.RadarSurface) {
#else
	if (beacon->IsActive && PlayerPtr->Is_Ally((HousesType)beaconhouse) && Houses[beacon->HouseID]->Is_Ally(PlayerPtr) && !Houses[beacon->HouseID]->IsDefeated) {
#endif
		beacon->DrawRadar(Map.RadarSurface, Map.RadarSurface->Get_Rect(), true);
	}
	delete beacon;
	for (k = 0; k < 3; k++) {
		if (beacon == Beacons[beaconhouse][k]) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (this==&BeaconManager) sequence[beaconhouse].remove(k+1);
#endif
			Beacons[beaconhouse][k] = 0;
			AllocatedCount--;
			if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
				goto end;
			}
			if (beaconhouse == PlayerPtr->HeapID && selected) {
				packet.Command = 0x21;
				strcpy(packet.Name, FUN_007350C0(Session.Players[0]->Name));
				packet.House = (unsigned char)beaconhouse;
				packet.ID = (unsigned char)k;
				for (int p = 1; p < Session.Players.Count(); p++) {
					FUN_004068E0("Sending beacon delete to %s\n", Session.Players[p]);
					Ipx.Send_Global_Message(&packet, 0x3d, 1, &Session.Players[p]->Address, 0, 0);
				}
			}
			goto end;
		}
	}
end:
	return;
}

// FUNCTION: GAMEMD 0x00431410
void BeaconManagerClass::DeleteAllBeacons(int house)
{
	if (AllocatedCount) {
		for (int i = 0; i < 3; i++) {
			if (Beacons[house][i]) {
				DeleteBeacon(house, i);
			}
		}
	}
}

#pragma pack(push, 1)
struct BeaconTextPacket {
	int Command;
	char Name[43];
	unsigned char ID;
	char House;
	wchar_t Text[128];
	char Rest[456 - 0x131];
};
#pragma pack(pop)

// FUNCTION: GAMEMD 0x00431450
void BeaconManagerClass::EditBeaconMessage(wchar_t * message, int house, int id, bool broadcast)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!(house == -1 && id == -1) && (!ValidBeaconHouse(house) || id < 0 || id >= 3)) return;
#endif
	bool selected = house == -1 && id == -1;
	BeaconClass * beacon;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BeaconTextPacket packet{};
#else
	BeaconTextPacket packet;
#endif
	if (selected) {
		beacon = FindSelected(-1);
	} else {
		beacon = Beacons[house][id];
	}
	if (!beacon) {
		return;
	}
	beacon->SetText(message);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Local composing uses (-1, -1, false); only commit and remote edits persist.
	if (YR::Spawn::Replay::Active() && (!selected || broadcast) && ValidBeaconHouse(beacon->HouseID)) {
		const int slot = selected ? BeaconSlot(*this, beacon) : id;
		if (slot >= 0) RecordBeacon(YR::Spawn::Replay::SideType::Text, beacon->HouseID, slot, COORD_NONE, beacon->Text);
	}
#endif
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		return;
	}
	if (selected && beacon->HouseID == PlayerPtr->HeapID && broadcast) {
		packet.Command = 0x22;
		strcpy(packet.Name, FUN_007350C0(Session.Players[0]->Name));
		if (message) {
			wcsncpy(packet.Text, message, 128);
		} else {
			wcscpy(packet.Text, Narrow_To_Wide(DAT_00889F64));
		}
		packet.House = (char)PlayerPtr->HeapID;
		packet.ID = 0xff;
		for (int j = 0; j < 3; j++) {
			if (Beacons[packet.House][j] == beacon) {
				packet.ID = j;
			}
		}
		if (packet.ID == 0xff) {
			return;
		}
		for (int p = 1; p < Session.Players.Count(); p++) {
			FUN_004068E0("Sending beacon text to %s\n", Session.Players[p]);
			Ipx.Send_Global_Message(&packet, 0x1c7, 1, &Session.Players[p]->Address, 0, 0);
		}
	} else if (beacon->HouseID != PlayerPtr->HeapID) {
		if (beacon->VisibleToPlayer()) {
			Coord coord = beacon->BeaconCoord;
			RadarEventClass::Create((RadarEventType)0xb, coord.As_Cell());
		}
	}
}

// FUNCTION: GAMEMD 0x00431700
void BeaconManagerClass::DrawRadar(Surface * surface, Rect bounds)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!RadarBeaconArt || RadarBeaconAnimPeriod <= 0) return;
#endif
	if (AllocatedCount) {
		if (::Frame % RadarBeaconAnimPeriod < BeaconManager.RadarBeaconFrameCount + 1) {
			for (int i = 0; i < 8; i++) {
				for (int j = 0; j < 3; j++) {
					BeaconClass * beacon = Beacons[i][j];
					if (beacon && beacon->VisibleToPlayer()) {
						beacon->DrawRadar(surface, bounds, false);
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00431800
bool BeaconManagerClass::RadarBeaconPulsing(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!RadarBeaconArt || RadarBeaconAnimPeriod <= 0) return false;
#endif
	if (AllocatedCount) {
		bool any = false;
		for (int i = 0; i < 8; i++) {
			for (int j = 0; j < 3; j++) {
				BeaconClass * beacon = Beacons[i][j];
				if (beacon && beacon->VisibleToPlayer()) {
					any = true;
					break;
				}
			}
		}
		if (any) {
			if (::Frame % RadarBeaconAnimPeriod < BeaconManager.RadarBeaconFrameCount + 1) {
				return true;
			}
		}
	}
	return false;
}
