// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_scene.h"
#include "_tactica.h"
#include <algorithm>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include "light.h"
#include "game/extensions/environment_runtime.h"
#endif
#include "ftimer.h"
#include "fastmath.h"
#include "wwmath.h"
#include "geometry.h"
#include "ion.h"
#include "_convert.h"
#include "_map.h"
#include "_mixfile.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "aircraft.h"
#include "anim.h"
#include "building.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "convert.h"
#include "data.h"
#include "draw.h"
#include "foot.h"
#include "globals.h"
#include "gscreen.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/control_replacement.h"
#include "game/frame_cost.h"
#endif
#include "msglist.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "stringtable.h"
#include "voc.h"
#include "vox.h"
#include "swizzle.h"
#include "vector.h"
#include "hashtable.h"
#include "scheme.h"
#include "capmgr.h"
#include "lightcon.h"
#include <objidl.h>
#include "msanim.h"
#include "cast.h"
#include "lightstorm.h"
#include "chronoscreen.h"
#if defined(YR_X64_DX11)
#include "game/gpu_chrono.h"
extern int DAT_007F5BFC;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "super.h"
#include "suprtype.h"
#include "builtype.h"
#include "_warhead.h"
#include "warhead.h"
#include "game/ares_powers.h"
#include "game/ares_sw.h"
#endif

// SYNTHETIC: GAMEMD 0x00539350 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00539380 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x005393A0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x005393C0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x005393E0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00539400 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00539420 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00539460 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00539490 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x005394C0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x005394F0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00539500 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00539520 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00539540 SYMBOL
// _$E47



int DAT_00A9FA98;
int DAT_00A9FAB0;
void __fastcall FUN_0053AD00(int r, int g, int b, bool tint);
void __fastcall FUN_0053C280(void);
void __fastcall FUN_0053AC50(void);
void __fastcall FUN_0053AF40(void);
void __fastcall FUN_0053B560(void);
void __fastcall FUN_0053A300(Coord);

#include "revent.h"
DynamicVectorClass<ColorScheme *> * __fastcall GetPaletteSchemesFromIterator(HashIterator * it);
int __fastcall SchemeLibrary_Count(void);
namespace Unsorted { extern Cell CellSpreadTable[]; }

#include "ionblast.h"




Cell LightningStorm::Coords = CELL_NONE;
Cell PsyDom::Coords = CELL_NONE;
DynamicVectorClass<AnimClass const *> LightningStorm::CloudsManifesting;

DynamicVectorClass<AnimClass const *> LightningStorm::CloudsPresent;
DynamicVectorClass<AnimClass const *> LightningStorm::BoltsPresent;

// SYNTHETIC: GAMEMD 0x00539560 SYMBOL
// _$E159
// SYNTHETIC: GAMEMD 0x00539570 SYMBOL
// _$E162
// SYNTHETIC: GAMEMD 0x00539580 SYMBOL
// _$E168
// SYNTHETIC: GAMEMD 0x005395C0 SYMBOL
// _$E165
// SYNTHETIC: GAMEMD 0x00539620 SYMBOL
// _$E174
// SYNTHETIC: GAMEMD 0x00539660 SYMBOL
// _$E171
// SYNTHETIC: GAMEMD 0x005396C0 SYMBOL
// _$E179
// SYNTHETIC: GAMEMD 0x00539700 SYMBOL
// _$E177

#include "dsurface.h"

DSurface * DAT_00A9FA9C;

// FUNCTION: GAMEMD 0x00539760
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
SuperWeaponTypeClass *PowerAt(int id)
{
    return id >= 0 && id < SuperWeaponTypes.Count() ? SuperWeaponTypes[id] : nullptr;
}
AresPowers::Config const &PowerSettings(int id)
{
    static const AresPowers::Config defaults;
    auto type = PowerAt(id);
    return type ? type->Powers : defaults;
}
bool StormText()
{
    int text = PowerSettings(AresPowers::StormIndex).PrintText;
    return text < 0 ? Rule->LightningPrintText : text != 0;
}
SuperClass *PowerInstance(HouseClass *owner, int id)
{
    return owner && id >= 0 && id < owner->SuperWeapon.Count() ? owner->SuperWeapon[id] : nullptr;
}
void PowerSound(HouseClass *owner, int id, int fallback)
{
    if (auto sw = PowerInstance(owner, id)) AresSW::Notify(*sw, AresSW::Activate);
    auto type = PowerAt(id);
    int sound = type && type->ActivationSound != -2 ? type->ActivationSound : fallback;
    if (sound < 0) return;
    if (type && type->Type == SUPER_PSYCHIC_DOMINATOR)
        VocClass::PlayIndexAtPos(sound, Map[PsyDom::Coords].Center_Coord(), 0);
    else VocClass::PlayGlobal(sound, 1.0f, 0x2000);
}
bool PowerLight(int id, int ambient, int red, int green, int blue)
{
    auto type = PowerAt(id);
    if (!type) return false;
    auto const *light = type->SW.Light;
    if (!light[0]) {
        Scen->DesiredAmbientLight = Scen->AmbientLight;
        FUN_0053AD00(-1, -1, -1, false);
    } else {
        Scen->DesiredAmbientLight = light[1] < 0 ? ambient : light[1];
        // Both INI colors and scenario tints are percentages. The
        // converter accepts thousandths.
        FUN_0053AD00((light[2] < 0 ? red : light[2]) * 10, (light[3] < 0 ? green : light[3]) * 10,
            (light[4] < 0 ? blue : light[4]) * 10, true);
    }
    return true;
}
AnimTypeClass const *PickEffect(TypeList<int> const &list, bool first = false)
{
    if (!list.Count()) return nullptr;
    return AresPowers::Animation(list[first ? 0 : Scen->RandomNumber(0, list.Count() - 1)], nullptr);
}
int Frames(AnimClass const *anim)
{
    auto image = anim ? static_cast<SHPStruct const *>(anim->Class_Of()->Get_Image_Data()) : nullptr;
    return image ? image->Count : 0;
}
}
#endif
void IonStormClass::Init(void)
{
#if defined(YR_X64_DX11)
	YR::Display::chronoCut = {};
	YR::Display::Reset_Chrono();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresPowers::StormIndex = AresPowers::DominatorIndex = AresPowers::FlashIndex = -1;
	AresPowers::DominatorDelay = 0;
	LightningStorm::TimeToEnd = false;
#endif
	PsyDom::Coords = CELL_NONE;
	LightningStorm::Coords = CELL_NONE;
	LightningStorm::Active = false;
	NukeFlash::Status = 0;
	LightningStorm::StartTime = -1;
	LightningStorm::Duration = -1;
	NukeFlash::StartTime = -1;
	NukeFlash::Duration = -1;
	PsyDom::Status = 0;
	PsyDom::Anim = NULL;
	PsyDom::Owner = NULL;
	LightningStorm::Deferment = 0;
	LightningStorm::Owner = NULL;
	LightningStorm::CloudsManifesting.Clear();
	LightningStorm::CloudsPresent.Clear();
	LightningStorm::BoltsPresent.Clear();
	Scen->DesiredAmbientLight = Scen->AmbientLight;
	if (DAT_00A9FA9C != NULL) {
		delete DAT_00A9FA9C;
	}
	DAT_00A9FA98 = 0;
	DAT_00A9FA9C = NULL;
	DAT_00A9FAB0 = 0;
	FUN_0053AD00(-1, -1, -1, 0);
}

// FUNCTION: GAMEMD 0x00539890
HRESULT IonStormClass::Save(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int powers[] = { AresPowers::StormIndex, AresPowers::DominatorIndex, AresPowers::FlashIndex, AresPowers::DominatorDelay };
	ULONG size = 0;
	if (FAILED(stream->Write(powers, sizeof(powers), &size)) || size != sizeof(powers)) return E_FAIL;
#endif
	int count;
	AnimClass const * item;
	HRESULT hr = stream->Write(&LightningStorm::Active, sizeof(LightningStorm::Active), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::StartTime, sizeof(LightningStorm::StartTime), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::Duration, sizeof(LightningStorm::Duration), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::Deferment, sizeof(LightningStorm::Deferment), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::TimeToEnd, sizeof(LightningStorm::TimeToEnd), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&NukeFlash::StartTime, sizeof(NukeFlash::StartTime), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&NukeFlash::Duration, sizeof(NukeFlash::Duration), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&NukeFlash::Status, sizeof(NukeFlash::Status), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&PsyDom::Status, sizeof(PsyDom::Status), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&PsyDom::Anim, sizeof(PsyDom::Anim), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::Coords, sizeof(LightningStorm::Coords), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&PsyDom::Coords, sizeof(PsyDom::Coords), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&LightningStorm::Owner, sizeof(LightningStorm::Owner), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Write(&PsyDom::Owner, sizeof(PsyDom::Owner), NULL);
	if (FAILED(hr)) return(hr);

	count = LightningStorm::CloudsManifesting.Count();
	hr = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i1 = 0; i1 < count; i1++) {
		item = LightningStorm::CloudsManifesting[i1];
		hr = stream->Write(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
	}

	count = LightningStorm::CloudsPresent.Count();
	hr = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i2 = 0; i2 < count; i2++) {
		item = LightningStorm::CloudsPresent[i2];
		hr = stream->Write(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
	}

	count = LightningStorm::BoltsPresent.Count();
	hr = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i3 = 0; i3 < count; i3++) {
		item = LightningStorm::BoltsPresent[i3];
		hr = stream->Write(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
	}
	return(hr);
}

// FUNCTION: GAMEMD 0x00539AE0
HRESULT IonStormClass::Load(IStream * stream)
{
#if defined(YR_X64_DX11)
	YR::Display::chronoCut = {};
	YR::Display::Reset_Chrono();
	delete DAT_00A9FA9C;
	DAT_00A9FA9C = nullptr;
	DAT_00A9FAB0 = DAT_00A9FA98 = 0;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int powers[4];
	ULONG size = 0;
	if (FAILED(stream->Read(powers, sizeof(powers), &size)) || size != sizeof(powers)) return E_FAIL;
	AresPowers::StormIndex = powers[0];
	AresPowers::DominatorIndex = powers[1];
	AresPowers::FlashIndex = powers[2];
	AresPowers::DominatorDelay = powers[3];
#endif
	int count;
	AnimClass const * item;
	HRESULT hr = stream->Read(&LightningStorm::Active, sizeof(LightningStorm::Active), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&LightningStorm::StartTime, sizeof(LightningStorm::StartTime), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&LightningStorm::Duration, sizeof(LightningStorm::Duration), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&LightningStorm::Deferment, sizeof(LightningStorm::Deferment), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&LightningStorm::TimeToEnd, sizeof(LightningStorm::TimeToEnd), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&NukeFlash::StartTime, sizeof(NukeFlash::StartTime), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&NukeFlash::Duration, sizeof(NukeFlash::Duration), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&NukeFlash::Status, sizeof(NukeFlash::Status), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&PsyDom::Status, sizeof(PsyDom::Status), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&PsyDom::Anim, sizeof(PsyDom::Anim), NULL);
	if (FAILED(hr)) return(hr);

	Swizzle_Pointer(&PsyDom::Anim);

	hr = stream->Read(&LightningStorm::Coords, sizeof(LightningStorm::Coords), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&PsyDom::Coords, sizeof(PsyDom::Coords), NULL);
	if (FAILED(hr)) return(hr);

	hr = stream->Read(&LightningStorm::Owner, sizeof(LightningStorm::Owner), NULL);
	if (FAILED(hr)) return(hr);

	Swizzle_Pointer(&LightningStorm::Owner);

	hr = stream->Read(&PsyDom::Owner, sizeof(PsyDom::Owner), NULL);
	if (FAILED(hr)) return(hr);

	Swizzle_Pointer(&PsyDom::Owner);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	hr = Load_Reference_Vector(stream, LightningStorm::CloudsManifesting);
	if (FAILED(hr)) return hr;
#else
	hr = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i1 = 0; i1 < count; i1++) {
		hr = stream->Read(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
		LightningStorm::CloudsManifesting.Add(item);
	}
	for (int j1 = 0; j1 < count; j1++) {
		Swizzle_Pointer(&LightningStorm::CloudsManifesting[j1]);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	hr = Load_Reference_Vector(stream, LightningStorm::CloudsPresent);
	if (FAILED(hr)) return hr;
#else
	hr = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i2 = 0; i2 < count; i2++) {
		hr = stream->Read(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
		LightningStorm::CloudsPresent.Add(item);
	}
	for (int j2 = 0; j2 < count; j2++) {
		Swizzle_Pointer(&LightningStorm::CloudsPresent[j2]);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	hr = Load_Reference_Vector(stream, LightningStorm::BoltsPresent);
	if (FAILED(hr)) return hr;
#else
	hr = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(hr)) return(hr);
	for (int i3 = 0; i3 < count; i3++) {
		hr = stream->Read(&item, sizeof(item), NULL);
		if (FAILED(hr)) return(hr);
		LightningStorm::BoltsPresent.Add(item);
	}
	for (int j3 = 0; j3 < count; j3++) {
		Swizzle_Pointer(&LightningStorm::BoltsPresent[j3]);
	}
#endif

	DAT_00A9FA9C = NULL;
	return(hr);
}

// FUNCTION: GAMEMD 0x00539EA0
void IonStormClass::Set_Ion_Storm_Active(bool active)
{
	LightningStorm::Active = active;
}

// FUNCTION: GAMEMD 0x00539EB0
void IonStormClass::Ion_Storm_Begin(int duration, int deferment, Cell cell, HouseClass * owner)
{
	if (cell == CELL_NONE) {
		while (!Map.In_Radar(cell)) {
			short y = Random_Pick(0, Map.MapRect.Height);
			short x = Random_Pick(0, Map.MapRect.Width);
			cell = Cell(x, y);
		}
	}
	LightningStorm::Coords = cell;
	LightningStorm::Owner = owner;
	if (LightningStorm::Active) {
		return;
	}
	if (deferment != 0) {
		if (LightningStorm::Deferment == 0 || LightningStorm::Deferment >= deferment) {
			LightningStorm::Deferment = deferment;
		}
		LightningStorm::Duration = duration;
		return;
	}
	RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, cell);
	LightningStorm::Duration = duration;
	LightningStorm::StartTime = ::Frame;
	LightningStorm::Active = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Enabled(YR_B_WEATHER))
		GameExtensions::Battle::Scene(YR_B_WEATHER,1,-1,AresPowers::StormIndex,{cell.X,cell.Y,0},
			{int(duration)},1,1,1);
#endif
	for (int i = 0; i < Houses.Count(); i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto &p = PowerSettings(AresPowers::StormIndex);
		int relation = owner == Houses[i] ? 1 : owner && owner->Is_Ally(Houses[i]) ? 2 : 4;
		if (p.OutageHouse & relation) {
#else
		if (LightningStorm::Owner == NULL || !LightningStorm::Owner->Is_Ally(Houses[i])) {
#endif
			if (!Houses[i]->IsDefeated && !Session.MultiplayerObserver) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int outage = p.Outage < 0 ? Rule->LightningStormDuration : p.Outage;
				if (outage > 0) Houses[i]->Create_Radar_Outage(outage);
#else
				Houses[i]->Create_Radar_Outage(duration);
#endif
			}
		}
	}
	if (PlayerPtr) {
		PlayerPtr->RecalcRadar = true;
	}
	FUN_0053C280();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PowerSound(owner, AresPowers::StormIndex, Rule->StormSound);
	if (StormText()) {
#else
	if (Rule->LightningPrintText) {
#endif
		int scheme = 3;
		if (PlayerPtr) {
			scheme = PlayerPtr->Scheme;
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		VocClass::PlayGlobal(Rule->StormSound, 1.0f, 0x2000);
#endif
		Session.Messages.Add_Message(NULL, 0, StringTable::LoadString("TXT_LIGHTNING_STORM", NULL, "D:\\ra2mdpost\\Ion.cpp", 0x213), scheme, TextPrintType(0x4046), 150, false);
	}
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x0053A090
void IonStormClass::Ion_Storm_End(void)
{
	if (LightningStorm::Active) {
		LightningStorm::TimeToEnd = true;
	}
}

// FUNCTION: GAMEMD 0x0053A0B0
void FUN_0053A0B0(void)
{
	if (LightningStorm::Active) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_WEATHER))
			GameExtensions::Battle::Scene(YR_B_WEATHER,1,-1,AresPowers::StormIndex,
				{LightningStorm::Coords.X,LightningStorm::Coords.Y,0},{},0,0,0);
#endif
		LightningStorm::Active = false;
		LightningStorm::Owner = NULL;
		LightningStorm::Coords = CELL_NONE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresPowers::StormIndex = -1;
#endif
		FUN_0053C280();
	}
}

// FUNCTION: GAMEMD 0x0053A0E0
bool LightningStorm::HasDeferment(void)
{
	return LightningStorm::Active || LightningStorm::Deferment > 0;
}

// FUNCTION: GAMEMD 0x0053A100
bool IonStormClass::Is_Ion_Storm_Active(void)
{
	return LightningStorm::Active;
}

#include "tactical.h"
// FUNCTION: GAMEMD 0x0053A110
bool NukeFlash::IsFadingIn(void)
{
	return NukeFlash::Status == 1;
}

// FUNCTION: GAMEMD 0x0053A120
bool FUN_0053A120(void)
{
	return NukeFlash::Status == 2;
}

// FUNCTION: GAMEMD 0x0053A130
bool HouseClass::IonSensitivesShouldBeOffline(void) const
{
	return false;
}

// FUNCTION: GAMEMD 0x0053A140
void IonStormClass::Lightning_Bolt(Cell cell)
{
	CellClass * cellptr = &Map[cell];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto &p = PowerSettings(AresPowers::StormIndex);
	int zz = p.CloudHeight;
	if (zz < 0) {
		auto bolt = p.CustomLists & 4 ? PickEffect(p.Bolts, true) : Rule->WeatherConBolts.Count() ? Rule->WeatherConBolts[0] : nullptr;
		auto data = bolt ? (short const *)bolt->Get_Image_Data() : nullptr;
		zz = data ? Tactical::Pixel_To_Z_Lepton(data[2] / 2) : 1200;
	}
#else
	int half = ((short const *)Rule->WeatherConBolts[0]->Get_Image_Data())[2] / 2;
	int zz = Tactical::Pixel_To_Z_Lepton(half);
#endif
	int bheight = (cellptr->IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
	Coord coord(cell, zz + bheight + cellptr->Height * LEVEL_LEPTON_H);
	if (coord != COORD_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto type = p.CustomLists & 2 ? PickEffect(p.Clouds) : Rule->WeatherConClouds.Count() ? Rule->WeatherConClouds.Pick(Scen->RandomNumber) : nullptr;
		if (!type) return;
#else
		AnimTypeClass const * type = Rule->WeatherConClouds.Pick(Scen->RandomNumber);
#endif
		AnimClass * anim = new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
		LightningStorm::CloudsManifesting.Add(anim);
		LightningStorm::CloudsPresent.Add(anim);
	}
}

// FUNCTION: GAMEMD 0x0053A300
void __fastcall FUN_0053A300(Coord coord)
{
	CellClass &cellptr = Map[coord];
	Coord center = Coord(cellptr.Cell_Coord());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto sw = PowerAt(AresPowers::StormIndex);
	auto &p = PowerSettings(AresPowers::StormIndex);
	auto type = p.CustomLists & 4 ? PickEffect(p.Bolts) : Rule->WeatherConBolts.Count() ? Rule->WeatherConBolts.Pick(Scen->RandomNumber) : nullptr;
	if (type) {
#else
	AnimTypeClass const *type = Rule->WeatherConBolts.Pick(Scen->RandomNumber);
#endif
	AnimClass *bolt = new AnimClass(type, center, 0, 1, ShapeFlags_Type(0x600), 0, false);
	LightningStorm::BoltsPresent.Add(bolt);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	}
#endif

	Cell cell = cellptr.CellID;
	int level = cellptr.Height;
	Coord where(cell, (cellptr.IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0) + level * LEVEL_LEPTON_H);
	if (where == COORD_NONE) {
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (p.CustomLists & 1) {
		if (p.Sounds.Count()) VocClass::PlayAt(p.Sounds[Scen->RandomNumber(0, p.Sounds.Count() - 1)], where, NULL);
	} else
#endif
	if (Rule->LightningSounds.Count() > 0) {
		int sound = Scen->RandomNumber();
		VocClass::PlayAt(Rule->LightningSounds[(unsigned)sound % Rule->LightningSounds.Count()], where, NULL);
	}
	LandType land = cellptr.Land_Type();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int damage = sw && sw->SW.Damage != INT_MIN ? sw->SW.Damage : Rule->LightningDamage;
	auto rod = cellptr.Cell_Building();
	if (!p.IgnoreRod && rod && rod->Class->IsLightningRod) damage = int(damage * rod->Class->RodModifier);
	auto warhead = sw && sw->SW.Warhead >= 0 && sw->SW.Warhead < Warheads.Count() ? Warheads[sw->SW.Warhead] : Rule->LightningWarhead;
	if (!warhead) return;
	auto anim = AresPowers::Animation(p.Explosion, Rule->WeatherConBoltExplosion);
	if (p.Explosion == -2 && !anim) anim = Combat_Anim(damage, warhead, land, where);
	if (anim) Mark_Bright_Anim(new AnimClass(anim, where, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(where), false), warhead);
#else
	int damage = Rule->LightningDamage;
	AnimTypeClass const *anim = Combat_Anim(damage, Rule->LightningWarhead, land, where);
	new AnimClass(anim, where, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(where), false);
#endif

	bool changed = false;
	BuildingClass *building = cellptr.Cell_Building();
	TechnoClass *object = cellptr.Cell_Techno(Point2D(0, 0), false, NULL);
	bool sheltered = object != NULL && object->Fetch_RTTI() == RTTI_INFANTRY;
	if (building == NULL && object == NULL) {
		switch (cellptr.Land_Type()) {
		case LAND_ROAD:
		case LAND_ROCK:
		case LAND_WALL:
		case LAND_WEEDS:
			changed = true;
			break;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Combat_Lighting(where, damage, warhead, false, 0);
	Explosion_Damage(where, damage, NULL, warhead, true, LightningStorm::Owner);
#else
	Combat_Lighting(where, damage, Rule->LightningWarhead, false, 0);
	Explosion_Damage(where, damage, NULL, Rule->LightningWarhead, true, LightningStorm::Owner);
#endif
	if (building != cellptr.Cell_Building() || object != cellptr.Cell_Techno(Point2D(0, 0), false, NULL) ||
	    cellptr.Height != level) {
		changed = true;
	}
	if (!sheltered && changed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int count = p.DebrisMax > 0 ? Random_Pick(MAX(0, MIN(p.DebrisMin, p.DebrisMax)), p.DebrisMax) : 0;
		for (int index = 0; index < count; ++index) {
			auto debris = p.CustomLists & 8 ? PickEffect(p.Debris) :
				Rule->MetallicDebris.Count() ? Rule->MetallicDebris[Random_Pick(0, Rule->MetallicDebris.Count() - 1)] : nullptr;
			if (debris) new AnimClass(debris, where, 0, 1, ShapeFlags_Type(0x600), 0, false);
		}
#else
		int count = Random_Pick(2, 4);
		for (int index = 0; index < count; index++) {
			new AnimClass(Rule->MetallicDebris[Random_Pick(0, Rule->MetallicDebris.Count() - 1)], where, 0, 1,
			              ShapeFlags_Type(0x600), 0, false);
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x0053A6C0
void IonStormClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer part_cost(FrameCost::EffectNuke);
#endif
	int i;
	if (NukeFlash::Status == 1) {
		if (NukeFlash::Duration != -1 && NukeFlash::StartTime + NukeFlash::Duration < ::Frame) {
			FUN_0053AC50();
		}
	} else if (NukeFlash::Status == 2) {
		if (NukeFlash::Duration != -1 && NukeFlash::StartTime + NukeFlash::Duration < ::Frame) {
			NukeFlash::Status = 0;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Next(FrameCost::EffectDominator);
#endif
	FUN_0053AF40();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Next(FrameCost::EffectChrono);
#endif
	FUN_0053B560();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Next(FrameCost::EffectStorm);
#endif

	if (LightningStorm::BoltsPresent.Count() > 0) {
		for (i = LightningStorm::BoltsPresent.Count() - 1; i >= 0; i--) {
			AnimClass const * anim = LightningStorm::BoltsPresent[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (anim->Animation.Fetch_Stage() >= Frames(anim) / 2) {
#else
			if (anim->Animation.Fetch_Stage() >= ((short const *)anim->Class_Of()->Get_Image_Data())[3] / 2) {
#endif
				LightningStorm::BoltsPresent.Delete_Index(i);
			}
		}
	}

	for (i = LightningStorm::CloudsManifesting.Count() - 1; i >= 0; i--) {
		AnimClass const * anim = LightningStorm::CloudsManifesting[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (anim->Animation.Fetch_Stage() >= (Frames(anim) + 1) / 2 || Frames(anim) <= 1) {
#else
		if (anim->Animation.Fetch_Stage() > ((short const *)anim->Class_Of()->Get_Image_Data())[3] / 2) {
#endif
			FUN_0053A300(anim->Center_Coord());
			LightningStorm::CloudsManifesting.Delete_Index(i);
		}
	}

	if (LightningStorm::CloudsPresent.Count() > 0) {
		for (i = LightningStorm::CloudsPresent.Count() - 1; i >= 0; i--) {
			AnimClass const * anim = LightningStorm::CloudsPresent[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (anim->Animation.Fetch_Stage() >= Frames(anim) - 1) {
#else
			if (anim->Animation.Fetch_Stage() >= ((short const *)anim->Class_Of()->Get_Image_Data())[3] - 1) {
#endif
				LightningStorm::CloudsPresent.Delete_Index(i);
			}
		}
	} else if (LightningStorm::TimeToEnd) {
		FUN_0053A0B0();
		LightningStorm::TimeToEnd = false;
	}

	if (LightningStorm::Active && !LightningStorm::TimeToEnd) {
		if (LightningStorm::Duration != -1 && LightningStorm::StartTime + LightningStorm::Duration < ::Frame) {
			LightningStorm::TimeToEnd = true;
			return;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto &p = PowerSettings(AresPowers::StormIndex);
		int direct = p.HitDelay == INT_MIN ? Rule->LightningHitDelay : p.HitDelay;
		if (direct > 0 && ::Frame % direct == 0) {
#else
		if (::Frame % Rule->LightningHitDelay == 0) {
#endif
			IonStormClass::Lightning_Bolt(LightningStorm::Coords);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int scatter = p.ScatterDelay == INT_MIN ? Rule->LightningScatterDelay : p.ScatterDelay;
		if (scatter <= 0 || ::Frame % scatter || p.ScatterCount <= 0) return;
		auto sw = PowerAt(AresPowers::StormIndex);
		int separation = p.Separation == INT_MIN ? Rule->LightningSeparation : p.Separation;
		float size = sw && sw->SW.Radius >= 0 ? sw->SW.Radius : float(Rule->LightningCellSpread);
		int height = sw ? sw->SW.Height : 0;
		for (int n = 0; n < p.ScatterCount; ++n) {
			int spread = int(MIN(float(MAP_CELL_W), MAX(0.0f, size * 0.5f)));
#else
		if (::Frame % Rule->LightningScatterDelay == 0) {
			int spread = Rule->LightningCellSpread >> 1;
#endif
			int lo = -spread;
			int tries;
			Cell target;
			bool blocked;
			for (tries = 3; tries > 0; tries--) {
				target = LightningStorm::Coords;
				target.X += Scen->RandomNumber(lo, spread);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int sy = height > 0 ? MIN(MAP_CELL_H, height / 2) : spread;
				target.Y += Scen->RandomNumber(-sy, sy);
				if (!Map.In_Radar(target) || !AresSW::InArea(LightningStorm::Coords, target,
					height > 0 ? size : size * 0.5f, height)) continue;
				if (!p.IgnoreRod) {
					// Inspect the impact tile, then its cardinal and diagonal neighbours.
					// A closer non-rod occupant prevents attraction to a farther rod.
					static const Cell offsets[] = { Cell(0,0), Cell(0,-1), Cell(1,0), Cell(0,1), Cell(-1,0),
						Cell(1,-1), Cell(1,1), Cell(-1,1), Cell(-1,-1) };
					for (const auto &offset : offsets) {
						Cell candidate = target + offset;
						if (!Map.In_Radar(candidate)) continue;
						auto object = Map[candidate].Cell_Techno(Point2D(0, 0), false, NULL);
						if (!object) continue;
						if (object->Fetch_RTTI() == RTTI_BUILDING && object->TClass->IsLightningRod) target = candidate;
						break;
					}
				}
#else
				target.Y += Scen->RandomNumber(lo, spread);
#endif
				blocked = false;
				for (i = 0; i < LightningStorm::CloudsPresent.Count(); i++) {
					Cell cc = LightningStorm::CloudsPresent[i]->Center_Coord().As_Cell();
					int dx = target.X - cc.X;
					if (dx < 0) dx = -dx;
					int dy = target.Y - cc.Y;
					if (dy < 0) dy = -dy;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (dx + dy < separation) {
#else
					if (dx + dy < Rule->LightningSeparation) {
#endif
						blocked = true;
						break;
					}
				}
				if (Map.In_Radar(target) && !blocked) {
					break;
				}
			}
			if (tries > 0) {
				IonStormClass::Lightning_Bolt(target);
			}
		}
	} else if (LightningStorm::Deferment > 0) {
		LightningStorm::Deferment--;
		if (LightningStorm::Deferment == 0) {
			IonStormClass::Ion_Storm_Begin(LightningStorm::Duration, 0, LightningStorm::Coords, LightningStorm::Owner);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (LightningStorm::Deferment % 225 == 0 && StormText()) {
#else
		} else if (LightningStorm::Deferment % 225 == 0 && Rule->LightningPrintText) {
#endif
			int scheme = 3;
			if (PlayerPtr) {
				scheme = PlayerPtr->Scheme;
			}
			VoxClass::Play("EVA_LightningStormCreated", -1, -1);
			Session.Messages.Add_Message(NULL, 0, StringTable::LoadString("TXT_LIGHTNING_STORM_APPROACHING", NULL, "D:\\ra2mdpost\\Ion.cpp", 0x3ce), scheme, TextPrintType(0x46), 150, false);
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool HasSecondaryLighting()
{
	return LightningStorm::Active || NukeFlash::Status == 1 || DAT_00A9FAB0 ||
		(PsyDom::Status != 0 && PsyDom::Status != 5);
}

static void RefreshNormalLighting()
{
	const auto& light = Scen->NormalLighting;
	auto tint = [](int n) { return int(std::clamp<int64_t>(int64_t(n) * 10, 0, INT_MAX)); };
	FUN_0053AD00(tint(light.RedTint), tint(light.GreenTint), tint(light.BlueTint), false);
}
#endif

// FUNCTION: GAMEMD 0x0053AB50
void IonStormClass::Apply_Secondary_Effect(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Post-load: cell drawers were cleared, and local light sources are now indexed.
	// Rebuild from the saved base tint before a temporary effect replaces it.
	// With no effect, keep the saved ambient transition and skip a second map pass.
	RefreshNormalLighting();
	if (HasSecondaryLighting()) FUN_0053C280();
#else
	FUN_0053C280();
#endif
	PlayerPtr->RecalcRadar = true;
}

// FUNCTION: GAMEMD 0x0053AB70
void FUN_0053AB70(void)
{
	NukeFlash::Status = 1;
	NukeFlash::Duration = 30;
	NukeFlash::StartTime = Frame;
	Scen->AmbientChangeTimer = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (PowerLight(AresPowers::FlashIndex, Scen->NukeAmbient, Scen->NukeLighting.RedTint, Scen->NukeLighting.GreenTint, Scen->NukeLighting.BlueTint)) return;
#endif
	Scen->DesiredAmbientLight = Scen->NukeAmbient;
	FUN_0053AD00(NORMAL_LIGHT * Scen->NukeLighting.RedTint / 100, NORMAL_LIGHT * Scen->NukeLighting.GreenTint / 100, NORMAL_LIGHT * Scen->NukeLighting.BlueTint / 100, 1);
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x0053AC50
void FUN_0053AC50(void)
{
	NukeFlash::Status = 2;
	NukeFlash::Duration = 15;
	NukeFlash::StartTime = ::Frame;
	FUN_0053C280();
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x0053AC80
void __fastcall UpdateHashPalLighting(int r, int g, int b, bool tint)
{
	HashIterator it = {0, 0, false};
	DynamicVectorClass<ColorScheme *> * schemes;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Acquire the library even before the first palette has been requested.
	(void)SchemeLibrary_Count();
#endif
	while ((schemes = GetPaletteSchemesFromIterator(&it)) != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// SchemeLibrary::Generate emits a flat and a lit converter per name.
		for (int i = 1; i < schemes->Count(); i += 2) {
			const auto* scheme = (*schemes)[i];
			if (scheme && scheme->Converter) scheme->Converter->Apply_Tint(r, g, b, tint);
		}
#else
		int count = SchemeLibrary_Count();
		for (int i = 0; i < count; i++) {
			(*schemes)[i]->Converter->Apply_Tint(r, g, b, tint);
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x0053AD00
void __fastcall FUN_0053AD00(int r, int g, int b, bool tint)
{
	int i;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Environment::OverrideTint(r,g,b,tint);
	if (tint && r>=0 && g>=0 && b>=0 && GameExtensions::Battle::Enabled(YR_B_LIGHT)) {
		const YR_BPointV1 rgb{r,g,b};
		r=GameExtensions::Battle::Scene(YR_B_LIGHT,0,-1,-1,rgb,{},r,0,4000);
		g=GameExtensions::Battle::Scene(YR_B_LIGHT,1,-1,-1,rgb,{},g,0,4000);
		b=GameExtensions::Battle::Scene(YR_B_LIGHT,2,-1,-1,rgb,{},b,0,4000);
	}
	// A permanent change needs the local tint of each cell. Do not overwrite
	// the normal RGB keys of shared terrain converters with a single value.
	const bool retint = !tint && r != -1;
	FrameCost::Timer tint_cost(FrameCost::TintSources);
	if (retint) LightSourceClass::Process_Lighting(0, true);
	tint_cost.Next(FrameCost::TintTiles);
#endif
	for (i = 0; i < TileDrawers.Count(); i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!TileDrawers[i]) continue; // Loading clears slots before the terrain drawers are rebuilt.
		if (retint) {
			if (TileDrawers[i]->UseIonLighting) TileDrawers[i]->Apply_Tint(-1, -1, -1, false);
			continue;
		}
#endif
		TileDrawers[i]->Apply_Tint(r, g, b, tint);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tint_cost.Next(FrameCost::TintSchemes);
#endif
	for (i = 0; i < ColorSchemes.Count(); i++) {
		ColorScheme * scheme = ColorSchemes[i];
		if (scheme->IntensityLevels > 1) {
			scheme->Converter->Apply_Tint(r, g, b, tint);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tint_cost.Next(FrameCost::TintHash);
#endif
	UpdateHashPalLighting(r, g, b, tint);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tint_cost.Stop();
	Map.Update_Cell_Colors(retint);
#else
	Map.Update_Cell_Colors();
#endif
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Permanent map-color events update native palettes/cells before restoring
	// the overlay; a single tinted pass would discard the base edit.
	if (retint) {
		int mixedR = -1, mixedG = -1, mixedB = -1;
		bool mixed = false;
		GameExtensions::Environment::OverrideTint(mixedR, mixedG, mixedB, mixed);
		if (mixed) FUN_0053AD00(mixedR, mixedG, mixedB, true);
	}
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void GameExtensions::Battle::MapLighting(const YR_BMapChangeV1& change)
{
	if (!Scen) return;
	auto& lighting=Scen->NormalLighting;
	const bool overlay=HasSecondaryLighting();
	auto apply=[](int& field,int next) {
		if (next<0 || next>400 || next==field) return false;
		field=next;
		return true;
	};
	const bool ambient=apply(Scen->AmbientLight,change.ambient);
	if (ambient && !overlay)
		Scen->CurrentAmbientLight=Scen->DesiredAmbientLight=Scen->AmbientLight;
	const bool red=apply(lighting.RedTint,change.red);
	const bool green=apply(lighting.GreenTint,change.green);
	const bool blue=apply(lighting.BlueTint,change.blue);
	if (!(red || green || blue || (ambient && !overlay)) || !TacticalMap) return;
	// Native permanent lighting updates cell-local light sources and
	// palette caches together. One refresh for all edited channels, only
	// on actual changes. Restore the temporary weather tint afterwards.
	RefreshNormalLighting();
	if (overlay) FUN_0053C280();
}
#endif

// FUNCTION: GAMEMD 0x0053AE00
void LightningStorm::PrintMessage(void)
{
	wchar_t const * text = StringTable::LoadString("Msg:LightningStormActive", NULL, "D:\\ra2mdpost\\Ion.cpp", 0x463);
	int scheme = 3;
	if (PlayerPtr) {
		scheme = PlayerPtr->Scheme;
	}
	Session.Messages.Add_Message(NULL, 0, text, scheme, TextPrintType(0x4046), 150, false);
}

// FUNCTION: GAMEMD 0x0053AE50
void __fastcall FUN_0053AE50(HouseClass * owner, Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PsyDom::Coords = cell;
	PsyDom::Owner = owner;
	auto &p = PowerSettings(AresPowers::DominatorIndex);
	auto type = AresPowers::Animation(p.First, Rule->DominatorFirstAnim);
	Coord coord = Map[cell].Center_Coord() + Coord(0, 0, p.FirstHeight);
	PsyDom::Anim = type ? new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false) : nullptr;
	PowerSound(owner, AresPowers::DominatorIndex, Rule->PsychicDominatorActivateSound);
#else
	if (Rule->DominatorFirstAnim == NULL || Rule->DominatorSecondAnim == NULL) {
		return;
	}
	PsyDom::Coords = cell;
	PsyDom::Owner = owner;
	AnimTypeClass const * type = Rule->DominatorFirstAnim;
	Coord coord = Map[PsyDom::Coords].Center_Coord();
	coord.Z += 750;
	PsyDom::Anim = new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
#endif
	PsyDom::Status = 1;
	Scen->AmbientChangeTimer = 1;
	FUN_0053C280();
}

void FUN_0053B080(void);

// FUNCTION: GAMEMD 0x0053AF40
void FUN_0053AF40(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (AresPowers::DominatorDelay > 0) {
		if (--AresPowers::DominatorDelay == 0 && PsyDom::Owner) FUN_0053AE50(PsyDom::Owner, PsyDom::Coords);
		return;
	}
#endif
	AnimClass * anim;
	AnimTypeClass * type;
	switch (PsyDom::Status) {
		case 0:
			goto done;

		case 1:
			PsyDom::Status = 2;
			break;

		case 2:
			{
			anim = PsyDom::Anim;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int percentage = PowerSettings(AresPowers::DominatorIndex).Percentage;
			if (percentage < 0) percentage = Rule->DominatorFireAtPercentage;
			int count = Frames(anim);
			if (!count || anim->Animation.Fetch_Stage() >= MIN(count - 1, count * MIN(percentage, 100) / 100)) {
#else
			float ratio = (float)anim->Animation.Fetch_Stage() / ((SHPStruct const *)PsyDom::Anim->Type->Get_Image_Data())->Get_Count();
			if (ratio >= Rule->DominatorFireAtPercentage * 0.01) {
#endif
				PsyDom::Status = 3;
				FUN_0053B080();
			}
			}
			break;

		case 3:
			anim = PsyDom::Anim;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!anim || Frames(anim) - anim->Animation.Fetch_Stage() <= 10) {
#else
			type = anim->Type;
			if (((SHPStruct const *)type->Get_Image_Data())->Count - anim->Animation.Fetch_Stage() <= 10) {
#endif
				PsyDom::Status = 4;
			}
			break;

		case 4:
			anim = PsyDom::Anim;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!anim || Frames(anim) - anim->Animation.Fetch_Stage() <= 1) {
#else
			type = anim->Type;
			if (((SHPStruct const *)type->Get_Image_Data())->Count - anim->Animation.Fetch_Stage() <= 1) {
#endif
				PsyDom::Status = 5;
				PsyDom::Coords = CELL_NONE;
				PsyDom::Anim = NULL;
				FUN_0053C280();
			}
			break;

		case 5:
			if (Scen->DesiredAmbientLight == Scen->CurrentAmbientLight) {
				PsyDom::Status = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresPowers::DominatorIndex = -1;
#endif
			}
			break;
	}
done:;
}


// FUNCTION: GAMEMD 0x0053B080
void FUN_0053B080(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (auto sw = PowerInstance(PsyDom::Owner, AresPowers::DominatorIndex)) {
		AresPowers::Dominate(*sw, PsyDom::Coords);
		return;
	}
	if (!PsyDom::Owner || !Rule->DominatorSecondAnim) {
		PsyDom::Anim = nullptr;
		return;
	}
#endif
	IonBlastClass * blast = new IonBlastClass(Map[PsyDom::Coords].Center_Coord());
	blast->DisableIonBeam = 1;
	AnimTypeClass const * type = Rule->DominatorSecondAnim;
	Coord coord = Map[PsyDom::Coords].Center_Coord();
	PsyDom::Anim = new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
	Explosion_Damage(coord, Rule->DominatorDamage, NULL, Rule->DominatorWarhead, true, LightningStorm::Owner);
	int count = MapClass::RadiusCount[Rule->DominatorCaptureRange < 10 ? Rule->DominatorCaptureRange : 10];
	DynamicVectorClass<TechnoClass *> victims;
	for (int n = 0; n < count; n++) {
		Cell const * ptr = &Unsorted::CellSpreadTable[n];
		Cell entry = *ptr;
		TechnoClass * techno = Map[entry + PsyDom::Coords].Cell_Techno(Point2D(0, 0), false, NULL);
		while (techno != NULL) {
			if (techno->Fetch_RTTI() != RTTI_BUILDING && !techno->Techno_Type_Class()->ImmuneToPsionics && !techno->IsIronCurtained() && !techno->Techno_Type_Class()->BalloonHover && !techno->In_Air()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				YR::Common::Engine::ControlReplacement replacement(*techno);
				if (!replacement.Release()) break;
				YR::Common::Engine::OwnerTransfer transfer(*techno, PsyDom::Owner, YR::Common::OwnerReason::PermanentControl);
				if (!replacement.Capture(PsyDom::Owner)) break;
#else
				if (techno->MindControlledBy != NULL) {
					techno->MindControlledBy->CaptureManager->FreeUnit(techno);
				}
				techno->Captured(PsyDom::Owner, true);
#endif
				techno->MindControlledByAUnit = true;
				int ring = techno->Techno_Type_Class()->MindControlRingOffset;
				Coord center = techno->Center_Coord() + Coord(0, 0, ring);
				AnimClass * anim = new AnimClass(Rule->PermaControlledAnimationType, center, 0, 1, ShapeFlags_Type(0x600), 0, false);
				techno->MindControlRingAnim = anim;
				if (anim != NULL) {
					anim->Attach_To(techno);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				transfer.Commit();
#endif
				victims.Add(techno);
			}
			if (techno->Next == NULL) {
				break;
			}
			techno = As_Techno(techno->Next);
		}
	}
	if (!PsyDom::Owner->Is_Human_Player()) {
		for (int i = victims.Count() - 1; i >= 0; i--) {
			victims[i]->QueueMission(MISSION_HUNT, false);
		}
	}
}

// FUNCTION: GAMEMD 0x0053B3F0
void FUN_0053B3F0(void)
{
}

// FUNCTION: GAMEMD 0x0053B400
bool PsyDom::Active(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (AresPowers::DominatorDelay > 0) return true;
#endif
	return PsyDom::Status ? true : false;
}

// FUNCTION: GAMEMD 0x0053B410
void PsyDom::PrintMessage(void)
{
	wchar_t const * text = StringTable::LoadString("Msg:DominatorActive", NULL, "D:\\ra2mdpost\\Ion.cpp", 0x53b);
	int scheme = 3;
	if (PlayerPtr) {
		scheme = PlayerPtr->Scheme;
	}
	Session.Messages.Add_Message(NULL, 0, text, scheme, TextPrintType(0x4046), 150, false);
}

#include "dsurface.h"


float DAT_00A9FAA0;
float DAT_00A9FAA4;

extern bool DAT_00A9FA94;
DSurface * DAT_00A9FAAC;
int DAT_00A9FAA8;
bool DAT_00A9FAD1;
AudioController DAT_00A9F9B8;
void __fastcall Hold_Scenario(int seconds);
void Release_Scenario(void);
void __fastcall FUN_007518C0(bool enabled);
void __fastcall Remove_Speech_Hold(void);
void __fastcall FUN_0053BBA0(bool forward);
void FUN_0053BAF0(void);
void FUN_0053BB80(void);

void Audio_Stop_Events(void);
void __fastcall Speech_Stop(bool);
void Lock_Scenario_Input(void);
int Add_Speech_Hold(void);

// FUNCTION: GAMEMD 0x0053B460
void __fastcall FUN_0053B460(int duration)
{
	if (duration > 0) {
		FUN_0053BAF0();
		DAT_00A9FA98 = duration;
		DAT_00A9FAA8 = duration;
		DAT_00A9FAB0 = 1;
		Audio_Stop_Events();
		Speech_Stop(true);
		DAT_00A9F9B8.Init();
		VocClass::PlayGlobal(Rule->LetsDoTheTimeWarpOutAgain, 1.0f, 0x2000, &DAT_00A9F9B8);
		FUN_007518C0(false);
		DAT_00A9FAD1 = Scen->IsInputLocked;
		Lock_Scenario_Input();
		Add_Speech_Hold();
	}
}

// FUNCTION: GAMEMD 0x0053B560
void FUN_0053B560(void)
{
	switch (DAT_00A9FAB0) {
	case 0:
		goto done;
	case 1:
		FUN_0053BBA0(false);
		if (--DAT_00A9FA98 == 0) {
			DAT_00A9FAB0 = 2;
			DAT_00A9FA98 = 45;
		}
		break;
	case 2:
#if defined(YR_X64_DX11)
		if (YR::Display::chronoCut.Current() && !YR::Display::Set_Chrono_White())
#endif
		CompositeSurface->Fill_Rect(TacticalRect, TacticalRect, DSurface::Build_Hicolor_Pixel(255, 255, 255));
		DAT_00A9FA98--;
		if (DAT_00A9FA98 == 1) {
			Hold_Scenario(0);
		}
		if (DAT_00A9FA98 == 0) {
			Map.Flag_To_Redraw(GS_REDRAW_ALL);
			DAT_00A9FA9C->Fill(0);
			DAT_00A9FAAC = CompositeSurface;
			CompositeSurface = DAT_00A9FA9C;
			DAT_00A9FAB0 = 0;
			DAT_00A9FA94 = true;
#if defined(YR_X64_DX11)
			// This is a second, independent cut. Do not stamp a retired view
			// with the new world's generation after a nested callback.
			auto& cut = YR::Display::chronoCut;
			cut = {YR::ECS::WorldLifetime(), CompositeSurface->Get_Width(), CompositeSurface->Get_Height()};
#endif
			Map.Render();
#if defined(YR_X64_DX11)
			const bool frozen = cut.Current() && YR::Display::Freeze_Chrono(*CompositeSurface, DAT_007F5BFC);
			if (!frozen) {
				YR::Display::Flush_Sprite_Batch();
				cut.software = cut.Current();
				YR::Display::Reset_Chrono();
			} else {
				// The last hold tick is still white. Phase 3 starts next tick.
				YR::Display::Set_Chrono_White();
			}
#endif
			DAT_00A9FA94 = false;
			CompositeSurface = DAT_00A9FAAC;
#if defined(YR_X64_DX11)
			if (!frozen) CompositeSurface->Fill_Rect(TacticalRect, TacticalRect, 0xffff);
#endif
			DAT_00A9FA98 = DAT_00A9FAA8;
			DAT_00A9FAB0 = 3;
			FUN_007518C0(true);
			DAT_00A9F9B8.EndLooping();
			VocClass::PlayGlobal(Rule->LetsDoTheTimeWarpInAgain, 1.0f, 0x2000, &DAT_00A9F9B8);
			FUN_007518C0(false);
		}
		break;
	case 3:
		FUN_0053BBA0(true);
		if (--DAT_00A9FA98 == 0) {
			Release_Scenario();
			DAT_00A9F9B8.EndLooping();
			DAT_00A9F9B8.SetEvent(NULL, NULL);
			DAT_00A9F9B8.FUN_00405C00();
			FUN_007518C0(true);
			Remove_Speech_Hold();
			if (!DAT_00A9FAD1) {
				Unlock_Scenario_Input();
			}
			DAT_00A9FAB0 = 0;
#if defined(YR_X64_DX11)
			const auto& cut = YR::Display::chronoCut;
			if (cut.Fits(CompositeSurface->Get_Width(), CompositeSurface->Get_Height()) &&
				!YR::Display::Restore_Chrono(*CompositeSurface) && cut.software)
#endif
			CompositeSurface->Blit_From(*DAT_00A9FA9C, false, true);
			FUN_0053BB80();
			Map.Flag_To_Redraw(GS_REDRAW_ALL);
		}
		break;
	}
done:;
}

extern int DAT_007F5BFC;

// FUNCTION: GAMEMD 0x0053B780
void __fastcall FUN_0053B780(DSurface * surface)
{
	if (DAT_00A9FAB0 != 3) {
		return;
	}
	int width = surface->Get_Width();
	int height = surface->Get_Height();
	int pad = (surface->Stride() - width * 2) / 2;
	height -= DAT_007F5BFC;
#if defined(YR_X64_DX11)
	if (!YR::Display::chronoCut.Fits(width, surface->Get_Height())) return;
	if (YR::Display::Try_Queue_White_Blend(*surface, height, DAT_00A9FA98 * 255 / DAT_00A9FAA8)) return;
#endif
	void * buffer = surface->Lock(Point2D(0, 0));
	unsigned short alpha = DAT_00A9FA98 * 255 / DAT_00A9FAA8;
	switch (DSurface::Get_Primary_Color_Mode()) {
	case 1: {
		int row;
		int col;
		unsigned short * dest = (unsigned short *)buffer;
		unsigned short * source = dest;
		for (row = height; row > 0; row--) {
			for (col = width; col > 0; col--) {
				unsigned short pixel = *source;
				unsigned short r = pixel >> 11;
				unsigned short g = (pixel >> 6) & 0x1F;
				unsigned short b = pixel & 0x3F;
				r += ((0x1F - r) * alpha) >> 8;
				g += ((0x1F - g) * alpha) >> 8;
				b += ((0x3F - b) * alpha) >> 8;
				*dest++ = (r << 11) | (g << 6) | b;
				source++;
			}
			dest += pad;
			source += pad;
		}
		break;
	}
	case 2: {
		int row;
		int col;
		unsigned short * dest = (unsigned short *)buffer;
		unsigned short * source = dest;
		for (row = height; row > 0; row--) {
			for (col = width; col > 0; col--) {
				unsigned short pixel = *source;
				unsigned short r = pixel >> 11;
				unsigned short g = (pixel >> 5) & 0x3F;
				unsigned short b = pixel & 0x1F;
				r += ((0x1F - r) * alpha) >> 8;
				g += ((0x3F - g) * alpha) >> 8;
				b += ((0x1F - b) * alpha) >> 8;
				*dest++ = (r << 11) | (g << 5) | b;
				source++;
			}
			dest += pad;
			source += pad;
		}
		break;
	}
	default: {
		int row;
		int col;
		unsigned short * dest = (unsigned short *)buffer;
		unsigned short * source = dest;
		for (row = height; row > 0; row--) {
			for (col = width; col > 0; col--) {
				unsigned short pixel = *source;
				unsigned short r = (pixel >> 10) & 0x1F;
				unsigned short g = (pixel >> 5) & 0x1F;
				unsigned short b = pixel & 0x1F;
				r += ((0x1F - r) * alpha) >> 8;
				g += ((0x1F - g) * alpha) >> 8;
				b += ((0x1F - b) * alpha) >> 8;
				*dest++ = (r << 10) | (g << 5) | b;
				source++;
			}
			dest += pad;
			source += pad;
		}
		break;
	}
	}
	surface->Unlock();
}

// FUNCTION: GAMEMD 0x0053BAD0
bool ChronoScreenEffect::Active(void)
{
	return DAT_00A9FAB0 != 0;
}

// FUNCTION: GAMEMD 0x0053BAE0
bool FUN_0053BAE0(void)
{
	return DAT_00A9FAB0 != 0;
}



// FUNCTION: GAMEMD 0x0053BAF0
void FUN_0053BAF0(void)
{
	if (DAT_00A9FA9C != NULL) {
		delete DAT_00A9FA9C;
		DAT_00A9FA9C = NULL;
	}
	DAT_00A9FA9C = new DSurface(CompositeSurface->Get_Width(), CompositeSurface->Get_Height(), true, false);
#if defined(YR_X64_DX11)
	YR::Display::Reset_Chrono();
	auto& cut = YR::Display::chronoCut;
	cut = {YR::ECS::WorldLifetime(), CompositeSurface->Get_Width(), CompositeSurface->Get_Height()};
	if (!YR::Display::Freeze_Chrono(*CompositeSurface, DAT_007F5BFC) && cut.Current())
		cut.software = DAT_00A9FA9C->Blit_From(*CompositeSurface, false, true);
#else
	DAT_00A9FA9C->Blit_From(*CompositeSurface, false, true);
#endif
	DAT_00A9FAA0 = 0;
	DAT_00A9FAA4 = 0;
}

// FUNCTION: GAMEMD 0x0053BB80
void FUN_0053BB80(void)
{
#if defined(YR_X64_DX11)
	YR::Display::chronoCut = {};
	YR::Display::Reset_Chrono();
#endif
	if (DAT_00A9FA9C != NULL) {
		delete DAT_00A9FA9C;
	}
	DAT_00A9FA9C = NULL;
}

void __fastcall FUN_0053C0A0(unsigned short * dest, unsigned short const * source,
	unsigned short alpha, int width, int height, int dest_pad, int source_stride);

// FUNCTION: GAMEMD 0x0053BBA0
void __fastcall FUN_0053BBA0(bool forward)
{
#if defined(YR_X64_DX11)
	const auto& cut = YR::Display::chronoCut;
	if (!cut.Fits(CompositeSurface->Get_Width(), CompositeSurface->Get_Height())) return;
#endif
	int width = DAT_00A9FA9C->Get_Width();
	int height = DAT_00A9FA9C->Get_Height() - DAT_007F5BFC;
	int bytes_per_pixel = DAT_00A9FA9C->Bytes_Per_Pixel();
	int source_stride = DAT_00A9FA9C->Stride() / bytes_per_pixel;
	int dest_pad = (CompositeSurface->Stride() - width * bytes_per_pixel) / bytes_per_pixel;
#if defined(YR_X64_DX11)
	// Retain the accumulated binary32 rounding at each step. A triangular
	// closed form changes table indices at pixel boundaries.
	DAT_00A9FAA4 = DAT_00A9FAA0 = 0.0f;
	const int step = forward ? DAT_00A9FA98 : DAT_00A9FAA8 - DAT_00A9FA98;
	for (int i = 0; i < step; ++i) {
		DAT_00A9FAA4 += 0.002;
		DAT_00A9FAA0 += DAT_00A9FAA4;
	}
	const unsigned short alpha = static_cast<unsigned short>(step * 255LL / DAT_00A9FAA8);
	if (YR::Display::Set_Chrono_Rotation(DAT_00A9FAA0, alpha) || !cut.software) return;
#endif
	unsigned short * dest = (unsigned short *)CompositeSurface->Lock(Point2D(0, 0));
	unsigned short const * source = (unsigned short const *)DAT_00A9FA9C->Lock(Point2D(0, 0));

	if (dest != NULL && source != NULL) {
#if !defined(YR_X64_DX11)
		DAT_00A9FAA4 = 0.0f;
		DAT_00A9FAA0 = 0.0f;
		int step;
		if (!forward) {
			step = DAT_00A9FAA8 - DAT_00A9FA98;
		} else {
			step = DAT_00A9FA98;
		}
		for (int i = 0; i < step; i++) {
			DAT_00A9FAA4 += 0.002;
			DAT_00A9FAA0 += DAT_00A9FAA4;
		}
		unsigned short alpha = step * 255 / DAT_00A9FAA8;
#endif

		switch (DSurface::Get_Primary_Color_Mode()) {
		case COLORMODE_565:
			FUN_0053C0A0(dest, source, alpha, width, height, dest_pad, source_stride);
			break;

		case COLORMODE_556:
		{
			unsigned short * output = dest;
			float center_x = float(width / 2);
			float center_y = float(height / 2);
			float radius_squared = center_x * center_x + center_y * center_y;
			float y = -center_y;
			for (int row = height; row > 0; row--) {
				float x = -center_x;
				for (int col = width; col > 0; col--) {
					float falloff = (1.0f - (x * x + y * y) / radius_squared) * 5.0f;
					float angle = falloff * falloff;
					angle *= DAT_00A9FAA0;
					float cosine = fastmath::cosf(angle);
					float sine = fastmath::sinf(angle);
					int source_x = WWMath::Float_To_Long(cosine * x + sine * y + center_x);
					int source_y = WWMath::Float_To_Long(cosine * y - sine * x + center_y);

					if (source_x < 0) {
						source_x = 0;
					} else if (source_x >= width) {
						source_x = width - 1;
					}
					if (source_y < 0) {
						source_y = 0;
					} else if (source_y >= height) {
						source_y = height - 1;
					}

					unsigned short const * pixel_source = source + source_y * source_stride + source_x;
					unsigned short red = *pixel_source >> 11;
					unsigned short green = (*pixel_source >> 6) & 0x1F;
					unsigned short blue = *pixel_source & 0x3F;
					red += ((0x1F - red) * alpha) >> 8;
					green += ((0x1F - green) * alpha) >> 8;
					blue += ((0x3F - blue) * alpha) >> 8;
					*output++ = (red << 11) | (green << 6) | blue;
					x += 1.0f;
				}
				y += 1.0f;
				output += dest_pad;
			}
			break;
		}

		default:
		{
			unsigned short * output = dest;
			float center_x = float(width / 2);
			float center_y = float(height / 2);
			float radius_squared = center_x * center_x + center_y * center_y;
			float y = -center_y;
			for (int row = height; row > 0; row--) {
				float x = -center_x;
				for (int col = width; col > 0; col--) {
					float falloff = (1.0f - (x * x + y * y) / radius_squared) * 5.0f;
					float angle = falloff * falloff;
					angle *= DAT_00A9FAA0;
					float cosine = fastmath::cosf(angle);
					float sine = fastmath::sinf(angle);
					int source_x = WWMath::Float_To_Long(cosine * x + sine * y + center_x);
					int source_y = WWMath::Float_To_Long(cosine * y - sine * x + center_y);

					if (source_x < 0) {
						source_x = 0;
					} else if (source_x >= width) {
						source_x = width - 1;
					}
					if (source_y < 0) {
						source_y = 0;
					} else if (source_y >= height) {
						source_y = height - 1;
					}

					unsigned short const * pixel_source = source + source_y * source_stride + source_x;
					unsigned short red = (*pixel_source >> 10) & 0x1F;
					unsigned short green = (*pixel_source >> 5) & 0x1F;
					unsigned short blue = *pixel_source & 0x1F;
					red += ((0x1F - red) * alpha) >> 8;
					green += ((0x1F - green) * alpha) >> 8;
					blue += ((0x1F - blue) * alpha) >> 8;
					*output++ = (red << 10) | (green << 5) | blue;
					x += 1.0f;
				}
				y += 1.0f;
				output += dest_pad;
			}
			break;
		}
		}
	}

	DAT_00A9FA9C->Unlock();
	CompositeSurface->Unlock();
}

// FUNCTION: GAMEMD 0x0053C0A0
void __fastcall FUN_0053C0A0(unsigned short * dest, unsigned short const * source,
	unsigned short alpha, int width, int height, int dest_pad, int source_stride)
{
	float center_x = float(width / 2);
	float center_y = float(height / 2);
	float radius_squared = center_x * center_x + center_y * center_y;
	float y = -center_y;

	for (int row = height; row > 0; row--) {
		float x = -center_x;
		for (int col = width; col > 0; col--) {
			float falloff = (1.0f - (x * x + y * y) / radius_squared) * 5.0f;
			float angle = DAT_00A9FAA0 * falloff * falloff;
			float cosine = fastmath::cosf(angle);
			float sine = fastmath::sinf(angle);
			int source_x = WWMath::Float_To_Long(cosine * x + sine * y + center_x);
			int source_y = WWMath::Float_To_Long(cosine * y - sine * x + center_y);

			if (source_x < 0) {
				source_x = 0;
			} else if (source_x >= width) {
				source_x = width - 1;
			}
			if (source_y < 0) {
				source_y = 0;
			} else if (source_y >= height) {
				source_y = height - 1;
			}

			unsigned short const * pixel = source + source_y * source_stride + source_x;
			unsigned short red = *pixel >> 11;
			unsigned short green = (*pixel >> 5) & 0x3F;
			unsigned short blue = *pixel & 0x1F;
			red += ((0x1F - red) * alpha) >> 8;
			green += ((0x3F - green) * alpha) >> 8;
			blue += ((0x1F - blue) * alpha) >> 8;
			*dest++ = (red << 11) | (green << 5) | blue;
			x += 1.0f;
		}
		dest += dest_pad;
		y += 1.0f;
	}
}

// FUNCTION: GAMEMD 0x0053C280
void __fastcall FUN_0053C280(void)
{
	if (NukeFlash::Status != 1 && DAT_00A9FAB0 == 0) {
		if (LightningStorm::Active) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (PowerLight(AresPowers::StormIndex, Scen->IonAmbientLight, Scen->IonLighting.RedTint, Scen->IonLighting.GreenTint, Scen->IonLighting.BlueTint)) return;
#endif
			Scen->DesiredAmbientLight = Scen->IonAmbientLight;
			FUN_0053AD00(Scen->IonLighting.RedTint * 1000 / 100, Scen->IonLighting.GreenTint * 1000 / 100, Scen->IonLighting.BlueTint * 1000 / 100, true);
		} else if (PsyDom::Status != 0 && PsyDom::Status != 5) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (PowerLight(AresPowers::DominatorIndex, Scen->DominatorAmbient, Scen->DominatorLighting.RedTint, Scen->DominatorLighting.GreenTint, Scen->DominatorLighting.BlueTint)) return;
#endif
			Scen->DesiredAmbientLight = Scen->DominatorAmbient;
			FUN_0053AD00(Scen->DominatorLighting.RedTint * 1000 / 100, Scen->DominatorLighting.GreenTint * 1000 / 100, Scen->DominatorLighting.BlueTint * 1000 / 100, true);
		} else {
			Scen->DesiredAmbientLight = Scen->AmbientLight;
			FUN_0053AD00(-1, -1, -1, false);
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (PowerLight(AresPowers::FlashIndex, Scen->NukeAmbient, Scen->NukeLighting.RedTint, Scen->NukeLighting.GreenTint, Scen->NukeLighting.BlueTint)) return;
#endif
		Scen->DesiredAmbientLight = Scen->NukeAmbient;
		FUN_0053AD00(Scen->NukeLighting.RedTint * 1000 / 100, Scen->NukeLighting.GreenTint * 1000 / 100, Scen->NukeLighting.BlueTint * 1000 / 100, true);
	}
}

// FUNCTION: GAMEMD 0x0053C450
bool TechnoClass::CanBePermaMindControlled(void) const
{
	if (this == NULL) {
		return false;
	}
	if (Fetch_RTTI() == RTTI_BUILDING) {
		return false;
	}
	if (Techno_Type_Class()->ImmuneToPsionics) {
		return false;
	}
	if (IsIronCurtained()) {
		return false;
	}
	if (Techno_Type_Class()->BalloonHover) {
		return false;
	}
	if (In_Air() != false) return false;
	return true;
}

// TEMPLATE: GAMEMD 0x0053C4C0
// ?Clear@?$DynamicVectorClass@PBVAnimClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0053C4F0
// ?ID@?$DynamicVectorClass@PBVAnimClass@@@@UAEHPBQBVAnimClass@@@Z
// TEMPLATE: GAMEMD 0x0053C510
// ?GetItem@?$VectorClass@PBVAnimClass@@@@UBEPBVAnimClass@@H@Z
// TEMPLATE: GAMEMD 0x0053C520
// ??8?$VectorClass@PBVAnimClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0053C560
// ?Resize@?$VectorClass@PBVAnimClass@@@@UAE_NHPBQBVAnimClass@@@Z
// TEMPLATE: GAMEMD 0x0053C610
// ?Clear@?$VectorClass@PBVAnimClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0053C640
// ?ID@?$VectorClass@PBVAnimClass@@@@UAEHABQBVAnimClass@@@Z
// TEMPLATE: GAMEMD 0x0053C680
// ?ID@?$VectorClass@PBVAnimClass@@@@UAEHPBQBVAnimClass@@@Z
// TEMPLATE: GAMEMD 0x0053C6A0
// ?Resize@?$DynamicVectorClass@PBVAnimClass@@@@UAE_NHPBQBVAnimClass@@@Z
// TEMPLATE: GAMEMD 0x0053C750
// ?ID@?$DynamicVectorClass@PBVAnimClass@@@@UAEHABQBVAnimClass@@@Z
// SYNTHETIC: GAMEMD 0x0053C780
// ??_G?$VectorClass@PBVAnimClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0053C7D0
// ??_G?$DynamicVectorClass@PBVAnimClass@@@@UAEPAXI@Z

#include <math.h>

int LightningStorm::StartTime = -1;
int LightningStorm::Duration = -1;
bool LightningStorm::Active;
int LightningStorm::Deferment;
HouseClass * LightningStorm::Owner;
bool LightningStorm::TimeToEnd;

int PsyDom::Status;
AnimClass * PsyDom::Anim;
HouseClass * PsyDom::Owner;

int NukeFlash::Status;
int NukeFlash::StartTime = -1;
int NukeFlash::Duration = -1;
