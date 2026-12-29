// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "theme.hh"

class BuildingClass;
class TechnoClass;
class ThemeClass;
class CCINIClass;
class ConvertClass;
class Surface;
class SHPStruct;

namespace AresUI {
// Plain storage so placement construction during load preserves the saved values.
using Name = char[128];
struct Side {
	int mix, yuri, gdi;
	bool hasColor;
	unsigned char red, green, blue;
	Name loading, message, dialog, dialogPal, banner, bannerPal;
	Name campaign, transition, animation, campaignPal, under, over;
	Name multiplayer, multiplayerPal, bars, win, lose;
	void Read(const CCINIClass& ini, const char* section);
	bool Bar(int index, Name& output) const;
};

struct Country {
	bool altFlag;
	Name screen, palette, title, special, brief, color, observer, flag, loading, taunt;
	bool Taunt(int number, Name& filename) const;
	void Read(const CCINIClass& ini, const char* section);
};

enum class MenuAction { Default, Disable, Hide, Message, Credits, SneakPeek };
struct MenuSettings {
	static constexpr int Count = 9;
	MenuAction actions[Count]{};
	bool quickExit = false;
	static const char* const Keys[Count];
	void Read(const CCINIClass& ini);
};

struct CampaignIcon {
	Name image, palette, subline, tooltip;
	int sound;
	ConvertClass* drawer;
	static constexpr int IDs[4] = { 0x6ea, 0x6ec, 0x6eb, 0x6ed };
	static constexpr int Slot(int id) {
		return id == IDs[0] ? 0 : id == IDs[1] ? 1 : id == IDs[2] ? 2 : id == IDs[3] ? 3 : -1;
	}
};

struct Cameo {
	Name palette, pcx, veteran;
	void Read(const CCINIClass& ini, const char* section, bool special);
	Surface* Image(bool alternate) const;
};

const TechnoClass* Selected_Product(const BuildingClass& building);
const Side& ForSide(int id);
const Side& Current();
const Country& ForCountry(int id);
int Style(int id);
bool Yuri(int id);
const char* Asset(const char* custom, const char* fallback, bool palette = false);
ThemeType LoadingTheme(const ThemeClass& music, const char* preferred, const char* side);
const char* Song(const char* custom, const char* fallback);
#if defined(_WIN64)
unsigned long long AssetRevision() noexcept;
void RebindTheaterPalettes();
#endif
void ResetAssets();
void PrepareSide(int id);
SHPStruct* Banner();
ConvertClass* BannerColors();
ConvertClass* Palette(const char* name, ConvertClass* fallback);
const void* Shape(const char* name);
Surface* Picture(const char* name);
Surface* CountryFlag(const char* name);
Surface* LoadPagePicture(const char* name); // caller owns the returned surface
}
