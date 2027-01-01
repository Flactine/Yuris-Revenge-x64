// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/file_names.h"
#include "game/client_assets.h"
#include "game/extensions/yrpp_b_native.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/spawn.h"
#endif
#include "rect.h"
#include "geometry.h"

// SYNTHETIC: GAMEMD 0x00552830 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00552850 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00552880 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x005528A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x005528C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x005528E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00552900 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00552920 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00552960 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00552990 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x005529C0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x005529F0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00552A00 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00552A20 SYMBOL
// _$E41

#include "ldprgmgr.h"
#include "mixfile.h"
#include "session.h"
#include "scenario.h"
#include "bitfont.h"
#include "surface.h"
#include "dsurface.h"
#include "_surface.h"
#include "bsurface.h"
#include "rgb.h"
#if defined(YR_X64_DX11)
#include "game/gpu_page_art.h"
#endif

extern int VideoModeWidth;
extern int VideoModeHeight;

extern int DAT_007F5BE0;
extern int DAT_007F5BE4;
extern int DAT_007F5BEC;
extern int DAT_007F5BF0;
extern PKey FastKey;

void __fastcall FUN_0072B460(void);
void __fastcall FUN_0072B870(void);
void __cdecl DebugStringNoPrefix(char const * text, ...);
Point2D __fastcall FUN_0072A9C0(Rect const * rect);
void __fastcall FUN_0072A9E0(Rect * rect, int amount);
void __fastcall FUN_0072B3E0(int side);
void __fastcall FUN_0072B530(int country);
void __fastcall ODFillRectTrans(Rect * rect, Surface * surface, unsigned short color, int alpha);

LoadProgressMgr * LoadProgressMgr::Instance;

// FUNCTION: GAMEMD 0x00552A40
LoadProgressMgr * LoadProgressMgr::Create(void)
{
	if (Instance == NULL) {
		LoadProgressMgr * manager = new LoadProgressMgr;
		Instance = manager;
	}
	return Instance;
}

// FUNCTION: GAMEMD 0x00552AA0
void LoadProgressMgr::Destroy(void)
{
	if (Instance != NULL) {
		Instance->FUN_00554370();
		operator delete(Instance);
	}
	Instance = NULL;
}

// FUNCTION: GAMEMD 0x00552AD0
LoadProgressMgr::LoadProgressMgr(void)
{
	LoadMix = 0;
	LoadMDMix = 0;
	LoadMessage = 0;
	LoadBriefing = 0;
	TitleBarSHP = 0;
	LoadScreenSHP = 0;
	LoadBarSHP = 0;
	TitleBarSHP_loaded = false;
	LoadScreenSHP_loaded = false;
	LoadBarSHP_loaded = false;
	Field54 = 0;
	Field58 = 0;
	Field5C = 0;
	ProgressSurface = 0;
}


// FUNCTION: GAMEMD 0x00552B10
void LoadProgressMgr::Compute_Rects(void)
{
	int render_width = VideoModeWidth;
	bool low_res = render_width == 640;
	int width = low_res ? DAT_007F5BE0 : DAT_007F5BE4;
	if (Session.Type == GAME_NORMAL) {
		int height = (low_res ? DAT_007F5BEC : DAT_007F5BF0) - 80;
		int x = (render_width - width) / 2;
		int y = (VideoModeHeight - height - 80) / 2;
		LoadScreenSHPRect.Width = LoadBarSHPRect.Width = TitleBarRect.Width = width;
		LoadBarSHPRect.X = TitleBarRect.X = x;
		TitleBarRect.Y = y;
		TitleBarRect.Height = 40;
		y += 40;
		LoadBarSHPRect.Y = y;
		LoadScreenSHPRect.X = x;
		LoadBarSHPRect.Height = height;
		y += height;
		LoadScreenSHPRect.Y = y;
		LoadScreenSHPRect.Height = 40;
	} else {
		int height = low_res ? DAT_007F5BEC : DAT_007F5BF0;
		LoadBarSHPRect.Set((render_width - width) / 2, (VideoModeHeight - height) / 2, width, height);
	}
}

// FUNCTION: GAMEMD 0x00552BE0
Point2D LoadProgressMgr::Text_Origin(void)
{
	Point2D p;
	if (Session.Type == GAME_NORMAL) {
		p.X = LoadScreenSHPRect.X;
		if (VideoModeWidth == DAT_007F5BE0) {
			p.X += 0x54;
		} else {
			p.X += 0xa4;
		}
		p.Y = LoadScreenSHPRect.Y + 7;
	} else {
		p = FUN_0072A9C0(&LoadBarSHPRect);
		if (VideoModeWidth == DAT_007F5BE0) {
			p.X += 0xc;
			p.Y += 0x100;
		} else {
			p.X += 0x10;
			p.Y += 0x141;
		}
	}
	return p;
}

// FUNCTION: GAMEMD 0x00552C90
int LoadProgressMgr::Get_Row_Width(void)
{
	int result = -1;
	if (Session.Type != GAME_NORMAL) {
		result = 0x146 + ((VideoModeWidth != DAT_007F5BE0) ? 0x50 : 0);
	}
	return result;
}

// FUNCTION: GAMEMD 0x00552CC0
void LoadProgressMgr::Load_Mixes(void)
{
	if (LoadMDMix == NULL) {
		DebugStringNoPrefix(" loadmd.MIX");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		LoadMDMix = new MixFileClass(YR::Spawn::ReadName(YR_NAME_LOAD_MIX), &FastKey);
#else
		LoadMDMix = new MixFileClass("LOADMD.MIX", &FastKey);
#endif
		if (LoadMDMix == NULL) {
			return;
		}
	}
	if (LoadMix == NULL) {
		LoadMix = new MixFileClass("LOAD.MIX", &FastKey);
		if (LoadMix == NULL) {
			return;
		}
	}
	if (Session.Type == GAME_NORMAL) {
		FUN_0072B3E0(Scen->PlayerSideIndex);
	} else {
		FUN_0072B530(Session.Players[0]->Get_Country());
	}
}

#include <string.h>
#include <stdio.h>
#include <wchar.h>
#undef LoadString
#include "stringtable.h"
#include "draw.h"
#include "dialog.h"
#include "scheme.h"
#include "hsv.h"
#include "progress.h"
#include "preview.h"
#include "ccini.h"
#include "ccfile.h"
#include "coopcamp.h"
#include "multiplayer.h"

char const * DAT_008297A8 = "ls%sukingdom.shp";
char const * DAT_008297AC = "ls%scuba.shp";
char const * DAT_008297B0 = "ls%sfrance.shp";
char const * DAT_008297B4 = "ls%sgermany.shp";
char const * DAT_008297B8 = "ls%siraq.shp";
char const * DAT_008297BC = "ls%skorea.shp";
char const * DAT_008297C0 = "ls%slibya.shp";
char const * DAT_008297C4 = "ls%srussia.shp";
char const * DAT_008297C8 = "ls%sustates.shp";
char const * DAT_008297CC = "ls%sobs.shp";
char const * DAT_008297D0 = "ls%syuri.shp";
char const * DAT_008297D4 = "640";
char const * DAT_008297D8 = "800";

char const * __fastcall FUN_0072B2F0(int width, int height, int side);
char const * __fastcall FUN_0072B310(int width, int height, int side);
ConvertClass * FUN_0072B340(void);
ConvertClass * FUN_0072B360(void);
ConvertClass * FUN_0072B380(void);
void __fastcall FUN_0072B390(char const * name);
ConvertClass * FUN_0072B500(void);
ConvertClass * FUN_0072B520(void);
void __fastcall FUN_0072B820(char const * name);

// FUNCTION: GAMEMD 0x00554100
inline void __fastcall FUN_00554100(Rect * rect)
{
	int width = VideoModeWidth;
	int box_width = DAT_007F5BE4;
	if (width >= box_width) {
		int dy = (VideoModeHeight - DAT_007F5BF0) / 2;
		int dx = (width - box_width) / 2;
		rect->X += dx;
		rect->Y += dy;
	}
}

// FUNCTION: GAMEMD 0x00554150
inline Rect __fastcall FUN_00554150(void)
{
	Rect rect;
	if (VideoModeWidth == DAT_007F5BE0) {
		rect = Rect(0x10, 0xeb, 200, 20);
	} else {
		rect = Rect(0x14, 0x12c, 200, 20);
	}
	FUN_00554100(&rect);
	return rect;
}

// FUNCTION: GAMEMD 0x005541C0
inline void __fastcall FUN_005541C0(wchar_t const * text, Surface * surface, Point2D point, int max_width, unsigned char align, bool fixed_width)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!text || !*text) return;
#endif
	int width = 0;
	int height = 0;
	BitFont::Instance->GetTextDimension(text, &width, &height, max_width);
	if (fixed_width) {
		width = max_width;
	}
	Rect area(point.X, point.Y, width, height);
	Rect rect(area);
	if (align & 1) {
		rect.X = point.X + (max_width - width) / 2;
	} else if (align & 2) {
		rect.X = point.X - width + max_width;
	}
	FUN_0072A9E0(&rect, -4);
#if defined(YR_X64_DX11)
	if (auto* page = YR::Display::PageCapture::For(surface)) {
		page->Box(rect.X, rect.Y, rect.Width, rect.Height, 0x9f, YR::Display::PageCommands::Shade);
		return;
	}
#endif
	ODFillRectTrans(&rect, surface, 0, 0x9f);
}

namespace OwnerDraw {
int __fastcall DrawWideText(Surface * surface, wchar_t const * text, LTRBStruct * rect, BitFont * font, unsigned color, int a, int flags, int b, int c, int d);
}

inline RGBClass Int_To_RGB(unsigned short color)
{
	return RGBClass(color >> DSurface::RedRight << DSurface::RedLeft, color >> DSurface::GreenRight << DSurface::GreenLeft, color >> DSurface::BlueRight << DSurface::BlueLeft);
}

// FUNCTION: GAMEMD 0x00554280
inline void __fastcall FUN_00554280(wchar_t const * text, Surface * surface, Rect * rect, unsigned short color, int a)
{
	BitFont * font = BitFont::Instance;
	LTRBStruct bounds;
	bounds.Left = rect->X;
	bounds.Top = rect->Y;
	bounds.Right = rect->X + rect->Width;
	bounds.Bottom = rect->Y + rect->Height;
	RGBClass rgb = Int_To_RGB(color);
	OwnerDraw::DrawWideText(surface, text, &bounds, font, (((rgb.Get_Blue() << 8) | rgb.Get_Green()) << 8) | rgb.Get_Red(), a, 0xc, 0, 0, 0);
}

static inline bool Is_Observer(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Type == GAME_SKIRMISH)
		return Session.Players.Count() && Session.Players[0] && Session.Players[0]->Slot.SpectatorFlag == -1;
#endif
	return (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.Players[0]->Slot.SpectatorFlag == -1;
}

static void Loading_Filename(char * name, int country, char const * suffix)
{
	if (country == 0) {
		sprintf(name, DAT_008297C8, suffix);
	} else if (country == 1) {
		sprintf(name, DAT_008297BC, suffix);
	} else if (country == 2) {
		sprintf(name, DAT_008297B0, suffix);
	} else if (country == 3) {
		sprintf(name, DAT_008297B4, suffix);
	} else if (country == 4) {
		sprintf(name, DAT_008297A8, suffix);
	} else if (country == 5) {
		sprintf(name, DAT_008297C0, suffix);
	} else if (country == 6) {
		sprintf(name, DAT_008297B8, suffix);
	} else if (country == 7) {
		sprintf(name, DAT_008297AC, suffix);
	} else if (country == 8) {
		sprintf(name, DAT_008297C4, suffix);
	} else if (country == 9) {
		sprintf(name, DAT_008297D0, suffix);
	}
}

static wchar_t const * Country_Name(int country)
{
	wchar_t const * name;
	if (Is_Observer()) {
		name = StringTable::LoadString("Name:Observer", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xb2);
	} else if (country == 0) {
		name = StringTable::LoadString("Name:Americans", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xb7);
	} else if (country == 1) {
		name = StringTable::LoadString("Name:Alliance", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xb9);
	} else if (country == 2) {
		name = StringTable::LoadString("Name:French", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xbb);
	} else if (country == 3) {
		name = StringTable::LoadString("Name:Germans", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xbd);
	} else if (country == 4) {
		name = StringTable::LoadString("Name:British", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xbf);
	} else if (country == 5) {
		name = StringTable::LoadString("Name:Africans", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xc1);
	} else if (country == 6) {
		name = StringTable::LoadString("Name:Arabs", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xc3);
	} else if (country == 7) {
		name = StringTable::LoadString("Name:Confederation", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xc5);
	} else if (country == 8) {
		name = StringTable::LoadString("Name:Russians", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xc7);
	} else if (country == 9) {
		name = StringTable::LoadString("Name:YuriCountry", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xc9);
	} else {
		name = NULL;
	}
	return name;
}

static wchar_t const * Country_Unit_Name(int country)
{
	wchar_t const * name;
	if (country == 0) {
		name = StringTable::LoadString("Name:Para", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xf7);
	} else if (country == 1) {
		name = StringTable::LoadString("Name:BEAGLE", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xf9);
	} else if (country == 2) {
		name = StringTable::LoadString("Name:GTGCAN", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xfb);
	} else if (country == 3) {
		name = StringTable::LoadString("Name:TNKD", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xfd);
	} else if (country == 4) {
		name = StringTable::LoadString("Name:SNIPE", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0xff);
	} else if (country == 5) {
		name = StringTable::LoadString("Name:DTRUCK", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x101);
	} else if (country == 6) {
		name = StringTable::LoadString("Name:DESO", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x103);
	} else if (country == 7) {
		name = StringTable::LoadString("Name:TERROR", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x105);
	} else if (country == 8) {
		name = StringTable::LoadString("Name:TTNK", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x107);
	} else if (country == 9) {
		name = StringTable::LoadString("Name:YURI", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x109);
	} else {
		name = NULL;
	}
	return name;
}

static wchar_t const * Country_Brief(int country)
{
	wchar_t const * brief;
	if (country == 0) {
		brief = StringTable::LoadString("LoadBrief:USA", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x12a);
	} else if (country == 1) {
		brief = StringTable::LoadString("LoadBrief:Korea", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x12c);
	} else if (country == 2) {
		brief = StringTable::LoadString("LoadBrief:French", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x12e);
	} else if (country == 3) {
		brief = StringTable::LoadString("LoadBrief:Germans", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x130);
	} else if (country == 4) {
		brief = StringTable::LoadString("LoadBrief:British", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x132);
	} else if (country == 5) {
		brief = StringTable::LoadString("LoadBrief:Lybia", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x134);
	} else if (country == 6) {
		brief = StringTable::LoadString("LoadBrief:Iraq", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x136);
	} else if (country == 7) {
		brief = StringTable::LoadString("LoadBrief:Cuba", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x138);
	} else if (country == 8) {
		brief = StringTable::LoadString("LoadBrief:Russia", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x13a);
	} else if (country == 9) {
		brief = StringTable::LoadString("LoadBrief:YuriCountry", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x13c);
	} else {
		brief = NULL;
	}
	return brief;
}

static Rect Coop_Brief_Rect(void)
{
	Rect rect;
	if (VideoModeWidth == DAT_007F5BE0) {
		rect.X = 0x10;
		rect.Y = 0x7e;
		rect.Width = 0x13e;
		rect.Height = 0x68;
	} else {
		rect.X = 0x14;
		rect.Y = 0x17c;
		rect.Width = 0x18e;
		rect.Height = 0x82;
	}
	FUN_00554100(&rect);
	return rect;
}

static void Upper_Case(wchar_t * text)
{
	for (; *text; text++) {
		if ((*text >= 'a' && *text <= 'z') || (*text >= 0xe0 && *text <= 0xfe)) {
			*text -= 0x20;
		}
	}
}

static Rect Brief_Rect(void)
{
	Rect rect;
	if (VideoModeWidth == DAT_007F5BE0) {
		rect.X = 0x10;
		rect.Y = 0x7e;
		rect.Width = 0x13e;
		rect.Height = 0x68;
	} else {
		rect.X = 0x14;
		rect.Y = 0x9e;
		rect.Width = 0x18e;
		rect.Height = 0x82;
	}
	FUN_00554100(&rect);
	return rect;
}

#include "filesystem.h"

#if defined(YR_X64_DX11)
#include "game/extensions/service_lookup.h"
#include "game/extensions/loadscreen.h"
#include "game/extensions/client_presentation.h"
#include "game/loading_bar.h"
#include "game/loading_background.h"
#include "display/game_display.h"
#include "game/yrpp_b2_page.inc"
#include "game/loading_notes.h"
extern HWND MainWindow;
#include "globals.h"
#include "houstype.h"
namespace GameExtensions::Battle { const wchar_t* ExistingLabel(const char*); }
#include "palette.h"
#include "_rules.h"
#include <memory>

void __fastcall FUN_0072ADE0(char const*, PaletteClass**, ConvertClass**);

namespace {
const char* __cdecl Rules_Key(void*, const char* section, int32_t ordinal, const char* name)
{
	if (!RuleINI || !section) return nullptr;
	if (!name) return ordinal < 0 ? nullptr : RuleINI->Get_Entry(section, ordinal);
	RuleINI->Reset();
	const bool present = RuleINI->Is_Present(section, name);
	RuleINI->Reset();
	return present ? name : nullptr;
}

// Read only the frame the loading page uses. Keep a private, decoded copy so
// progress updates need neither file access nor repeated RLE decoding. The
// regular theater cache is reset during loading and cannot own these layers.
std::unique_ptr<unsigned char[]> Page_Shape_Data(const char* name, SHPStruct* stock, bool progress)
{
	if (!stock) return {};
	CCFileClass file(name);
	if (!file.Is_Available() || !file.Open(FileClass::READ)) return {};
	unsigned short header[4]{};
	SHPFrame frame{};
	const int length = file.Size();
	if (file.Read(header, sizeof(header)) != sizeof(header) || header[0] || !header[3] ||
		(progress && !YR::Display::LoadingBarShape(header[1], header[2], header[3])) ||
		header[1] != stock->Get_Width() || header[2] != stock->Get_Height() ||
		file.Read(&frame, sizeof(frame)) != sizeof(frame) ||
		frame.Width <= 0 || frame.Height <= 0 || frame.Left < 0 || frame.Top < 0 ||
		frame.Left + frame.Width > header[1] || frame.Top + frame.Height > header[2] ||
		frame.Offset < int(sizeof(header) + header[3] * sizeof(frame)) || frame.Offset >= length ||
		file.Seek(frame.Offset, SEEK_SET) != frame.Offset) return {};
	const int count = frame.Width * frame.Height;
	constexpr int start = sizeof(header) + sizeof(frame);
	auto data = std::make_unique<unsigned char[]>(start + count);
	auto pixels = data.get() + start;
	if (frame.Flags & 2) {
		const int limit = (std::min)(length - frame.Offset, 2 * (frame.Width + 1) * frame.Height);
		auto encoded = std::make_unique<unsigned char[]>(limit);
		if (file.Read(encoded.get(), limit) != limit ||
			!YR::Display::Decode_Menu_Shp_Rows(encoded.get(), frame.Width, frame.Height, pixels, true, limit)) return {};
		frame.Flags = 1;
	} else if (count > length - frame.Offset || file.Read(pixels, count) != count) return {};
	header[3] = 1;
	frame.Offset = start;
	memcpy(data.get(), header, sizeof(header));
	memcpy(data.get() + sizeof(header), &frame, sizeof(frame));
	return data;
}

struct PageLayer {
	std::unique_ptr<unsigned char[]> shape;
	std::unique_ptr<Surface> bitmap;
	YR::Display::PageCommands softwareImage;
	std::unique_ptr<PaletteClass> palette;
	std::unique_ptr<ConvertClass> colors;
	Point2D offset{0, 0};

	void Load(YR_LoadLayerV1& layer, SHPStruct* stock, bool progress = false)
	{
		layer.image[sizeof(layer.image) - 1] = layer.palette[sizeof(layer.palette) - 1] = 0;
		if (layer.dx >= -32768 && layer.dx <= 32767 && layer.dy >= -32768 && layer.dy <= 32767)
			offset = Point2D(layer.dx, layer.dy);
		if (*layer.image) {
			const auto* ext = strrchr(layer.image, '.');
			if (ext && !_stricmp(ext, ".pcx")) bitmap.reset(AresUI::LoadPagePicture(layer.image));
			else shape = Page_Shape_Data(layer.image, stock, progress);
			if (!bitmap && !shape) DebugStringNoPrefix(" Loading layer unavailable, keeping stock image\n");
		}
		if (!bitmap && *layer.palette) {
			CCFileClass file(layer.palette);
			if (file.Is_Available() && file.Size() >= 768) {
				PaletteClass* pal = nullptr;
				ConvertClass* convert = nullptr;
				FUN_0072ADE0(layer.palette, &pal, &convert);
				palette.reset(pal);
				colors.reset(convert);
			}
			if (!colors) DebugStringNoPrefix(" Loading palette unavailable, keeping stock colors\n");
		}
	}

	bool Apply(Surface& target, SHPStruct*& image, ConvertClass*& drawer, Point2D& origin)
	{
		origin += offset;
		if (shape) image = reinterpret_cast<SHPStruct*>(shape.get());
		if (colors) drawer = colors.get();
		if (!bitmap) return false;
		// PCX::BlitToSurface uses purple as its transparent color. Reuse page
		// clipping for negative offsets too; DrawTrans assumes an in-bounds rect.
		constexpr unsigned purple = 0xf81f;
		if (auto* page = YR::Display::PageCapture::For(&target)) {
			const Rect dest(origin.X, origin.Y, bitmap->Get_Width(), bitmap->Get_Height());
			return YR::Display::Page_Bitmap(*page, dest, *bitmap, purple);
		}
		if (softwareImage.ops.empty() &&
			!YR::Display::Page_Bitmap(softwareImage, bitmap->Get_Rect(), *bitmap, purple)) return false;
		softwareImage.origin = {origin.X, origin.Y};
		YR::Display::Replay_Page(target, softwareImage);
		return true;
	}
};

// The page owns copies. No scenario INI, CSF or extension pointers survive Draw.
std::unique_ptr<PageLayer> campaignBar;
struct Notes {
    std::vector<std::wstring> texts;
    Rect panel{0,0,0,0};
    unsigned short ink{};
    size_t current{};
    ULONGLONG interval{}, deadline{};
    UINT_PTR timer{};
    bool presenting{};
    void clear() {
        if (timer) KillTimer(nullptr,timer);
        *this=Notes{};
    }
    void advance() {
        current=(current+1)%texts.size();
        deadline=GetTickCount64()+interval;
    }
    void draw(Surface& target) const {
        if (texts.empty() || !BitFont::Instance) return;
        auto box=[&](const Rect& area,int color) {
            if (auto* page=YR::Display::PageCapture::For(&target)) YR::Display::Page_Box(*page,area,color);
            else target.Fill_Rect(target.Get_Rect(),area,color);
        };
        box(panel,ink);
        box(Rect(panel.X+1,panel.Y+1,panel.Width-2,panel.Height-2),0);
        wchar_t text[512]{};
        wcsncpy_s(text,texts[current].c_str(),_TRUNCATE);
        auto* second=wcschr(text,L'\n');
        if (second) *second++=0;
        Rect row(panel.X+4,panel.Y+8,panel.Width-8,15);
        auto line=[&](wchar_t* value) {
            value[wcscspn(value,L"\r\n")]=0;
            FUN_00554280(value,&target,&row,ink,1); // BitText center, independently per line
        };
        line(text);
        if (panel.Height==51 && second && *second) {row.Y+=20;line(second);}
    }
} notes;
bool ActiveNotes() {
    return notes.texts.size()>1 && Progress.Callback && Progress.Callback==LoadProgressMgr::Instance &&
        !Progress.Has_Dialog() && Progress.IsActive && Progress.Buffer;
}
void PresentNotes() {
    if (notes.presenting || YR::Display::PageCapture::current) return;
    notes.presenting=true;
    Progress.Display_Progress();
    notes.presenting=false;
}
void CALLBACK NoteTimer(HWND,UINT,UINT_PTR timer,DWORD) {
    if (timer==notes.timer && ActiveNotes() && GetTickCount64()>=notes.deadline) PresentNotes();
}
}
bool YR::LoadingNotes::Click(bool pressed) {
    if (!ActiveNotes()) return false;
    if (pressed) {notes.advance();PresentNotes();}
    return true;
}
void YR::LoadingNotes::Overlay(Surface& target) {
    if (!ActiveNotes()) return;
    // Some load stages report progress without running the normal input pump.
    // Drain only the main window's left clicks, never gameplay or network events.
    MSG msg{};
    for (int i=0;MainWindow && i<16 && PeekMessage(&msg,MainWindow,WM_LBUTTONDOWN,WM_LBUTTONDBLCLK,PM_REMOVE);++i) {
        if (msg.message==WM_QUIT) {PostQuitMessage(int(msg.wParam));break;}
        if (msg.message==WM_LBUTTONDOWN || msg.message==WM_LBUTTONDBLCLK) notes.advance();
    }
    if (notes.interval && GetTickCount64()>=notes.deadline) notes.advance();
    notes.draw(target);
}

bool LoadProgressMgr::Apply_Bar_Art(Surface& target, SHPStruct*& shape, ConvertClass*& drawer, Rect& rect)
{
	if (!campaignBar) return false;
	Point2D origin = rect.Top_Left();
	const bool drawn = campaignBar->Apply(target, shape, drawer, origin);
	rect.X = origin.X;
	rect.Y = origin.Y;
	return drawn;
}
#endif

// FUNCTION: GAMEMD 0x00552D60
#if defined(YR_X64_DX11)
void LoadProgressMgr::Draw(CCINIClass* map)
#else
void LoadProgressMgr::Draw(void)
#endif
{
	bool low_res = (VideoModeWidth == DAT_007F5BE0);
#if defined(YR_X64_DX11)
	notes.clear();
	campaignBar.reset();
	YR::Display::Set_Loading_Presentation(true);
	// A scenario preview can be followed by a second Draw on the same manager.
	delete ProgressSurface;
#endif
	ProgressSurface = new BSurface(VideoModeWidth, VideoModeHeight, 2);
	if (ProgressSurface == NULL) {
		return;
	}
	int color = DSurface::Build_Hicolor_Pixel(BlackColor);
	Rect rect(0, 0, 0, 0);
	rect.Width = VideoModeWidth;
	rect.Height = VideoModeHeight;
#if defined(YR_X64_DX11)
	using namespace YR::Display;
	const bool gpu = Progress.Callback == this && !Progress.Has_Dialog()
		&& Begin_Game_Page(PageType::Loading, VideoModeWidth, VideoModeHeight);
	PageCapture capture(ProgressSurface, gpu ? &gamePage.background : nullptr);
	auto fill = [&](const Rect& area) {
		if (capture.list) Page_Box(*capture.list, area, color);
		else ProgressSurface->Fill_Rect(rect, area, color);
	};
	auto art = [&](ConvertClass* drawer, SHPStruct* shape, Point2D position) {
		if (!drawer || !shape) return;
		if (capture.list) {
			if (Page_Shape(*capture.list, *drawer, shape, position, rect)) return;
			Fall_Back_Page(*ProgressSurface);
		}
		Draw_Shape(*ProgressSurface, *drawer, (ShapeSet*)shape, 0, position, rect, SHAPE_WIN_REL);
	};
	fill(rect);
	auto note = [&](int country) {
		using namespace GameExtensions::Battle;
		if (!Enabled(YR_B_UI_OPTION) || !BitFont::Instance) return;
		const bool observer = Is_Observer();
		const char* id = !observer && unsigned(country) < unsigned(HouseTypes.Count()) &&
			HouseTypes[country] ? HouseTypes[country]->Name() : nullptr;
		const GameExtensions::ConfigView config(map, "");
		const auto staged = LocalUI::RequestNote(config,id,observer,Session.Type == GAME_NORMAL,
			LoadBarSHPRect.Width,LoadBarSHPRect.Height);
		if (!staged.lines) return;
		const int width = (std::min)(staged.width,LoadBarSHPRect.Width);
		const int height = staged.lines == 2 ? 51 : 31;
		const int inset=GameExtensions::Client::Visual(YR_UI_NOTE_INSET,5,
			LoadBarSHPRect.Height-height,staged.lines,width,LoadBarSHPRect.Height);
		Rect panel(LoadBarSHPRect.X+(LoadBarSHPRect.Width-width)/2,
			LoadBarSHPRect.Y+LoadBarSHPRect.Height-height-inset,width,height);
		if (panel.X < 0 || panel.Y < 0 || panel.X+width > rect.Width || panel.Y+height > rect.Height) return;
		const int rgb=GameExtensions::Client::Visual(YR_UI_NOTE_RGB,0xffffff,0xffffff,staged.lines,width);
		const auto white = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(rgb>>16,(rgb>>8)&255,rgb&255));
		notes.panel=panel;
		notes.ink=white;
		auto add=[](const char* key) {
			const auto* text=ExistingLabel(key);
			if (text && *text && wcsnlen(text,512)<512) notes.texts.emplace_back(text);
		};
		try {
			add(staged.key);
			for (const auto& key:staged.next) add(key.c_str());
		} catch (...) { notes.clear();return; }
		if (notes.texts.empty()) return;
		notes.draw(*ProgressSurface);
		if (notes.texts.size()<2 || Progress.Callback!=this) return;
		int seconds=RuleINI ? RuleINI->Get_Int("General","TipBarInterval",3) : 3;
		if (map) seconds=map->Get_Int("Basic","TipBarInterval",seconds);
		if (seconds<0) seconds=3;
		notes.interval=1000ULL*seconds;
		notes.deadline=GetTickCount64()+notes.interval;
		if (seconds) notes.timer=SetTimer(nullptr,0,100,NoteTimer);
	};
#else
	ProgressSurface->Fill_Rect(rect, rect, color);
#endif

	if (Session.Type == GAME_NORMAL) {
		char const * background;
		if (low_res) {
			background = Scen->LS640BkgdName;
		} else {
			background = Scen->LS800BkgdName;
		}
		if (*background == '\0') {
			return;
		}
		FUN_0072B390(Scen->LS800BkgdPal);
		LoadMessage = NULL;
		if (*Scen->LSLoadMessage != '\0') {
			LoadMessage = StringTable::LoadString(Scen->LSLoadMessage, NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x297);
		}
		LoadBriefing = NULL;
		if (*Scen->LSBrief != '\0') {
			LoadBriefing = StringTable::LoadString(Scen->LSBrief, NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x29b);
		}
		int side = Progress.Get_Side();
		char const * titlebar = FUN_0072B2F0(VideoModeWidth, VideoModeHeight, side);
		char const * loadbar = FUN_0072B310(VideoModeWidth, VideoModeHeight, side);
		TitleBarSHP = (SHPStruct *)FileSystem::LoadWholeFileEx(titlebar, TitleBarSHP_loaded);
		LoadBarSHP = (SHPStruct *)FileSystem::LoadWholeFileEx(loadbar, LoadBarSHP_loaded);
#if defined(YR_X64_DX11)
		const bool picture = IsPagePCX(background);
		if (picture) {
			if (!DrawPagePCX(*ProgressSurface, background, LoadBarSHPRect.Top_Left(), LoadBarSHPRect))
				DebugStringNoPrefix(" Invalid campaign loading PCX, keeping page backdrop\n");
		} else
#endif
		LoadScreenSHP = (SHPStruct *)FileSystem::LoadWholeFileEx(background, LoadScreenSHP_loaded);
		ConvertClass * titlebar_drawer = FUN_0072B340();
		ConvertClass * screen_drawer = FUN_0072B360();
		ConvertClass * loadbar_drawer = FUN_0072B380();

		Point2D pt(TitleBarRect.X, TitleBarRect.Y);
#if defined(YR_X64_DX11)
		PageLayer titleLayer, frameLayer;
		auto* svc = GameExtensions::Lookup<YR_LoadScreenV1>(YR_LOADSCREEN_SERVICE, 1);
		if (svc && svc->configure) {
			const GameExtensions::ConfigView config(map, "");
			YR_LoadScreenInputV1 input{config, Scen->PlayerSideIndex, Rules_Key};
			YR_LoadArtV1 overrides{};
			if (svc->configure(svc->state, &input, &overrides)) {
				titleLayer.Load(overrides.title, TitleBarSHP);
				frameLayer.Load(overrides.frame, LoadBarSHP);
				auto& bar = overrides.bar;
				if (Progress.Callback == this && (*bar.image || *bar.palette || bar.dx || bar.dy)) {
					campaignBar = std::make_unique<PageLayer>();
					campaignBar->Load(bar, static_cast<SHPStruct*>(Progress.Buffer), true);
				}
			}
		}
		auto layer = [&](PageLayer& custom, ConvertClass* colors, SHPStruct* shape, Point2D pos, const Rect& area) {
			if (custom.Apply(*ProgressSurface, shape, colors, pos)) return;
			if (shape) art(colors, shape, pos);
			else fill(area);
		};
		layer(titleLayer, titlebar_drawer, TitleBarSHP, pt, TitleBarRect);
		pt.Y = LoadBarSHPRect.Y;
		if (!picture) art(screen_drawer, LoadScreenSHP, pt);
		pt.Y = LoadScreenSHPRect.Y;
		layer(frameLayer, loadbar_drawer, LoadBarSHP, pt, LoadScreenSHPRect);
#else
		if (TitleBarSHP != NULL) {
			Draw_Shape(*ProgressSurface, *titlebar_drawer, (ShapeSet *)TitleBarSHP, 0, pt, rect, SHAPE_WIN_REL);
		} else {
			ProgressSurface->Fill_Rect(rect, TitleBarRect, color);
		}
		pt.Y = LoadBarSHPRect.Y;
		Draw_Shape(*ProgressSurface, *screen_drawer, (ShapeSet *)LoadScreenSHP, 0, pt, rect, SHAPE_WIN_REL);
		pt.Y = LoadScreenSHPRect.Y;
		if (LoadBarSHP != NULL) {
			Draw_Shape(*ProgressSurface, *loadbar_drawer, (ShapeSet *)LoadBarSHP, 0, pt, rect, SHAPE_WIN_REL);
		} else {
			ProgressSurface->Fill_Rect(rect, LoadScreenSHPRect, color);
		}
#endif

		pt.X = TitleBarRect.X + 10;
		pt.Y = TitleBarRect.Y + 10;
		ColorScheme * scheme = Progress.Side_Scheme();
		if (LoadMessage != NULL) {
			Fancy_Text_Print_Wide(LoadMessage, ProgressSurface, &rect, &pt, scheme, 0, TextPrintType(TPF_EFNT|TPF_NOSHADOW));
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR_BReplyV1 layout{sizeof(layout),1};
		if (LoadBriefing && GameExtensions::Battle::Enabled(YR_B_BRIEFING)) {
			auto e=GameExtensions::Battle::Event(YR_B_BRIEFING,1);
			e.kind=low_res ? 640 : 800;
			e.position={LoadBarSHPRect.X,LoadBarSHPRect.Y,0};
			e.data.briefing={Scen->UIName,Scen->LSBrief,low_res ? Scen->LS640BriefLocX : Scen->LS800BriefLocX,
				low_res ? Scen->LS640BriefLocY : Scen->LS800BriefLocY};
			layout=GameExtensions::Battle::Decide(e);
		}
		if (LoadBriefing && layout.value) {
#else
		if (LoadBriefing != NULL) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// The string table owns the UTF-16 text throughout this paint.
			// Combine map, panel and optional provider offsets before narrowing.
			const auto px=static_cast<long long>(low_res ? Scen->LS640BriefLocX : Scen->LS800BriefLocX)
				+ LoadBarSHPRect.X + layout.dx;
			const auto py=static_cast<long long>(low_res ? Scen->LS640BriefLocY : Scen->LS800BriefLocY)
				+ LoadBarSHPRect.Y + layout.dy;
			if (px<0 || py<0 || px>=ProgressSurface->Get_Width() || py>=ProgressSurface->Get_Height()) return;
			pt.X=static_cast<int>(px);
			pt.Y=static_cast<int>(py);
			const int wrap=(std::min)(400,ProgressSurface->Get_Width()-pt.X);
			const wchar_t* buffer=LoadBriefing;
#else
			if (low_res) {
				pt.X = Scen->LS640BriefLocX + LoadBarSHPRect.X;
				pt.Y = Scen->LS640BriefLocY + LoadBarSHPRect.Y;
			} else {
				pt.X = Scen->LS800BriefLocX + LoadBarSHPRect.X;
				pt.Y = Scen->LS800BriefLocY + LoadBarSHPRect.Y;
			}
			const int wrap=400;
			wchar_t buffer[2048];
			wcscpy(buffer, LoadBriefing);
#endif
			RGBClass rgb = scheme->HSV;
			int text_color = DSurface::Build_Hicolor_Pixel(rgb);
			int width = 0;
			int height = 0;
			BitFont::Instance->GetTextDimension(buffer, &width, &height, wrap);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			width=(std::min)(width,wrap);
			height=(std::min)(height,ProgressSurface->Get_Height()-pt.Y);
			if (width<=0 || height<=0) return;
#endif
			Rect text_rect;
			text_rect = Rect(pt.X, pt.Y, width, height);
			FUN_005541C0(buffer, ProgressSurface, pt, wrap, 0, false);
			FUN_00554280(buffer, ProgressSurface, &text_rect, text_color, 0);
		}
#if defined(YR_X64_DX11)
		note(-1);
#endif
		return;
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int country = Session.Players[0]->Get_Country();
		const auto& ui = AresUI::ForCountry(country);
		AresUI::Name name{};
#else
		int country = Session.Players[0]->Get_Country();
		char name[32];
#endif
		ConvertClass * drawer;
		bool found = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* spawn = YR::Spawn::Current();
		const bool coop = (spawn && spawn->coopLoading) ||
			(Session.MPGameMode && Session.MPGameMode->vt_entry_08());
		if (coop) {
#else
		if (Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
#endif
			CoopCampEntry * entry = NULL;
			DAT_0089F518.FUN_0049E400(Session.ScenarioFileName, &entry);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (entry && entry->Text48.length() && entry->Text44.length() && entry->Text44.length() < sizeof(name)) {
#else
			if (entry->Text48.length() != 0 && entry->Text44.length() != 0) {
#endif
				FUN_0072B820(entry->Text48.get());
				drawer = FUN_0072B520();
				strcpy(name, entry->Text44.get());
				found = true;
			}
		}
		if (found == false) {
			char const * suffix;
			if (VideoModeWidth == DAT_007F5BE0) {
				suffix = DAT_008297D4;
			} else {
				suffix = DAT_008297D8;
			}
			if (Is_Observer()) {
				sprintf(name, DAT_008297CC, suffix);
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (auto screen = AresUI::Asset(ui.screen, nullptr)) strcpy_s(name, screen);
				else Loading_Filename(name, country >= 0 && country <= 9 ? country : 0, suffix);
#else
				Loading_Filename(name, country, suffix);
#endif
			}
			drawer = FUN_0072B500();
		}
#if defined(YR_X64_DX11)
		// Asset() deliberately accepts SHP only. Keep its stock filename as
		// fallback for a missing or malformed custom PCX.
		const char* bitmap = found ? name : (!Is_Observer() ? ui.screen :
			(low_res ? "ls640obs.pcx" : "ls800obs.pcx"));
		const bool picture = DrawPagePCX(*ProgressSurface, bitmap,
			FUN_0072A9C0(&LoadBarSHPRect), LoadBarSHPRect);
		if (!picture && !IsPagePCX(name))
#endif
		LoadScreenSHP = (SHPStruct *)FileSystem::LoadWholeFileEx(name, LoadScreenSHP_loaded);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		CCINIClass ini;
		CCFileClass file(Session.ScenarioFileName);
		ini.Load(file, true, false);
#endif
		MapPreviewClass * preview = new MapPreviewClass;
		if (Scen->IsRandom) {
			preview->Read_PCX_Preview("RandMap.img");
		} else {
			preview->Read_INI_Preview(Session.ScenarioFileName);
		}
		Point2D origin = FUN_0072A9C0(&LoadBarSHPRect);
		if (drawer != NULL && LoadScreenSHP != NULL) {
#if defined(YR_X64_DX11)
			if (!picture) art(drawer, LoadScreenSHP, origin);
#else
			Draw_Shape(*ProgressSurface, *drawer, (ShapeSet *)LoadScreenSHP, 0, origin, rect, SHAPE_WIN_REL);
#endif
		}
		ColorScheme * scheme = Progress.Loading_Scheme();
		RGBClass rgb = scheme->HSV;
		int text_color = DSurface::Build_Hicolor_Pixel(rgb);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		preview->DrawMap(*ProgressSurface, LoadBarSHPRect);
#else
		preview->DrawMap(*ProgressSurface);
#endif
		delete preview;

		wchar_t const * country_name = Country_Name(country);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Is_Observer() && ui.title[0]) country_name = StringTable::LoadString(ui.title, nullptr, __FILE__, __LINE__);
		if (!country_name) country_name = L"";
#endif
		Rect name_rect;
		if (VideoModeWidth == DAT_007F5BE0) {
			name_rect.Set(0x181, 0x1b4, 200, 20);
		} else {
			name_rect.Set(0x21c, 0x136, 200, 20);
		}
		FUN_00554100(&name_rect);
		Rect box(name_rect);
		origin = FUN_0072A9C0(&box);
		FUN_005541C0(country_name, ProgressSurface, origin, box.Width, 2, false);
		FUN_00554280(country_name, ProgressSurface, &box, text_color, 2);

		if (!Is_Observer()) {
			wchar_t unit_name[128];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto special = ui.special[0] ? StringTable::LoadString(ui.special, nullptr, __FILE__, __LINE__) : Country_Unit_Name(country);
			wcsncpy_s(unit_name, special ? special : L"", _TRUNCATE);
#else
			wcscpy(unit_name, Country_Unit_Name(country));
#endif
			Upper_Case(unit_name);
			Rect unit_rect;
			if (VideoModeWidth == DAT_007F5BE0) {
				unit_rect.Set(0x10, 0x48, 200, 20);
			} else {
				unit_rect.Set(0x14, 0x5a, 200, 20);
			}
			FUN_00554100(&unit_rect);
			box = unit_rect;
			int black = DSurface::Build_Hicolor_Pixel(BlackColor);
			FUN_00554280(unit_name, ProgressSurface, &box, black, 0);

			wchar_t const * brief = Country_Brief(country);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ui.brief[0]) brief = StringTable::LoadString(ui.brief, nullptr, __FILE__, __LINE__);
			if (!brief) brief = L"";
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (coop) {
#else
			if (Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
#endif
				box = Coop_Brief_Rect();
			} else {
				box = Brief_Rect();
			}
			origin = FUN_0072A9C0(&box);
			FUN_005541C0(brief, ProgressSurface, origin, box.Width, 0, true);
			FUN_00554280(brief, ProgressSurface, &box, text_color, 0);
		}

		wchar_t const * loading = StringTable::LoadString("GUI:LoadingEx", NULL, "D:\\ra2mdpost\\LdPrgMgr.cpp", 0x365);
		box = FUN_00554150();
		origin = FUN_0072A9C0(&box);
		FUN_005541C0(loading, ProgressSurface, origin, box.Width, 0, false);
		FUN_00554280(loading, ProgressSurface, &box, text_color, 0);
#if defined(YR_X64_DX11)
		note(country);
#endif
	}
}


// FUNCTION: GAMEMD 0x00554350
void LoadProgressMgr::FUN_00554350(Surface * target)
{
	if (ProgressSurface != NULL) {
		target->Blit_From(*ProgressSurface, false, true);
	}
}

// FUNCTION: GAMEMD 0x00554370
void LoadProgressMgr::FUN_00554370(void)
{
#if defined(YR_X64_DX11)
	notes.clear();
	campaignBar.reset();
	YR::Display::Set_Loading_Presentation(false);
	if (YR::Display::Loading_Page()) YR::Display::Close_Game_Page();
#endif
	if (TitleBarSHP_loaded && TitleBarSHP != NULL) {
		operator delete(TitleBarSHP);
	}
	TitleBarSHP = NULL;
	if (LoadScreenSHP_loaded && LoadScreenSHP != NULL) {
		operator delete(LoadScreenSHP);
	}
	LoadScreenSHP = NULL;
	if (LoadBarSHP_loaded && LoadBarSHP != NULL) {
		operator delete(LoadBarSHP);
	}
	LoadBarSHP = NULL;
	FUN_0072B460();
	FUN_0072B870();
	if (LoadMix != NULL) {
		delete LoadMix;
		LoadMix = NULL;
	}
	if (LoadMDMix != NULL) {
		delete LoadMDMix;
		LoadMDMix = NULL;
	}
	if (ProgressSurface != NULL) {
		delete ProgressSurface;
	}
	ProgressSurface = NULL;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void LoadProgressMgr::On_Progress_Changed(void)
{
#if defined(YR_X64_DX11)
	if (YR::Display::Loading_Page()) return;
#endif
	FUN_00554350(HiddenSurface);
}
#endif

// FUNCTION: GAMEMD 0x00554400
bool LoadProgressMgr::INoticeSink_Unknown(DWORD message, DWORD extra)
{
	if (message == 0x11ae) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		On_Progress_Changed();
#else
		FUN_00554350(HiddenSurface);
#endif
		return true;
	}
	return false;
}
