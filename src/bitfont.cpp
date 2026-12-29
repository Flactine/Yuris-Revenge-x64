// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include <windows.h>
#include "bitfont.h"
#include "ccfile.h"
#include "surface.h"
#include "rgb.h"
#include <stdlib.h>
#include <string.h>
#if defined(YR_X64_DX11)
#include <algorithm>
#include "game/gpu_sprite_batch.h"
#include "game/vector_font.h"
#include "game/text_icon.h"
#include "display/menu_paint.h"
#include "display/game_page.h"

namespace {
// Bind only the current borrowed pixel lock. Other surfaces and nested fonts
// keep the normal materializing lock, without changing the BitFont layout.
struct GlyphLock {
	BitFont * font;
	Surface * surface;
};
thread_local GlyphLock glyphLock{};
}
#endif

static inline void Reset_Defaults(BitFont * font)
{
	font->InternalPTR = 0;
	font->Color = 0x7FFF;
	font->DefaultColor2 = 0x3555;
	font->Unknown_28 = 0x40;
	font->Bool_40 = true;
	font->field_41 = true;
	font->field_18 = 1;
	font->field_1C = 1;
	font->field_20 = 0;
	font->pGraphBuffer = 0;
	font->Pointer_8 = 0;
	SetRect((RECT *)&font->Bounds, 0, 0, 0, 0);
	font->State_2C = 1;
}


BitFont * BitFont::Instance;

// SYNTHETIC: GAMEMD 0x00433860 SYMBOL
// _$E8

// FUNCTION: GAMEMD 0x00433880
BitFont::BitFont(char const * filename)
{
	Reset_Defaults(this);
	InternalPTR = LoadInternalData(filename);
	if (InternalPTR) {
		field_18 = InternalPTR->Stride;
		field_1C = InternalPTR->Lines;
		Make_Missing_Char();
	} else {
		Reset_Defaults(this);
	}
}

// FUNCTION: GAMEMD 0x00433940
BitFont::~BitFont(void)
{
	if (Pointer_8) free(Pointer_8);
	if (InternalPTR) InternalPTR->Destroy();
}

struct FontShortHeaderType {
	int Magic;
	int FontWidth;
	int Stride;
	int FontHeight;
	int Lines;
	int Count;
	int SymbolDataSize;
};

struct FontRangeType {
	unsigned short Symbol;
	unsigned short Reserved;
	int First;
	int Last;
};

struct FontFileHeaderType {
	int Magic;
	int FontWidth;
	int Stride;
	int FontHeight;
	int Lines;
	int RangeCount;
	int SymbolDataSize;
	int RangeOffset;
	int BitmapOffset;
};

// FUNCTION: GAMEMD 0x00433990
BitFont::InternalData * BitFont::LoadInternalData(char const * filename)
{
	InternalData * data = 0;
	FontShortHeaderType header;
	CCFileClass * file = new CCFileClass(filename);
	if (file != 0) {
		if (file->Is_Available() && file->Open(FileClass::READ)) {
			data = new InternalData;
			if (data != 0) {
				memset(data, 0, sizeof(InternalData));
				data->SymbolTable =
					(unsigned short *)operator new(0x10000 * sizeof(unsigned short));
				if (data->SymbolTable != 0) {
					memset(data->SymbolTable, 0, 0x10000 * sizeof(unsigned short));
					if (file->Read(&header, sizeof(header)) == sizeof(header)) {
						if (header.Magic == 0x546E6F66) {
							data->FontHeight = header.FontHeight;
							data->Lines = header.Lines;
							data->Stride = header.Stride;
							data->FontWidth = header.FontWidth;
							data->SymbolDataSize = header.SymbolDataSize;
							data->Count = header.Count;
							if (file->Read(data->SymbolTable,
										   0x10000 * sizeof(unsigned short))
								!= 0x10000 * sizeof(unsigned short)) {
								goto failed;
							}
						} else if (header.Magic == 0x744E6F46) {
							file->Seek(0, SEEK_SET);
							FontFileHeaderType fileheader;
							if (file->Read(&fileheader, sizeof(fileheader))
								!= sizeof(fileheader)) {
								goto failed;
							}
							data->FontHeight = fileheader.FontHeight;
							data->Lines = fileheader.Lines;
							data->Stride = fileheader.Stride;
							data->FontWidth = fileheader.FontWidth;
							data->SymbolDataSize = fileheader.SymbolDataSize;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							const int length = file->Size();
							if (fileheader.RangeCount <= 0 || fileheader.RangeCount > 65536 ||
								fileheader.RangeOffset < int(sizeof(fileheader)) ||
								fileheader.BitmapOffset < int(sizeof(fileheader)) ||
								fileheader.BitmapOffset > length ||
								fileheader.RangeOffset + 1LL * fileheader.RangeCount * int(sizeof(FontRangeType)) > length)
								goto failed;
#endif
							FontRangeType * ranges = (FontRangeType *)malloc(
								fileheader.RangeCount * sizeof(FontRangeType));
							if (ranges == 0) {
								goto failed;
							}
							file->Seek(fileheader.RangeOffset, SEEK_SET);
							if (file->Read(ranges,
										   fileheader.RangeCount * sizeof(FontRangeType))
								!= fileheader.RangeCount * sizeof(FontRangeType)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								free(ranges);
#endif
								goto failed;
							}
							data->Count = 0;
							for (unsigned index = 0;
								 index < (unsigned)fileheader.RangeCount;
								 index++) {
								unsigned short symbol = ranges[index].Symbol;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								const auto& range = ranges[index];
								if (range.First < 0 || range.Last < range.First || range.Last > 65535 ||
									range.Symbol + range.Last - range.First >= 65535 ||
									data->Count + range.Last - range.First >= 65535) {
									free(ranges);
									goto failed;
								}
#endif
								for (int character = ranges[index].First;
									 character <= ranges[index].Last;
									 character++, symbol++) {
									data->SymbolTable[character] = symbol + 1;
									data->Count++;
								}
							}
							free(ranges);
							file->Seek(fileheader.BitmapOffset, SEEK_SET);
						} else {
							goto failed;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Validate before allocating or expanding the missing-character glyph.
						if (data->Count <= 0 || data->Count > 65535 || data->Stride <= 0 ||
							data->FontHeight <= 0 || data->Lines <= 0 ||
							1LL * data->Stride * data->FontHeight >= data->SymbolDataSize ||
							1LL * data->Count * data->SymbolDataSize > file->Size() - file->Seek(0, SEEK_CUR))
							goto failed;
#endif
						int size = data->Count * data->SymbolDataSize;
						data->ValidSymbolCount = 0;
						for (int character = 0; character < 0x10000; character++) {
							if (data->SymbolTable[character]) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (data->SymbolTable[character] > data->Count) goto failed;
#endif
								data->ValidSymbolCount++;
							}
						}
						data->Bitmaps = (char *)operator new(size);
						if (data->Bitmaps != 0
							&& file->Read(data->Bitmaps, size) == size) {
							goto loaded;
						}
					}
				}
failed:
				if (data->SymbolTable) {
					delete data->SymbolTable;
				}
				if (data->Bitmaps) {
					delete data->Bitmaps;
				}
				delete data;
				data = 0;
			}
		}
loaded:
		delete file;
	}
	return data;
}

// FUNCTION: GAMEMD 0x00433C00
void BitFont::InternalData::Destroy(void)
{
	if (SymbolTable) delete SymbolTable;
	if (Bitmaps) delete Bitmaps;
	delete this;
}

// FUNCTION: GAMEMD 0x00433C30
bool BitFont::Load(char const * filename)
{
	InternalPTR = LoadInternalData(filename);
	if (InternalPTR) {
		field_18 = InternalPTR->Stride;
		field_1C = InternalPTR->Lines;
		Make_Missing_Char();
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00433C70
unsigned short BitFont::SetColor(unsigned short color)
{
	unsigned short old = Color;
	Color = color;
	return old;
}

// FUNCTION: GAMEMD 0x00433C80
unsigned short BitFont::SetShadowColor(unsigned short color)
{
	DefaultColor2 = color;
	return Color;
}

// FUNCTION: GAMEMD 0x00433C90
bool BitFont::SetClipMode(bool clipped)
{
	bool old = field_41;
	field_41 = clipped;
	return old;
}

// FUNCTION: GAMEMD 0x00433CA0
void BitFont::SetBounds(LTRBStruct * bounds)
{
	if (bounds) {
		Bounds.Left = bounds->Left;
		Bounds.Top = bounds->Top;
		Bounds.Right = bounds->Right;
		Bounds.Bottom = bounds->Bottom;
	} else {
		Bounds.Bottom = 0;
		Bounds.Right = 0;
		Bounds.Top = 0;
		Bounds.Left = 0;
	}
}

// FUNCTION: GAMEMD 0x00433CE0
bool BitFont::SetFlag40(bool flag)
{
	bool old = Bool_40;
	Bool_40 = flag;
	return old;
}

// FUNCTION: GAMEMD 0x00433CF0
bool BitFont::GetTextDimension(wchar_t const * text, int * width, int * height, int maxwidth)
{
	int break_width = 0;
	if (!InternalPTR || !text) {
		if (height) *height = 0;
		if (width) *width = 0;
		return false;
	}
#if defined(YR_X64_DX11)
	if (YR::Text::Measure(*this,text,width,height,maxwidth)) return true;
#endif
	int max_line_width = 0;
	int line_width = 0;
	int line_height = field_1C;
	int total_height = line_height;
	int count = 0;
	wchar_t const * break_text = 0;
	unsigned short previous = 0;
	unsigned short ch = *text++;
	while (ch) {
		switch (ch) {
		case 10:
		case 13:
#if defined(YR_X64_DX11)
			break_text = nullptr;
#endif
			if (previous != 13) {
				line_width = 0;
				count = 0;
				total_height += line_height;
			}
			break;
		case 9:
			line_width += Unknown_28;
			line_width -= line_width % Unknown_28;
			break;
		case 32:
			break_text = text;
			break_width = max_line_width;
		default: {
#if defined(YR_X64_DX11)
			int char_width = Char_Pixel_Width(ch);
			if (!char_width && Pointer_8) char_width = *static_cast<unsigned char*>(Pointer_8);
			if (char_width) {
#else
			unsigned char * bitmap = GetCharacterBitmap(ch);
			if (!bitmap) bitmap = (unsigned char *)Pointer_8;
			if (bitmap) {
				int char_width = *bitmap;
#endif
				++count;
				line_width += char_width + State_2C;
				if (maxwidth && line_width > maxwidth) {
					if (break_text) {
						if (count > 1) {
							text = break_text;
							max_line_width = break_width;
						}
					} else {
						if (count > 1) {
							line_width -= char_width + State_2C;
							--text;
						}
						if (line_width > max_line_width) max_line_width = line_width;
					}
					line_width = 0;
					count = 0;
					break_text = 0;
					total_height += line_height;
				} else if (line_width > max_line_width) max_line_width = line_width;
			}
			break;
		}
		}
		previous = ch;
		ch = *text++;
	}
	if (width) *width = max_line_width;
	if (height) *height = total_height;
	return true;
}

// FUNCTION: GAMEMD 0x00433ED0
int BitFont::String_Pixel_Width(wchar_t const * text, int maxwidth)
{
	GetTextDimension(text, &maxwidth, 0, maxwidth);
	return maxwidth;
}

// FUNCTION: GAMEMD 0x00433EF0
int BitFont::Bold_String_Pixel_Width(wchar_t const * text, int maxwidth)
{
	if (Bool_40) {
		State_2C = 2;
		GetTextDimension(text, &maxwidth, 0, maxwidth);
		State_2C = 1;
	} else {
		GetTextDimension(text, &maxwidth, 0, maxwidth);
	}
	return maxwidth;
}

// FUNCTION: GAMEMD 0x00433F50
int BitFont::Chars_In_Width(wchar_t const * text, int maxwidth, int maxchars, int wrap)
{
	int width = 0;
	int count = 0;
	if (!InternalPTR || !text) return 0;
#if defined(YR_X64_DX11)
	if (int n = YR::Text::Fit(*this,text,maxwidth,maxchars,wrap != 0); n >= 0) return n;
#endif
	{
		unsigned short ch = *text;
		while (ch) {
			switch (ch) {
				case 9:
					width += Unknown_28;
					width -= width % Unknown_28;
					break;
				case 10:
				case 13:
					break;
				default: {
#if defined(YR_X64_DX11)
					int advance = Char_Pixel_Width(ch);
					if (!advance && Pointer_8) advance = *static_cast<unsigned char*>(Pointer_8);
					if (advance) width += advance + State_2C;
#else
					unsigned char * bitmap = GetCharacterBitmap(ch);
					if (!bitmap) bitmap = (unsigned char *)Pointer_8;
					if (bitmap) width += *bitmap + State_2C;
#endif
					break;
				}
			}
			++count;
			if (width > maxwidth) {
				--count;
				if (wrap && ch > 32) {
					--text;
					int split = count;
					while (split && *text > 32) {
						--split;
						--text;
					}
					if (split) count = split;
				}
				break;
			}
			if (maxchars && count == maxchars) break;
			if (wrap && (ch == 13 || ch == 10)) break;
			ch = *++text;
		}
	}
	return count;
}

// FUNCTION: GAMEMD 0x004340A0
bool BitFont::Bold_Text_Dimensions(wchar_t const * text, int * width, int * height, int maxwidth)
{
	if (Bool_40) {
		State_2C = 2;
		bool r = GetTextDimension(text, width, height, maxwidth);
		State_2C = 1;
		return r;
	}
	return GetTextDimension(text, width, height, maxwidth);
}

// FUNCTION: GAMEMD 0x00434100
int BitFont::Set_Tab_Width(int x)
{
	int old = Unknown_28;
	Unknown_28 = x;
	return old;
}

// FUNCTION: GAMEMD 0x00434110
void BitFont::Set_Tab_Origin(int x)
{
	field_20 = x;
}

#define BLIT_CLIPPED(mask) \
	if (cx >= clipL && cx <= clipR && (bits & (mask))) *d = color; \
	d++; cx++; w--;

#define BLIT_PLAIN(mask) \
	if (bits & (mask)) *d = color; \
	d++; w--;

#if defined(YR_X64_DX11)
// Decoration spans share the glyph lock and its inclusive viewport. Keep
// fills ordered with letters in menu, loading page and gameplay captures.
void YR::Text::PaintIcon(BitFont& face, const Icon& icon, int x, int y)
{
	if (!icon.image) return;
	LTRBStruct rect{x, y, x + icon.width - 1, y + icon.height - 1};
	LTRBStruct clipped;
	if (!face.Clip_Rect(&clipped, &rect, &face.Bounds)) return;
	const Rect area(clipped.Left, clipped.Top, clipped.Right - clipped.Left + 1, clipped.Bottom - clipped.Top + 1);
	if (area.Width <= 0 || area.Height <= 0) return;
	auto& image = *icon.image;
	const Rect src(area.X - x, area.Y - y, area.Width, area.Height);
	auto* menu = Display::MenuCapture::current;
	if (menu && menu->font != &face) menu = nullptr;
	auto* target = glyphLock.font == &face ? glyphLock.surface : nullptr;
	auto* page = target ? Display::PageCapture::For(target) : nullptr;
	if (!menu && !page && target && Display::Try_Queue_Surface_Copy(
		*target, target->Get_Rect(), area, image, image.Get_Rect(), src, true)) return;

	auto* pixels = static_cast<const unsigned short*>(image.Lock(src.Top_Left()));
	if (!pixels) return;
	const int pitch = image.Stride();
	if (menu) {
		menu->paint.Image({area.X, area.Y, area.X + area.Width, area.Y + area.Height},
			{area.Width, area.Height}, pixels, pitch, false, 0);
	} else if (page) {
		page->Bitmap(area.X, area.Y, area.Width, area.Height, pixels, pitch, area.Width, area.Height, 0);
	} else if (face.pGraphBuffer) {
		if (target) {
			Display::SpriteAccessScope access(target, area);
		}
		for (int row = 0; row < area.Height; ++row) {
			auto* dst = reinterpret_cast<unsigned short*>(face.pGraphBuffer) + (area.Y + row) * face.PitchDiv2 + area.X;
			for (int col = 0; col < area.Width; ++col) {
				if (pixels[col]) dst[col] = pixels[col];
			}
			if (row + 1 < area.Height) pixels += pitch / 2;
		}
	}
	image.Unlock();
}

void YR::Text::FillTextRect(BitFont& face, int x, int y, int width, int height, unsigned short color)
{
	if (width <= 0 || height <= 0) return;
	LTRBStruct rect{x, y, x + width - 1, y + height - 1};
	LTRBStruct clipped;
	if (!face.Clip_Rect(&clipped, &rect, &face.Bounds)) return;
	if (auto* capture = Display::MenuCapture::current; capture && capture->font == &face) {
		capture->paint.Fill({clipped.Left, clipped.Top, clipped.Right + 1, clipped.Bottom + 1}, color);
		return;
	}
	if (!face.pGraphBuffer) return;
	const Rect area(clipped.Left, clipped.Top, clipped.Right - clipped.Left + 1, clipped.Bottom - clipped.Top + 1);
	if (area.Width <= 0 || area.Height <= 0) return;
	if (glyphLock.font == &face) {
		auto* target = glyphLock.surface;
		if (auto* page = Display::PageCapture::For(target)) {
			page->Box(area.X, area.Y, area.Width, area.Height, color);
			return;
		}
		if (Display::Try_Queue_Fill(*target, area, color)) return;
		Display::SpriteAccessScope access(target, area);
	}
	for (int row = clipped.Top; row <= clipped.Bottom; ++row) {
		auto* dst = reinterpret_cast<unsigned short*>(face.pGraphBuffer) + row * face.PitchDiv2;
		std::fill_n(dst + clipped.Left, area.Width, color);
	}
}
#endif

// FUNCTION: GAMEMD 0x00434120
int BitFont::Blit(unsigned short ch, int x, int y, int unknown)
{
	if (ch == 9) {
		x += Unknown_28;
		return x - (x - field_20) % Unknown_28;
	}
	unsigned short color = Color;
	if (unknown != -1) color = unknown;
	unsigned char * glyph = GetCharacterBitmap(ch);
#if defined(YR_X64_DX11)
	const auto* vectorGlyph = this == Instance && InternalPTR
		? YR::Text::Lookup(ch, glyph ? *glyph : 0, InternalPTR->FontHeight) : nullptr;
	if (!vectorGlyph && !glyph) {
#else
	if (!glyph) {
#endif
		glyph = (unsigned char *)Missing_Char(&color);
		if (!glyph) return x;
	}
#if !defined(YR_X64_DX11)
	if (!pGraphBuffer) return x;
#endif
	int height = InternalPTR->FontHeight;
#if defined(YR_X64_DX11)
	const bool gray = vectorGlyph != nullptr;
	if (gray) height = vectorGlyph->height;
	const int width = gray ? vectorGlyph->width : *glyph;
	const int pitch = gray ? width : field_18;
	const unsigned char* data = gray ? vectorGlyph->alpha : glyph + 1;
	if (!data) return State_2C + width + x; // whitespace
	if (auto* capture = YR::Display::MenuCapture::current; capture && capture->font == this) {
		LTRBStruct rect{x, y, x + width - 1, y + height - 1};
		LTRBStruct clipped = rect;
		if ((!field_41 && !gray) || Clip_Rect(&clipped, &rect, &Bounds)) {
			capture->paint.Glyph({clipped.Left, clipped.Top, clipped.Right + 1, clipped.Bottom + 1},
				data + pitch * (clipped.Top - y), pitch, clipped.Left - x, color, gray);
		}
		return State_2C + width + x;
	}
	if (!pGraphBuffer) return x;
	if (glyphLock.font == this) {
		Surface * target = glyphLock.surface;
		LTRBStruct rect{x, y, x + width - 1, y + height - 1};
		LTRBStruct clipped = rect;
		if ((field_41 || gray) && !Clip_Rect(&clipped, &rect, &Bounds)) return State_2C + width + x;
		const Rect area(clipped.Left, clipped.Top, clipped.Right - clipped.Left + 1,
			clipped.Bottom - clipped.Top + 1);
		if (area.Width <= 0 || area.Height <= 0) return State_2C + width + x;
		if (auto* page = YR::Display::PageCapture::For(target)) {
			page->Letter(area.X, area.Y, area.Width, area.Height, data + pitch * (area.Y - y),
				pitch, area.X - x, color, gray);
			return State_2C + width + x;
		}
		if (YR::Display::Try_Queue_Glyph(*target, area.X, area.Y, area.Width, area.Height,
			data + pitch * (area.Y - y), pitch, area.X - x, color, gray)) return State_2C + width + x;
		// The lock skipped materialization. Replay overlapping draws before
		// falling through to the original masked writes via pGraphBuffer.
		YR::Display::SpriteAccessScope access(target, area);
	}
	if (gray) {
		LTRBStruct rect{x, y, x + width - 1, y + height - 1};
		LTRBStruct clipped = rect;
		if (Clip_Rect(&clipped, &rect, &Bounds)) {
			auto* base = reinterpret_cast<unsigned short*>(pGraphBuffer);
			const bool tooltip = base == YR::Text::TooltipGlyphScope::target;
			const int count = clipped.Right - clipped.Left + 1;
			for (int row = clipped.Top; row <= clipped.Bottom; ++row) {
				auto* dst = base + row * PitchDiv2 + clipped.Left;
				const auto* src = data + (row - y) * pitch + (clipped.Left - x);
				if (tooltip) YR::Text::TooltipGlyphScope::Write(dst, dst + PitchDiv2 / 2, src, count, color);
				else YR::Text::BlendGlyphRow(dst, src, count, color);
			}
		}
		return State_2C + width + x;
	}
#else
	unsigned char * data = glyph + 1;
	int width = *glyph;
#endif
	if (field_41) {
		LTRBStruct rect;
		LTRBStruct clipped;
		SetRect((RECT *)&rect, x, y, x + width - 1, y + height - 1);
		if (!Clip_Rect(&clipped, &rect, &Bounds)) return State_2C + width + x;
		if (rect.Left < clipped.Left || rect.Right > clipped.Right || rect.Top < clipped.Top || rect.Bottom > clipped.Bottom) {
			int skip = clipped.Top - rect.Top;
			int rows = clipped.Bottom - clipped.Top + 1;
			y += skip;
			data += field_18 * skip;
			short * line = pGraphBuffer + (PitchDiv2 * y + x);
			int clipL = clipped.Left;
			int clipR = clipped.Right;
			while (rows--) {
				int w = width;
				int cx = x;
				short * d = line;
				const unsigned char * p = data;
				do {
					unsigned char bits = *p++;
					if (bits == 0) {
						d += 8;
						w -= 8;
						cx += 8;
						continue;
					}
					BLIT_CLIPPED(0x80) if (w <= 0) break;
					BLIT_CLIPPED(0x40) if (w <= 0) break;
					BLIT_CLIPPED(0x20) if (w <= 0) break;
					BLIT_CLIPPED(0x10) if (w <= 0) break;
					BLIT_CLIPPED(8) if (w <= 0) break;
					BLIT_CLIPPED(4) if (w <= 0) break;
					BLIT_CLIPPED(2) if (w <= 0) break;
					BLIT_CLIPPED(1)
				} while (w > 0);
				data += field_18;
				line += PitchDiv2;
				y++;
			}
			return State_2C + width + x;
		}
	}
	short * line = pGraphBuffer + (PitchDiv2 * y + x);
	while (height--) {
		int w = width;
		const unsigned char * p = data;
		short * d = line;
		do {
			unsigned char bits = *p++;
			if (bits == 0) {
				d += 8;
				w -= 8;
				continue;
			}
			BLIT_PLAIN(0x80) if (w <= 0) break;
			BLIT_PLAIN(0x40) if (w <= 0) break;
			BLIT_PLAIN(0x20) if (w <= 0) break;
			BLIT_PLAIN(0x10) if (w <= 0) break;
			BLIT_PLAIN(8) if (w <= 0) break;
			BLIT_PLAIN(4) if (w <= 0) break;
			BLIT_PLAIN(2) if (w <= 0) break;
			BLIT_PLAIN(1)
		} while (w > 0);
		data += field_18;
		line += PitchDiv2;
	}
	return State_2C + width + x;
}


#include "dsurface.h"

extern RGBClass WhiteColor;

// FUNCTION: GAMEMD 0x00434500
int BitFont::Draw_String(wchar_t const * text, int x, int y, int w, int h)
{
#if defined(YR_X64_DX11)
	int end = YR::Text::Paint(*this,text,x,y,w,0,0,h,8,true);
	if (end != INT_MIN) return end;
#endif
	int count = 0;
	unsigned short ch = *text++;
	unsigned short saved = Color;
	if (ch) {
		int t = h - 1;
		int ratio = (9 - h) * 31;
		while (ch) {
			if (h) {
				if (count >= h) {
					Color = saved;
					int width;
					GetTextDimension(text, &width, 0, 0);
					return x + width;
				}
				if (t < 8) {
					unsigned char r = (saved >> DSurface::RedRight) << DSurface::RedLeft;
					unsigned char b = (saved >> DSurface::BlueRight) << DSurface::BlueLeft;
					unsigned char g = (saved >> DSurface::GreenRight) << DSurface::GreenLeft;
					RGBClass c = RGBClass(r, g, b);
					c.Adjust(ratio, WhiteColor);
					Color = (unsigned short)(((c.Get_Green() >> DSurface::GreenLeft) << DSurface::GreenRight)
						| ((c.Get_Blue() >> DSurface::BlueLeft) << DSurface::BlueRight)
						| ((c.Get_Red() >> DSurface::RedLeft) << DSurface::RedRight));
				}
				count++;
				ratio += 31;
				t--;
			}
			if (ch != 13 && ch != 10) {
				x = Blit(ch, x, y, -1);
			}
			if (w && --w == 0) break;
			ch = *text++;
		}
	}
	Color = saved;
	return x;
}

// FUNCTION: GAMEMD 0x004346C0
unsigned char * BitFont::GetCharacterBitmap(wchar_t ch)
{
	unsigned char * result = 0;
	InternalData * data = InternalPTR;
	if (data) {
		int index = data->SymbolTable[ch];
		if (index) {
			result = (unsigned char *)(data->SymbolDataSize * (index - 1) + data->Bitmaps);
		}
	}
	return result;
}

// FUNCTION: GAMEMD 0x00434700
void BitFont::Make_Missing_Char(void)
{
	Pointer_8 = malloc(InternalPTR->FontHeight * InternalPTR->Stride + 2);
	if (InternalPTR) {
		unsigned char * src = GetCharacterBitmap(0x58);
		if (src) {
			*(unsigned char *)Pointer_8 = *src++;
			unsigned char * dst = (unsigned char *)Pointer_8 + 1;
			for (unsigned y = 0; y < (unsigned)InternalPTR->FontHeight; y++) {
				for (unsigned x = 0; x < (unsigned)InternalPTR->Stride; x++) {
					*dst++ = ~*src++;
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00434790
void * BitFont::Missing_Char(unsigned short * color)
{
	if (color) *color ^= 0x5555;
	return Pointer_8;
}

// FUNCTION: GAMEMD 0x004347B0
void BitFont::Widen_Space(void)
{
	if (InternalPTR) {
		field_1C++;
		unsigned char * p = 0;
		int index = InternalPTR->SymbolTable[0x20];
		if (index) p = (unsigned char *)(InternalPTR->SymbolDataSize * (index - 1) + InternalPTR->Bitmaps);
		(*p)++;
	}
}

// FUNCTION: GAMEMD 0x004347E0
void BitFont::Set_Wide_Space(void)
{
	if (InternalPTR) {
		field_1C++;
		unsigned char * space = 0;
		int index = InternalPTR->SymbolTable[0x20];
		if (index) space = (unsigned char *)(InternalPTR->SymbolDataSize * (index - 1) + InternalPTR->Bitmaps);
		unsigned char * dest = 0;
		index = InternalPTR->SymbolTable[0x3000];
		if (index) dest = (unsigned char *)(InternalPTR->SymbolDataSize * (index - 1) + InternalPTR->Bitmaps);
		if (dest) {
			if (space) *dest = *space << 1;
			else *dest = (unsigned char)InternalPTR->FontWidth;
		}
	}
}

// FUNCTION: GAMEMD 0x00434840
bool BitFont::Clip_Rect(LTRBStruct * out, LTRBStruct * rect, LTRBStruct * bounds)
{
	if (rect->Top > bounds->Bottom || bounds->Top > rect->Bottom || rect->Left > bounds->Right || bounds->Left > rect->Right) {
		out->Left = 0;
		out->Top = 0;
		out->Right = -1;
		out->Bottom = -1;
		return false;
	}
	*out = *rect;
	if (out->Top < bounds->Top) out->Top = bounds->Top;
	if (out->Left < bounds->Left) out->Left = bounds->Left;
	if (out->Bottom > bounds->Bottom) out->Bottom = bounds->Bottom;
	if (out->Right > bounds->Right) out->Right = bounds->Right;
	return true;
}

// FUNCTION: GAMEMD 0x004348F0
void BitFont::Lock(Surface * surface)
{
#if defined(YR_X64_DX11)
	if (glyphLock.font == this) glyphLock = {};
	if (auto* capture = YR::Display::MenuCapture::current; capture && capture->surface == surface) {
		capture->font = this;
	} else if (!glyphLock.font && (YR::Display::PageCapture::For(surface) || YR::Display::Can_Queue_Glyphs(surface))) {
		YR::Display::SpriteLockScope borrow(surface);
		pGraphBuffer = (short *)surface->Lock(Point2D(0, 0));
		if (pGraphBuffer) glyphLock = {this, surface};
	} else
#endif
	pGraphBuffer = (short *)surface->Lock(Point2D(0, 0));
	PitchDiv2 = (unsigned)surface->Stride() >> 1;
	LTRBStruct area;
	area.Left = 0;
	area.Top = 0;
	area.Right = surface->Get_Width() - 1;
	area.Bottom = surface->Get_Height() - 1;
	if (!(Bounds.Right | Bounds.Bottom | Bounds.Top | Bounds.Left)) {
		Bounds.Left = area.Left;
		Bounds.Top = area.Top;
		Bounds.Right = area.Right;
		Bounds.Bottom = area.Bottom;
	} else {
		Clip_Rect(&Bounds, &Bounds, &area);
	}
}

// FUNCTION: GAMEMD 0x00434990
void BitFont::UnLock(Surface * surface)
{
#if defined(YR_X64_DX11)
	if (auto* capture = YR::Display::MenuCapture::current; capture && capture->font == this) {
		capture->font = nullptr;
		PitchDiv2 = 0;
		return;
	}
	if (glyphLock.font == this) glyphLock = {};
#endif
	surface->Unlock();
	pGraphBuffer = 0;
	PitchDiv2 = 0;
}

// FUNCTION: GAMEMD 0x004349B0
int BitFont::Char_Pixel_Width(wchar_t ch)
{
	InternalData * data = InternalPTR;
	if (data) {
#if defined(YR_X64_DX11)
		const auto* bitmap = GetCharacterBitmap(ch);
		const int width = bitmap ? *bitmap : 0;
		if (this == Instance) {
			if (auto* glyph = YR::Text::Lookup(ch, width, data->FontHeight)) return glyph->width;
		}
		return width;
#else
		int index = data->SymbolTable[ch];
		if (index) {
			unsigned char * bitmap = (unsigned char *)(data->SymbolDataSize * (index - 1) + data->Bitmaps);
			if (bitmap) return *bitmap;
		}
#endif
	}
	return 0;
}

// FUNCTION: GAMEMD 0x004349F0
void BitFont::Init(void)
{
	InternalPTR = 0;
	field_20 = 0;
	pGraphBuffer = 0;
	Pointer_8 = 0;
	Color = 0x7FFF;
	DefaultColor2 = 0x3555;
	Unknown_28 = 0x40;
	Bool_40 = true;
	field_41 = true;
	field_18 = 1;
	field_1C = 1;
	SetRect((RECT *)&Bounds, 0, 0, 0, 0);
	State_2C = 1;
}

// SYNTHETIC: GAMEMD 0x00434A40
// ??_GBitFont@@UAEPAXI@Z
