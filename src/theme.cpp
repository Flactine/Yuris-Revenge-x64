// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && (defined(YR_X64_DX11) || defined(YR_MUSIC_CHECK))
#define YR_THEME_WORKER
#include "audio/music_catalog.h"
#endif
#include "always.h"
#include "geometry.h"
#include "theme.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_commands.h"
#endif
#include "ccfile.h"
#include "ccini.h"
#include "ccrand.h"
#include "dbgprint.h"
#include "dsaudio.h"
#include "globals.h"
#include "goptions.h"
#include "houstype.h"
#include "incdec.h"
#include "session.h"
#include "house.h"
#include "scenario.h"
#include "vector.h"
#include "audsrc.h"
#include "audplay.h"
#include <string.h>
#include <stdlib.h>

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_HAVE_AUDIO_OGG)
#include "audio/ogg_stream.h"
#endif

// SYNTHETIC: GAMEMD 0x00720230 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00720260 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00720280 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x007202A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x007202C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x007202E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00720300 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00720340 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00720370 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x007203A0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x007203D0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x007203E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00720400 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00720420 SYMBOL
// _$E54


extern int FUN_00407000(void);
extern AudioDevice * AudioGetDevice(void);
#include "cd.h"
extern void __cdecl FUN_004068E0(char const * format, ...);
extern char DAT_00889F64[];
char DAT_00B0F1F8[_MAX_FNAME + _MAX_EXT];
extern bool DAT_00A8ED64;
extern AudioAttribs * AudioScoreAttribs;
extern AudioAttribs * AudioFadeAttribs;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Only the engine playlist is scanned at mount time. Do not cache eligibility
// by owner or scenario, and leave explicit song requests independent of this.
// -1 means no completed scan. Retire failed tracks without making each
// subsequent music tick search an entirely unreadable playlist.
static int AvailableThemeFiles = -1;
#endif

// FUNCTION: GAMEMD 0x00720440
ThemeControl::ThemeControl(void) :
	Scenario(0),
	Duration(0),
	Normal(true),
	Repeat(false),
	Available(false),
	Owner(-1)
{
	Name[0] = '\0';
	Sound[0] = '\0';
	UIName[0] = L'\0';
}

// FUNCTION: GAMEMD 0x00720480
bool ThemeControl::Fill_In(CCINIClass & ini)
{
	ini.Reset();
	if (ini.Is_Present(Name)) {
		ini.Get_String(Name, "Sound", DAT_00889F64, Sound, sizeof(Sound));
		char * ptr = Sound;
		while (*ptr == '$' || *ptr == '#') {
			ptr++;
		}
		strcpy(Sound, ptr);
		Scenario = ini.Get_Int(Name, "Scenario", Scenario);
		Normal = ini.Get_Bool(Name, "Normal", Normal);
		Repeat = ini.Get_Bool(Name, "Repeat", Repeat);
		Owner = ini.Get_Side(Name, "Side", (SideType)Owner);
		if (Normal) {
			ini.ReadStringtableEntry(Name, "Name", UIName, 64);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00720590
void ThemeClass::Init_Themes(CCINIClass & ini)
{
#if defined(YR_THEME_WORKER)
	if (this == &Theme) {
		YR::Music::Cancel(Stream);
		YR::Music::Clear();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (this == &Theme) AvailableThemeFiles = -1;
#endif
	ThemeControl *ctrl;
	int count = ini.Entry_Count("Themes");
	for (int i = 0; i < count; i++) {
		char name[32];
		if (ini.Get_String("Themes", ini.Get_Entry("Themes", i), DAT_00889F64, name, sizeof(name))) {

			ThemeType theme = From_Name(name);
			if (theme == THEME_NONE) {
				ctrl = new ThemeControl;
				strcpy(ctrl->Name, name);
				Themes.Add(ctrl);
			} else {
				ctrl = Themes[theme];
			}

			ctrl->Fill_In(ini);
		}
	}

	if (AudioGetDevice()) {
		Stream = AudioStreamerCreate(AudioGetDevice(), 20000);
		if (Stream) {
			AudioStreamerSetName(Stream, "Music Stream");
			AudioStreamerSetAttribs(Stream, AudioScoreAttribs);
			AudioStreamerSetFadeAttribs(Stream, AudioFadeAttribs);
		}
	}
}

// FUNCTION: GAMEMD 0x00720770
void ThemeClass::Free_Themes(void)
{
#if defined(YR_THEME_WORKER)
	if (this == &Theme) {
		YR::Music::Shutdown();
		YR::Music::Clear();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (this == &Theme) AvailableThemeFiles = -1;
	// Waiting for the fade pumps callbacks. Retire the old playlist first.
	Current = -1;
	Score = THEME_NONE;
	Pending = THEME_NONE;
	IsFading = false;
#endif
	while (Themes.Count() > 0) {
		delete Themes[0];
		Themes.Delete_Index(0);
	}
	if (Stream) {
		AudioStreamerFadeOut(Stream);
		AudioStreamerWaitForFade(Stream);
		AudioStreamerStop(Stream);
		AudioStreamerDestroy(Stream);
		Stream = NULL;
	}
}

// FUNCTION: GAMEMD 0x007207F0
void ThemeClass::Scan(void)
{
	char name[512];
#if defined(YR_THEME_WORKER)
	if (this == &Theme) {
		YR::Music::Cancel(Stream);
		YR::Music::Clear();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int found = 0;
	if (this == &Theme) AvailableThemeFiles = -1;
#endif

	if (ScoresPresent && FUN_00407000() && !DAT_00A8ED64) {
#if defined(YR_THEME_WORKER)
		if (this == &Theme) YR::Music::BeginScan(Themes.Count());
#endif
		for (ThemeType theme = THEME_FIRST; theme < Themes.Count(); theme++) {
#if defined(YR_THEME_WORKER)
			Themes[theme]->Duration = 0;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_HAVE_AUDIO_OGG)
			Themes[theme]->Ogg = false;
			_makepath(name, NULL, NULL, Themes[theme]->Sound, ".ogg");
			{
				CCFileClass ogg(name);
				if (ogg.Is_Available(0) && AudioOggAvailable() && ogg.Open(FileClass::READ)) {
#if defined(YR_THEME_WORKER)
					if (this == &Theme && YR::Music::Capture(theme, ogg, true, Themes[theme]->Duration)) {
						Themes[theme]->Available = Themes[theme]->Ogg = true;
						++found;
						continue;
					}
#endif
					int rate = 0;
					int channels = 0;
					long long frames = 0;
					AudioOggStream * stream = AudioOggOpen(&ogg, &rate, &channels, &frames);
					if (stream) {
						AudioOggClose(stream);
						Themes[theme]->Available = true;
						Themes[theme]->Ogg = true;
						Themes[theme]->Duration = static_cast<float>(frames) / rate;
#if defined(YR_THEME_WORKER)
						if (this == &Theme) YR::Music::Remember(theme, Themes[theme]->Duration);
#endif
						++found;
					}
				}
			}
			if (!Themes[theme]->Ogg)
#endif
			{
				_makepath(name, NULL, NULL, Themes[theme]->Sound, ".WAV");
				CCFileClass file(name);
				Themes[theme]->Available = file.Is_Available(0);
				if (Themes[theme]->Available) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					++found;
#endif
					AudioFormat format;
					int length;
					AudioFormatInit(&format);
#if defined(YR_THEME_WORKER)
					if (!file.Open(FileClass::READ)) {
						Themes[theme]->Available = false;
						--found;
						continue;
					}
					if (this == &Theme && YR::Music::Capture(theme, file, false, Themes[theme]->Duration)) continue;
#else
					file.Open(1);
#endif
					if (AudioFormatReadWaveFile(&file, &format, &length)) {
						Themes[theme]->Duration = (int)(AudioFormatTime(&format, length) / 1000);
#if defined(YR_THEME_WORKER)
						if (this == &Theme) YR::Music::Remember(theme, Themes[theme]->Duration);
					} else {
						Themes[theme]->Available = false;
						--found;
#endif
					}
				}
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (this == &Theme) AvailableThemeFiles = found;
#if defined(YR_THEME_WORKER)
		if (this == &Theme) YR::Music::EndScan();
#endif
#endif
	}
}

// FUNCTION: GAMEMD 0x00720940
char const * ThemeClass::Base_Name(ThemeType theme) const
{
	if ((unsigned)theme < (unsigned)Themes.Count()) {
		return(Themes[theme]->Name);
	}
	return("No theme");
}

// FUNCTION: GAMEMD 0x00720960
ThemeClass::ThemeClass(void) :
	Current(-1),
	Score(THEME_NONE),
	Pending(THEME_NONE),
	Volume(255),
	IsRepeat(false),
	IsFading(false),
	IsShuffle(false),
	Stream(NULL)
{
}

// FUNCTION: GAMEMD 0x007209B0
wchar_t const * ThemeClass::Full_Name(ThemeType theme) const
{
	if ((unsigned)theme < (unsigned)Themes.Count()) {
		return(Themes[theme]->UIName);
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x007209D0
void ThemeClass::AI(void)
{
	if (FUN_00407000() && !DAT_00A8ED64) {
		if (ScoresPresent && Volume > 0 && !Still_Playing()) {
			if (Pending != THEME_NONE && Pending != THEME_QUIET && !ScenarioInit) {
				if (Pending == THEME_PICK_ANOTHER) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Keep the request pending across a rescan. A missing playlist
					// must not probe the intro WAV on every audio service tick.
					const auto next = Next_Song(Score);
					if (next == THEME_NONE) return;
					Pending = next;
#else
					Pending = Next_Song(Score);
#endif
					FUN_004068E0("Theme::AI(Next song = %d)\n", Pending);
				}
#if defined(YR_THEME_WORKER)
				// Pending already carries the selected song across ticks (and saves).
				// Keep immediate Play_Song calls synchronous for menus and extensions.
				if (this == &Theme && Stream && CD::Is_Override_Swap() &&
						unsigned(Pending) < unsigned(Themes.Count()) && Themes[Pending]->Available) {
					const auto state = YR::Music::Advance(Stream, Pending);
					if (state == YR::Music::State::Preparing) return;
					if (state != YR::Music::State::Legacy) {
						GameExtensions::Battle::ForgetMusic();
						IsFading = false;
						if (state == YR::Music::State::Started) {
							Score = Pending;
							Current = Pending;
						} else {
							// Skip a broken song instead of retrying it every audio tick.
							Themes[Pending]->Available = false;
							if (AvailableThemeFiles > 0) --AvailableThemeFiles;
							Score = THEME_NONE;
							Current = -1;
						}
						Pending = THEME_PICK_ANOTHER;
						return;
					}
				}
#endif
				Play_Song(Pending);
				Pending = THEME_PICK_ANOTHER;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00720A80
ThemeType ThemeClass::Next_Song(ThemeType theme) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Themes.Count() || (this == &Theme && AvailableThemeFiles == 0)) return THEME_NONE;
	if (theme >= Themes.Count()) theme = THEME_NONE;
#endif
	int i;

	if (theme > THEME_NONE && (!Themes[theme]->Repeat && !IsRepeat) || theme < THEME_FIRST) {
		if (IsShuffle == true) {
			ThemeType newtheme;
			i = 0;
			do {
				newtheme = (ThemeType)NonCriticalRandomNumber(THEME_FIRST, Themes.Count() - 1);
				i++;
			} while (i < 1000 && (newtheme == theme || !Is_Allowed(newtheme)));
			if (i == 1000) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Is_Allowed(newtheme)) return newtheme;
				if (!Is_Allowed(THEME_FIRST)) return THEME_NONE;
#endif
				newtheme = THEME_FIRST;
			}
			return(newtheme);

		} else {
			i = Themes.Count();
			i++;
			do {
				theme = ThemeType(theme + 1);
				if (theme >= Themes.Count()) {
					theme = THEME_FIRST;
				}
				i--;
				if (i == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					return THEME_NONE;
#else
					return(THEME_FIRST);
#endif
				}
			} while (!Is_Allowed(theme));
		}
	}
	return(theme);
}

// FUNCTION: GAMEMD 0x00720B20
void ThemeClass::Queue_Song(ThemeType theme)
{
	if (!ScoresPresent) return;
	if (!FUN_00407000() || DAT_00A8ED64) return;

#if defined(YR_THEME_WORKER)
	if (this == &Theme && Pending != theme) YR::Music::Cancel(Stream);
#endif
	Pending = theme;
	if (theme == THEME_NONE || theme == THEME_PICK_ANOTHER || theme == Score) return;

	FUN_004068E0("Theme::QueueSong(%d)\n", theme);
	if (Still_Playing() == true) {
		if (Stream) AudioStreamerFadeOut(Stream);
		IsFading = true;
	}
}

// FUNCTION: GAMEMD 0x00720BB0
int ThemeClass::Play_Song(ThemeType theme)
{
#if defined(YR_THEME_WORKER)
	if (this == &Theme && YR::Music::Cancel(Stream)) Pending = THEME_NONE;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::ForgetMusic();
#endif
	if (ScoresPresent && FUN_00407000() && !DAT_00A8ED64) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Still_Playing() && Score == theme) {
			// A fade-out can leave the stream playing after Score is cleared.
			if (IsFading && static_cast<unsigned>(theme) < static_cast<unsigned>(Themes.Count())) {
				AudioStreamerFadeIn(Stream);
				IsFading = false;
				Pending = IsRepeat || Themes[theme]->Repeat ? theme : THEME_NONE;
			}
			return(Current);
		}
#else
		if (Still_Playing() && Score == theme) return(Current);
#endif
		Stop(false);
		IsFading = false;
		if (theme != THEME_NONE && theme != THEME_QUIET) {
			if (theme > THEME_NONE && Volume > 0) {
				Score = theme;
				int cd = CD::Is_Override_Swap() ? 0 : CD::Get_Current_Disk(0);
				if (Stream && cd > -1) {
					AudioStreamerPlayWAV(Stream, Theme_File_Name(theme), 1);
					Current = theme;
				} else {
					Current = -1;
					if (Stream && cd <= -1 && Pending == THEME_NONE) {
						Theme.Queue_Song(theme);
					}
				}
				FUN_004068E0("Theme::PlaySong(%d) - %s\n", Score, IsRepeat == true || Themes[theme]->Repeat == true ? "Repeating" : "Playing");
				if (IsRepeat == true || Themes[theme]->Repeat == true) {
					Pending = theme;
				}
			} else {
				Pending = theme;
			}
		}
	}
	return(Current);
}

// FUNCTION: GAMEMD 0x00720E10
char const * ThemeClass::Theme_File_Name(ThemeType theme)
{
	if ((unsigned)theme < (unsigned)Themes.Count()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_HAVE_AUDIO_OGG)
		_makepath(DAT_00B0F1F8, NULL, NULL, Themes[theme]->Sound, Themes[theme]->Ogg ? ".ogg" : ".WAV");
#else
		_makepath(DAT_00B0F1F8, NULL, NULL, Themes[theme]->Sound, ".WAV");
#endif
		return(DAT_00B0F1F8);
	}
	return(DAT_00889F64);
}

// FUNCTION: GAMEMD 0x00720E50
int ThemeClass::Track_Length(ThemeType theme) const
{
	if ((unsigned)theme < (unsigned)Themes.Count()) {
		return (int)Themes[theme]->Duration;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00720E80
void ThemeClass::Fade_Stream(void)
{
	if (Stream) AudioStreamerFadeOut(Stream);
	IsFading = true;
}

// FUNCTION: GAMEMD 0x00720EA0
void ThemeClass::Stop(bool fade)
{
#if defined(YR_THEME_WORKER)
	if (this == &Theme && YR::Music::Cancel(Stream)) {
		Current = -1;
		Score = Pending = THEME_NONE;
		IsFading = false;
		return;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ScoresPresent && FUN_00407000() && !DAT_00A8ED64 &&
			(Current != -1 || (!fade && Stream && IsFading))) {
#else
	if (ScoresPresent && FUN_00407000() && !DAT_00A8ED64 && Current != -1) {
#endif
		if (fade && Still_Playing() == true) {
			FUN_004068E0("Theme::Stop(%d) - Fading\n", Score);
			if (Stream) AudioStreamerFadeOut(Stream);
			IsFading = true;
		} else {
			FUN_004068E0("Theme::Stop(%d)\n", Score);
			if (Stream) AudioStreamerStop(Stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			IsFading = false;
#endif
		}
		Current = -1;
		Score = THEME_NONE;
		Pending = THEME_NONE;
	}
}

// FUNCTION: GAMEMD 0x00720F70
void ThemeClass::Suspend(void)
{
#if defined(YR_THEME_WORKER)
	// Keep Pending for resume. There is no live channel for this request yet.
	if (this == &Theme && YR::Music::Cancel(Stream)) {
		Current = -1;
		Score = THEME_NONE;
		IsFading = false;
		return;
	}
#endif
	if (ScoresPresent && FUN_00407000() && !DAT_00A8ED64 && Current != -1) {
		FUN_004068E0("Theme::Suspend(%d)\n", Score);
		if (Stream) AudioStreamerStop(Stream);
		Current = -1;
		Pending = Score;
		Score = THEME_NONE;
	}
}

// FUNCTION: GAMEMD 0x00720FD0
bool ThemeClass::Still_Playing(void) const
{
	if (Stream) {
		if (IsFading && !AudioStreamerIsFading(Stream)) {
#if defined(YR_THEME_WORKER)
			if (!YR::Music::TryStopFaded(Stream)) return true;
#else
			AudioStreamerStop(Stream);
#endif
		}
		return(AudioStreamerIsPlaying(Stream) != 0);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00721010
long ThemeClass::Save(IStream * stream)
{
	long hr = stream->Write(&Score, 4, 0);
	if (hr >= 0) {
		hr = stream->Write(&Pending, 4, 0);
	}
	return hr;
}

// FUNCTION: GAMEMD 0x00721040
long ThemeClass::Load(IStream * stream)
{
	int score;
	int pending;
	long hr = stream->Read(&score, 4, 0);
	if (hr >= 0) {
		hr = stream->Read(&pending, 4, 0);
		if (hr >= 0 && Options.InGameMusic) {
			Theme.Play_Song((ThemeType)score);
			Theme.Queue_Song((ThemeType)pending);
		}
	}
	return hr;
}

// FUNCTION: GAMEMD 0x00721140
bool ThemeClass::Is_Allowed(ThemeType index) const
{
	if (index == THEME_QUIET || index == THEME_PICK_ANOTHER) return true;
	if ((unsigned)index >= (unsigned)Themes.Count()) return false;
	if (!Themes[index]->Available) return false;
	if (!Themes[index]->Normal) return false;
	if (PlayerPtr != NULL && Themes[index]->Owner != -1 && PlayerPtr->Class->Side != Themes[index]->Owner) return false;
	if (Session.Type == GAME_NORMAL && Scen->Scenario < Themes[index]->Scenario) return false;
	return true;
}

// FUNCTION: GAMEMD 0x007211E0
bool ThemeClass::IsNormal(ThemeType index) const
{
	if (index != THEME_QUIET && index != THEME_PICK_ANOTHER && (unsigned)index < (unsigned)Themes.Count()) {
		if (Themes[index]->Normal) return true;
		return false;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00721210
ThemeType ThemeClass::From_Name(char const * name) const
{
	if (name && strlen(name) > 0) {
		ThemeType theme;
		for (theme = THEME_FIRST; theme < Themes.Count(); theme = ThemeType(theme + 1)) {
			if (stricmp(Themes[theme]->Name, name) == 0) {
				return(theme);
			}
		}
	}
	return(THEME_NONE);
}

// FUNCTION: GAMEMD 0x00721270
char const * ThemeClass::GetID(ThemeType index) const
{
	if (index >= 0 && index < Themes.Count()) {
		return Themes[index]->Name;
	}
	return "none";
}

// FUNCTION: GAMEMD 0x00721290
void ThemeClass::Set_Volume(int volume)
{
	Volume = MIN(volume, 255);
}

// TEMPLATE: GAMEMD 0x007212B0
// ?Clear@?$DynamicVectorClass@PAUThemeControl@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x007212E0
// ?ID@?$DynamicVectorClass@PAUThemeControl@@@@UAEHPBQAUThemeControl@@@Z

// TEMPLATE: GAMEMD 0x00721300
// ?Resize@?$DynamicVectorClass@PAUThemeControl@@@@UAE_NHPBQAUThemeControl@@@Z

// TEMPLATE: GAMEMD 0x007213B0
// ?ID@?$DynamicVectorClass@PAUThemeControl@@@@UAEHABQAUThemeControl@@@Z

// SYNTHETIC: GAMEMD 0x007213E0
// ??_G?$DynamicVectorClass@PAUThemeControl@@@@UAEPAXI@Z
