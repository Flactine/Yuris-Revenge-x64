// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "rect.h"
#include "dsurface.h"
#include "bitfont.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/client_assets.h"
#include "game/spawn.h"
#endif
#if defined(YR_X64_DX11)
#include "game/vector_font.h"
#include "game/extensions/companion_ui.h"
#include "game/extensions/service_lookup.h"
#include "ccini.h"
#include "ccfile.h"
#include <algorithm>
#endif
#include "rgb.h"

struct Drawing {
	static int RGB_To_Int(int red, int green, int blue);
};

extern RGBClass WhiteColor;

inline RGBClass Int_To_RGB(int color)
{
	return RGBClass(
		(unsigned char)((unsigned short)color >> DSurface::RedRight) << DSurface::RedLeft,
		(unsigned char)((unsigned short)color >> DSurface::GreenRight) << DSurface::GreenLeft,
		(unsigned char)((unsigned short)color >> DSurface::BlueRight) << DSurface::BlueLeft);
}

inline int RGB_To_Int(RGBClass const & rgb)
{
	return Drawing::RGB_To_Int(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue());
}

inline int Align_Offset(int w, int width, int flags)
{
	int offset = 0;
	if (w > width) {
		if (flags & 1) {
			offset = (w - width) / 2;
		} else if (flags & 2) {
			offset = w - width;
		}
	}
	return offset;
}

inline bool Draw_Line(BitFont * font, wchar_t const * & start, wchar_t const * end, int x, int y, int w, int width, int flags, int & index, int & xpos, int color, int count, int fade)
{
	xpos = x + Align_Offset(w, width, flags);
	while (start < end) {
		index++;
		int c = color;
		if (count) {
			if (index >= count) {
				c = -1;
			} else {
				int remain = count - index - 1;
				if (remain < fade) {
					RGBClass rgb = Int_To_RGB(color);
					rgb.Adjust((255 / fade) * (fade - remain), WhiteColor);
					c = RGB_To_Int(rgb);
				}
			}
		}
		if (c == -1) {
			return false;
		}
		xpos = font->Blit(*start++, xpos, y, c);
	}
	return true;
}

BitText * BitText::Instance;

void Create_Font(void);
void Destroy_Font(void);
void __stdcall Release_Font(BitFont * font);

// SYNTHETIC: GAMEMD 0x00434AB0 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x00434AD0
BitText::BitText(void)
{
	Create_Font();
}

// FUNCTION: GAMEMD 0x00434B10
BitText::~BitText(void)
{
	Destroy_Font();
}

// FUNCTION: GAMEMD 0x00434B40
int BitText::PrintChar(BitFont * font, Surface * surface, unsigned short ch, int x, int y)
{
	int result = x;
	if (font) {
		font->Lock(surface);
		font->Set_Tab_Origin(x);
		result = font->Blit(ch, x, y, -1);
		font->UnLock(surface);
	}
	return result;
}

// FUNCTION: GAMEMD 0x00434B90
int BitText::Print(BitFont * font, Surface * surface, wchar_t const * text, int x, int y, int w, int h)
{
	int result = x;
	if (font) {
		font->Lock(surface);
		font->Set_Tab_Origin(x);
		result = font->Draw_String(text, x, y, w, h);
		font->UnLock(surface);
	}
	return result;
}

// FUNCTION: GAMEMD 0x00434BF0
int BitText::PrintBold(BitFont * font, Surface * surface, wchar_t const * text, int x, int y, int w)
{
	int result = 0;
	if (font) {
		if (font->Bool_40) {
			font->State_2C = 2;
			font->Lock(surface);
			font->Set_Tab_Origin(x);
			font->Draw_String(text, x, y, w, 0);
			font->UnLock(surface);
			int x1 = x + 1;
			font->Lock(surface);
			font->Set_Tab_Origin(x1);
			result = font->Draw_String(text, x1, y, w, 0);
			font->UnLock(surface);
			font->State_2C = 1;
		} else {
			font->Lock(surface);
			font->Set_Tab_Origin(x);
			result = font->Draw_String(text, x, y, w, 0);
			font->UnLock(surface);
		}
	}
	return result;
}

// FUNCTION: GAMEMD 0x00434CD0
bool BitText::DrawText(BitFont * font, Surface * surface, wchar_t const * text, int x, int y, int w, int h, int a8, int a9, int a10)
{
	int width = 0;
	if (!font || !text) {
		return false;
	}

	font->Lock(surface);
	font->Set_Tab_Origin(x);

#if defined(YR_X64_DX11)
	if (YR::Text::Paint(*font,text,x,y,w,h,a8,a9 == 1 ? -1 : a9 > 1 ? a9-1 : 0,a10,false) != INT_MIN) {
		font->UnLock(surface);
		return true;
	}
#endif
	wchar_t const * start = text;
	int height = 0;
	int savedwidth = 0;
	wchar_t const * saved = 0;
	wchar_t prev = 0;
	int count = 0;
	int color = font->Color;
	int index = 0;
	int xpos;
	wchar_t ch;

	while ((ch = *text) != 0) {
		switch (ch) {
			case '\r':
			case '\n':
#if defined(YR_X64_DX11)
				saved = nullptr; // A word break cannot cross a paragraph.
#endif
				if (prev != '\r') {
					if (!Draw_Line(font, start, text, x, y, w, width, a8, index, xpos, color, a9, a10)) {
						font->UnLock(surface);
						return true;
					}
					width = 0;
					count = 0;
					height += font->field_1C;
					if (h && height >= h) {
						font->UnLock(surface);
						return true;
					}
					y += font->field_1C;
				}
				start++;
				break;

			case '\t':
				width += font->Unknown_28;
				width -= width % font->Unknown_28;
				break;

			case ' ':
				savedwidth = width;
				saved = text;

			default:
				{
#if defined(YR_X64_DX11)
					int advance = font->Char_Pixel_Width(ch);
					if (!advance && !(advance = font->Char_Pixel_Width('?'))) break;
					int cw = advance + font->State_2C;
#else
					unsigned char * bmp = font->GetCharacterBitmap(ch);
					if (!bmp && !(bmp = font->GetCharacterBitmap('?'))) {
						break;
					}
					int cw = *bmp + font->State_2C;
#endif
					count++;
					width += cw;
					if (w && width > w) {
						if (saved) {
							if (count > 1) {
								width = savedwidth;
								text = saved;
							}
						} else if (count > 1) {
							width -= cw;
							text--;
						}
						xpos = x + Align_Offset(w, width, a8);
#if defined(YR_X64_DX11)
						// Without a space, text was backed up to the last fitting
						// glyph so that the next iteration retries the overflow.
						const auto *lineEnd = saved ? text : text + 1;
						while (start < lineEnd) {
#else
						while (start < text) {
#endif
							index++;
							int c = color;
							if (a9) {
								if (index >= a9) {
									c = -1;
								} else {
									int remain = a9 - index - 1;
									if (remain < a10) {
										RGBClass rgb = Int_To_RGB(color);
										rgb.Adjust((255 / a10) * (a10 - remain), WhiteColor);
										c = RGB_To_Int(rgb);
									}
								}
							}
							if (c == -1) {
								font->UnLock(surface);
								return true;
							}
							xpos = font->Blit(*start++, xpos, y, c);
						}
						if (text == saved) {
							saved = 0;
							start++;
						}
						width = 0;
						count = 0;
						height += font->field_1C;
						if (h && height >= h) {
							font->UnLock(surface);
							return true;
						}
						y += font->field_1C;
					}
				}
				break;
		}
		prev = ch;
		text++;
	}

	xpos = x + Align_Offset(w, width, a8);
	while (start < text) {
		index++;
		int c = color;
		if (a9) {
			if (index >= a9) {
				c = -1;
			} else {
				int remain = a9 - index - 1;
				if (remain < a10) {
					RGBClass rgb = Int_To_RGB(color);
					rgb.Adjust((255 / a10) * (a10 - remain), WhiteColor);
					c = RGB_To_Int(rgb);
				}
			}
		}
		if (c == -1) {
			font->UnLock(surface);
			return true;
		}
		xpos = font->Blit(*start++, xpos, y, c);
	}
	font->UnLock(surface);
	return true;
}

// FUNCTION: GAMEMD 0x00435340
bool BitText::DrawShadow(BitFont * font, Surface * surface, wchar_t const * text, int x, int y, int w, int h, int a8, int a9, int a10)
{
	if (!font) {
		return false;
	}
	font->Set_Tab_Origin(x);
	unsigned short c = font->DefaultColor2;
	unsigned short old = font->SetColor(c);
#if defined(YR_X64_DX11)
	YR::Text::shadowPass = true;
#endif
	DrawText(font, surface, text, x + 1, y + 1, w, h, a8, a9, a10);
#if defined(YR_X64_DX11)
	YR::Text::shadowPass = false;
#endif
	font->SetColor(old);
	return DrawText(font, surface, text, x, y, w, h, a8, a9, a10);
}

// FUNCTION: GAMEMD 0x004353F0
bool BitText::DrawBold(BitFont * font, Surface * surface, wchar_t const * text, int x, int y, int w, int h, int a8, int a9, int a10)
{
	if (!font) {
		return false;
	}
	font->Set_Tab_Origin(x);
	bool result;
	if (font->Bool_40) {
		font->State_2C = 2;
		DrawText(font, surface, text, x, y, w, h, a8, a9, a10);
		x++;
		result = DrawText(font, surface, text, x, y, w, h, a8, a9, a10);
		font->State_2C = 1;
	} else {
		result = DrawText(font, surface, text, x, y, w, h, a8, a9, a10);
	}
	return result;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
BitFont* YR::Spawn::OpenBitmapFont(bool spawned)
{
	if (spawned) {
		auto* font = new BitFont("CNCNET.FNT");
		// Widen_Space and the missing-character bitmap need these glyphs.
		if (font->GetCharacterBitmap(L' ') && font->GetCharacterBitmap(L'X')) return font;
		delete font;
	}
	return new BitFont("GAME.FNT");
}
#endif

#if defined(YR_X64_DX11)
namespace {
bool Companion_Font(YR::Text::LegacyOptions& options)
{
	const auto* hud = GameExtensions::Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD",1);
	if (!hud || !hud->hidden) return false;
	const GameExtensions::ConfigView config(nullptr,"");
	char value[32]{};
	if (!config.read(config.context,YR_INI_PLAYER,"Kaleidoscope","VecText.Enable",value,sizeof(value)) ||
		(*value!='1' && *value!='y' && *value!='Y' && *value!='t' && *value!='T' && _stricmp(value,"on"))) return false;
	// UIMDINI is normally loaded only after the first side is selected.
	// Read the same UI source once when building the font, never on a blit.
	CCINIClass ui;
	CCFileClass file(YR::Spawn::Assets().ui);
	if (file.Is_Available() && ui.Load(file,false,false)) ui.Load_Includes(YR::Spawn::Assets().ui);
	if (!ui.Get_Bool("VecText","Render",true)) return false;
	options.pixels = std::clamp(ui.Get_Int("VecText","FontPx",0),0,40);
	options.digitTracking = ui.Get_Int("VecText","DigitTrack",0);
	const int cap = std::clamp(ui.Get_Int("VecText","CreditPx",0),0,40);
	options.creditPixels = cap ? (std::max)(4,cap) : 11;
	options.creditOffset = std::clamp(ui.Get_Int("VecText","CreditDY",0),-8,8);
	options.menu = ui.Get_Bool("VecText","MenuTake",false);
	options.tipBox = ui.Get_Bool("VecText","TipBox",false);
	options.brief = ui.Get_Bool("VecText","BriefOwn",false);
	options.briefWidth = std::clamp(ui.Get_Int("VecText","BriefWidth",620),0,4000);
	options.briefLine = std::clamp(ui.Get_Int("VecText","BriefLine",130),0,300);
	options.briefTrack = std::clamp(ui.Get_Int("VecText","BriefTrack",2),0,12);
	options.proportional = ui.Get_Bool("VecText","BriefAdv",true);
	options.mark = ui.Get_Bool("VecText","BriefMark",true);
	char face[128]{};
	ui.Get_String("VecText","FontFace","simhei.ttf",face,sizeof(face));
	wchar_t name[128]{};
	if (*face && !strpbrk(face,"/\\:") && MultiByteToWideChar(CP_ACP,0,face,-1,name,128)) {
		const auto* ext = wcsrchr(name,L'.');
		if (ext && (!_wcsicmp(ext,L".ttf") || !_wcsicmp(ext,L".ttc"))) {
			if (GetFileAttributesW(name)!=INVALID_FILE_ATTRIBUTES) options.file=name;
			else {
				wchar_t windows[MAX_PATH]{};
				const auto n = GetWindowsDirectoryW(windows,MAX_PATH);
				if (n && n<MAX_PATH) options.file=std::wstring(windows)+L"\\Fonts\\"+name;
			}
		}
	}
	return true;
}
}
#endif

// FUNCTION: GAMEMD 0x004354D0
void Create_Font(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BitFont::Instance = YR::Spawn::OpenBitmapFont(YR::Spawn::Enabled());
#else
	BitFont::Instance = new BitFont("GAME.FNT");
#endif
#if defined(YR_X64_DX11)
	YR::Text::LegacyOptions legacy;
	YR::Text::Configure(Companion_Font(legacy) ? &legacy : nullptr);
#endif
}

// FUNCTION: GAMEMD 0x00435500
void Destroy_Font(void)
{
	Release_Font(BitFont::Instance);
}

// FUNCTION: GAMEMD 0x00435530
void __stdcall Release_Font(BitFont * font)
{
	delete font;
	if (font == BitFont::Instance) {
#if defined(YR_X64_DX11)
		YR::Text::Close();
#endif
		BitFont::Instance = 0;
	}
}

// SYNTHETIC: GAMEMD 0x00435560
// ??_GBitText@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x004355B0
// ??0RGBClass@@QAE@EEE@Z

// FUNCTION: GAMEMD 0x004355D0
inline int Drawing::RGB_To_Int(int red, int green, int blue)
{
	return ((red >> DSurface::RedLeft) << DSurface::RedRight)
		| ((green >> DSurface::GreenLeft) << DSurface::GreenRight)
		| ((blue >> DSurface::BlueLeft) << DSurface::BlueRight);
}
