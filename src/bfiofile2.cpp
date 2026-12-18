// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "bink/bridge.h"
#if defined(YR_X64_DX11)
#include "display/game_movie.h"
#include "game/sidebar_scale.h"
#include "display/dx11_movie_layer.h"
#endif
#endif
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game_exit.h"
#endif
#include "rect.h"
#include <windows.h>
#include <string.h>
#include "movies.h"
#include "subtitle.h"
#include "surface.h"
#include "dsurface.h"
#include "_surface.h"
#include "_keyboar.h"
#include "keyboard.h"
#include "globals.h"
#include "gscreen.h"
#include "rawfile.h"
#include "mixfile.h"
#include "goptions.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "ccfile.h"
#if defined(YR_X64_DX11)
#include "ownrdraw.h"
#include "windlg.h"
extern OwnerDraw::Tooltip ODTooltip;
namespace OwnerDraw { extern HWND ComboDropActiveDropHwnd; }

void YR::Display::Radar_Dialog_Cover(RECT& dialog, RECT& tooltip, RECT& dropdown) noexcept
{
	// Paused scenario dialogs can paint directly onto VisibleSurface even
	// when GPU menu controls are disabled. Use the same coordinates as OD.
	if (const HWND top = WS_Top_Window(); top && IsWindowVisible(top)) Get_Display_Rect(top, &dialog);
	if (ODTooltip.isActive && !ODTooltip.isHidden) {
		const auto& r = ODTooltip.bounds;
		tooltip = {r.X, r.Y, r.X + r.Width, r.Y + r.Height};
	}
	if (OwnerDraw::ComboDropActiveDropHwnd) Get_Display_Rect(OwnerDraw::ComboDropActiveDropHwnd, &dropdown);
}
#endif

using LegacyBink::BinkClose;
using LegacyBink::BinkDoFrame;
using LegacyBink::BinkGetError;
using LegacyBink::BinkGoto;
using LegacyBink::BinkNextFrame;
using LegacyBink::BinkPause;
using LegacyBink::BinkSetVolume;
using LegacyBink::BinkWait;

static unsigned int Bink_Surface_Format()
{
	const auto red = DSurface::Build_Hicolor_Pixel(255, 0, 0);
	const auto green = DSurface::Build_Hicolor_Pixel(0, 255, 0);
	const auto blue = DSurface::Build_Hicolor_Pixel(0, 0, 255);
	if (red == 0xf800 && green == 0x07e0 && blue == 0x001f) return LegacyBink::rgb565;
	if (red == 0x7c00 && green == 0x03e0 && blue == 0x001f) return LegacyBink::rgb555;
	return LegacyBink::bgr32;
}

static bool Copy_Native_Bink_Frame(BinkInfo * movie, Surface * surface, int x, int y, unsigned int format)
{
	if (!movie || !surface || surface->Bytes_Per_Pixel() != 2) return false;
	Rect clip = Intersect(Rect(0, 0, surface->Get_Width(), surface->Get_Height()),
		Rect(x, y, movie->Width, movie->Height));
#if defined(YR_X64_DX11)
	if (surface == SidebarSurface && clip.Height > YR::Display::RadarMovieHeight)
		clip.Height = YR::Display::RadarMovieHeight;
#endif
	if (clip.Width <= 0 || clip.Height <= 0) {
#if defined(YR_X64_DX11)
		if (surface == VisibleSurface) YR::Display::Discard_Fullscreen_Frame(movie);
#endif
		return true;
	}
#if defined(YR_X64_DX11)
	if (surface == SidebarSurface && !YR::Display::Floating_Radar() && format == LegacyBink::rgb565
		&& YR::Display::Try_Upload_Radar_Movie(movie, x, y)) return true;
	if (surface == AlternateSurface && format == LegacyBink::rgb565
		&& YR::Display::Try_Upload_Menu_Movie(movie, x, y)) return true;
#endif
	int sourceStride = 0;
	const auto* pixels = LegacyBink::Frame_Pixels(movie, format, sourceStride);
	if (!pixels) return false;
	void * buffer = surface->Lock(Point2D(0, 0));
	if (!buffer) return false;
	const int destStride = surface->Stride();
	const int sourceBytesPerPixel = format == LegacyBink::bgr32 ? 4 : 2;
	const auto* firstSource = pixels + (clip.Y - y) * sourceStride + (clip.X - x) * sourceBytesPerPixel;
	auto* firstDest = static_cast<unsigned char*>(buffer) + clip.Y * destStride + clip.X * 2;
	for (int row = 0; row < clip.Height; ++row) {
		const auto* source = firstSource + row * sourceStride;
		auto* dest = firstDest + row * destStride;
		if (sourceBytesPerPixel == 2) {
			memcpy(dest, source, clip.Width * 2);
		} else {
			for (int column = 0; column < clip.Width; ++column) {
				const auto* color = source + column * 4;
				const auto pixel = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(color[2], color[1], color[0]));
				memcpy(dest + column * 2, &pixel, sizeof(pixel));
			}
		}
	}
	return surface->Unlock();
}

#if defined(YR_X64_DX11)
bool YR::Display::Get_Radar_Bink_Pixels(BinkInfo* movie, VqaPlane& plane)
{
	if (!movie) return false;
	int pitch = 0;
	const auto* pixels = LegacyBink::Frame_Pixels(movie, LegacyBink::rgb565, pitch);
	if (!pixels || pitch < movie->Width * 2) return false;
	plane = {VqaPlane::Format::RGB565, pixels, movie->Width, movie->Height, pitch, nullptr, false};
	return true;
}

bool YR::Display::MovieCaption::Update(Dx11MovieLayer& layer, ID3D11Device& device,
	ID3D11DeviceContext& context, MovieSubtitles* subs, int width, int height, int offsetX, int offsetY)
{
	if (!subs || !subs->mSubTitles || subs->Callback || !subs->SubSurface
		|| subs->CaptionRect.Width <= 0 || subs->CaptionRect.Height <= 0) {
		if (cue) layer.Clear_Caption();
		cue = nullptr;
		return true;
	}
	// Process renders each immutable cue once, even when consecutive cues
	// have identical bounds. Never retain a pointer into the locked surface.
	const void* identity = subs->mActiveSubTitle ? static_cast<void*>(subs->mActiveSubTitle) : subs;
	if (cue == identity) return true;
	auto& image = *subs->SubSurface;
	const auto size = image.Get_Rect();
	const auto glyphs = Intersect(size, subs->CaptionRect);
	if (glyphs.Width <= 0 || glyphs.Height <= 0) {
		layer.Clear_Caption();
		cue = identity;
		return true;
	}
	const LONG x = (width - size.Width) / 2 + glyphs.X - offsetX;
	const LONG y = height - size.Height + glyphs.Y - offsetY;
	if (image.Bytes_Per_Pixel() != 2) return false;
	const auto pixels = image.Lock(Point2D(glyphs.X, glyphs.Y));
	if (!pixels) return false;
	const bool ok = layer.Set_Caption(device, context, {x, y, x + glyphs.Width, y + glyphs.Height},
		{size.Width, size.Height}, pixels, image.Stride());
	if (!image.Unlock() || !ok) return false;
	cue = identity;
	return true;
}

bool YR::Display::Update_Bink_Caption(MovieCaption& caption, Dx11MovieLayer& layer, ID3D11Device& device,
	ID3D11DeviceContext& context, BinkHandle& player)
{
	return caption.Update(layer, device, context, player.Subtitles, player.DestRect.Width, player.DestRect.Height);
}

bool YR::Display::Repaint_Fullscreen_Frame(BinkInfo* movie, BinkHandle* player, int x, int y)
{
	if (!VisibleSurface || VisibleSurface->Is_Locked()
		|| !static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) return false;
	if (Try_Upload_Fullscreen_Movie(movie, x, y)) return true;
	if (!Copy_Native_Bink_Frame(movie, VisibleSurface, x, y, LegacyBink::rgb565)) return false;
	if (player) player->Draw_Subtitle(VisibleSurface);
	return true;
}
#endif
#else
extern "C" {
__declspec(dllimport) BinkInfo * __stdcall BinkOpen(void const *, unsigned int);
__declspec(dllimport) int __stdcall BinkSetSoundSystem(void *, unsigned int);
__declspec(dllimport) void * __stdcall BinkOpenDirectSound(unsigned int);
__declspec(dllimport) int __stdcall BinkSetVolume(BinkInfo *, int);
__declspec(dllimport) int __stdcall BinkDDSurfaceType(void *);
__declspec(dllimport) int __stdcall BinkDoFrame(BinkInfo *);
__declspec(dllimport) void __stdcall BinkNextFrame(BinkInfo *);
__declspec(dllimport) void __stdcall BinkClose(BinkInfo *);
__declspec(dllimport) void __stdcall BinkGoto(BinkInfo *, unsigned int, int);
__declspec(dllimport) int __stdcall BinkPause(BinkInfo *, int);
__declspec(dllimport) int __stdcall BinkWait(BinkInfo *);
__declspec(dllimport) char * __stdcall BinkGetError(void);
__declspec(dllimport) int __stdcall BinkCopyToBuffer(BinkInfo *, void *, int, unsigned int, unsigned int, unsigned int, unsigned int);
}
#endif


void __cdecl FUN_004068E0(char const *, ...);
extern int MessageLoopCount;
int FUN_00407000(void);
struct IDirectSound;
IDirectSound * GetDirectSoundObject(void);
float BinkVolume;

int __fastcall Peek_Windows_Message(MSG * msg, HWND window, unsigned int filter_min, unsigned int filter_max, unsigned int remove);
int __fastcall Get_Windows_Message(MSG * msg, HWND window, unsigned int filter_min, unsigned int filter_max);

// SYNTHETIC: GAMEMD 0x00432670 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x00432690
BinkHandle::BinkHandle(char const * name)
{
	Flag = false;
	Bink = NULL;
	DrawSurface = NULL;
	Subtitles = NULL;
	Finished = false;
	FileHandle = INVALID_HANDLE_VALUE;
	Playing = true;
	Open(name);
}

// FUNCTION: GAMEMD 0x004326C0
BinkHandle::BinkHandle(char const * name, Surface * surface)
{
	Flag = false;
	DrawSurface = surface;
	Bink = NULL;
	Subtitles = NULL;
	FileHandle = INVALID_HANDLE_VALUE;
	Playing = true;
	Finished = false;
	Open(name);
}

// FUNCTION: GAMEMD 0x00432700
BinkHandle::~BinkHandle(void)
{
	if (Subtitles != NULL) {
		delete Subtitles;
		Subtitles = NULL;
	}
	if (Bink != NULL) {
#if defined(YR_X64_DX11)
		YR::Display::Unregister_Movie(Bink);
#endif
		BinkClose(Bink);
		Bink = NULL;
	}
	if (FileHandle != INVALID_HANDLE_VALUE) {
		CloseHandle(FileHandle);
		FileHandle = INVALID_HANDLE_VALUE;
	}
}

// FUNCTION: GAMEMD 0x00432750
bool BinkHandle::Open(char const * name)
{
	Close();
	StartFrame = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto file = std::make_unique<CCFileClass>(name);
	const bool opened = file->CDFileClass::Is_Available()
		? file->CDFileClass::Open(FileClass::READ) != 0 : file->Open_Mix_Entry(name);
	if (!opened) file.reset();
	Bink = LegacyBink::Open(std::move(file), FUN_00407000() != 0);
#else
	if (FUN_00407000()) {
		BinkSetSoundSystem(BinkOpenDirectSound, (unsigned int)GetDirectSoundObject());
	}
	bool exists = (RawFileClass(name).Is_Available(0) == 1);
	if (exists) {
		Bink = BinkOpen(name, 0);
	} else {
		int offset = 0;
		MixFileClass * mix = NULL;
		if (MixFileClass::Offset(name, NULL, &mix, &offset, NULL) == true) {
			FileHandle = CreateFileA(mix->Filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, NULL);
			if (FileHandle != INVALID_HANDLE_VALUE) {
				SetFilePointer(FileHandle, offset, NULL, FILE_BEGIN);
				Bink = BinkOpen(FileHandle, 0x800000);
			}
		}
	}
#endif
	if (Bink == NULL) {
		FUN_004068E0("Bink Error: %s\n", BinkGetError());
		return false;
	}
	memcpy(&BinkVolume, &Options.VoiceVolume, sizeof(BinkVolume));
	BinkSetVolume(Bink, (int)(BinkVolume * 32768.0f));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameDelay = static_cast<int>(60ull * Bink->FrameRateDiv / Bink->FrameRate);
#else
	FrameDelay = 60 / (Bink->FrameRate / Bink->FrameRateDiv);
#endif
	Subtitles = Subtitles_Open(name);
	Rect draw(0, 0, Bink->Width, Bink->Height);
	if (DrawSurface == NULL) {
#if defined(YR_X64_DX11)
		// Center on the logical surface. Client scaling happens at presentation.
		DrawSurface = Subtitles && Subtitles->mSubTitles ? HiddenSurface : VisibleSurface;
		draw.X = (DrawSurface->Get_Width() - draw.Width) / 2;
		draw.Y = (DrawSurface->Get_Height() - draw.Height) / 2;
#else
		if (Subtitles != NULL && Subtitles->mSubTitles != NULL) {
			DrawSurface = HiddenSurface;
			draw.X = (DrawSurface->Get_Width() - draw.Width) / 2;
			draw.Y = (DrawSurface->Get_Height() - draw.Height) / 2;
		} else {
			DrawSurface = VisibleSurface;
			RECT rc;
			GetClientRect(MainWindow, &rc);
			draw.X = (rc.right - rc.left - draw.Width) / 2;
			draw.Y = (rc.bottom - rc.top - draw.Height) / 2;
		}
#endif
	}
#if defined(YR_X64_DX11)
	Set_Position(draw.X, draw.Y);
#else
	DestRect = Intersect(DrawSurface->Get_Rect(), draw);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CopyFlags = Bink_Surface_Format();
#if defined(YR_X64_DX11)
	// Only these menu backgrounds are opaque. Other owner-drawn clips
	// can be sampled by software effects or covered by later sidebar blits.
	if (DrawSurface == AlternateSurface && CopyFlags == LegacyBink::rgb565
		&& (!Subtitles || !Subtitles->mSubTitles)
		&& (!_stricmp(name, "Ra2ts_l.bik") || !_stricmp(name, "Ra2ts_s.bik"))) {
		YR::Display::Register_Menu_Movie(Bink);
	}
#endif
#else
	CopyFlags = BinkDDSurfaceType(((DSurface *)VisibleSurface)->Get_DD_Surface());
#endif
	return true;
}

// FUNCTION: GAMEMD 0x00432A60
void BinkHandle::Close(void)
{
	if (Subtitles != NULL) {
		delete Subtitles;
		Subtitles = NULL;
	}
	if (Bink != NULL) {
#if defined(YR_X64_DX11)
		YR::Display::Unregister_Movie(Bink);
#endif
		BinkClose(Bink);
		Bink = NULL;
	}
	if (FileHandle != INVALID_HANDLE_VALUE) {
		CloseHandle(FileHandle);
		FileHandle = INVALID_HANDLE_VALUE;
	}
}

// FUNCTION: GAMEMD 0x00432AB0
void BinkHandle::Set_Position(int x, int y)
{
#if defined(YR_X64_DX11)
	// The primary has no follow-up blit. Both the shader and the software
	// copy need the original, possibly negative origin to crop the source.
	if (DrawSurface == VisibleSurface) {
		DestRect = Rect(x, y, Bink->Width, Bink->Height);
		return;
	}
#endif
	DestRect = Intersect(DrawSurface->Get_Rect(), Rect(x, y, Bink->Width, Bink->Height));
}

// FUNCTION: GAMEMD 0x00432BD0
void BinkHandle::FUN_00432BD0(int frame)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
	YR::Display::Discard_Fullscreen_Frame(Bink);
	// The normal Process cursor only moves forward. Rewinding a local
	// caption must also rewind its cursor, without replaying radar messages.
	// Reuse Process on the next decoded frame so coincident and overlapping
	// cues keep file order. This work is confined to explicit backward seeks.
	if (Bink && (frame <= 0 || static_cast<unsigned>(frame) < Bink->FrameNum)
		&& Subtitles && Subtitles->mSubTitleIndex && !Subtitles->Callback) {
		if (Subtitles->SubSurface && Subtitles->CaptionRect.Is_Valid()) {
			Subtitles->SubSurface->Fill_Rect(Subtitles->CaptionRect, 0);
		}
		Subtitles->PreviousRect = Subtitles->CaptionRect;
		Subtitles->CaptionRect = Rect(0, 0, 0, 0);
		Subtitles->Reset();
	}
#endif
	BinkGoto(Bink, frame > 0 ? static_cast<unsigned int>(frame) : 1u);
#else
	BinkGoto(Bink, frame, 1);
#endif
	StartFrame = 0;
}

// FUNCTION: GAMEMD 0x00432BF0
int BinkHandle::Frame_Time(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return static_cast<int>(1000ull * Bink->FrameRateDiv / Bink->FrameRate);
#else
	return 1000 / (Bink->FrameRate / Bink->FrameRateDiv);
#endif
}

// FUNCTION: GAMEMD 0x00432C10
void BinkHandle::Set_Subtitle_Callback(void (__fastcall * callback)(void *))
{
	if (Subtitles != NULL) {
		Subtitles->SetCallback(callback);
	}
}

// FUNCTION: GAMEMD 0x00432C30
void BinkHandle::Pause(bool pause)
{
	BinkPause(Bink, pause);
}

// FUNCTION: GAMEMD 0x00432C50
bool BinkHandle::FUN_00432C50(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return LegacyBink::BinkAtEnd(Bink);
#else
	return (Bink->FrameNum >= Bink->Frames || Bink->FrameNum < StartFrame);
#endif
}

// FUNCTION: GAMEMD 0x00432C70
void BinkHandle::FUN_00432C70(void)
{
	if (Bink == NULL) {
		FUN_004068E0("Bink Error: %s\n", BinkGetError());
		return;
	}
	Keyboard->Clear();
	Playing = true;
	Finished = false;
#if defined(YR_X64_DX11)
	// Play_Movie uses Flag to disallow skipping, not to select a target.
	// HiddenSurface is the blocking player's software composition target.
	// Owner-drawn menu and sidebar players never enter this registration.
	const bool fullscreen = VisibleSurface && DrawSurface
		&& (DrawSurface == VisibleSurface || DrawSurface == HiddenSurface)
		&& static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()
		&& CopyFlags == LegacyBink::rgb565;
	if (fullscreen) YR::Display::Register_Fullscreen_Movie(Bink, Subtitles && Subtitles->mSubTitles ? this : nullptr);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BinkPause(Bink, 0);
#endif
	for (;;) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) break;
#endif
		if (FUN_00432C50()) {
			break;
		}
		MessageLoopCount++;
		MSG msg;
		if (Peek_Windows_Message(&msg, 0, 0, 0, 0)) {
			if (!Get_Windows_Message(&msg, 0, 0, 0)) {
				break;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			continue;
		}
		if (!Playing) {
			Sleep(33);
		}
		if (DrawSurface == VisibleSurface) {
#if defined(YR_X64_DX11)
			Draw_Frame(DrawSurface, DestRect.X, DestRect.Y);
#else
			RECT rc;
			GetClientRect(MainWindow, &rc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			DSurface::Client_To_Surface(MainWindow, (POINT *)&rc);
#else
			ClientToScreen(MainWindow, (POINT *)&rc);
#endif
			int px = DestRect.X + rc.left;
			int py = DestRect.Y + rc.top;
			Draw_Frame(DrawSurface, px, py);
#endif
		} else if (Draw_Frame(DrawSurface, DestRect.X, DestRect.Y)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
			if (!YR::Display::Fullscreen_Frame_Active(Bink))
#endif
				Movie_Blit_Frame(*DrawSurface, DestRect, DestRect);
#else
			RECT rc;
			GetClientRect(MainWindow, &rc);
			ClientToScreen(MainWindow, (POINT *)&rc);
			Rect dest = DestRect;
			dest.X += rc.left;
			dest.Y += rc.top;
			VisibleSurface->Blit_From(dest, *DrawSurface, DestRect, false, true);
#endif
		}
		if (Keyboard->Check() != KN_NONE && Flag == false) {
			if (Keyboard->Get() == (KN_ESC | KN_RLSE_BIT)) {
				break;
			}
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!FUN_00432C50()) BinkPause(Bink, 1);
#endif
#if defined(YR_X64_DX11)
	if (fullscreen) YR::Display::Unregister_Movie(Bink);
#endif
	Keyboard->Clear();
}

// FUNCTION: GAMEMD 0x00432E40
bool BinkHandle::Draw_Frame(Surface * surface, int x, int y)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Bink == NULL || !surface || FUN_00432C50()) return false;
#endif
	if (BinkVolume != Options.VoiceVolume) {
		memcpy(&BinkVolume, &Options.VoiceVolume, sizeof(BinkVolume));
		BinkSetVolume(Bink, (int)(BinkVolume * 32768));
	}
	if (!GameInFocus) {
		if (Playing == true) {
			FUN_004068E0("Pause bink movie\n");
			Playing = false;
			BinkPause(Bink, 1);
		}
	} else if (!Playing) {
		FUN_004068E0("Resume bink movie\n");
		Playing = true;
		BinkPause(Bink, 0);
		if (DrawSurface == VisibleSurface) {
			RECT rc;
			GetClientRect(MainWindow, &rc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			DSurface::Client_To_Surface(MainWindow, (POINT *)&rc);
#else
			ClientToScreen(MainWindow, (POINT *)&rc);
#endif
			int px = DestRect.X + rc.left;
			int py = DestRect.Y + rc.top;
			Copy_Frame(DrawSurface, px, py, true);
		} else {
			Copy_Frame(DrawSurface, DestRect.X, DestRect.Y, true);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BinkWait(Bink) != 0) return false;
#else
	bool ready = Finished;
	if (!ready) {
		ready = BinkWait(Bink) == 0;
	}
	if (!ready) {
		return false;
	}
#endif
	do {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!BinkDoFrame(Bink)) {
			FUN_004068E0("Bink Error: %s\n", BinkGetError());
			return false;
		}
#else
		BinkDoFrame(Bink);
#endif
		Finished = false;
		bool subtitle = false;
		if (Subtitles != NULL) {
			subtitle = Subtitles->Process(Bink->FrameNum * FrameDelay);
#if !defined(YR_X64_DX11)
			if (subtitle) {
				Erase_Subtitle(surface);
			}
#endif
		}
#if defined(YR_X64_DX11)
		Copy_Frame(surface, x, y, subtitle);
#else
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Copy_Native_Bink_Frame(Bink, surface, x, y, CopyFlags);
#else
		void * buffer = surface->Lock(Point2D(0, 0));
		if (buffer != NULL) {
			int pitch = surface->Stride();
			int height = surface->Get_Height();
			unsigned int flags = CopyFlags;
			if (subtitle) {
				flags |= 0x80000000;
			}
			BinkCopyToBuffer(Bink, buffer, pitch, height, x, y, flags);
			surface->Unlock();
		}
#endif
		Draw_Subtitle(surface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Movie_Request_Redraw(surface);
#endif
#endif
		StartFrame = Bink->FrameNum;
		BinkNextFrame(Bink);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} while (!FUN_00432C50() && BinkWait(Bink) == 0);
#else
	} while (BinkWait(Bink) == 0);
#endif
	return true;
}

// FUNCTION: GAMEMD 0x00433020
void BinkHandle::Check_Frame_Ready(void)
{
	if (BinkWait(Bink) == 0) {
		Finished = true;
	}
}

// FUNCTION: GAMEMD 0x00433040
bool BinkHandle::Render_Frame(void)
{
	return Draw_Frame(DrawSurface, DestRect.X, DestRect.Y);
}

// FUNCTION: GAMEMD 0x00433060
void BinkHandle::Redraw(void)
{
	if (DrawSurface == VisibleSurface) {
		RECT rc;
		GetClientRect(MainWindow, &rc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		DSurface::Client_To_Surface(MainWindow, (POINT *)&rc);
#else
		ClientToScreen(MainWindow, (POINT *)&rc);
#endif
		int x = DestRect.X + rc.left;
		int y = DestRect.Y + rc.top;
		Redraw_Frame(DrawSurface, x, y);
	} else {
		Redraw_Frame(DrawSurface, DestRect.X, DestRect.Y);
	}
}

// FUNCTION: GAMEMD 0x00433180
void BinkHandle::Redraw_Frame(Surface * surface, int x, int y)
{
#if defined(YR_X64_DX11)
	Copy_Frame(surface, x, y, true);
#else
	Erase_Subtitle(surface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Copy_Native_Bink_Frame(Bink, surface, x, y, CopyFlags);
#else
	void * buffer = surface->Lock(Point2D(0, 0));
	if (buffer != NULL) {
		int pitch = surface->Stride();
		int height = surface->Get_Height();
		BinkCopyToBuffer(Bink, buffer, pitch, height, x, y, CopyFlags | 0x80000000);
		surface->Unlock();
	}
#endif
	Draw_Subtitle(surface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Movie_Request_Redraw(surface);
#endif
#endif
}

// FUNCTION: GAMEMD 0x004331F0
void BinkHandle::Copy_Frame(Surface * surface, int x, int y, bool subtitle)
{
#if defined(YR_X64_DX11)
	if (surface == DrawSurface && CopyFlags == LegacyBink::rgb565
		&& YR::Display::Try_Upload_Fullscreen_Movie(Bink, x, y)) {
		Movie_Request_Redraw(VisibleSurface);
		return;
	}
#endif
	if (subtitle) {
		Erase_Subtitle(surface);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Copy_Native_Bink_Frame(Bink, surface, x, y, CopyFlags);
#else
	void * buffer = surface->Lock(Point2D(0, 0));
	if (buffer != NULL) {
		int pitch = surface->Stride();
		int height = surface->Get_Height();
		unsigned int flags = CopyFlags;
		if (subtitle) {
			flags |= 0x80000000;
		}
		BinkInfo * bink = Bink;
		BinkCopyToBuffer(bink, buffer, pitch, height, x, y, flags);
		surface->Unlock();
	}
#endif
	Draw_Subtitle(surface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Movie_Request_Redraw(surface);
#endif
}

// FUNCTION: GAMEMD 0x00433270
void BinkHandle::Draw_Subtitle(Surface * surface)
{
	MovieSubtitles * subtitles = Subtitles;
	if (subtitles != NULL && subtitles->mSubTitles != NULL) {
		Rect * caption = &subtitles->CaptionRect;
		if (caption->Width > 0 && caption->Height > 0) {
			Surface * image = subtitles->SubSurface;
			Rect size = image->Get_Rect();
			Rect dest = *caption;
			int dx = (DestRect.Width - size.Width) / 2;
			int dy = DestRect.Height - size.Height;
			dest.X += dx;
			dest.Y += dy;
			dest.X += DestRect.X;
			dest.Y += DestRect.Y;
			surface->Blit_From(dest, *image, *caption, true, true);
		}
	}
}

// FUNCTION: GAMEMD 0x00433330
void BinkHandle::Erase_Subtitle(Surface * surface)
{
	if (Subtitles != NULL && Subtitles->mSubTitles != NULL) {
		Rect rect = Subtitles->PreviousRect;
		if (rect.Width > 0 && rect.Height > 0) {
			Rect size = Subtitles->SubSurface->Get_Rect();
			int dx = (DestRect.Width - size.Width) / 2;
			int dy = DestRect.Height - size.Height;
			rect.X += dx;
			rect.Y += dy;
			rect.X += DestRect.X;
			rect.Y += DestRect.Y;
			surface->Fill_Rect(rect, 0);
		}
	}
}

// FUNCTION: GAMEMD 0x004333E0
int BinkHandle::Current_Time(void)
{
	return Bink->FrameNum * FrameDelay;
}

// FUNCTION: GAMEMD 0x004333F0
void BinkHandle::Update_Focus(void)
{
	if (!GameInFocus) {
		if (Playing == true) {
			FUN_004068E0("Pause bink movie\n");
			Playing = false;
			BinkPause(Bink, 1);
		}
	} else if (!Playing) {
		FUN_004068E0("Resume bink movie\n");
		Playing = true;
		BinkPause(Bink, 0);
		Redraw();
	}
}

struct BitCursor {
	unsigned char * Ptr;
	unsigned char Bit;
};

// FUNCTION: GAMEMD 0x00433560
unsigned char __fastcall Bits_Open_Read(BitCursor * cursor, unsigned char * ptr)
{
	cursor->Ptr = ptr;
	cursor->Bit = 0;
	unsigned char first = *ptr;
	first &= 1;
	return first;
}

// FUNCTION: GAMEMD 0x00433570
bool __fastcall Bits_Read(BitCursor * cursor)
{
	cursor->Bit++;
	if (cursor->Bit == 8) {
		cursor->Bit = 0;
		cursor->Ptr++;
	}
	if ((*cursor->Ptr & (1 << cursor->Bit)) > 0) return 1;
	return 0;
}

// FUNCTION: GAMEMD 0x004335A0
void __fastcall Bits_Open_Write(BitCursor * cursor, unsigned char * ptr, unsigned char value)
{
	cursor->Ptr = ptr;
	cursor->Bit = 0;
	*ptr = value;
}

// FUNCTION: GAMEMD 0x004335B0
void __fastcall Bits_Write(BitCursor * cursor, unsigned char bit)
{
	cursor->Bit++;
	if (cursor->Bit == 8) {
		cursor->Bit = 0;
		cursor->Ptr++;
		*cursor->Ptr = 0;
	}
	*cursor->Ptr |= (unsigned char)(bit << cursor->Bit);
}

// FUNCTION: GAMEMD 0x004335E0
int __fastcall Bit_Stuff(unsigned char * source, unsigned char * dest, int count)
{
	BitCursor in;
	BitCursor out;
	int stuffed = 1;
	unsigned int index = 0;
	Bits_Open_Write(&out, dest, Bits_Open_Read(&in, source));
	while (--count != 0) {
		index++;
		if (index % 7 == 0) {
			Bits_Write(&out, 1);
			stuffed++;
		}
		Bits_Write(&out, Bits_Read(&in));
	}
	return stuffed;
}

// FUNCTION: GAMEMD 0x004336C0
unsigned int __fastcall Bit_Unstuff(unsigned char * source, unsigned char * dest, unsigned int count)
{
	BitCursor in;
	BitCursor out;
	unsigned int bytes = (count + 7) >> 3;
	Bits_Open_Write(&out, dest, Bits_Open_Read(&in, source));
	unsigned int index = 0;
	while (--count != 0) {
		index++;
		if (index % 7 == 0) {
			Bits_Read(&in);
		}
		Bits_Write(&out, Bits_Read(&in));
	}
	return bytes;
}

// FUNCTION: GAMEMD 0x00433770
unsigned int __fastcall Bit_Unstuff_String(unsigned char * source, wchar_t * dest, unsigned int count)
{
	BitCursor in;
	BitCursor out;
	Bits_Open_Write(&out, (unsigned char *)dest, Bits_Open_Read(&in, source));
	unsigned int index = 0;
	int bits = 0;
	unsigned int words = 0;
	while (words < count) {
		++index;
		if (index % 7 == 0) Bits_Read(&in);
		Bits_Write(&out, Bits_Read(&in));
		if (++bits % 16 == 0) {
			++words;
			if (*(wchar_t *)(out.Ptr - 2) == 0) return words;
		}
	}
	dest[count - 1] = 0;
	return words;
}
