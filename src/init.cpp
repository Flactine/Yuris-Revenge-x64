// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/debug_log.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b2_advice.inc"
#include "game/extensions/yrpp_b_commands.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game_exit.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/heading.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/loose_asset_index.h"
#include "game/load_probe.h"
#include "game/battle_assets.h"
#include "game/extensions/sw_sidebar.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/ares_ui_colors.h"
#include "game/extensions/factory_overlay.h"
#include "game/extensions/extension_host.h"
#include "game/ares_slot_colors.h"
#include "game/ares_csf.h"
#include "game/common_presentation.h"
#include "game/engine_disposal.h"
#endif
#include "init.h"
#include "firewall.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "dialog_data.h"
#include "msgloop.h"
#include "game/skirmish_seed.h"
#include "network/protocol.h"
#include "game/recording_rules.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/mission_actions.h"
#include "game/extensions/site.h"
#include "event.h"
#include "game/extensions/map_variables.h"
#include "game/spawn.h"
#include "game/spawn_replay_messages.h"
#include "game/spawn_playback.h"
#include "game/client_assets.h"
#include "game/expansion_series.h"
#include "game/type_select.h"
#include "game/client_options.h"
#include "game/sidebar_scale.h"
#include <algorithm>
#include <bit>
#endif
#if defined(YR_X64_DX11)
#include "windlg.h"
#include "display/game_color_settings.h"
#include <memory>
#include "display/game_display.h"
#include "game/ui_tutorial.h"
#endif
#include "_bench.h"
#include "_command.h"
#include "_convert.h"
#include "_font.h"
#include "_keyboar.h"
#include "_logic.h"
#include "_map.h"
#include "_mixfile.h"
#include "_palette.h"
#include "_pk.h"
#include "_rand.h"
#include "_rect.h"
#include "_rules.h"
#include "_script.h"
#include "_surface.h"
#include "_tactica.h"
#include "_theater.h"
#include "_timer.h"
#include "_tooltip.h"
#include "_voxel.h"
#include "abstract.h"
#include "addon.h"
#include "aircraft.h"
#include "airctype.h"
#include "alphashp.h"
#include "anim.h"
#include "bench.h"
#include "blight.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "campaign.h"
#include "ccfile.h"
#include "cctooltip.h"
#include "cd.h"
#include "cdcntrl.h"
#include "cell.h"
#include "command.h"
#include "conquer.h"
#include "data.h"
#include "dbgprint.h"
#include "dialog.h"
#include "dsaudio.h"
#include "dsurface.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_screenshot.h"
#include "game/hotkey_settings.h"
#include <string>
#include <unordered_map>
#endif
#include "egos.h"
#include "empulse.h"
#include "enviro.h"
#include "expand.h"
#include "factory.h"
#include "fog.h"
#include "gamedlg.h"
#include "getcpu.h"
#include "geometry.h"
#include "globals.h"
#include "goptions.h"
#include "houstype.h"
#include "incdec.h"
#include "infatype.h"
#include "ionblast.h"
#include "ipxmgr.h"
#include "keyboard.h"
#include "language\language.h"
#include "laser.h"
#include "linetrail.h"
#include "light.h"
#include "lightcon.h"
#include "loaddlg.h"
#include "logic.h"
#include "mainopt.h"
#include "mixfile.h"
#include "modemgst.h"
#include "modemhst.h"
#include "mono.h"
#include "movie.h"
#include "mplayer.h"
#include "msanim.h"
#include "msgbox.h"
#include "netdlg.h"
#include "netdlg2.h"
#include "newmenu.h"
#include "nulldlg.h"
#include "nullmgr.h"
#include "obscure.h"
#include "overlay.h"
#include "overtype.h"
#include "ovrlight.h"
#include "ownrdraw.h"
#include "partsys.h"
#include "pcx.h"
#include "queue.h"
#include "ramfile.h"
#include "revent.h"
#include "rndstraw.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "script.h"
#include "side.h"
#include "skirmish.h"
#include "smudtype.h"
#include "stimer.h"
#undef LoadString
#include "stringtable.h"
#include "tactical.h"
#include "tag.h"
#include "team.h"
#include "techno.h"
#include "terrain.h"
#include "theme.h"
#include "timer.h"
#include "tracker.h"
#include "trigger.h"
#include "tube.h"
#include "unit.h"
#include "unittype.h"
#include "vein.h"
#include "voc.h"
#include "volinfo.h"
#include "vox.h"
#include "vqoption.h"
#include "wave.h"
#include "waypoint.h"
#include "winstub.h"
#include "wonline.h"
#include "worlddom.h"
#include "wspipx.h"
#include "wsproto.h"
#include "wspudp.h"
#include "wwfont.h"
#include "bench.hh"
#include "scrnsel.hh"
#include <ctime>
#include <dos.h>

// SYNTHETIC: GAMEMD 0x0052B7A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0052B7C0 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x0052B7F0 SYMBOL
// _$E115
// SYNTHETIC: GAMEMD 0x0052B810 SYMBOL
// _$E118
// SYNTHETIC: GAMEMD 0x0052B830 SYMBOL
// _$E121
// SYNTHETIC: GAMEMD 0x0052B850 SYMBOL
// _$E124
// SYNTHETIC: GAMEMD 0x0052B870 SYMBOL
// _$E127
// SYNTHETIC: GAMEMD 0x0052B890 SYMBOL
// _$E130
// SYNTHETIC: GAMEMD 0x0052B8D0 SYMBOL
// _$E133
// SYNTHETIC: GAMEMD 0x0052B900 SYMBOL
// _$E136
// SYNTHETIC: GAMEMD 0x0052B930 SYMBOL
// _$E139
// SYNTHETIC: GAMEMD 0x0052B960 SYMBOL
// _$E142
// SYNTHETIC: GAMEMD 0x0052B970 SYMBOL
// _$E145


// SYNTHETIC: GAMEMD 0x0052B990 SYMBOL
// _$E148

extern int VideoModeWidth;
extern int VideoModeHeight;

// FUNCTION: GAMEMD 0x0052B9B0
void __fastcall FUN_0052B9B0(HWND dialog)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Spawn::Enabled()) return;
#endif
	HWND control = GetDlgItem(dialog, 0x71A);
	if (control) {
		int x = (VideoModeWidth <= 800) ? 0 : (VideoModeWidth - 800) / 2;
		int y = (VideoModeHeight <= 600) ? 0 : (VideoModeHeight - 600) / 2;
		SetWindowPos(control, NULL, x, y, -1, -1, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
		SendMessage(control, 0x4E3, 1, 0);
		if (VideoModeWidth == 640) {
			SendMessage(control, 0x4E4, 0, (LPARAM)"Ra2ts_s");
		} else {
			SendMessage(control, 0x4E4, 0, (LPARAM)"Ra2ts_l");
		}
	}
}

void __cdecl FUN_004068E0(char const * format, ...);
extern unsigned char DAT_00A8E960;
void __fastcall Darken_Surface(Surface * surface, bool flag);
void __fastcall Read_Battle_INI(CCINIClass & ini);
void Play_Movie(char const * name, ThemeType theme, bool clrscrn_after, bool stretch, bool clrscrn_before, bool fullscreen);
int __fastcall Play_Taunt(char code);
#include "audtimer.h"
extern HINSTANCE ProgramInstance;
namespace Game {
	extern int Seed;
	extern unsigned char RecordingFlag;
	extern HINSTANCE hInstance;
	extern int ObserverMode;
}

void FUN_0052CB50(void);
void Init_Random(void);

#include "debugpage.h"
#include "playcd.h"
#include "voxdrsys.h"
#include "animtype.h"

DebugPage * __fastcall FUN_005BC450(int page);
void __fastcall FUN_0060D430(void);
void __fastcall Load_All_Art(void);
int __fastcall FUN_00406B10(int enable);
static ShapeSet const * Load_Mouse_Shapes(bool & allocated);
void __fastcall FUN_007510D0(INIClass & ini);
void __fastcall FUN_00753000(INIClass & ini);
void __fastcall Speech_Free_All(void);
void Init_Game_Modes(void);
int DAT_00840A70 = 1;
ShapeSet const * DAT_00B0BCF0;
extern bool DAT_00B0BCF4;

static bool Bootstrap(void);
static void Init_Mouse(void)
{
	DAT_00B0BCF0 = Load_Mouse_Shapes(DAT_00B0BCF4);
	if (DAT_00B0BCF0 != NULL) {
		MouseCursor->Hide_Mouse();
		Point2D point = Point2D(0, 0);
		MouseCursor->Set_Cursor(point, DAT_00B0BCF0, 0);
	}
	Map.Set_Default_Mouse(MOUSE_NORMAL, false);
	Call_Back();
}
static bool Init_CDROM_Access(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void Trace_Startup(char const *stage, HRESULT result);
static bool DumpTypesRequested;

enum class LocalMixfileState {
	NotLocal,
	Ready,
	Incomplete,
};

static bool Local_Archive_Exists(char const *name)
{
	RawFileClass archive(name);
	return archive.Open();
}

static bool Local_Archive_Is_Usable(char const *name)
{
	RawFileClass archive(name);
	return archive.Open() && archive.Size() > 0;
}

static void Report_Incomplete_Local_Installation(char const *name)
{
	wchar_t message[256];
	swprintf_s(message, L"Missing or empty local game archive: %hs. Restore the archive before starting the game.", name);
	if (YR::Spawn::Enabled()) {
		YR::Spawn::Fail(message);
	} else {
		MessageBoxW(nullptr, message, L"Yuri's Revenge x64", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
	}
}

static LocalMixfileState Use_Local_Expansion_Mixfiles()
{
	if (CCFileClass::Is_There_Search_Drives()) return LocalMixfileState::NotLocal;

	// Recognize a local installation before a reader asks for the expansion disc.
	// Missing media must not make it look like a CD installation.
	const auto& assets = YR::Spawn::Assets();
	const char* expansion = YR::Spawn::ReadName(YR_NAME_GAME_MIX);
	if (!Local_Archive_Exists("RA2.MIX") && !Local_Archive_Exists(expansion) &&
		!Local_Archive_Exists(assets.multi) && !Local_Archive_Exists(assets.maps) &&
		!Local_Archive_Exists(assets.movies)) {
		return LocalMixfileState::NotLocal;
	}
	for (const char *name : {"RA2.MIX", expansion, assets.multi}) {
		if (!Local_Archive_Is_Usable(name)) {
			Report_Incomplete_Local_Installation(name);
			return LocalMixfileState::Incomplete;
		}
	}

	CD::Override_Swap(true);
	CD::Set_Required_Disk(DISK_LOCAL);
	return LocalMixfileState::Ready;
}
#endif


void __cdecl DebugStringNoPrefix(char const * text, ...);
bool Init_Secondary_Mixfiles(void);
#if defined(YR_X64_DX11)
#include "game/gpu_page_art.h"
#endif
void FUN_005312A0(void);
void Init_Campaigns(void);
bool Init_Bulk_Data(void);
static CCINIClass *Select_Rules_INI();
bool Init_Rules(void);
unsigned __int64 DAT_00A8F788;
void Init_Commands(void);

// FUNCTION: GAMEMD 0x0052BA60
int Init_Game(int, char *[])
{
	FUN_004068E0("Init Game\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const LocalMixfileState local_state = Use_Local_Expansion_Mixfiles();
	if (YR::Spawn::Failed() || local_state == LocalMixfileState::Incomplete) return 1;
	const bool local_mixfiles = local_state == LocalMixfileState::Ready;
	Trace_Startup(local_mixfiles ? "Using local expansion MIX files" : "Using existing expansion media search", S_OK);
	// Bootstrap resolves the first INI names and probes startup assets.
	GameExtensions::LooseAssets::MountArchives();
#endif
	Scen = new ScenarioClass;
	if (Scen == NULL) {
		FUN_004068E0("Failed to instantiate Scenario!\n");
		return -1;
	}
	Rule = new RulesClass;
	if (Rule == NULL) {
		FUN_004068E0("Failed to instantiate Rules!\n");
		return -1;
	}
	FUN_004068E0("Bootstrap.....");
	if (!Bootstrap()) {
		DebugStringNoPrefix(" ..Failed to bootstrap!\n");
		return -1;
	}
	DebugStringNoPrefix(" ...OK\n");
	FUN_004068E0("Init Mouse\n");
	Init_Mouse();
#if defined(YR_X64_DX11)
	YR::Tutorial::Initialize();
#endif
	FUN_004068E0("Init CDROM\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!local_mixfiles && !Init_CDROM_Access()) {
#else
	if (!Init_CDROM_Access()) {
#endif
		FUN_004068E0("Failed to initialize CDROM access!\n");
		return 1;
	}
	FUN_004068E0("Init Secondary Mixfiles.....");
	if (!Init_Secondary_Mixfiles()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Secondary MIX setup failed", E_FAIL);
#endif
		DebugStringNoPrefix(" ...Failed!!!\n");
		return -1;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Trace_Startup("Secondary MIX files initialized", S_OK);
	YR::Spawn::ResolveStartupAssets(false);
	if (YR::DebugLog::enabled) {
		const auto& files = YR::Spawn::Assets();
		YR::DebugLog::Write("assets: rules=%s art=%s ai=%s ui=%s mission=%s battle=%s",
			files.rules, files.art, files.ai, files.ui, files.mission, files.battle);
	}
#if defined(YR_X64_DX11)
	// All rule sources are mounted now. Select and parse once, before the
	// startup page and renderer calibration, but apply gameplay rules later.
	std::unique_ptr<CCINIClass> selectedRules(Select_Rules_INI());
	if (!selectedRules) return -1;
	YR::Display::Configure_Game_Colors(YR::Display::Rules_Color_Default(*selectedRules));
	if (YR::Display::requestRgb888) YR::Display::Bind_Ui_Color_Sources888();
#endif
	Options.Load_Movie_List();
#endif
	DebugStringNoPrefix(" ...OK\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool showStartup = !YR::Spawn::Enabled();
	if (showStartup)
#endif
	{
		Play_Movie("EA_WWLOGO", THEME_NONE, 1, 1, 1, 0);
		FUN_005312A0();
	}
#if defined(YR_X64_DX11)
	struct StartupPageScope {
		void Close() {
			if (YR::Display::gamePage.type == YR::Display::PageType::Startup) YR::Display::Close_Game_Page();
		}
		~StartupPageScope() { Close(); }
	} startupPage;
#endif
	FUN_004068E0("Init Campaigns\n");
	Init_Campaigns();
	FUN_004068E0("Init Heaps\n");
	FUN_004068E0("Init Threads\n");
	FUN_004068E0("Reading Game Settings\n");
	Options.Load_Settings();
	FUN_004068E0("Init Anim System\n");
	Initialize_Options();
	Set_Option(0);
	FUN_004068E0("Init Color Remap Tables\n");
	GadgetClass::Set_Color_Scheme(DEFAULT_GADGET_SCHEME);
	FUN_004068E0("Creating TacticalMap\n");
	delete TacticalMap;
	TacticalMap = new Tactical;
	if (TacticalMap == NULL) {
		FUN_004068E0("Failed to create TacticalMap!\n");
		return -1;
	}
	LogicalSurface = HiddenSurface;

	FUN_004068E0("Reading SOUNDMD.INI\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass voc_file(YR::Spawn::Assets().sound);
#else
	CCFileClass voc_file("SOUNDMD.INI");
#endif
	if (!voc_file.Is_Available()) {
		FUN_004068E0("Failed to find SOUNDMD.INI!\n");
		return -1;
	}
	CCINIClass voc_ini;
	if (!voc_ini.Load(voc_file, false, false)) {
		FUN_004068E0("Failed to load SOUNDMD.INI!\n");
		return -1;
	}
	Free_Vocs();
	FUN_007510D0(voc_ini);

	FUN_004068E0("Reading EVAMD.INI\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass eva_file(YR::Spawn::Assets().eva);
#else
	CCFileClass eva_file("EVAMD.INI");
#endif
	if (!eva_file.Is_Available()) {
		FUN_004068E0("Failed to find EVAMD.INI!\n");
		return -1;
	}
	CCINIClass eva_ini;
	if (!eva_ini.Load(eva_file, false, false)) {
		FUN_004068E0("Failed to load EVAMD.INI!\n");
		return -1;
	}
	Speech_Free_All();
	FUN_00753000(eva_ini);

	FUN_004068E0("Reading THEMEMD.INI\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass theme_file(YR::Spawn::Assets().theme);
#else
	CCFileClass theme_file("THEMEMD.INI");
#endif
	if (!theme_file.Is_Available()) {
		FUN_004068E0("Failed to find THEMEMD.INI!\n");
		return -1;
	}
	CCINIClass theme_ini;
	if (!theme_ini.Load(theme_file, false, false)) {
		FUN_004068E0("Failed to load THEMEMD.INI!\n");
		return -1;
	}
	Theme.Free_Themes();
	Theme.Init_Themes(theme_ini);
	Theme.Scan();

	FUN_004068E0("Init Bulk Data\n");
	if (!Init_Bulk_Data()) {
		return -1;
	}
	FUN_004068E0("Init Rules\n");
#if defined(YR_X64_DX11)
	RuleINI = selectedRules.release();
#endif
	if (!Init_Rules()) {
		FUN_004068E0("Failed to initialize Rules!\n");
		return -1;
	}
	Rule->Do_AnimTypes(*RuleINI);
	for (int anim = 0; anim < AnimTypes.Count(); ++anim) {
		AnimTypeClass *type = AnimTypes[anim];
		type->Read_INI(ArtINI);
	}
	Rule->Do_BuildingTypes(*RuleINI);
	for (int building = 0; building < BuildingTypes.Count(); ++building) {
		BuildingTypeClass *type = BuildingTypes[building];
		type->Read_INI(*RuleINI);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (showStartup)
#endif
	{
		while (AudioGetTime() < DAT_00A8F788) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Windows_Message_Handler();
			Sleep(10);
#endif
		}
#if defined(YR_X64_DX11)
		startupPage.Close();
#endif
		FUN_0052CB50();
	}
	Session.MaxPlayers = Rule->MaxPlayers;
	GadgetClass::Set_Color_Scheme(DEFAULT_GADGET_SCHEME);
	Session.GamesPlayed = 0;
	Session.NumScores = 0;
	Session.CurGame = 0;
	for (int i = 0; i < MAX_MULTI_NAMES; ++i) {
		Session.Score[i].Name[0] = 0;
		Session.Score[i].Wins = 0;
		for (int j = 0; j < MAX_MULTI_GAMES; ++j) {
			Session.Score[i].Kills[j] = -1;
			Session.Score[i].Lost[j] = -1;
			Session.Score[i].Built[j] = -1;
			Session.Score[i].Score[j] = -1;
		}
	}
	memset(Session.PlayerChatEnabled, true, sizeof(Session.PlayerChatEnabled));
	Init_Random();
	FUN_004068E0("Init Commands\n");
	Init_Commands();
	FUN_004068E0("Game Init Completed.\n");
	Init_Game_Modes();
	return 0;
}


// FUNCTION: GAMEMD 0x0052CB50
void FUN_0052CB50(void)
{
	if (Special.IsFromInstall) {
		Play_Movie("A00_F00E", THEME_NONE, 1, 1, 1, 0);
	}
	Darken_Surface(NULL, true);
	Call_Back();
}

// FUNCTION: GAMEMD 0x0052CB80
void FUN_0052CB80(void)
{
}

// FUNCTION: GAMEMD 0x0052CB90
void Init_Campaigns(void)
{
	bool found = false;
	WIN32_FIND_DATA fd;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HANDLE handle = _stricmp(YR::Spawn::Assets().battle, "BATTLEMD.INI")
		? INVALID_HANDLE_VALUE : FindFirstFile("BATTLEMD*.INI", &fd);
#else
	HANDLE handle = FindFirstFile("BATTLEMD*.INI", &fd);
#endif

	while (handle != INVALID_HANDLE_VALUE) {
		if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_TEMPORARY)) == 0) {
			const char * name = &fd.cAlternateFileName[0];
			if (strlen(name) == 0) {
				name = &fd.cFileName[0];
			}

			CCFileClass file(name);
			CCINIClass * ini = new CCINIClass;
			ini->Load(file, false, false);

			if (stricmp(name, "BATTLEMD.INI") == 0) {
				found = true;
			}

			Read_Battle_INI(*ini);
			delete ini;
		}

		if (FindNextFile(handle, &fd) == 0) {
			break;
		}
	}

	if (handle != INVALID_HANDLE_VALUE) {
		FindClose(handle);
	}

	if (!found) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		CCFileClass file(YR::Spawn::Assets().battle);
#else
		CCFileClass file("BATTLEMD.INI");
#endif
		CCINIClass * ini = new CCINIClass;

		if (ini != NULL) {
			ini->Load(file, false, false);
			Read_Battle_INI(*ini);
			delete ini;
		}
	}
}

BOOL CALLBACK Rules_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static bool Load_Art_INI()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass art_file(YR::Spawn::Assets().art);
#else
	CCFileClass art_file("ARTMD.INI");
#endif
	if (!ArtINI.Load(art_file, false, false)) {
		FUN_004068E0("Failed to load ARTMD.INI!\n");
		return false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ArtINI.Load_Includes(YR::Spawn::Assets().art);
#endif
	return true;
}

static CCINIClass *Select_Rules_INI()
{
	DynamicVectorClass<CCINIClass *> Rules;

	bool found = false;
	WIN32_FIND_DATA fd;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HANDLE handle = _stricmp(YR::Spawn::Assets().rules, "RULESMD.INI")
		? INVALID_HANDLE_VALUE : FindFirstFile("RULEMD*.INI", &fd);
#else
	HANDLE handle = FindFirstFile("RULEMD*.INI", &fd);
#endif

	while (handle != INVALID_HANDLE_VALUE) {
		if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_TEMPORARY)) == 0) {
			const char * name = &fd.cAlternateFileName[0];
			if (*name == '\0') {
				name = &fd.cFileName[0];
			}

			CCFileClass file(name);
			CCINIClass * rule = new CCINIClass;
			rule->Load(file, false, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			rule->Load_Includes(name);
#endif

			if (stricmp(name, "RULESMD.INI") == 0) {
				found = true;
				Rules.Add_Head(rule);
			} else {
				Rules.Add(rule);
			}
		}

		if (FindNextFile(handle, &fd) == 0) {
			break;
		}
	}

	if (handle != INVALID_HANDLE_VALUE) {
		FindClose(handle);
	}

	if (!found) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		CCFileClass file(YR::Spawn::Assets().rules);
#else
		CCFileClass file("RULESMD.INI");
#endif
		CCINIClass * rule = new CCINIClass;
		rule->Load(file, false, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		rule->Load_Includes(YR::Spawn::Assets().rules);
#endif
		Rules.Add_Head(rule);
	}

	if (Rules.Count() <= 0) return NULL;
#if !defined(YR_X64_DX11)
	if (!Load_Art_INI()) return NULL;
#endif
	int choice = 0;
	if (Rules.Count() > 1) {
		choice = DialogBoxParam(ProgramInstance, MAKEINTRESOURCE(147), MainWindow, (DLGPROC)Rules_Choice_Dialog_Proc, (LPARAM)&Rules);
		if (choice < 0 || choice >= Rules.Count()) choice = 0;
	}
	CCINIClass *selected = Rules[choice];
	// Dispose of the unselected INIs once, as in the original loader.
	for (int index = 0; index < Rules.Count(); index++) {
		if (Rules[index] != selected) delete Rules[index];
	}
	return selected;
}

// FUNCTION: GAMEMD 0x0052CD70
bool Init_Rules(void)
{
#if defined(YR_X64_DX11)
	if (!RuleINI || !Load_Art_INI()) return false;
#else
	RuleINI = Select_Rules_INI();
	if (!RuleINI) return false;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::LooseAssets::Configure(*RuleINI,true);
#endif
	Rule->Color_Schemes(*RuleINI);
	Rule->Read_ColorAdd(*RuleINI);
	Rule->Do_Movies(ArtINI);
	Rule->Audio_Visual_Rules(*RuleINI);
	Rule->MPlayer(*RuleINI);

	Session.Options.Credits = Rule->MPMoney;
	Session.Options.UnitCount = Rule->MPUnitCount;
	BuildLevel = Rule->MPBuildLevel;
	Session.Options.GameSpeed = Rule->GameSpeed;
	Session.Options.AIDifficulty = (DiffType)Rule->AIDifficultyStruct;
	Session.Options.AIPlayers = Rule->AIPlayers;
	Session.Options.BridgeDestruction = Rule->IsMPBridgeDestruction;
	Session.Options.Bases = Rule->IsMPBasesOn;
	Session.Options.Goodies = Rule->IsMPCrates;
	Session.Options.CTF = Rule->IsMPCaptureTheFlag;
	Session.Options.HarvTruce = Rule->HarvesterTruce;
	Session.Options.CrapEngineers = Rule->MultiEngineer;
	Session.Options.AlliesAllowed = Rule->AlliesAllowed;
	Session.Options.ShortGame = Rule->ShortGame;
	Session.Options.SWAllowed = Rule->SuperWeaponsAllowed;
	Session.Options.BuildOffAlly = Rule->BuildOffAlly;
	Session.Options.FogOfWar = Rule->FogOfWar;
	Session.Options.MCVRedeploy = Rule->MCVRedeploys;

	CCFileClass lang_file("LANGRULE.INI");
	if (lang_file.Is_Available() == true) {
		CCINIClass lang_ini;
		if (lang_ini.Load(lang_file, true, false) > 1) {
			return false;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::LooseAssets::Configure(lang_ini,false);
#endif
		Rule->Addition(lang_ini);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass ai_file(YR::Spawn::Assets().ai);
#else
	CCFileClass ai_file("AIMD.INI");
#endif
	AIINI.Load(ai_file, true, false);

	return true;
}

// FUNCTION: GAMEMD 0x0052D430
BOOL CALLBACK Rules_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	char buffer[128];

	switch (message) {
		case WM_INITDIALOG: {
			Center_Window_Within_Window(window);

			DynamicVectorClass<CCINIClass *> * rules;
			rules = (DynamicVectorClass<CCINIClass *> *)lparam;

			HWND list = GetDlgItem(window, IDC_RULES_LIST);

			for (int index = 0; index < rules->Count(); index++) {
				(*rules)[index]->Get_String("General", "Name", "", buffer, sizeof(buffer));
				ListBox_AddString(list, buffer);
			}
			ListBox_SetCurSel(list, 0);
		}
		break;

		case WM_HELP:
			On_WM_HELP(lparam);
			break;

		case WM_CONTEXTMENU:
			On_WM_CONTEXTMENU(wparam);
			break;

		case WM_MOVING:
			return(On_WM_MOVING(window, wparam, lparam));

		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case IDCANCEL:
				case IDC_RULES_OK:
					if (HIWORD(wparam) == BN_CLICKED) {
						HWND list = GetDlgItem(window, IDC_RULES_LIST);
						EndDialog(window, ListBox_GetCurSel(list));
						DestroyWindow(window);
					}
					break;
			}
			break;
	}

	return(0);
}

// FUNCTION: GAMEMD 0x0052D5B0
BOOL CALLBACK Pick_Protocol_Dialog(HWND window, UINT message, WPARAM wparam, LPARAM           )
{
	switch (message) {
		case WM_COMMAND:
			switch ((int)wparam) {
				case IDCANCEL:
					EndDialog(window, 0);
					break;

				case IDC_PROTOCOL_IPX:
					EndDialog(window, 1);
					break;

				case IDC_PROTOCOL_UDP:
					EndDialog(window, 2);
					break;
			}
			break;
	}
	return(FALSE);
}

// FUNCTION: GAMEMD 0x0052D610
void FUN_0052D610(void)
{
}

// FUNCTION: GAMEMD 0x0052D620
void FUN_0052D620(void)
{
}

// FUNCTION: GAMEMD 0x0052D630
void FUN_0052D630(void)
{
}

namespace UI {
	int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
AresUI::MenuSettings frontEnd;
struct MenuButton { int id, index; };
constexpr MenuButton MainButtons[] = { {0x683,0}, {0x684,1}, {0x578,2}, {0x686,3}, {0x55c,-1} };
constexpr MenuButton SingleButtons[] = { {0x688,4}, {0x689,-1}, {0x579,5} };
constexpr MenuButton MovieButtons[] = { {0x68d,6}, {0x68e,7}, {0x68f,8} };

template<class Result, size_t N>
bool Customize_Menu(HWND dialog, UINT message, WPARAM command, Result* result, const MenuButton (&buttons)[N])
{
	using AresUI::MenuAction;
	if (message == WM_COMMAND && result) {
		// Only button activations reach this bounded (3-5 entry) dispatch.
		for (auto button : buttons) {
			if (button.id != LOWORD(command) || button.index < 0) continue;
			switch (frontEnd.actions[button.index]) {
				case MenuAction::Hide:
				case MenuAction::Disable: return true;
				case MenuAction::Credits: *result = 15; return true;
				case MenuAction::SneakPeek: *result = 13; return true;
				case MenuAction::Message: *result = 20 + button.index; return true;
				default: return false;
			}
		}
	}
	if (message == WM_INITDIALOG) {
		// Preserve actual owner-draw row coordinates at each resolution. Read
		// each row once after layout, moving survivors into earlier free rows.
		int rows[N]{}, count = 0, next = 0;
		for (auto button : buttons) {
			HWND item = GetDlgItem(dialog, button.id);
			RECT rect{};
			if (!item || !GetWindowRect(item, &rect)) continue;
			MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&rect), 2);
			rows[count++] = rect.top;
			auto action = button.index < 0 ? MenuAction::Default : frontEnd.actions[button.index];
			if (action == MenuAction::Disable || action == MenuAction::Hide) EnableWindow(item, FALSE);
			if (action == MenuAction::Hide) {
				ShowWindow(item, SW_HIDE);
				continue;
			}
			if (rows[next] != rect.top)
				SetWindowPos(item, nullptr, rect.left, rows[next], 0, 0, SWP_NOZORDER | SWP_NOSIZE | SWP_NOACTIVATE);
			++next;
		}
	}
	return false;
}
}
#endif

// FUNCTION: GAMEMD 0x0052D640
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Single_Player_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Single_Player_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* result = DialogData::Context<INT_PTR>(window);
	if (message == WM_COMMAND && !result) return FALSE;
	if (Customize_Menu(window, message, wparam, result, SingleButtons)) return TRUE;
#else
	int * result = (int *)GetWindowLong(window, 8);
#endif
	switch (message) {
		case WM_PAINT:
			{
				HWND item = GetDlgItem(window, 0x71A);
				SendMessage(item, 0x4F0, 0, 0);
			}
			break;

		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case 0x686:
					*result = 0x12;
					return(0);

				case 0x579:
					*result = 0xB;
					return(0);

				case 0x688:
					*result = 8;
					return(0);

				case 0x689:
					*result = 9;
					return(0);

				case 0x68A:
					*result = 10;
					return(0);
			}
			break;

		case 0x497: {
			HWND item = GetDlgItem(window, 0x689);
			if (item) {
				bool present = LoadOptionsClass().Files_Present();
				EnableWindow(item, present);
			}
			return(0);
		}
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0052D790
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK FUN_0052D790(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK FUN_0052D790(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

	{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* result = DialogData::Context<INT_PTR>(window);
		if (message == WM_COMMAND && !result) return FALSE;
		if (Customize_Menu(window, message, wparam, result, MovieButtons)) return TRUE;
#else
		int * result = (int *)GetWindowLong(window, 8);
#endif
		switch (message) {
			case WM_PAINT:
				{
					HWND item = GetDlgItem(window, 0x71A);
					SendMessage(item, 0x4F0, 0, 0);
				}
				break;

			case WM_COMMAND:
				switch (LOWORD(wparam)) {
					case 0x68D:
						*result = 0xD;
						break;

					case 0x68E:
						*result = 0xE;
						break;

					case 0x68F:
						*result = 0xF;
						break;

					case 0x686:
						*result = 0x12;
						break;
				}
				break;
		}
	}
	return(0);
}

int DAT_00825C80 = -1;

// FUNCTION: GAMEMD 0x0052D870
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Movie_List_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Movie_List_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	bool changed = false;
	HWND list = GetDlgItem(window, 0x744);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* result = DialogData::Context<INT_PTR>(window);
#else
	int * result = (int *)GetWindowLong(window, 8);
#endif
	switch (message) {
		case 0x497:
			if (list) {
				Options.Fill_Movie_List(list);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				EnableWindow(GetDlgItem(window, 0x745), SendMessage(list, LB_GETCOUNT, 0, 0) > 0);
#endif
				if (SendMessage(list, LB_SETCURSEL, DAT_00825C80, 0) == -1) {
					SendMessage(list, LB_SETCURSEL, 0, 0);
				}
			} else if (result) {
				*result = -1;
				return(0);
			}
			break;

		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case 0x686:
					if (result) {
						*result = -1;
					}
					break;

				case 0x744:
					if (HIWORD(wparam) == 0) {
						changed = true;
					}
					break;

				case 0x745:
					changed = true;
					break;
			}
			break;
	}

	if (list && changed) {
		int sel = SendMessage(list, LB_GETCURSEL, 0, 0);
		DAT_00825C80 = sel;
		if (sel != -1) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			LRESULT data = SendMessage(list, LB_GETITEMDATA, sel, 0);
			if (data == LB_ERR) return FALSE;
#else
			int data = SendMessage(list, LB_GETITEMDATA, sel, 0);
#endif
			if (data && result) {
				*result = data;
			}
		}
	}
	return(0);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "palette.h"
#include "convert.h"
void __fastcall FUN_0072ADE0(const char*, PaletteClass**, ConvertClass**);
#endif

struct CampaignPick {
	int Choice;
	bool Done;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CampaignSelection Selection{};
	PaletteClass* Palettes[4]{};
	~CampaignPick() {
		for (int i = 0; i < 4; ++i) {
			delete Selection.Icons[i].drawer;
			delete Palettes[i];
		}
	}
#endif
};

extern const char * DAT_00822774[];
int DAT_00A8F7A8;
HWND DAT_00A8F7B0;
unsigned __int64 DAT_00A8F7A0;
int DAT_00825C20 = -1;
int DAT_00825C74 = -1;
int DAT_00825C78 = -1;
int DAT_00825C7C = -1;
extern const char * DAT_00825C68;
extern const char * DAT_00825C6C;
extern const char * DAT_00825C70;
unsigned char DAT_00A8F7AD;
AudioController DAT_00A8F300;
extern unsigned char DAT_00ABCE08;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)

static int Campaign_List_Choice(HWND list)
{
	int row = int(SendMessage(list, LB_GETCURSEL, 0, 0));
	if (row < 0) return CAMPAIGN_NONE;
	int index = int(SendMessage(list, LB_GETITEMDATA, row, 0));
	return index >= 0 && index < Campaigns.Count() ? index : CAMPAIGN_NONE;
}

static int Campaign_Hover_Sound(int index, int fallback)
{
	if (index < 0 || index >= Campaigns.Count()) return -1;
	auto *entry = Campaigns[index];
	if (*entry->HoverSound) return VocClass::FindIndex(entry->HoverSound);
	if (!stricmp(entry->IniName, "ALL1")) return VocClass::FindIndex("AlliedCampaignSelect");
	if (!stricmp(entry->IniName, "SOV1")) return VocClass::FindIndex("SovietCampaignSelect");
	if (!stricmp(entry->IniName, "TUT1")) return VocClass::FindIndex("BootCampSelect");
	return fallback;
}

const AresUI::CampaignIcon* Campaign_Icon(HWND window, int id)
{
	auto* pick = DialogData::Context<CampaignPick>(window);
	const int slot = AresUI::CampaignIcon::Slot(id);
	return pick && slot >= 0 && pick->Selection.Slots[slot] != CAMPAIGN_NONE ? &pick->Selection.Icons[slot] : nullptr;
}

static void Campaign_Create_Controls(HWND window, const CampaignSelection& settings)
{
	// Add only requested controls before owner-draw registers the dialog.
	// This also works with the original external two-icon dialog resource.
	for (int i = 2; i < 4; ++i) {
		if (settings.Slots[i] == CAMPAIGN_NONE) continue;
		auto add = [&](int id, DWORD style, DWORD extra) {
			if (!GetDlgItem(window, id))
				CreateWindowExA(extra, "Static", "", WS_CHILD | WS_VISIBLE | style, 0, 0, 260, 20,
					window, reinterpret_cast<HMENU>(INT_PTR(id)), ProgramInstance, nullptr);
		};
		add(AresUI::CampaignIcon::IDs[i], SS_BLACKFRAME, WS_EX_TRANSPARENT);
		add(0x7a7 + i, SS_CENTER, 0);
	}
}

static void Campaign_Buttons_Init(HWND window, const CampaignSelection& settings)
{
	// Use the original two row anchors. Pack visible slots by ordinal, so
	// skipping slot 3 reverses the three-button triangle without renumbering.
	RECT anchors[2]{};
	for (int row = 0; row < 2; ++row) {
		GetWindowRect(GetDlgItem(window, AresUI::CampaignIcon::IDs[row]), &anchors[row]);
		MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&anchors[row]), 2);
	}
	int ordinal = 0;
	for (int i = 0; i < 4; ++i) {
		const auto& config = settings.Icons[i];
		HWND image = GetDlgItem(window, AresUI::CampaignIcon::IDs[i]);
		HWND label = GetDlgItem(window, 0x7a7 + i);
		if (settings.Slots[i] == CAMPAIGN_NONE) {
			if (image) ShowWindow(image, SW_HIDE);
			if (label) ShowWindow(label, SW_HIDE);
			continue;
		}
		const int row = ordinal >= settings.TopCount;
		const int column = ordinal++ - (row ? settings.TopCount : 0);
		const int count = row ? settings.Count - settings.TopCount : settings.TopCount;
		if (settings.ExtraSlots) {
			auto rect = anchors[row];
			const int center = (rect.left + rect.right) / 2;
			const int gap = center < 280 ? 0 : 12;
			const int width = (std::min)(260, center - gap / 2);
			const int x = count == 1 ? center - width / 2 : column ? center + gap / 2 : center - width - gap / 2;
			MoveWindow(image, x, rect.top, width, 136, FALSE);
			MoveWindow(label, x, rect.top + 138, width, 20, FALSE);
		}
		const auto text = *config.subline ? StringTable::LoadString(config.subline, nullptr, __FILE__, __LINE__) : L"";
		SendMessage(label, 0x4b2, 0, reinterpret_cast<LPARAM>(text));
		SendMessage(image, 0x4d5, 0, 0);
		SendMessage(image, 0x4d4, 0, 0);
		PostMessage(image, 0x4d7, 0, reinterpret_cast<LPARAM>(window));
	}
}

static void Campaign_List_Update(HWND window, bool play)
{
	const int index = Campaign_List_Choice(GetDlgItem(window, 0x455));
	if (index == CAMPAIGN_NONE) return;
	auto *entry = Campaigns[index];
	const wchar_t *summary = *entry->Summary ? StringTable::LoadString(entry->Summary, nullptr, __FILE__, __LINE__) : L"";
	SendDlgItemMessage(window, 0x7A8, 0x4B2, 0, (LPARAM)summary);
	if (play) {
		DAT_00825C20 = Campaign_Hover_Sound(index, -1);
		DAT_00A8F7A0 = AudioGetTime() + 250;
	}
}

static void Campaign_List_Init(HWND window, HWND list, CampaignSelection const &settings)
{
	// Reuse the built-in owner-drawn list, slider and text controls.
	for (int id : {0x6EA, 0x6EB, 0x6EC, 1820, 0x7A7})
		if (HWND control = GetDlgItem(window, id)) ShowWindow(control, SW_HIDE);
	int count = 0;
	for (int index = 0; index < Campaigns.Count(); ++index) {
		if (!settings.Visible(index)) continue;
		const auto row = SendMessage(list, 0x4CD, 0, (LPARAM)Campaigns[index]->Description);
		if (row < 0) continue;
		SendMessage(list, LB_SETITEMDATA, row, index);
		++count;
	}
	RECT bounds{};
	GetClientRect(window, &bounds);
	const int width = bounds.right, height = bounds.bottom;
	const int row = int(SendMessage(list, LB_GETITEMHEIGHT, 0, 0));
	const int desired = row > 0 ? settings.Rows * row + 4 : height / 3;
	const int maximum = height * (settings.ShowSummary ? 56 : 68) / 100;
	const int bottom = height / 16 + (desired < maximum ? desired : maximum);
	MoveWindow(list, width / 10, height / 16, width * 59 / 100, bottom - height / 16, FALSE);
	MoveWindow(GetDlgItem(window, 0x50F), width / 4, bottom + height / 28, width * 3 / 10, height / 20, FALSE);
	MoveWindow(GetDlgItem(window, 1822), width / 4, bottom + height / 10, width / 6, height / 20, FALSE);
	MoveWindow(GetDlgItem(window, 0x670), width * 2 / 5, bottom + height / 10, width / 6, height / 20, FALSE);
	HWND summary = GetDlgItem(window, 0x7A8);
	MoveWindow(summary, width / 16, bottom + height / 6, width * 2 / 3, height / 6, FALSE);
	ShowWindow(summary, settings.ShowSummary && count ? SW_SHOW : SW_HIDE);
	EnableWindow(GetDlgItem(window, 0x40E), count != 0);
	if (count) {
		SendMessage(list, LB_SETCURSEL, 0, 0);
		Campaign_List_Update(window, false);
	}
}
#endif

#include "ownertalk.h"

bool Load_Recording_Values(CCFileClass & file);
bool Save_Recording_Values(CCFileClass & file);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Reject_Recording();
#endif

struct CheatEntryStruct {
	bool * State;
	const char * CheatString;
	const char * VersionSuffix;
	bool IsAllowedInMP;
};

extern CheatEntryStruct OriginalCheats[4];

#include "movieunlock.h"

namespace UI {
	HWND __fastcall BeginDialog(int id, DLGPROC proc, int extra);
	void __fastcall EndDialog(HWND window);
	bool __fastcall Updated(void);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Campaign_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK Campaign_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
int Main_Menu(unsigned int timeout);
bool Start_Network_Session(void);
int __fastcall FUN_0077B2A0(bool returning);
void FUN_0072D9A0(void);
void FUN_0072DAA0(void);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
int __fastcall FUN_0060D380(int resource, DLGPROC proc, bool focus);
#endif
void __fastcall FUN_0053F1F0(int value);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Skirmish_Mode_Dialog(std::optional<std::uint32_t> seed);

struct SkirmishSeedConfiguration {
	std::optional<std::uint32_t> value;
	bool invalid = false;
};

static SkirmishSeedConfiguration Read_Skirmish_Seed()
{
	char text[11]; // Ten decimal digits and the terminator.
	SetLastError(ERROR_SUCCESS);
	const DWORD length = GetEnvironmentVariableA("YR_X64_SKIRMISH_SEED", text, sizeof(text));
	if (length == 0 && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return {};

	const auto value = length < sizeof(text) ? SkirmishSeed::Parse({text, length}) : std::nullopt;
	return {value, !value};
}
#else
bool Skirmish_Mode_Dialog(void);
#endif
void __fastcall FUN_0078ABF0(bool a, wchar_t const * text);
void Planning_Reset_State(void);
void Show_Who_Was_Responsible(void);
extern unsigned char DAT_008A00A0;
int DAT_00825C84 = -1;

static void Cheat_Disable(void)
{
	for (int c = 0; c < 4; c++) {
		if (!OriginalCheats[c].IsAllowedInMP) {
			*OriginalCheats[c].State = false;
		}
	}
}

static CampaignType Choose_Campaign(void)
{
	CampaignPick pick;
	pick.Done = false;
	pick.Choice = -1;

	if (Campaigns.Count() == 0) {
		Init_Campaigns();
		if (Campaigns.Count() == 0) {
			return(CAMPAIGN_NONE);
		}
	}

	FUN_0072D9A0();
	DAT_00A8F300.Init();
	DAT_00A8F7A0 = 0;
	DAT_00A8F7A8 = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{
		CCINIClass settings;
		CCFileClass ui(YR::Spawn::Assets().ui);
		if (ui.Is_Available() && settings.Load(ui, false, false)) settings.Load_Includes(YR::Spawn::Assets().ui);
		pick.Selection.Read(settings);
		DAT_00A8F7B0 = nullptr;
		DAT_00825C20 = -1;
		for (int i = 0; i < 4; ++i) {
			if (pick.Selection.Slots[i] == CAMPAIGN_NONE) continue;
			auto& icon = pick.Selection.Icons[i];
			icon.sound = Campaign_Hover_Sound(pick.Selection.Slots[i], -1);
			if (_stricmp(icon.palette, "fsalg.pal") && _stricmp(icon.palette, "fsslg.pal"))
				if (auto name = AresUI::Asset(icon.palette, nullptr, true))
					FUN_0072ADE0(name, &pick.Palettes[i], &icon.drawer);
		}
	}
	HWND dialog = UI::BeginDialogWithContext(0x94, Campaign_Choice_Dialog_Proc, 0, &pick);
	if (dialog != nullptr) {
#else
	HWND dialog = UI::BeginDialog(0x94, Campaign_Choice_Dialog_Proc, 0);
	if (dialog != NULL) {
		SetWindowLong(dialog, DWL_USER, (LONG)&pick);
#endif
		Center_Window_Within_Window(dialog, MainWindow);
		OwnerDraw::Display_Dialog(dialog);
		while (!pick.Done && UI::Updated() != true) {
			if (DAT_00825C20 != -1 && DAT_00A8F7A0 < AudioGetTime()) {
				DAT_00A8F300.Stop();
				VocClass::PlayGlobal(DAT_00825C20, 1.0f, 0x2000, &DAT_00A8F300);
				DAT_00825C20 = -1;
			}
			if (SurfacesRestored) {
				SurfacesRestored = 0;
				Darken_Surface(NULL, true);
				Update_Visible_Surface(false, HiddenSurface);
			}
		}
		UI::EndDialog(dialog);
	}

	DAT_00A8F7A0 = AudioGetTime() + 3000;
	while (DAT_00A8F300.GetEvent() && DAT_00A8F7A0 > AudioGetTime()) {
		Call_Back();
	}
	FUN_0072DAA0();
	return((CampaignType)pick.Choice);
}

// FUNCTION: GAMEMD 0x0052D9A0
bool Select_Game(bool )
{
	bool gameloaded;
	int selection;
	bool process;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	std::optional<SkirmishSeedConfiguration> selected_skirmish_seed;
	const auto* spawn = YR::Spawn::Current();
	int returnMenu = 0x12;
	{
		CCINIClass settings;
		CCFileClass ui(YR::Spawn::Assets().ui);
		if (ui.Is_Available() && settings.Load(ui, false, false)) settings.Load_Includes(YR::Spawn::Assets().ui);
		frontEnd.Read(settings);
		AresUI::DialogColors.Read(settings);
		AresUI::ConfigurePlayerColors(settings, RuleINI);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!spawn)
#endif
		Theme.Play_Song(Theme.From_Name("INTRO"));

restart:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Recording::Reset();
	GameExtensions::MapRules::ResetCampaign();
	selected_skirmish_seed.reset();
#endif
	gameloaded = false;
	process = true;

	GameActive = true;
	PlayerPtr = NULL;
	DoList.Init();
	OutList.Init();
	Frame = 0;
	Scen->MissionTimer = 0;
	Scen->MissionTimer.Stop();
	Scen->CDifficulty = DIFF_NORMAL;
	Scen->Difficulty = DIFF_NORMAL;
	PlayerWins = false;
	PlayerLoses = false;
	PlayerRestarts = false;
	PlayerAborts = false;
	Session.MultiplayerObserver = false;
	Map.Set_Cursor_Shape(NULL);
	Map.PendingObjectPtr = 0;
	Map.PendingObject = 0;
	Map.PendingHouse = HOUSE_NONE;

	Session.ProcessTicks = 0;
	Session.ProcessFrames = 0;
	Session.DesiredFrameRate = 30;
	NewMaxAheadFrame1 = 0;
	NewMaxAheadFrame2 = 0;

	for (int i = 0; i < MAX_MULTI_GAMES; i++) {
		Session.Score[i].Kills[Session.CurGame] = -1;
	}

	Map.Set_Default_Mouse(MOUSE_NORMAL, false);

	if (ToolTips != NULL) {
		ToolTips->Activate(false);
	}

	if (Session.Type == GAME_NORMAL) {
		selection = 0x12;
	} else if (Session.Type == GAME_INTERNET) {
		selection = 0x11;
	} else {
		selection = 0x10;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (spawn) {
		Game::ObserverMode = false;
		Session.Suspended = 0;
		if (!YR::Spawn::Prepare()) return false;
		gameloaded = spawn->mode == YR::Spawn::Mode::Load || spawn->resumeFrame != 0;
		if (spawn->mode == YR::Spawn::Mode::Mission) {
			new (&Environment) EnvironmentClass;
			selection = 8;
		}
	} else
#endif
	if (!Debug_Map) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.Play && !Session.RecordFile.Is_Available()) Session.Play = false;
#endif
		if (Session.Play && Session.RecordFile.Is_Available()) {
			if (Session.RecordFile.Open(FileClass::READ) && Load_Recording_Values(Session.RecordFile)) {
				process = false;
				Theme.Stop(true);
			} else {
				Session.Play = false;
			}
		}

		while (process) {

			if (PacketTransport != NULL) {
				if (Session.ViaPacketRouter) {
					if (Ipx.LobbyChannel) {
						OwnerTalk.Send_Shutdown();
					}
					Session.ViaPacketRouter = false;
				}
				delete PacketTransport;
				PacketTransport = NULL;
				Start_Network_Session();
			}

			if (selection == 0x12 && !Debug_ForceScenario) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				returnMenu = 0x12;
#endif
				selection = Main_Menu(3600);
			}

			if (Debug_ForceScenario) {
				selection = 8;
			}

			if (selection != 7) {
				Theme.Play_Song(Theme.From_Name("INTRO"));
			}

			Call_Back();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (selection >= 20 && selection < 20 + AresUI::MenuSettings::Count) {
				char key[64];
				sprintf_s(key, "TXT_%s_MSG", AresUI::MenuSettings::Keys[selection - 20]);
				_strupr_s(key);
				auto text = StringTable::LoadString(key, nullptr, __FILE__, __LINE__);
				auto ok = StringTable::LoadString("TXT_OK", nullptr, __FILE__, __LINE__);
				WWMessageBox().Process(text, ok, nullptr, nullptr);
				Darken_Surface(nullptr, true);
				selection = returnMenu;
				continue;
			}
#endif
			switch (selection) {

				case -1:
					if (Session.Attract && Session.RecordFile.Is_Available()) {
						Session.Play = true;

						if (Session.RecordFile.Open(FileClass::READ) && Load_Recording_Values(Session.RecordFile)) {
							process = false;
							Theme.Stop(true);
						} else {
							Session.Play = false;
							selection = 0x12;
						}
					} else {
						selection = 0x12;
					}
					break;

				case 1:
					Game::ObserverMode = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					returnMenu = 1;
					selection = static_cast<int>(FUN_0060D380(0x100, Single_Player_Dialog_Proc, true));
#else
					selection = FUN_0060D380(0x100, Single_Player_Dialog_Proc, true);
#endif
					break;

				case 2:
					selection = 0x10;
					Session.Type = GAME_INTERNET;
					FUN_0053F1F0(2);
					break;

				case 3:
					selection = 0x10;
					Session.Type = GAME_IPX;
					FUN_0053F1F0(1);
					break;

				case 4:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					returnMenu = 4;
					selection = static_cast<int>(FUN_0060D380(0x101, FUN_0052D790, true));
#else
					selection = FUN_0060D380(0x101, FUN_0052D790, true);
#endif
					break;

				case 5:
					selection = 0x12;
					Main_Options_Dialog();
					break;

				case 6: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (frontEnd.quickExit) {
						Options.Save_Settings();
						selection = 7;
						break;
					}
#endif
					wchar_t const * text = StringTable::LoadString("GUI:ExitAreYouSure", NULL, "D:\\ra2mdpost\\Init.CPP", 0x9C6);
					wchar_t const * ok = StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\Init.CPP", 0x9C7);
					wchar_t const * cancel = StringTable::LoadString("GUI:Cancel", NULL, "D:\\ra2mdpost\\Init.CPP", 0x9C8);
					Darken_Surface(NULL, true);
					if (WWMessageBox().Process(text, ok, cancel, NULL) == 0) {
						selection = 7;
						Options.Save_Settings();
					} else {
						Darken_Surface(NULL, true);
						selection = 0x12;
					}
					break;
				}

				case 13:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					selection = returnMenu;
#else
					selection = 4;
#endif
					Play_Movie("RENEGADE.BIK", THEME_NONE, 1, 1, 1, 0);
					Darken_Surface(NULL, true);
					break;

				case 14: {
					MovieUnlockableInfo * movie = (MovieUnlockableInfo *)FUN_0060D380(0x129, Movie_List_Dialog_Proc, true);
					if (movie != (MovieUnlockableInfo *)-1 && movie != NULL) {
						if (CD().Force_Available((DiskID)movie->DiskRequired)) {
							Play_Movie(movie->Filename, THEME_NONE, 1, 1, 1, 0);
							Darken_Surface(NULL, true);
						}
					} else {
						selection = 4;
					}
					break;
				}

				case 15:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					selection = returnMenu;
#else
					selection = 4;
#endif
					Show_Who_Was_Responsible();
					Theme.Queue_Song(Theme.From_Name("INTRO"));
					Darken_Surface(NULL, true);
					break;

				case 7: {
					Theme.Stop(true);

					int timeout = (TickCount + 50 * TIMER_SECOND);

					while (Theme.Still_Playing() && Is_Speaking() && (timeout > TickCount)) {
						Call_Back();
					}

					Theme.Stop();

					if (!HicolorFlag) {
						Set_Palette(BlackPalette, FADE_PALETTE_SLOW);
					}

					return(false);
				}

				case 8:
					new (&Environment) EnvironmentClass;

					Scen->Campaign = Choose_Campaign();
					if (Scen->Campaign == CAMPAIGN_NONE) {
						process = true;
						selection = 1;
						break;
					}

					switch (Options.Difficulty) {
						case 0:
							Scen->CDifficulty = DIFF_HARD;
							Scen->Difficulty = DIFF_EASY;
							break;

						case 1:
							Scen->CDifficulty = DIFF_HARD;
							Scen->Difficulty = DIFF_NORMAL;
							break;

						case 2:
							Scen->CDifficulty = DIFF_NORMAL;
							Scen->Difficulty = DIFF_NORMAL;
							break;

						case 3:
							Scen->CDifficulty = DIFF_EASY;
							Scen->Difficulty = DIFF_NORMAL;
							break;

						case 4:
							Scen->CDifficulty = DIFF_EASY;
							Scen->Difficulty = DIFF_HARD;
							break;
					}

					Session.Type = GAME_NORMAL;
					process = false;
					break;

				case 9:
					ScenarioInit++;
					Init_Campaigns();
					ScenarioInit--;
					if (LoadOptionsClass().Load()) {
						process = false;
						gameloaded = true;
					} else {
						selection = 1;
					}
					break;

				case 10:
					selection = 1;
					break;

				case 11:
					Session.Type = GAME_SKIRMISH;

				case 0x10:
				case 0x11: {
					Session.Read_MultiPlayer_Settings();

					for (int house = 0; house < HouseTypes.Count(); house++) {
						HouseTypes[house]->Read_INI(*RuleINI);
					}

					Session.Suspended = 0;

					switch (Session.Type) {
						case GAME_NORMAL:
							selection = 0x12;
							continue;

						case GAME_SKIRMISH:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (!Session.LoadGame && !Session.Play) {
								selected_skirmish_seed = Read_Skirmish_Seed();
							}
							if (!Skirmish_Mode_Dialog(selected_skirmish_seed ? selected_skirmish_seed->value : std::nullopt)) {
								selected_skirmish_seed.reset();
#else
							if (!Skirmish_Mode_Dialog()) {
#endif
								Session.Type = GAME_NORMAL;
								selection = 1;
							}
							break;

						case GAME_NULL_MODEM:
						case GAME_MODEM:
							Cheat_Disable();
							Session.NetOpen = true;

							if (NullModem.Num_Connections()) {
								NullModem.Init_Send_Queue();

								if ((Session.Type == GAME_NULL_MODEM && Session.ModemType == MODEM_NULL_HOST) || (Session.Type == GAME_MODEM && Session.ModemType == MODEM_DIALER)) {
									if (!ModemHost().Dialog()) {
										Session.Type = GAME_NORMAL;
										selection = 0x12;
									}
								} else {
									if (ModemGuest().Dialog() == false) {
										Session.Type = GAME_NORMAL;
										selection = 0x12;
									}
								}
							} else {
								selection = 0x12;
								Session.Type = GAME_NORMAL;
								continue;
							}
							break;

						case GAME_INTERNET: {
							Cheat_Disable();
							FUN_004068E0("Init.cpp - GAME_INTERNET\n");
							memset(Session.PlayerFirewall, 0, sizeof(Session.PlayerFirewall));
							Session.unknown_3070 = 0;
							bool success = Start_Network_Session();
							int res = FUN_0077B2A0(selection == 0x11);
							selection = 0x10;
							Session.NetOpen = false;

							switch (res) {
								case -1:
									Theme.Stop(true);

									if (!HicolorFlag) {
										Set_Palette(BlackPalette, FADE_PALETTE_SLOW);
									}

									if (PacketTransport != NULL) {
										delete PacketTransport;
									}

									PacketTransport = NULL;
									return(false);

								case -2:
								case 0:
									if (PacketTransport != NULL) {
										delete PacketTransport;
									}

									PacketTransport = NULL;
									selection = 0x12;
									Session.Type = GAME_NORMAL;
									Theme.Play_Song(Theme.From_Name("INTRO"));
									break;

								case 1:
									FUN_004068E0("Return from WOL to play a %d player game\n", Session.Players.Count());
									if (success) {
										process = false;
										DAT_00825C84 = 2;
									} else {
										Session.Type = GAME_NORMAL;
										selection = 0x12;

										if (PacketTransport != NULL) {
											delete PacketTransport;
										}

										PacketTransport = NULL;
										DAT_00825C84 = -1;
									}
									break;

								case 2:
									if (PacketTransport != NULL) {
										delete PacketTransport;
									}

									PacketTransport = NULL;
									Session.Type = GAME_NORMAL;
									selection = 0xB;
									break;
							}
							break;
						}
					}

					switch (Session.Type) {
						case GAME_MODEM:
						case GAME_NULL_MODEM:
						case GAME_INTERNET:
						case GAME_SKIRMISH:
							process = false;
							break;

						case GAME_IPX:
							Cheat_Disable();
							Session.Read_MultiPlayer_Settings();

							if (PacketTransport != NULL) {
								delete PacketTransport;
								PacketTransport = NULL;
							}

							for (int house = 0; house < HouseTypes.Count(); house++) {
								HouseTypes[house]->Read_INI(*RuleINI);
							}

							Session.Type = GAME_IPX;
							Session.CommProtocol = COMM_PROTOCOL_MULTI_E_COMP;

							if (PacketTransport == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								// Keep the LAN lobby and its per-machine address identity.
								// Only the underlying datagrams change from IPX to IPv4.
								PacketTransport = new UDPInterfaceClass;
								const bool initialized = PacketTransport->Init() && Net2Init_Network();
								if (initialized) {
									Darken_Surface(NULL, true);
								} else {
									WWMessageBox().Process(L"Could not open the LAN UDP socket. Check the network settings and try again.",
										StringTable::LoadString("TXT_OK", NULL, __FILE__, __LINE__), NULL, NULL);
								}
								if (initialized && Net2Remote_Connect()) {
#else
								PacketTransport = new IPXInterfaceClass;
								PacketTransport->Init();

								Darken_Surface(NULL, true);

								if (Net2Init_Network() && Net2Remote_Connect()) {
#endif
									process = false;
								} else {
									Session.Type = GAME_NORMAL;
									selection = 0x12;

									if (PacketTransport != NULL) {
										delete PacketTransport;
									}

									PacketTransport = NULL;
								}
							}
							break;
					}
					break;
				}

				default:
					break;
			}
		}
	}

	if (Session.Type == GAME_INTERNET) {
		FUN_0078ABF0(true, StringTable::LoadString("TXT_AWAY_LOADING", NULL, "D:\\ra2mdpost\\Init.CPP", 0xBB1));
	}

	Keyboard->Clear();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	std::optional<std::uint32_t> skirmish_seed;
	if (spawn) {
		if (!gameloaded) skirmish_seed = spawn->seed;
	} else if (Session.Type == GAME_SKIRMISH && !gameloaded && !Session.LoadGame && !Session.Play) {
		const auto config = selected_skirmish_seed ? *selected_skirmish_seed : Read_Skirmish_Seed();
		if (config.invalid) {
			MessageBoxA(NULL, "YR_X64_SKIRMISH_SEED must be a decimal integer from 0 to 4294967295.",
				"x64 Skirmish", MB_OK | MB_ICONERROR);
			return(false);
		}
		skirmish_seed = config.value;
	}
	if (skirmish_seed) {
		Seed = std::bit_cast<int>(*skirmish_seed);
		Scen->RandomNumber = *skirmish_seed;
		NonCriticalRandomNumber = *skirmish_seed;
	} else if (!spawn && !gameloaded && !Session.LoadGame)
#endif
	Init_Random();
	Planning_Reset_State();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (spawn && YR::Spawn::Replay::Playing() && !YR::Spawn::Replay::TryRestoreCheckpoint(gameloaded))
		return false;
#endif
	if (!gameloaded && !Session.LoadGame) {
		FUN_004068E0("About to load a %d player game.\n", Session.Players.Count());

		Hide_Mouse();

		if (selection != 8) {
			if (!HicolorFlag) {
				Set_Palette(BlackPalette, FADE_PALETTE_MEDIUM, Call_Back);
			}

			HiddenSurface->Fill(0);
			Update_Visible_Surface(true, HiddenSurface);
		}

		Show_Mouse();

		if (Session.Type == GAME_INTERNET) {
			for (int i = 0; i < MAX_PLAYERS; i++) {
				Session.LastPortProbeTime[i] = TickCount;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.Play) Session.Record = false;
		if (Session.Record && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH))
			YR::Recording::BeginCapture();
		if (spawn) {
			const bool mission = spawn->mode == YR::Spawn::Mode::Mission;
			const auto id = spawn->campaignID;
			const auto campaign = mission && id >= 0 && id < Campaigns.Count()
				? static_cast<CampaignType>(id) : CAMPAIGN_NONE;
			if (!Start_Scenario(spawn->scenario, mission, campaign)) {
				if (mission && GameExit::Quick_Exit_Requested()) return false;
				return YR::Spawn::Fail(L"Unable to start the scenario specified in spawn.ini.");
			}
			if (mission && spawn->customMissionID) Scen->IsEndOfGame = true;
		} else
#endif
		if (Session.Type != GAME_NORMAL || Debug_ForceScenario || Session.Play) {
			if (!Start_Scenario(Scen->ScenarioName, true, CAMPAIGN_NONE)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Session.Play) Reject_Recording();
#endif
				if (Debug_Map) {
					FUN_0078ABF0(false, L"");
					return(false);
				} else {
					goto restart;
				}
			}
		} else {
			if (!Start_Scenario(Campaigns[Scen->Campaign]->ScenarioName, true, Scen->Campaign)) {
				if (Debug_Map) {
					FUN_0078ABF0(false, L"");
					return(false);
				} else {
					goto restart;
				}
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Includes alternate map paths that never reached rule finalization.
		if (Session.Play && !YR::Recording::Playing()) {
			Reject_Recording();
			goto restart;
		}
#endif
		if (Session.Record) {
			if (!Session.RecordFile.Open(FileClass::WRITE) || !Save_Recording_Values(Session.RecordFile)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				YR::Recording::Reset();
#endif
				Session.Record = false;
			}
		}

		Special.IsFromInstall = false;
	}

	FUN_004068E0("IsTGrowth = %d\n", Special.IsTGrowth);
	FUN_004068E0("IsTSpread = %d\n", Special.IsTSpread);

	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && !Session.Play) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool connected = Session.Create_Connections() != 0;
		if (spawn && spawn->mode == YR::Spawn::Mode::Network &&
			(!connected || Ipx.Num_Connections() != spawn->playerCount - 1)) {
			return YR::Spawn::Fail(L"Could not connect every player specified in spawn.ini.");
		}
		if (spawn && Session.Type == GAME_IPX)
			YR::Spawn::clientOptions.ApplyCommunication(Session.PlayerChatEnabled, Session.LANTaunts);
#else
		Session.Create_Connections();
#endif

		if (Session.Type == GAME_IPX) {
			Ipx.Set_Timing(MAX(TIMER_SECOND / 4, Ipx.Global_Response_Time() + 2), (unsigned int) -1, 10 * TIMER_SECOND, true);

			Ipx.Set_External_Timing(MAX(TIMER_SECOND, Ipx.Global_Response_Time() + 2), (unsigned int) -1, 10 * TIMER_SECOND);
		} else {
			if (Session.Type == GAME_INTERNET && Session.PrecalcDesiredFrameRate == 0) {
				Ipx.Set_Timing(MAX(TIMER_SECOND, Ipx.Global_Response_Time() + 2), (unsigned int) -1, 10 * TIMER_SECOND, true);
			}
		}
	}

	Call_Back();
	Hide_Mouse();

	if (!HicolorFlag) {
		Set_Palette(BlackPalette, FADE_PALETTE_MEDIUM, Call_Back);
	}

	HiddenSurface->Fill(0);
	Update_Visible_Surface(true, HiddenSurface);
	Show_Mouse();
	LogicalSurface = HiddenSurface;
	Map.Override_Mouse_Shape(MOUSE_NO_MOVE);
	Map.Revert_Mouse_Shape();

	if (!Debug_Map) {
		Map.Activate(1);
	}

	Map.Flag_To_Redraw();
	Call_Back();

	Hide_Mouse();
	FUN_0078ABF0(false, L"");

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Both fresh scenarios and restored games have their final registries here.
	if (spawn && (DumpTypesRequested || YR::Spawn::clientOptions.dumpTypes)) {
		const bool written = YR::Spawn::DumpRulesTypes();
		Trace_Startup("Export DumpRulesTypes.ini", written ? S_OK : E_FAIL);
	}
#endif
	return(true);
}

static inline HWND Child_At(HWND window, LPARAM lparam, bool screen_coordinates = false)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Non-client hit tests use screen coordinates, while button messages
	// already give a point relative to this dialog's client area.
	POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
	if (screen_coordinates && !ScreenToClient(window, &pt)) return nullptr;
#else
	POINT pt = { LOWORD(lparam), HIWORD(lparam) };
	RECT rect;
	GetWindowRect(window, &rect);
	pt.x -= rect.left;
	pt.y -= rect.top;
#endif
	return ChildWindowFromPointEx(window, pt, CWP_SKIPINVISIBLE);
}

// FUNCTION: GAMEMD 0x0052EC00
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Campaign_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Campaign_Choice_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (message == WM_INITDIALOG) {
		if (auto* pick = DialogData::Context<CampaignPick>(window))
			Campaign_Create_Controls(window, pick->Selection);
	}
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

	switch (message) {
		case WM_HSCROLL:
			if ((HWND)lparam == GetDlgItem(window, 0x50F)) {
				const char * label = DAT_00822774[HIWORD(wparam)];
				HWND item = GetDlgItem(window, 0x670);
				SendMessage(item, 0x4B2, 0, (LPARAM)StringTable::LoadString(label, NULL, "D:\\ra2mdpost\\Init.CPP", 0x4E5));
				return(0);
			}
			break;

		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case 0x686: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					auto* pick = DialogData::Context<CampaignPick>(window);
#else
					CampaignPick * pick = (CampaignPick *)GetWindowLong(window, 8);
#endif
					if (pick) {
						pick->Choice = -1;
						pick->Done = true;
						return(0);
					}
					break;
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				case 0x455:
					if (HIWORD(wparam) == LBN_SELCHANGE) Campaign_List_Update(window, true);
					else if (HIWORD(wparam) == LBN_DBLCLK) SendMessage(window, WM_COMMAND, 0x40E, 0);
					return 0;
#endif
				case 0x40E:
					if (HIWORD(wparam) == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						auto* pick = DialogData::Context<CampaignPick>(window);
#else
						CampaignPick * pick = (CampaignPick *)GetWindowLong(window, 8);
#endif
						if (pick) {
							HWND list = GetDlgItem(window, 0x455);
							if (list) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								pick->Choice = Campaign_List_Choice(list);
								if (pick->Choice == CAMPAIGN_NONE) return 0;
								ScenarioClass::WasGameSaved = false;
#else
								pick->Choice = SendMessage(list, LB_GETCURSEL, 0, 0);
#endif
								pick->Done = true;
							}
						}
						HWND item = GetDlgItem(window, 0x50F);
						if (item) {
							Options.Difficulty = SendMessage(item, 0x400, 0, 0);
							return(0);
						}
					}
					break;
			}
			break;

		case WM_NCHITTEST:
			if (DAT_00A8F7B0 == NULL) {
				HWND child = Child_At(window, lparam, true);
				if (child) {
					int id = GetDlgCtrlID(child);
					if (DAT_00A8F7A8 != id) {
						SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
						SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
						DAT_00A8F7A0 = AudioGetTime() + 500;
						DAT_00825C20 = -1;
						DAT_00A8F7A8 = 0;
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (auto icon = Campaign_Icon(window, id); icon && DAT_00A8F7A8 != id) {
						DAT_00825C20 = icon->sound;
						SendDlgItemMessage(window, id, 0x4D3, 0, 0);
						DAT_00A8F7A8 = id;
					}
#else
					if (id == 0x6EA) {
						if (DAT_00A8F7A8 != id) {
							DAT_00825C20 = DAT_00825C78;
							SendDlgItemMessage(window, id, 0x4D3, 0, 0);
							DAT_00A8F7A8 = id;
						}
					} else if (id == 0x6EC) {
						if (DAT_00A8F7A8 != id) {
							DAT_00825C20 = DAT_00825C74;
							SendDlgItemMessage(window, id, 0x4D3, 0, 0);
							DAT_00A8F7A8 = id;
						}
					} else if (id == 0x6EB) {
						if (DAT_00A8F7A8 != id) {
							DAT_00825C20 = DAT_00825C7C;
						}
						SendDlgItemMessage(window, 0x6EB, 0x4D3, 0, 0);
						DAT_00A8F7A8 = 0x6EB;
					}
#endif
				} else if (DAT_00A8F7A8) {
					SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
					SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
				}
			}
			break;

		case WM_LBUTTONDOWN: {
			HWND child = Child_At(window, lparam);
			if (child) {
				int id = GetDlgCtrlID(child);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Campaign_Icon(window, id)) {
#else
				if (id == 0x6EA || id == 0x6EC || id == 0x6EB) {
#endif
					VocClass::PlayGlobal(Rule->GUIMainButtonSound, 1.0f, 0x2000);
					DAT_00A8F7B0 = child;
					SetCapture(window);
				}
			}
			break;
		}

		case WM_LBUTTONUP: {
			HWND child = Child_At(window, lparam);
			if (child) {
				int id = GetDlgCtrlID(child);
				if (child == DAT_00A8F7B0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					auto* pick = DialogData::Context<CampaignPick>(window);
#else
					CampaignPick * pick = (CampaignPick *)GetWindowLong(window, 8);
#endif
					if (pick) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						pick->Choice = pick->Selection.Pick(id);
						pick->Done = pick->Choice != CAMPAIGN_NONE;
#else
						if (id == 0x6EA) {
							pick->Choice = CampaignClass::From_Name(DAT_00825C68);
							pick->Done = true;
						} else if (id == 0x6EC) {
							pick->Choice = CampaignClass::From_Name(DAT_00825C6C);
							pick->Done = true;
						} else if (id == 0x6EB) {
							pick->Choice = CampaignClass::From_Name(DAT_00825C70);
							pick->Done = true;
						}
#endif
						if (pick->Done) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							Trace_Startup("Campaign icon selected", pick->Choice == CAMPAIGN_NONE ? E_FAIL : S_OK);
#endif
							ScenarioClass::WasGameSaved = false;
							SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
							SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
							HWND item = GetDlgItem(window, 0x50F);
							if (item) {
								Options.Difficulty = SendMessage(item, 0x400, 0, 0);
							}
							if (DAT_00825C20 != -1) {
								DAT_00A8F300.Stop();
								VocClass::PlayGlobal(DAT_00825C20, 1.0f, 0x2000, &DAT_00A8F300);
								DAT_00825C20 = -1;
							}
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				} else if (Campaign_Icon(window, id)) {
#else
				} else if (id == 0x6EA || id == 0x6EC || id == 0x6EB) {
#endif
					if (DAT_00A8F7A8) {
						SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
						SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
					}
					SendDlgItemMessage(window, id, 0x4D5, 0, 0);
					SendDlgItemMessage(window, id, 0x4D3, 0, 0);
					DAT_00A8F7A8 = id;
				} else if (DAT_00A8F7A8) {
					SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
					SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
					DAT_00A8F7A8 = 0;
				}
			} else if (DAT_00A8F7A8) {
				SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D5, 0, 0);
				SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
				DAT_00A8F7A8 = 0;
			}
			if (GetCapture() == window) {
				ReleaseCapture();
			}
			DAT_00A8F7B0 = NULL;
			break;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// OD_SUBCLASSED runs inside RegisterWindow, before Resize_Dialogs
		// and owner-draw layout. Position controls after both have finished.
		case WM_INITDIALOG: {
#else
		case 0x497: {
			DAT_00825C74 = VocClass::FindIndex("SovietCampaignSelect");
			DAT_00825C78 = VocClass::FindIndex("AlliedCampaignSelect");
			DAT_00825C7C = VocClass::FindIndex("BootCampSelect");
#endif

			HWND list = GetDlgItem(window, 0x455);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *pick = DialogData::Context<CampaignPick>(window);
			const bool listMode = pick && list && pick->Selection.List;
			if (listMode) {
				Campaign_List_Init(window, list, pick->Selection);
#else
			if (DAT_00A8F7AD) {
				if (list) {
					for (int index = 0; index < Campaigns.Count(); index++) {
						SendMessage(list, 0x4CD, 0, (LPARAM)Campaigns[index]->Description);
					}
					SendMessage(list, LB_SETCURSEL, 0, 0);
				}
#endif
			} else {
				ShowWindow(list, SW_HIDE);
				HWND ok = GetDlgItem(window, 0x40E);
				ShowWindow(ok, SW_HIDE);
				EnableWindow(ok, FALSE);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!listMode && pick) Campaign_Buttons_Init(window, pick->Selection);
#else
			HWND icon = GetDlgItem(window, 0x7A7);
			if (icon) {
				SendMessage(icon, 0x4B2, 0, (LPARAM)StringTable::LoadString("STT:AlliedCampaignIcon", NULL, "D:\\ra2mdpost\\Init.CPP", 0x4A6));
			}
			icon = GetDlgItem(window, 0x7A8);
			if (icon) {
				SendMessage(icon, 0x4B2, 0, (LPARAM)StringTable::LoadString("STT:SovietCampaignIcon", NULL, "D:\\ra2mdpost\\Init.CPP", 0x4AB));
			}

#endif
			HWND item = GetDlgItem(window, 0x50F);
			if (item) {
				PostMessage(item, 0x4AC, 0, 0);
				PostMessage(item, 0x406, 1, 0x20000);
				PostMessage(item, 0x405, 1, Options.Difficulty);
			}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			SendDlgItemMessage(window, 0x6EA, 0x4D5, 0, 0);
			SendDlgItemMessage(window, 0x6EA, 0x4D4, 0, 0);
			SendDlgItemMessage(window, 0x6EC, 0x4D5, 0, 0);
			SendDlgItemMessage(window, 0x6EC, 0x4D4, 0, 0);
			SendDlgItemMessage(window, 0x6EB, 0x4D5, 0, 0);
			SendDlgItemMessage(window, 0x6EB, 0x4D4, 0, 0);

			item = GetDlgItem(window, 0x6EA);
			if (item) {
				PostMessage(item, 0x4D7, 0, (LPARAM)window);
			}
			item = GetDlgItem(window, 0x6EC);
			if (item) {
				PostMessage(item, 0x4D7, 0, (LPARAM)window);
				return(0);
			}
#endif
			break;
		}

		case 0x4D8:
			if (wparam == 0) {
				SendDlgItemMessage(window, DAT_00A8F7A8, 0x4D4, 0, 0);
				return(0);
			}
			break;
	}
	return(0);
}

extern CCINIClass RA2MDINI;

// FUNCTION: GAMEMD 0x0052F3F0
bool Start_Network_Session(void)
{
	if (PacketTransport != NULL) {
		delete PacketTransport;
		PacketTransport = NULL;
	}

	for (int house = 0; house < HouseTypes.Count(); house++) {
		HouseTypes[house]->Read_INI(*RuleINI);
	}

	if (PacketTransport == NULL) {
		PacketTransport = new UDPInterfaceClass;
	}

	Session.CommProtocol = COMM_PROTOCOL_MULTI_E_COMP;
	PacketTransport->Open_Socket(0);
	Ipx.Set_Timing(30, (unsigned int)-1, 600, true);
	FUN_004068E0("About to initialise the network code\n");
	bool success = Init_Network();
	PacketTransport->Start_Listening();

	memset(Session.PlayerPorts, 0, sizeof(Session.PlayerPorts));
	Session.unknown_3078 = false;
	Session.unknown_306C = false;
	Session.PacketRouterPort = 0;
	Session.unknown_306E = 0;
	Session.unknown_308C = 0;
	Session.FallbackHost = -1;
	Session.RouterResponseTime = 20;
	Session.unknown_30A0 = 0;
	Session.unknown_30A4 = 0;
	Session.unknown_30A8 = -1;
	memset(Session.ConnectionPairs, 0, sizeof(Session.ConnectionPairs));
	memset(Session.ConnectionResults, -1, sizeof(Session.ConnectionResults));
	memset(Session.unknown_2E18, 0, sizeof(Session.unknown_2E18));
	memset(Session.PlayerPortBase, 0, sizeof(Session.PlayerPortBase));
	Session.NumConnectionPairs = 0;

	if (Session.ForcePortBase) {
		Session.PortBase = Session.ForcePortBase;
	} else if (Session.unknown_3018) {
		Session.PortBase += 7;
		if (Session.PortBase >= 1950) {
			Session.PortBase = 1250;
		}
		Session.unknown_3018 = false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RawFileClass file(YR::Files::Settings());
#else
	RawFileClass file("RA2MD.INI");
#endif
	RA2MDINI.Put_Int("MultiPlayer", "PortBase", Session.PortBase, 0);
	RA2MDINI.Put_Int("MultiPlayer", "PortPool", FirewallHelper.Port, 0);
	RA2MDINI.Save(file, false);
	OwnerTalk.Reset();
	Session.NetOpen = true;
	return(success);
}

// FUNCTION: GAMEMD 0x0052F610
void Anim_Init(void)
{
	Initialize_Options();
	Set_Option(OPTION_PLAY_FROM_MIXFILE);
}

extern unsigned char DAT_00A8ED6B;
extern int DAT_00840A70;
extern int DAT_00A8F784;
extern unsigned char DAT_0089E3A0;
namespace Game { unsigned char EnableMPSyncDebug; }
extern bool DAT_00A8EDDC;
int DAT_00B77E18;
extern unsigned char DAT_008175B0;
extern unsigned char DAT_0089F978;
extern bool DAT_00A8ED64;
void __fastcall FUN_00734F50(int value);
void __fastcall FUN_00734F80(int value);
void __fastcall FUN_007B2720(int value);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_debug_keys.h"
#include "game/performance_command.h"
#include "game/extensions/placement_forms.h"
#include "game/extensions/placing_api.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/rules_session.h"
#if defined(YR_X64_DX11)
#include "game/zoom_command.h"
#include "game/extensions/control_session.h"
#include "game/extensions/companion_ui.h"
#include "game/extensions/yard_ui.h"
#endif
static YR::PerfHud::Command *fpsCommand;
#endif

// FUNCTION: GAMEMD 0x0052F620
bool Parse_Command_Line(int argc, char * argv[])
{
	Special.Init();
	Debug_Map = false;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DumpTypesRequested = false;
	NoExceptionHandler = false;
	AresDebug::AllowControl = AresDebug::Logging = false;
	YR::Spawn::commandLineWindowed.reset();
#endif

	for (int index = 1; index < argc; index++) {
		char * string = strupr(argv[index]);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (stricmp(string, "-SPAWN") == 0) {
			YR::Spawn::Enable();
			continue;
		}
		if (stricmp(string, "-DUMPTYPES") == 0) {
			DumpTypesRequested = true;
			continue;
		}
		if (GameExit::Parse_Exception_Option(string, NoExceptionHandler)) continue;
		if (AresDebug::Parse(string)) continue;
#endif
		if (stricmp("-jabber", string) == 0) {
			FUN_00734F50(1);
			continue;
		}
		if (stricmp("-str", string) == 0) {
			FUN_00734F80(1);
			continue;
		}
		if (stricmp("-nostr", string) == 0) {
			FUN_00734F80(0);
			continue;
		}
		if (stricmp("-noaudio", string) == 0) {
			DAT_00840A70 = 0;
			continue;
		}
		if (stricmp("-record", string) == 0) {
			DAT_00A8F784 = 1;
			continue;
		}
		if (stricmp("-play", string) == 0) {
			DAT_00A8F784 = 2;
			continue;
		}

		if (stricmp("/?", string) == 0 || stricmp("-?", string) == 0 || stricmp("-h", string) == 0 || stricmp("/h", string) == 0) {
			_putws(StringTable::LoadString("TXT_OPTION_HELP_01", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD56));
			_putws(StringTable::LoadString("TXT_OPTION_HELP_02", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD57));
			_putws(StringTable::LoadString("TXT_OPTION_HELP_03", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD58));
			_putws(StringTable::LoadString("TXT_OPTION_HELP_04", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD59));
			_putws(StringTable::LoadString("TXT_OPTION_HELP_05", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD5A));
			_putws(StringTable::LoadString("TXT_OPTION_HELP_06", NULL, "D:\\ra2mdpost\\Init.CPP", 0xD5B));
			return(false);
		}

		if (Obfuscate(string) == 0xD95C68A2) {
			Special.IsFromInstall = true;
			continue;
		}

		if (strstr(string, "-CD")) {
			CD::Override_Swap(true);
			CDFileClass::Set_Search_Drives(&string[3]);
			continue;
		}

		if (strstr(string, "-DESTNET")) {
			NetNumType net;
			NetNodeType node;

			int i = 0;
			char * p = strtok(string + 8, ".");
			while (p) {
				int x;
				sscanf(p, "%x", &x);
				if (i < 4) {
					net[i] = (char)x;
				} else {
					node[i-4] = (char)x;
				}
				i++;
				p = strtok(NULL, ".");
			}

			if (i >= 4) {
				Session.IsBridge = 1;
				memset(node, 0xff, 6);
				Session.BridgeNet = IPXAddressClass(net, node, 0);
			}
			continue;
		}

		if (strstr(string, "-SOCKET")) {
			unsigned short socket;
			socket = (unsigned short)(atoi(string + strlen("SOCKET")));
			socket += (unsigned short)0x4000;
			if (socket >= 0x4000 && socket < 0x8000) {
				Ipx.Set_Socket(socket);
			}
			continue;
		}

		FUN_007B2720(0);

		if (strstr(string, "-MPDEBUG")) {
			Game::EnableMPSyncDebug = true;
			Session.EnableMultiplayerDebug = true;
		}

		if (strstr(string, "-DROP=")) {
			FUN_007B2720((unsigned short)atoi(string + strlen("-DROP=")));
			continue;
		}

		if (strstr(string, "-SPEEDCONTROL")) {
			DAT_00A8EDDC = true;
		}
		if (strstr(string, "-DLINK1")) {
			DAT_00B77E18 = 1;
		}
		if (strstr(string, "-NETGEAR")) {
			DAT_00B77E18 = 2;
		}
		if (strstr(string, "-NOROUTER")) {
			Session.UsePacketRouter = false;
		}

		if (strstr(string, "-STEALTH")) {
			Session.NetStealth = true;
			continue;
		}
		if (strstr(string, "-MESSAGES")) {
			Session.NetProtect = false;
			continue;
		}
		if (strstr(string, "-ATTRACT")) {
			Session.Attract = true;
			continue;
		}

		if (isdigit(string[1])) {
			sscanf(string, "-%dX%d", &Options.ScreenWidth, &Options.ScreenHeight);
			continue;
		}
		if (strcmp(string, "-480") == 0) {
			Options.ScreenHeight = 480;
			continue;
		}
		if (strcmp(string, "-16") == 0) {
			HicolorFlag = true;
			continue;
		}
		if (stricmp(string, "-WIN") == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Spawn::commandLineWindowed = true;
#else
			WindowedMode = true;
#endif
			continue;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (stricmp(string, "-FULLSCREEN") == 0) {
			YR::Spawn::commandLineWindowed = false;
			continue;
		}
#endif

		if (strnicmp(string, "-X", strlen("-O")) == 0) {
			string += strlen("-X");
			while (*string) {
				char code = *string++;
				switch (toupper(code)) {
					case 'Q':
						DAT_00A8ED64 = true;
						break;
					default:
						_putws(StringTable::LoadString("TXT_INVALID", NULL, "D:\\ra2mdpost\\Init.CPP", 0xE94));
						return(false);
				}
			}
			continue;
		}
	}
	return(true);
}

void __fastcall Fill_Surface_Rect(Surface * surface, Rect const * rect, bool flag);

extern RandomStraw CryptRandom;
int __fastcall FUN_0053E720(void);

extern int DAT_00A8ED98;
// FUNCTION: GAMEMD 0x0052FC20
void Init_Random(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A loaded scenario already owns the generator at the saved frame.
	if (Session.LoadGame) return;
#endif
	FUN_004068E0("Init random number\n");
	if (Session.LoadGame || Session.Play || FUN_0053E720()) {
		Scen->RandomNumber = Seed;
		NonCriticalRandomNumber = Seed;
		FUN_004068E0("Seed is %08x\n", Seed);
		return;
	}

	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		SYSTEMTIME t;
		GetSystemTime(&t);
		CryptRandom.Seed_Byte(t.wMilliseconds);
		CryptRandom.Seed_Bit(t.wSecond);
		CryptRandom.Seed_Bit(t.wSecond>>1);
		CryptRandom.Seed_Bit(t.wSecond>>2);
		CryptRandom.Seed_Bit(t.wSecond>>3);
		CryptRandom.Seed_Bit(t.wSecond>>4);
		CryptRandom.Seed_Bit(t.wMinute);
		CryptRandom.Seed_Bit(t.wMinute>>1);
		CryptRandom.Seed_Bit(t.wMinute>>2);
		CryptRandom.Seed_Bit(t.wMinute>>3);
		CryptRandom.Seed_Bit(t.wMinute>>4);
		CryptRandom.Seed_Bit(t.wHour);
		CryptRandom.Seed_Bit(t.wDay);
		CryptRandom.Seed_Bit(t.wDayOfWeek);
		CryptRandom.Seed_Bit(t.wMonth);
		CryptRandom.Seed_Bit(t.wYear);

		if (CustomSeed != 0) {
			Seed = CustomSeed;
		} else {
			CryptRandom.Get(&Seed, sizeof(Seed));
			Seed = GetTickCount();
		}
	}

	FUN_004068E0("Seed is %08x\n", Seed);
	Scen->RandomNumber = Seed;
	NonCriticalRandomNumber = Seed;
}

// FUNCTION: GAMEMD 0x0052FEC0
void __fastcall Darken_Surface(Surface * surface, bool flag)
{
	if (surface == NULL) {
		surface = HiddenSurface;
	}
	surface->Fill(0);
	int width = surface->Get_Width();
	int height = surface->Get_Height();
	Rect rect(0, 0, width, height);
	BSurface * image = new BSurface(width, height, 2);
	Fill_Surface_Rect(image, &rect, 0);
	surface->Blit_From(*image, false, true);
	delete image;
	if (flag) {
#if defined(YR_X64_DX11)
		if (surface == HiddenSurface) YR::Display::Pause_Shell_Backdrop();
#endif
		Update_Visible_Surface(false, surface);
	}
}

// FUNCTION: GAMEMD 0x0052FF90
void Load_Title_Page(const char * name, bool visible)
{
	HiddenSurface->Fill(0);
	Load_Title_Screen(name, HiddenSurface, &CCPalette);
	if (visible)
		Update_Visible_Surface(true, HiddenSurface);
}

// FUNCTION: GAMEMD 0x0052FFD0
void Blank_Hidden_Surface(bool visible)
{
	HiddenSurface->Fill(0);
	if (visible)
		Update_Visible_Surface(true, HiddenSurface);
}

// FUNCTION: GAMEMD 0x00530000
bool Init_Expansion_Files(void)
{
	HANDLE handle;
	WIN32_FIND_DATA ff;
	MFCD * ptr;

	handle = FindFirstFile("ECACHE*.MIX", &ff);
	while (handle != INVALID_HANDLE_VALUE) {
		if ((ff.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_TEMPORARY)) == 0) {
			ptr = new MFCD(ff.cFileName, &FastKey);
			if (ptr != NULL) {
				ExpandMix.Add(ptr);
				ptr->Cache();
			}
		}
		if (FindNextFile(handle, &ff) == false) {
			break;
		}
	}
	if (handle != INVALID_HANDLE_VALUE) {
		FindClose(handle);
	}

	handle = FindFirstFile("ELOCAL*.MIX", &ff);
	while (handle != INVALID_HANDLE_VALUE) {
		if ((ff.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_TEMPORARY)) == 0) {
			ptr = new MFCD(ff.cFileName, &FastKey);
			if (ptr != NULL) {
				ExpandMix.Add(ptr);
			}
		}
		if (FindNextFile(handle, &ff) == false) {
			break;
		}
	}
	if (handle != INVALID_HANDLE_VALUE) {
		FindClose(handle);
	}
	return(true);
}

MFCD * DAT_00884DF8;
MFCD * DAT_00884DFC;
MFCD * DAT_00884E48;
MFCD * DAT_00884E4C;
MFCD * DAT_00884E50;
MFCD * DAT_00884E54;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
MixFileClass* YR::Spawn::OpenClientMix(bool spawned)
{
	if (!spawned || !RawFileClass("CNCNET.MIX").Is_Available()) return nullptr;
	auto* mix = new MFCD("CNCNET.MIX", &FastKey);
	if (mix->Is_Valid()) return mix;
	delete mix;
	return nullptr;
}

void Load_Modern_Expansion_Mixfiles()
{
	auto mount = [](const char* name) {
		auto* expand = new MFCD(name, &FastKey);
		ExpandMix.Add(expand);
		DebugStringNoPrefix(" %s", name);
	};
	// First archive wins. Use the normal expansion lifetime for client files.
	if (auto* client = YR::Spawn::OpenClientMix(YR::Spawn::Enabled())) {
		if (ExpandMix.Add(client)) DebugStringNoPrefix(" CNCNET.MIX");
		else delete client;
	}
	char suffix[3]{}, client[64]{};
	const bool custom = YR::Spawn::ReadAssetSuffix(suffix);
	if (custom) sprintf_s(client, "EXPAND%s%%02d.MIX", suffix);
	YR::Files::MountExpansions(YR::Files::startup, custom ? client : nullptr, mount,
		[](const char* name) { return RawFileClass(name).Is_Available(); },
		[&] { YR::Spawn::ResolveClientAssets(suffix); });
	YR::Spawn::ResolveStartupAssets(true);
}
#endif
// FUNCTION: GAMEMD 0x005301A0
bool Init_Bootstrap_Mixfiles(void)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int index;
	char name[64];
	MFCD * expand;
#endif
	DiskID temp;

	temp = CD::Get_Required_Disk();
	CD::Set_Required_Disk(DISK_LOCAL);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	for (index = 99; index >= 0; index--) {
		sprintf(name, "EXPANDMD%02d.MIX", index);
		if (RawFileClass(name).Is_Available()) {
			expand = new MFCD(name, &FastKey);
			if (expand != NULL) {
				ExpandMix.Add(expand);
				DebugStringNoPrefix(" %s", name);
			}
		}
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* gameArchive = YR::Spawn::ReadName(YR_NAME_GAME_MIX);
#else
	const char* gameArchive = "RA2MD.MIX";
#endif
	DAT_00884DF8 = new MFCD(gameArchive, &FastKey);
	if (DAT_00884DF8 == NULL) {
		return(false);
	}
	DAT_00884DFC = new MFCD("RA2.MIX", &FastKey);
	if (DAT_00884DFC == NULL) {
		return(false);
	}

	DebugStringNoPrefix(" CACHE.MIX");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* cacheArchive = YR::Spawn::ReadName(YR_NAME_CACHE_MIX);
#else
	const char* cacheArchive = "CACHEMD.MIX";
#endif
	DAT_00884E48 = new MFCD(cacheArchive, &FastKey);
	if ((DAT_00884E48 == NULL) || (MFCD::Cache(cacheArchive) == false)) {
		return(false);
	}

	DebugStringNoPrefix(" CACHE.MIX");
	DAT_00884E4C = new MFCD("CACHE.MIX", &FastKey);
	if ((DAT_00884E4C == NULL) || (MFCD::Cache("CACHE.MIX") == false)) {
		return(false);
	}

	DebugStringNoPrefix(" CACHE.MIX");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* localArchive = YR::Spawn::ReadName(YR_NAME_LOCAL_MIX);
#else
	const char* localArchive = "LOCALMD.MIX";
#endif
	DAT_00884E50 = new MFCD(localArchive, &FastKey);
	if (DAT_00884E50 == NULL) {
		return(false);
	}
	DAT_00884E54 = new MFCD("LOCAL.MIX", &FastKey);
	if (DAT_00884E54 == NULL) {
		return(false);
	}

	DebugStringNoPrefix(" LOCAL.MIX");
	CD::Set_Required_Disk(temp);
	return(true);
}

MFCD * DAT_00884E38;
MFCD * DAT_00884E3C;
MFCD * DAT_00884E40;
MFCD * DAT_00884E44;
MFCD * DAT_00884E18;
MFCD * DAT_00884E14;
MFCD * DAT_00884E28;
MFCD * DAT_00884E24;
MFCD * DAT_00884E60;
MFCD * DAT_00884E64;
MFCD * DAT_00884DD8;
extern MFCD * DAT_0087E738;
MFCD * DAT_00884E2C;
extern DynamicVectorClass<MFCD *> ExpandSideMix;
extern DynamicVectorClass<MFCD *> MoviesMixLocal;

#include "filesystem.h"

unsigned char * FileSystem::GRFXTXT_PAL;
SHPStruct * FileSystem::GRFXTXT_SHP;
ConvertClass * FileSystem::GRFXTXT_Convert;

// FUNCTION: GAMEMD 0x00530460
bool Init_Secondary_Mixfiles(void)
{
	char name[260];
	int cd;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* conqArchive = YR::Spawn::ReadName(YR_NAME_CONQ_MIX);
#else
	const char* conqArchive = "CONQMD.MIX";
#endif
	if (CCFileClass(conqArchive).Is_Available()) {
		DAT_00884E38 = new MFCD(conqArchive, &FastKey);
	}
	DebugStringNoPrefix(" %s", conqArchive);
	if (DAT_00884E38 == NULL) return false;

	if (DAT_00884E18 != NULL) {
		delete DAT_00884E18;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* generArchive = YR::Spawn::ReadName(YR_NAME_GENER_MIX);
#else
	const char* generArchive = "GENERMD.MIX";
#endif
	DAT_00884E18 = new MFCD(generArchive, &FastKey);
	DAT_00884E18->Cache();
	if (DAT_00884E14 != NULL) {
		delete DAT_00884E14;
	}
	DAT_00884E14 = new MFCD("GENERIC.MIX", &FastKey);
	DAT_00884E14->Cache();
	if (DAT_00884E28 != NULL) {
		delete DAT_00884E28;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* isogenArchive = YR::Spawn::ReadName(YR_NAME_ISOGEN_MIX);
#else
	const char* isogenArchive = "ISOGENMD.MIX";
#endif
	DAT_00884E28 = new MFCD(isogenArchive, &FastKey);
	if (DAT_00884E24 != NULL) {
		delete DAT_00884E24;
	}
	DAT_00884E24 = new MFCD("ISOGEN.MIX", &FastKey);

	if (CCFileClass("CONQUER.MIX").Is_Available()) {
		DAT_00884E3C = new MFCD("CONQUER.MIX", &FastKey);
	}
	DebugStringNoPrefix(" CONQUER.MIX");
	if (DAT_00884E3C == NULL) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* cameoArchive = YR::Spawn::ReadName(YR_NAME_CAMEO_MIX);
#else
	const char* cameoArchive = "CAMEOMD.MIX";
#endif
	if (CCFileClass(cameoArchive).Is_Available()) {
		DAT_00884E40 = new MFCD(cameoArchive, &FastKey);
	}
	DebugStringNoPrefix(" %s", cameoArchive);
	if (DAT_00884E40 == NULL) return false;
	if (CCFileClass("CAMEO.MIX").Is_Available()) {
		DAT_00884E44 = new MFCD("CAMEO.MIX", &FastKey);
	}
	DebugStringNoPrefix(" CAMEO.MIX");
	if (DAT_00884E44 == NULL) return false;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	cd = CD::Is_Override_Swap() ? 0 : CD::Get_Current_Disk(60) + 1;
#else
	cd = CD::Get_Current_Disk(60) + 1;
#endif
	if (CD::Is_Override_Swap() == true) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		strcpy_s(name, YR::Spawn::Assets().mapsPattern);
#else
		strcpy(name, "MAPSMD*.MIX");
#endif
		if (CDFileClass::Find_First_File(name) == true) {
			DebugStringNoPrefix(" %s", name);
			DAT_00884E60 = new MFCD(name, &FastKey);
			while (CDFileClass::Find_Next_File(name) == true) {
				DebugStringNoPrefix(" %s", name);
				MFCD * mix = new MFCD(name, &FastKey);
				if (mix != NULL) {
					ExpandSideMix.Add(mix);
				}
			}
			CDFileClass::Find_Close();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		else if (YR::Files::startup.AllowDefault(YR_NAME_MAPS)) {
#else
		else {
#endif
			strcpy(name, "MAPS*.MIX");
			if (CDFileClass::Find_First_File(name) == true) {
				DebugStringNoPrefix(" %s", name);
				DAT_00884E64 = new MFCD(name, &FastKey);
				while (CDFileClass::Find_Next_File(name) == true) {
					DebugStringNoPrefix(" %s", name);
					MFCD * mix = new MFCD(name, &FastKey);
					if (mix != NULL) {
						ExpandSideMix.Add(mix);
					}
				}
				CDFileClass::Find_Close();
			}
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Files::DiscName(name, YR::Spawn::Assets().maps, cd);
#else
		sprintf(name, "MAPSMD%02d.MIX", cd);
#endif
		if (CCFileClass(name).Is_Available()) {
			DAT_00884E60 = new MFCD(name, &FastKey);
		}
		DebugStringNoPrefix(" %s", name);
		sprintf(name, "MAPS%02d.MIX", cd);
		if (CCFileClass(name).Is_Available()) {
			DAT_00884E64 = new MFCD(name, &FastKey);
		}
		DebugStringNoPrefix(" %s", name);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DAT_00884E60 == NULL && !CD::Is_Override_Swap()) return false;
#else
	if (DAT_00884E60 == NULL) return false;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto& assets = YR::Spawn::Assets();
	if (CCFileClass(assets.multi).Is_Available()) {
		DAT_00884DD8 = new MFCD(assets.multi, &FastKey);
	}
	DebugStringNoPrefix(" %s", assets.multi);
	if (DAT_00884DD8 == NULL) return false;

	if (CCFileClass(assets.music).Is_Available()) {
		FUN_004068E0("     Initializing %s\n", assets.music);
		ScoresMix = new MFCD(assets.music, &FastKey);
#else
	if (CCFileClass("MULTIMD.MIX").Is_Available()) {
		DAT_00884DD8 = new MFCD("MULTIMD.MIX", &FastKey);
	}
	DebugStringNoPrefix(" MULTIMD.MIX");
	if (DAT_00884DD8 == NULL) return false;

	if (CCFileClass("THEMEMD.MIX").Is_Available()) {
		FUN_004068E0("     Initializing ThemesMD.MIX\n");
		ScoresMix = new MFCD("THEMEMD.MIX", &FastKey);
#endif
	} else if (CCFileClass("THEME.MIX").Is_Available()) {
		FUN_004068E0("     Initializing Themes.MIX\n");
		ScoresMix = new MFCD("THEME.MIX", &FastKey);
	}
	DebugStringNoPrefix(" THEME.MIX");
	ScoresPresent = true;
	Theme.Scan();

	if (CD::Is_Override_Swap() == true) {
		strcpy(name, "MOVMD*.MIX");
		if (RawFileClass("MOVIES01.MIX").Is_Available()) {
			strcpy(name, "MOVIES*.MIX");
		}
		if (RawFileClass("MIXFILES\\MOVIES01.MIX").Is_Available()) {
			strcpy(name, "MIXFILES\\MOVIES*.MIX");
		}
		if (RawFileClass("MOVMD01.MIX").Is_Available()) {
			strcpy(name, "MOVMD*.MIX");
		}
		if (RawFileClass("MIXFILES\\MOVMD01.MIX").Is_Available()) {
			strcpy(name, "MIXFILES\\MOVMD*.MIX");
		}
		if (RawFileClass("MOVMD03.MIX").Is_Available()) {
			strcpy(name, "MOVMD*.MIX");
		}
		if (RawFileClass("MIXFILES\\MOVMD03.MIX").Is_Available()) {
			strcpy(name, "MIXFILES\\MOVMD*.MIX");
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (assets.moviesPattern[0]) strcpy_s(name, assets.moviesPattern);
#endif
		if (CDFileClass::Find_First_File(name) == true) {
			DebugStringNoPrefix(" %s", name);
			DAT_00884E2C = new MFCD(name, &FastKey);
			while (CDFileClass::Find_Next_File(name) == true) {
				DebugStringNoPrefix(" %s", name);
				MFCD * mix = new MFCD(name, &FastKey);
				if (mix != NULL) {
					MoviesMixLocal.Add(mix);
				}
			}
			CDFileClass::Find_Close();
		} else {
			strcpy(name, "MOVIES*.MIX");
			if (CDFileClass::Find_First_File(name) == true) {
				DebugStringNoPrefix(" %s", name);
				DAT_00884E2C = new MFCD(name, &FastKey);
				while (CDFileClass::Find_Next_File(name) == true) {
					DebugStringNoPrefix(" %s", name);
					MFCD * mix = new MFCD(name, &FastKey);
					if (mix != NULL) {
						MoviesMixLocal.Add(mix);
					}
				}
				CDFileClass::Find_Close();
			}
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Files::DiscName(name, YR::Spawn::Assets().movies, cd);
#else
		sprintf(name, "MOVMD%02d.MIX", cd);
#endif
		if (CCFileClass(name).Is_Available()) {
			DAT_00884E2C = new MFCD(name, &FastKey);
		} else {
			sprintf(name, "MOVIES%02d.MIX", cd);
			if (CCFileClass(name).Is_Available()) {
				DAT_00884E2C = new MFCD(name, &FastKey);
			}
		}
		DebugStringNoPrefix(" %s", name);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CD::Is_Override_Swap()) return true;
#endif
	return DAT_00884E2C ? true : false;
}


extern VoxelDataStruct DropPodVoxel;

static bool Init_One_Time_Systems(void)
{
	Call_Back();

	Map.One_Time();
	Options.One_Time();
	Session.One_Time();
	ObjectTypeClass::One_Time();
	BuildingTypeClass::One_Time();
	ObjectTypeClass::One_Time();
	ObjectTypeClass::One_Time();
	ObjectTypeClass::One_Time();
	UnitTypeClass::One_Time();
	ObjectTypeClass::One_Time();
	ObjectTypeClass::One_Time();
	AircraftTypeClass::One_Time();
	HouseClass::One_Time();
	SpotLightClass::One_Time();
	IonBlastClass::One_Time();

	CCFileClass dropvxl("DPOD.VXL");
	DropPodVoxel.VoxLib = new VoxelLibrary(dropvxl);
	if (DropPodVoxel.VoxLib == NULL) {
		FUN_004068E0("Failed to create VoxLib!\n");
		return(false);
	}

	CCFileClass dropmot("DPOD.HVA");
	DropPodVoxel.MotLib = new MotionLibrary(dropmot);
	if (DropPodVoxel.MotLib == NULL) {
		FUN_004068E0("Failed to create MotLib!\n");
		return(false);
	}

	return(true);
}

#include "bitfont.h"
#include "draw.h"




static ShapeSet const * Load_Mouse_Shapes(bool & allocated)
{
	return static_cast<ShapeSet const *>(FileSystem::LoadWholeFileEx("MOUSE.SHA", allocated));
}

// FUNCTION: GAMEMD 0x005312A0
void FUN_005312A0(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Rect bounds = HiddenSurface->Get_Rect();
#if defined(YR_X64_DX11)
	using namespace YR::Display;
	const bool gpu = !TacticalActive && !Map.ScreenX && !Map.ScreenY
		&& (!TacticalMap || TacticalMap->ZoomFactor == 1.0)
		&& VisibleSurface && VisibleSurface->Get_Rect() == bounds
		&& Begin_Game_Page(PageType::Startup, bounds.Width, bounds.Height);
	PageCapture capture(HiddenSurface, gpu ? &gamePage.background : nullptr);
	if (gpu) Page_Box(*capture.list, bounds, 0);
	else
#endif
	HiddenSurface->Fill(0);
	CCFileClass palette_file("GLSMD.PAL");
	unsigned char colors[256 * 3];
	if (palette_file.Open(FileClass::READ) && palette_file.Read(colors, sizeof(colors)) == sizeof(colors)) {
		const SHPStruct * shape = nullptr;
		if (bounds.Width == 640) {
			shape = static_cast<const SHPStruct *>(FileSystem::LoadFile("GLSSMD.SHP", true));
		}
		if (!shape) {
			shape = static_cast<const SHPStruct *>(FileSystem::LoadFile("GLSLMD.SHP", true));
		}
		if (shape && shape->Get_Count() > 0 && shape->Get_Width() > 0 && shape->Get_Height() > 0) {
			for (auto & channel : colors) channel <<= 2;
			PaletteClass palette(colors);
			ConvertClass convert(palette, GamePalette, *HiddenSurface, 1, false);
			Point2D position((bounds.Width - shape->Get_Width()) / 2, (bounds.Height - shape->Get_Height()) / 2);
#if defined(YR_X64_DX11)
			if (!capture.list || !Page_Shape(*capture.list, convert, const_cast<SHPStruct*>(shape), position, bounds)) {
				if (capture.list) Fall_Back_Page(*HiddenSurface);
#endif
			Draw_Shape(*HiddenSurface, convert, reinterpret_cast<const ShapeSet *>(shape), 0, position, bounds);
#if defined(YR_X64_DX11)
			}
#endif
		}
	}
#else
	CCFileClass file("GLSMD.PAL");
	PaletteClass * pal = NULL;
	SHPStruct * shp = NULL;
	ConvertClass * convert = NULL;

	if (file.Is_Available()) {
		pal = (PaletteClass *)Load_Alloc_Data(file);
		file.Close();
		for (int index = 0; index < 256; index++) {
			(*pal)[index] = RGBClass(
				(unsigned char)((*pal)[index].Get_Red() << 2),
				(unsigned char)((*pal)[index].Get_Green() << 2),
				(unsigned char)((*pal)[index].Get_Blue() << 2));
		}
		if (pal != NULL) {
			convert = new ConvertClass(*pal, GamePalette, *VisibleSurface, 1, false);
			if (convert != NULL) {
				shp = (SHPStruct *)FileSystem::LoadFile(VideoModeWidth == 640 ? "GLSSMD.SHP" : "GLSLMD.SHP", false);
			}
		}
	}

	RECT client;
	GetClientRect(MainWindow, &client);
	Rect bounds(0, 0, client.right - client.left, client.bottom - client.top);
	if (shp != NULL) {
		Point2D pt((bounds.Width - shp->Get_Width()) / 2, (bounds.Height - shp->Get_Height()) / 2);
		Draw_Shape(*HiddenSurface, *convert, (ShapeSet *)shp, 0, pt, bounds);
	}
#endif

	Point2D textpt;
	wchar_t const * text = StringTable::LoadString("TXT_COPYRIGHT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1342);
	BitFont * font = Font_From_TPF((TextPrintType)0x16);
	textpt.X = 0;
	textpt.Y = bounds.Height - 40;
	if (font) {
		textpt.X = bounds.Width - font->String_Pixel_Width(text, 0) - 10;
	}
	Fancy_Text_Print_Wide(text, HiddenSurface, &bounds, &textpt, 0xFFFF, 0, (TextPrintType)0x16);

	text = StringTable::LoadString("GUI:WWBrand", NULL, "D:\\ra2mdpost\\Init.CPP", 0x134D);
	if (font) {
		textpt.X = bounds.Width - font->String_Pixel_Width(text, 0) - 10;
		textpt.Y = textpt.Y + font->field_1C + 3;
	}
	Fancy_Text_Print_Wide(text, HiddenSurface, &bounds, &textpt, 0xFFFF, 0, (TextPrintType)0x16);

	text = StringTable::LoadString("GUI:LoadingEx", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1357);
	textpt.X = 10;
	textpt.Y = 10;
	Fancy_Text_Print_Wide(text, HiddenSurface, &bounds, &textpt, 0xFFFF, 0, (TextPrintType)0x16);

	text = StringTable::LoadString("GUI:TradeMarkTop", NULL, "D:\\ra2mdpost\\Init.CPP", 0x135E);
	textpt.X = 10;
	textpt.Y = bounds.Height - 40;
	Fancy_Text_Print_Wide(text, HiddenSurface, &bounds, &textpt, 0xFFFF, 0, (TextPrintType)0x16);

	text = StringTable::LoadString("GUI:TradeMarkBottom", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1365);
	textpt.X = 10;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	textpt.Y += font ? font->field_1C + 3 : 3;
#else
	textpt.Y = textpt.Y + font->field_1C + 3;
#endif
	Fancy_Text_Print_Wide(text, HiddenSurface, &bounds, &textpt, 0xFFFF, 0, (TextPrintType)0x16);

#if defined(YR_X64_DX11)
	const bool submitted = capture.list && Show_Game_Page();
	if (!submitted && capture.list) Fall_Back_Page(*HiddenSurface);
	capture.list = nullptr;
	if (!submitted)
#endif
	Update_Visible_Surface(true, HiddenSurface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	static_cast<DSurface *>(VisibleSurface)->Present_Window_Frame();
#endif
	DAT_00A8F788 = AudioGetTime() + 5000;

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (pal != NULL) {
		delete pal;
	}
	if (shp != NULL) {
		delete shp;
	}
	if (convert != NULL) {
		delete convert;
	}
#endif
}

// FUNCTION: GAMEMD 0x00531680
bool Init_Bulk_Data(void)
{
	if (DAT_00884E38 == NULL || !DAT_00884E38->Cache()) {
		return(false);
	}
	if (DAT_00884E3C == NULL || !DAT_00884E3C->Cache()) {
		return(false);
	}
	if (DAT_00884E40 == NULL || !DAT_00884E40->Cache()) {
		return(false);
	}
	if (DAT_00884E44 == NULL || !DAT_00884E44->Cache()) {
		return(false);
	}

	Call_Back();
	return(Init_One_Time_Systems());
}

int DAT_00A8EC90;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// RECORD.BIN embeds full EventClass images. A previous image has the same
// size but no power stamp. Validate the whole header before applying settings.
constexpr unsigned RecordingMagic = 0x34365259u; // YR64
struct RecordingHeader {
	unsigned magic;
	std::int32_t protocol;
	unsigned size;
	YR::Recording::Stamp rules;
	int gameType, buildLevel, seed, scenario;
	char name[sizeof(Scen->ScenarioName)];
	int extra;
	unsigned special;
	unsigned char options[sizeof(OptionsClass)];
};
RecordingHeader previousRecordingSettings{};

RecordingHeader Recording_Settings()
{
	RecordingHeader header{RecordingMagic, NetworkProtocol::Version, sizeof(RecordingHeader),
		YR::Recording::Encode(GameExtensions::TechnoRules()), int(Session.Type), BuildLevel, Seed, Scen->Scenario};
	memcpy(header.name, Scen->ScenarioName, sizeof(header.name));
	header.extra = DAT_00A8EC90;
	memcpy(&header.special, &Special, sizeof(header.special));
	memcpy(header.options, &Options, sizeof(header.options));
	return header;
}

void Apply_Recording(const RecordingHeader& header)
{
	BuildLevel = header.buildLevel;
	Seed = header.seed;
	Scen->Scenario = header.scenario;
	memcpy(Scen->ScenarioName, header.name, sizeof(header.name));
	DAT_00A8EC90 = header.extra;
	memcpy(&Special, &header.special, sizeof(header.special));
	memcpy(&Options, header.options, sizeof(header.options));
}
}

static void Reject_Recording()
{
	// Only the scenario reader can check the final rules. A late rejection
	// must not install the recording's options in the next menu or match.
	Session.RecordFile.Close();
	Session.Play = false;
	YR::Recording::Reset();
	if (previousRecordingSettings.magic == RecordingMagic)
		Apply_Recording(previousRecordingSettings);
	previousRecordingSettings = {};
	FUN_004068E0("Recording scenario or rule verification failed.\n");
}
#endif

// FUNCTION: GAMEMD 0x005318C0
bool Save_Recording_Values(CCFileClass & file)
{
	FUN_004068E0("Saving recording values for scenario : %s\n", Scen->ScenarioName);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto header = Recording_Settings();
	if ((GameExtensions::TechnoPolicy::Available() && header.rules.semantics == 0) ||
		file.Write(&header, sizeof(header)) != sizeof(header)) {
		file.Close();
		return false;
	}
#else
	file.Write(&BuildLevel, sizeof(BuildLevel));
	file.Write(&Seed, sizeof(Seed));
	file.Write(&Scen->Scenario, sizeof(Scen->Scenario));
	file.Write(Scen->ScenarioName, sizeof(Scen->ScenarioName));
	file.Write(&DAT_00A8EC90, sizeof(DAT_00A8EC90));
	file.Write(&Special, 4);
	file.Write(&Options, sizeof(OptionsClass));
#endif
	return(true);
}

// FUNCTION: GAMEMD 0x00531960
bool Load_Recording_Values(CCFileClass & file)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RecordingHeader header;
	YR::Recording::Reset();
	previousRecordingSettings = {};
	if (file.Read(&header, sizeof(header)) != sizeof(header) || header.magic != RecordingMagic ||
		header.protocol != NetworkProtocol::Version || header.size != sizeof(header) ||
		header.gameType != int(Session.Type) || !memchr(header.name, 0, sizeof(header.name)) ||
		!YR::Recording::PreparePlayback(header.rules, GameExtensions::TechnoPolicy::Capabilities())) {
		file.Close();
		return false;
	}
	previousRecordingSettings = Recording_Settings();
	Apply_Recording(header);
#else
	file.Read(&BuildLevel, sizeof(BuildLevel));
	file.Read(&Seed, sizeof(Seed));
	file.Read(&Scen->Scenario, sizeof(Scen->Scenario));
	file.Read(Scen->ScenarioName, sizeof(Scen->ScenarioName));
	file.Read(&DAT_00A8EC90, sizeof(DAT_00A8EC90));
	file.Read(&Special, 4);
	file.Read(&Options, sizeof(OptionsClass));
#endif
	FUN_004068E0("Loaded recording values for scenario : %s\n", Scen->ScenarioName);
	return(true);
}

char DAT_00A8F314[128];
char DAT_00A8F4A0[128];
char DAT_00A8F420[128];
char DAT_00A8F520[128];
char DAT_00A8F394[128];

// FUNCTION: GAMEMD 0x00531A00
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Version_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Version_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	HWND handle;
	int * res;
	char buffer[256];
	char build_date[128];
	char build_number[128];
	char build_by[128];
	int cpu_type;
	bool mmx;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, IDCANCEL)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = DialogData::Context<int>(window);
	if (message == WM_COMMAND && !res) return FALSE;
#else
	res = (int *)GetWindowLong(window, 8);
#endif

	switch (message) {
		case 0x497:
			handle = GetDlgItem(window, 0x5B5);
			SendMessage(handle, 0x4CD, 0, (LPARAM)StringTable::LoadString("TXT_SHORT_TITLE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1630));

			sprintf(buffer, "Version %s", Version_Name());
			SendMessage(handle, 0x4C8, 0, (LPARAM)buffer);

			sprintf(buffer, "Internal Version %s", VerNum.Version_Name());
			SendMessage(handle, 0x4C8, 0, (LPARAM)buffer);

			build_date[0] = 0;
			Build_Date_String(build_date, sizeof(build_date));
			sprintf(buffer, "Release Build: %s by %s - %s", Build_Number_String(build_number, sizeof(build_number)), Build_By_String(build_by, sizeof(build_by)), build_date);
			SendMessage(handle, 0x4C8, 0, (LPARAM)buffer);

			cpu_type = 5;
			mmx = false;
			SendMessage(handle, 0x4C8, 0, (LPARAM)DAT_00A8F314);
			SendMessage(handle, 0x4C8, 0, (LPARAM)DAT_00A8F4A0);
			SendMessage(handle, 0x4C8, 0, (LPARAM)DAT_00A8F420);
			SendMessage(handle, 0x4C8, 0, (LPARAM)DAT_00A8F520);
			SendMessage(handle, 0x4C8, 0, (LPARAM)DAT_00A8F394);
			Get_CPU_Type(cpu_type, mmx, NULL, 0);
			sprintf(buffer, "MMX %s, Vendor: %s", mmx ? "Yes" : "No", "Not available");
			SendMessage(handle, 0x4C8, 0, (LPARAM)buffer);

			Get_Language_Version(buffer);
			SendMessage(handle, 0x4C8, 0, (LPARAM)buffer);
			break;

		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case IDCANCEL:
				case IDOK:
					*res = LOWORD(wparam);
					break;
			}
			break;
	}
	return(FALSE);
}


namespace UI {
	HWND __fastcall BeginDialog(int id, DLGPROC proc, int extra);
	void __fastcall EndDialog(HWND window);
}

// FUNCTION: GAMEMD 0x00531C30
void Version_Dialog(void)
{
	HWND dialog;
	int res = 0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	dialog = UI::BeginDialogWithContext(0xD4, Version_Dialog_Proc, 0, &res);
	if (dialog != nullptr) {
#else
	dialog = UI::BeginDialog(0xD4, (DLGPROC)Version_Dialog_Proc, 0);
	if (dialog != NULL) {
		SetWindowLong(dialog, DWL_USER, (LONG)&res);
#endif
		OwnerDraw::Display_Dialog(dialog);

		while (res == 0) {
			if (UI::Updated() == true) {
				break;
			}
			Title_Screen_Restore();
		}
		UI::EndDialog(dialog);
	}
}

char DAT_00A8F7B8[32];
void __fastcall FUN_0052B9B0(HWND dialog);

static bool Cheat_Key_Process(char chr)
{
	if (!isalnum(chr) || chr == '~') {
		memset(DAT_00A8F7B8, 0, sizeof(DAT_00A8F7B8));
		return(false);
	}

	char tmp[2];
	tmp[0] = chr;
	tmp[1] = 0;
	DebugStringNoPrefix(tmp);

	int len = strlen(DAT_00A8F7B8);
	if (len >= (int)sizeof(DAT_00A8F7B8) - 1) {
		len = 0;
		DAT_00A8F7B8[0] = 0;
	}
	DAT_00A8F7B8[len] = toupper(chr);

	for (int c = 0; c < 4; c++) {
		if (strstr(DAT_00A8F7B8, OriginalCheats[c].CheatString) != NULL) {
			*OriginalCheats[c].State = !(*OriginalCheats[c].State);
			memset(DAT_00A8F7B8, 0, sizeof(DAT_00A8F7B8));
			return(true);
		}
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Main_Menu_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK Main_Menu_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif

// FUNCTION: GAMEMD 0x00531CC0
int Main_Menu(unsigned int timeout)
{
	HWND dialog;
	int retval = 0x12;

	CD::Set_Required_Disk(DISK_ANY);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	dialog = UI::BeginDialogWithContext(0xE2, Main_Menu_Dialog_Proc, 0, &retval);
	if (dialog != nullptr) {
#else
	dialog = UI::BeginDialog(0xE2, (DLGPROC)Main_Menu_Dialog_Proc, 0);
	if (dialog != NULL) {
		SetWindowLong(dialog, DWL_USER, (LONG)&retval);
#endif
		Center_Window_Within_Window(dialog, MainWindow);
		OwnerDraw::Display_Dialog(dialog);
		SetFocus(MainWindow);

		FUN_0052B9B0(dialog);

		do {
			if (UI::Updated()) {
				retval = 7;
			}
			Title_Screen_Restore();

			if (Keyboard->Check()) {
				int input = Keyboard->Get();
				if ((input & 0x800) == 0) {
					if (Cheat_Key_Process((char)input) == true) {
						VocClass::PlayGlobal(Rule->OptionsChanged, 1.0f, 0x2000);
						Title_Screen_Restore(true);
					}
				}
			}
		} while (retval == 0x12);

		UI::EndDialog(dialog);

		SYSTEMTIME t;
		GetSystemTime(&t);
		CryptRandom.Seed_Byte(t.wMilliseconds);
	} else {
		retval = 7;
	}

	SetFocus(MainWindow);
	return(retval);
}

// FUNCTION: GAMEMD 0x00531F60
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Main_Menu_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Main_Menu_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	int * res;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x3EE)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return(rc);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = DialogData::Context<int>(window);
	if (message == WM_COMMAND && !res) return FALSE;
	if (Customize_Menu(window, message, wparam, res, MainButtons)) return TRUE;
#else
	res = (int *)GetWindowLong(window, DWL_USER);
#endif

	switch (message) {
		case 0x497: {
			HWND control = GetDlgItem(window, 0x71D);
			wchar_t text[128];
			swprintf(text, L"%s %s", StringTable::LoadString("GUI:Version", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1757), Narrow_To_Wide(VerNum.Version_Name()));
			SendMessage(control, 0x4B2, 0, (LPARAM)text);
		}
		break;
		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case 0x683: *res = 1; break;
				case 0x684: *res = 2; break;
				case 0x578: *res = 3; break;
				case 0x686: *res = 4; break;
				case 0x55C: *res = 5; break;
				case 0x3EE: *res = 6; break;
			}
			break;
		case WM_PAINT:
			HWND item = GetDlgItem(window, 0x71A);
			SendMessage(item, 0x4F0, 0, 0);
			break;
	}
	return(FALSE);
}

// FUNCTION: GAMEMD 0x00532100
void Title_Screen_Restore(bool force)
{
	if (SurfacesRestored || force) {
		SurfacesRestored = false;
		Darken_Surface(NULL, true);
#if defined(YR_X64_DX11)
		if (HWND dialog = WS_Top_Window(); GameInFocus && dialog && IsWindowVisible(dialog)) {
			RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		}
#else
		Update_Visible_Surface(false, HiddenSurface);
#endif
	}
}

// FUNCTION: GAMEMD 0x00532130
void FUN_00532130(void)
{
}

// FUNCTION: GAMEMD 0x00532140
void FUN_00532140(void)
{
}

extern char DAT_00A8F5B4[];
wchar_t DAT_00A8F654[128];
extern bool DAT_00A8F7D8;
void __fastcall Group_Assign(int group);
void __fastcall FUN_007311C0(int group);
void __fastcall Group_Reselect(int group);
void __fastcall Group_Select_Members(int group);
void FUN_00730AF0(void);
void FUN_00730D60(void);
void FUN_00730EA0(void);
void FUN_00730F30(void);
void FUN_00730FE0(void);
void FUN_007315A0(void);
void FUN_007318F0(void);
void Delete_Command(void);
void Command_Beacon(void);
void __fastcall Command_Planning_Mode_On(bool flag);
void __fastcall Command_Planning_Mode_Off(bool flag);
void __fastcall FUN_00732280(bool flag);
void Type_Select_Key_Down(void);
void Type_Select_Key_Up(void);
void __fastcall FUN_00733380(bool redraw);
void __fastcall FUN_007336C0(bool redraw);
void FUN_00734120(void);
BuildingClass * FUN_007342A0(void);
BuildingClass * FUN_007342B0(void);
unsigned int __fastcall Compute_Name_CRC_W(wchar_t * name);
int DAT_00825C88 = -1;


class CreateTeamCommandClass : public CommandClass
{
	public:
		CreateTeamCommandClass(int team) : Team(team) {}

		virtual char const * Get_Unique_Name(void) const
		{
			sprintf(DAT_00A8F5B4, "TeamCreate_%d", Team);
			return DAT_00A8F5B4;
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_CREATE_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1815), Team);
			return DAT_00A8F654;
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1817);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_CREATE_TEAM_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1819), Team);
			return DAT_00A8F654;
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            GameExtensions::Control::SetEventFlag("NumericGroupsUsed");
#endif
			Group_Assign(Team);
		}

	private:
		int Team;
};

#if defined(YR_X64_DX11)
class ToggleOverlaySidebarCommand final : public CommandClass
{
public:
	const char* Get_Unique_Name() const override { return "Toggle Overlay Sidebar"; }
	const wchar_t* Get_Category() const override {
		return AresCSF::CommandText("TXT_INTERFACE", L"Interface", L"\u754c\u9762");
	}
	const wchar_t* Get_Display_Name() const override {
		return AresCSF::CommandText("TXT_KALEIDOSCOPE_SIDEBAR_TOGGLE", L"Toggle Overlay Sidebar", L"\u5207\u6362\u8986\u76d6\u5f0f\u4fa7\u680f");
	}
	const wchar_t* Get_Description() const override {
		return AresCSF::CommandText("TXT_KALEIDOSCOPE_SIDEBAR_TOGGLE_DESC", L"Collapse or show the overlay sidebar.",
			L"\u6298\u53e0\u6216\u5c55\u5f00\u8986\u76d6\u5f0f\u4fa7\u680f");
	}
	void Execute(int) const override {
		if (GameExtensions::Yard::Layout().overlay) YR::Display::Toggle_Floating_Radar();
	}
};
class OverlayCategoryCommand final : public CommandClass
{
	int page;
public:
	explicit OverlayCategoryCommand(int category) : page(category) {}
	const char* Get_Unique_Name() const override { return page == 4 ? "Sidebar Ship Tab" : "Sidebar Aircraft Tab"; }
	const wchar_t* Get_Category() const override {
		return AresCSF::CommandText("TXT_INTERFACE", L"Interface", L"\u754c\u9762");
	}
	const wchar_t* Get_Display_Name() const override {
		return page == 4 ? AresCSF::CommandText("TXT_KALEIDOSCOPE_SHIP_TAB",L"Ship Tab",L"\u5207\u6362\u8230\u8239\u751f\u4ea7\u9875\u9762") :
			AresCSF::CommandText("TXT_KALEIDOSCOPE_AIRCRAFT_TAB",L"Aircraft Tab",L"\u5207\u6362\u98de\u673a\u751f\u4ea7\u9875\u9762");
	}
	const wchar_t* Get_Description() const override { return Get_Display_Name(); }
	void Execute(int) const override {
		if (GameExtensions::Yard::Layout().six) {
			YR::Display::Show_Overlay_Tab();
			YR::Display::Select_Overlay_Category(page);
		}
	}
};
#endif
class SetStructureTabCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "StructureTab";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_STRUCTURE_TAB", NULL, "D:\\ra2mdpost\\Init.CPP", 0x182A);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x182C);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_STRUCTURE_TAB_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x182E);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_X64_DX11)
			YR::Display::Show_Overlay_Tab();
#endif
			if (Map.Column[0].FUN_006ABAC0()) {
				Map.SetTab(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (GameExtensions::Site::RecallTab(false)) return;
#endif
				BuildingClass * building = FUN_007342A0();
				if (building != NULL) {
					PlayerPtr->Manual_Place(building->Who_Can_Build_Me(false, false), building);
				}
			}
		}
};

class SetDefenseTabCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "DefenseTab";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_DEFENSE_TAB", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1844);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1846);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_DEFENSE_TAB_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1848);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_X64_DX11)
			YR::Display::Show_Overlay_Tab();
#endif
			if (Map.Column[1].FUN_006ABAC0()) {
				Map.SetTab(1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (GameExtensions::Site::RecallTab(true)) return;
#endif
				BuildingClass * building = FUN_007342B0();
				if (building != NULL) {
					PlayerPtr->Manual_Place(building->Who_Can_Build_Me(false, false), building);
				}
			}
		}
};

class SetInfantryTabCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "InfantryTab";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_INFANTRY_TAB", NULL, "D:\\ra2mdpost\\Init.CPP", 0x185E);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1860);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_INFANTRY_TAB_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1862);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_X64_DX11)
			YR::Display::Show_Overlay_Tab();
#endif
			if (Map.Column[2].FUN_006ABAC0()) {
				Map.SetTab(2);
			}
		}
};

class SetUnitTabCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "UnitTab";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_UNIT_TAB", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1873);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1875);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_UNIT_TAB_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1877);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_X64_DX11)
			YR::Display::Show_Overlay_Tab();
			if (YR::Display::Select_Overlay_Category(3,true)) return;
#endif
			if (Map.Column[3].FUN_006ABAC0()) {
				Map.SetTab(3);
			}
		}
};

class SelectTeamCommandClass : public CommandClass
{
	public:
		SelectTeamCommandClass(int team) : Team(team) {}

		virtual char const * Get_Unique_Name(void) const
		{
			sprintf(DAT_00A8F5B4, "TeamSelect_%d", Team);
			return DAT_00A8F5B4;
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_SELECT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1894), Team);
			return DAT_00A8F654;
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1896);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_SELECT_TEAM_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1898), Team);
			return DAT_00A8F654;
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            GameExtensions::Control::SetEventFlag("NumericGroupsUsed");
#endif
			FUN_007311C0(Team);
		}

	private:
		int Team;
};

class AddTeamCommandClass : public CommandClass
{
	public:
		AddTeamCommandClass(int team) : Team(team) {}

		virtual char const * Get_Unique_Name(void) const
		{
			sprintf(DAT_00A8F5B4, "TeamAddSelect_%d", Team);
			return DAT_00A8F5B4;
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_ADD_SELECT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18B6), Team);
			return DAT_00A8F654;
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18B8);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_ADD_SELECT_TEAM_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18BA), Team);
			return DAT_00A8F654;
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            GameExtensions::Control::SetEventFlag("NumericGroupsUsed");
#endif
			Group_Select_Members(Team);
		}

	private:
		int Team;
};

class CenterTeamCommandClass : public CommandClass
{
	public:
		CenterTeamCommandClass(int team) : Team(team) {}

		virtual char const * Get_Unique_Name(void) const
		{
			sprintf(DAT_00A8F5B4, "TeamCenter_%d", Team);
			return DAT_00A8F5B4;
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_CENTER_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18D9), Team);
			return DAT_00A8F654;
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_TEAM", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18DB);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_CENTER_TEAM_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x18DD), Team);
			return DAT_00A8F654;
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            GameExtensions::Control::SetEventFlag("NumericGroupsUsed");
#endif
			Group_Reselect(Team);
		}

	private:
		int Team;
};

class TauntCommandClass : public CommandClass
{
	public:
		TauntCommandClass(int team) : Team(team) {}

		virtual char const * Get_Unique_Name(void) const
		{
			sprintf(DAT_00A8F5B4, "Taunt_%d", Team);
			return DAT_00A8F5B4;
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_TAUNT_NUMBER", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1900), Team);
			return DAT_00A8F654;
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_TAUNT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1905);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			swprintf(DAT_00A8F654, StringTable::LoadString("TXT_TAUNT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1909), Team);
			return DAT_00A8F654;
		}
		virtual void Execute(int key) const
		{
			if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
				if (!Session.MultiplayerObserver) {
					int now = timeGetTime();
					if (DAT_00825C88 == -1 || now - DAT_00825C88 > 5000) {
						if ((Session.LANTaunts && Session.Type == GAME_IPX) || (Session.WOLTaunts && Session.Type == GAME_INTERNET)) {
							DAT_00825C88 = now;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							GlobalPacketType packet{};
							const auto* lobby = YR::Spawn::NetworkConfig();
							if (!lobby) strncpy_s(packet.Name, FUN_007350C0(Session.Players[0]->Name), _TRUNCATE);
							packet.Command = NetCommandType(0x1D);
#else
							GlobalPacketType packet;
							packet.Command = NetCommandType(0x1D);
							strcpy(packet.Name, FUN_007350C0(Session.Players[0]->Name));
#endif
							packet.Taunt.Color = Session.PrefColor;
							packet.Taunt.NameCRC = Compute_Name_CRC_W(Session.GameName);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							const int command = YR::ECS::Country::Taunt(Session.Players[0]->Get_Country(), Team);
							if (command < 0) return;
							packet.Taunt.ID = static_cast<unsigned char>(command);
#else
							unsigned char house = Session.Players[0]->Player.House << 4;
							packet.Taunt.ID = house ^ ((house ^ Team) & 0x0F);
#endif
							Play_Taunt(packet.Taunt.ID);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (PlayerPtr) YR::Spawn::Replay::RecordTaunt(PlayerPtr->HeapID, packet.Taunt.ID);
							if (lobby) {
								// Network IDs already are MultiN slots. Duplicate names and
								// quick-match aliases cannot identify the intended peer.
								const int count = Ipx.Num_Connections();
								bool sent = false;
								for (int i = 0; i < count; ++i) {
									if (!lobby->TauntRecipient(Ipx.Connection_ID(i), Session.PlayerChatEnabled)) continue;
									Ipx.Send_Global_Message(&packet, sizeof(packet), 1, Ipx.Connection_Address_At(i), 0, 0);
									sent = true;
								}
								if (sent) Ipx.Service();
								return;
							}
#endif

							packet.Taunt.Recipients = 0;
							int house_count = Houses.Count();
							for (int i = 0; i < house_count; i++) {
								HouseClass * house = Houses[i];
								if (house != NULL && house->Class->IsMultiplay && Session.PlayerChatEnabled[i]) {
									int count = Ipx.Num_Connections();
									for (int j = 0; j < count; j++) {
										int id = Ipx.Connection_ID(j);
										if (wcscmp(house->UIName, Ipx.Connection_Name(id)) == 0) {
											IPXAddressClass * address = Ipx.Connection_Address(id);
											if (Session.ViaPacketRouter) {
												packet.Taunt.Recipients |= OwnerTalk.Mask_From_ID(id);
											} else {
												Ipx.Send_Global_Message(&packet, sizeof(packet), 1, address);
												Ipx.Service();
											}
										}
									}
								}
							}

							if (Session.ViaPacketRouter && packet.Taunt.Recipients) {
								Ipx.Send_Global_Message(&packet, sizeof(packet), 1, &Session.Players[0]->Address);
								Ipx.Service();
							}
						}
					}
				}
			}
		}

	private:
		int Team;
};

class NextObjectCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "NextObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_NEXT_OBJECT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x197E);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1980);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_NEXT_OBJECT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1982);
		}
		virtual void Execute(int key) const
		{
			Map.Power_Mode_Control(0);
			Map.Waypoint_Mode_Control(0, false);
			Map.Repair_Mode_Control(0);
			Map.Sell_Mode_Control(0);
			ObjectClass * obj = Map.Next_Object(CurrentObject.Count() ? CurrentObject[0] : NULL);
			if (obj != NULL) {
				Unselect_All();
				obj->Select();
				Map.Center_Map();
				Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
			}
		}
};

class PlanningModeCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "PlanningMode";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:PlanningMode", NULL, "D:\\ra2mdpost\\Init.CPP", 0x19B4);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x19B6);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:PlanningModeDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x19B8);
		}
		virtual bool PreventCombinationOverride(int key) const
		{
			return (key & WWKEY_SHIFT_BIT) || (key & WWKEY_CTRL_BIT) || (key & WWKEY_ALT_BIT);
		}
		virtual bool ExtraTriggerCondition(int key) const
		{
			return true;
		}
		virtual bool Unknown1C(int key) const
		{
			return !(key & WWKEY_RLS_BIT);
		}
		virtual void Execute(int key) const
		{
			if (key & WWKEY_RLS_BIT) {
				Command_Planning_Mode_Off(false);
			} else {
				Command_Planning_Mode_On(false);
			}
		}
};

class CombatantSelectCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "CombatantSelect";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:CombatantSelect", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A08);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A0A);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:CombatantSelectDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A0C);
		}
		virtual bool PreventCombinationOverride(int key) const
		{
			return (key & WWKEY_SHIFT_BIT) != 0;
		}
		virtual void Execute(int key) const
		{
			FUN_00732280((key & WWKEY_SHIFT_BIT) == 0);
		}
};

class TypeSelectCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "TypeSelect";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:TypeSelect", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A22);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A24);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:TypeSelectDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A26);
		}
		virtual bool PreventCombinationOverride(int key) const
		{
			return (key & WWKEY_SHIFT_BIT) != 0;
		}
		virtual bool ExtraTriggerCondition(int key) const
		{
			return true;
		}
		virtual bool Unknown1C(int key) const
		{
			return !(key & WWKEY_RLS_BIT);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Input::ProcessTypeSelect(key);
#else
			if (key & WWKEY_RLS_BIT) {
				Type_Select_Key_Up();
			} else {
				Type_Select_Key_Down();
			}
#endif
		}
};

class HealthNavCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "HealthNav";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:HealthNavigation", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A48);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A4A);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:HealthNavigationDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A4C);
		}
		virtual bool PreventCombinationOverride(int key) const
		{
			return (key & WWKEY_SHIFT_BIT) != 0;
		}
		virtual void Execute(int key) const
		{
			FUN_00733380((key & WWKEY_SHIFT_BIT) == 0);
		}
};

class VeterancyNavCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "VeterancyNav";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:VetNavigation", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A62);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A64);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:VetNavigationDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1A66);
		}
		virtual bool PreventCombinationOverride(int key) const
		{
			return (key & WWKEY_SHIFT_BIT) != 0;
		}
		virtual void Execute(int key) const
		{
			FUN_007336C0((key & WWKEY_SHIFT_BIT) == 0);
		}
};

class PrevObjectCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "PreviousObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_PREV_OBJECT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AA1);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AA3);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_PREV_OBJECT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AA5);
		}
		virtual void Execute(int key) const
		{
			Map.Power_Mode_Control(0);
			Map.Waypoint_Mode_Control(0, false);
			Map.Repair_Mode_Control(0);
			Map.Sell_Mode_Control(0);
			ObjectClass * obj = Map.Prev_Object(CurrentObject.Count() ? CurrentObject[0] : NULL);
			if (obj != NULL) {
				Unselect_All();
				obj->Select();
				Map.Center_Map();
				Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
			}
		}
};

class StopCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "StopObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_STOP_OBJECT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ACA);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ACC);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_STOP_OBJECT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ACE);
		}
		virtual void Execute(int key) const
		{
			FUN_00730EA0();
		}
};

class AllToCheerCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "AllToCheer";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:AllCheer", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ADC);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ADE);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:AllCheerDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AE0);
		}
		virtual void Execute(int key) const
		{
			FUN_00730F30();
		}
};

class DeployCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "DeployObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_DEPLOY_OBJECT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AF7);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AF9);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_DEPLOY_OBJECT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1AFB);
		}
		virtual void Execute(int key) const
		{
			FUN_00730AF0();
		}
};

class GuardCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "GuardObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_GUARD", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B13);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B15);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_GUARD_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B17);
		}
		virtual void Execute(int key) const
		{
			FUN_00730D60();
		}
};

class ScatterCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ScatterObject";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SCATTER", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B30);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B32);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SCATTER_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B34);
		}
		virtual void Execute(int key) const
		{
			FUN_00730FE0();
		}
};

class CenterViewCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "CenterView";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_CENTER_VIEW", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B4B);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B4D);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_CENTER_VIEW_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B4F);
		}
		virtual void Execute(int key) const
		{
			if (CurrentObject.Count() > 0) {
				Map.Center_Map();
				Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
			}
		}
};

class CenterBaseCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "CenterBase";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_CENTER_BASE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B6A);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_SELECTION", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B6C);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_CENTER_BASE_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B6E);
		}
		virtual void Execute(int key) const
		{
			FUN_007315A0();
		}
};

class AllianceCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ToggleAlliance";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_ALLIANCE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B85);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_CONTROL", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B87);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_ALLIANCE_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1B89);
		}
		virtual void Execute(int key) const
		{
			FUN_007318F0();
		}
};

class ToggleRepairCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ToggleRepair";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_REPAIR_MODE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BBF);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BC1);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_REPAIR_MODE_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BC3);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Advice::Toggle(GameExtensions::Battle::Advice::RepairState(PlayerPtr),GameExtensions::Modules::Input)) return;
#endif
			Map.Repair_Mode_Control(-1);
		}
};

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class TogglePowerCommandClass final : public CommandClass
{
	public:
		char const * Get_Unique_Name() const override { return "TogglePower"; }
		wchar_t const * Get_Display_Name() const override
		{
			return YR::Common::LocalText("TXT_TOGGLE_POWER", L"Toggle Power", L"\u5207\u6362\u5efa\u7b51\u4f9b\u7535");
		}
		wchar_t const * Get_Category() const override
		{
			return StringTable::LoadString("TXT_INTERFACE", nullptr, __FILE__, __LINE__);
		}
		wchar_t const * Get_Description() const override
		{
			return YR::Common::LocalText("TXT_TOGGLE_POWER_DESC",
				L"Click one of your buildings to switch its power off or on.",
				L"\u70b9\u51fb\u5df1\u65b9\u5efa\u7b51\uff0c\u5173\u95ed\u6216\u6062\u590d\u4f9b\u7535\u3002");
		}
		void Execute(int) const override
		{
			if (Rule && Rule->TogglePowerAllowed) Map.Power_Mode_Control(-1);
		}
};
#endif

class ToggleSellCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ToggleSell";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SELL_MODE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BD9);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BDB);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SELL_MODE_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1BDD);
		}
		virtual void Execute(int key) const
		{
			Map.Sell_Mode_Control(-1);
		}
};

class BeaconPlacementCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "PlaceBeacon";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_PLACE_BEACON", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C04);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C06);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_PLACE_BEACON_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C08);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::BeaconKey(Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH)) {
#else
			if (Session.Type != GAME_NORMAL && Session.Type != 5) {
#endif
				Command_Beacon();
			}
		}
};

class CenterREventCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "CenterOnRadarEvent";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_RADAR_EVENT", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C1B);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C1D);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_RADAR_EVENT_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C1F);
		}
		virtual void Execute(int key) const
		{
			FUN_00734120();
		}
};

class SidebarUpCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SidebarUp";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SIDEBAR_UP", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C51);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C53);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SIDEBAR_UP_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1C55);
		}
		virtual void Execute(int key) const
		{
			Map.Scroll(true, -1);
		}
};

class SidebarDownCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SidebarDown";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SIDEBAR_DOWN", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1CDD);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1CDF);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SIDEBAR_DOWN_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1CE1);
		}
		virtual void Execute(int key) const
		{
			Map.Scroll(false, -1);
		}
};

class OptionsCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "Options";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_OPTIONS", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D6A);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D6C);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_OPTIONS_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D6E);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (key==KN_ESC && (GameExtensions::Heading::CancelAim() || GameExtensions::Units::UndoHub(true))) return;
#endif
			Queue_Options();
		}
};

class View1CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "View1";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK1", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E1B);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E1D);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK1_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E1F);
		}
		virtual void Execute(int key) const
		{
			Coord coord(Scen->Views[0]);
			coord.Z = Map.Get_Height_GL(coord);
			TacticalMap->Set_Tactical_Position(coord);
			if (Map.PendingObject) {
				Map.Set_Cursor_Pos();
			}
		}
};

class View2CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "View2";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK2", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E3F);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E41);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK2_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E43);
		}
		virtual void Execute(int key) const
		{
			Coord coord(Scen->Views[1]);
			coord.Z = Map.Get_Height_GL(coord);
			TacticalMap->Set_Tactical_Position(coord);
			if (Map.PendingObject) {
				Map.Set_Cursor_Pos();
			}
		}
};

class View3CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "View3";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK3", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E63);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E65);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK3_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E67);
		}
		virtual void Execute(int key) const
		{
			Coord coord(Scen->Views[2]);
			coord.Z = Map.Get_Height_GL(coord);
			TacticalMap->Set_Tactical_Position(coord);
			if (Map.PendingObject) {
				Map.Set_Cursor_Pos();
			}
		}
};

class View4CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "View4";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK4", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E87);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E89);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_VIEW_BOOKMARK4_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1E8B);
		}
		virtual void Execute(int key) const
		{
			Coord coord(Scen->Views[3]);
			coord.Z = Map.Get_Height_GL(coord);
			TacticalMap->Set_Tactical_Position(coord);
			if (Map.PendingObject) {
				Map.Set_Cursor_Pos();
			}
		}
};

class SetView1CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SetView1";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK1", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EAB);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EAD);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK1_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EAF);
		}
		virtual void Execute(int key) const
		{
			Point2D pixel = TacticalMap->Get_Relative_Tactical_Position();
			Scen->Views[0] = TacticalMap->Pixel_To_Cell(pixel);
		}
};

class SetView2CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SetView2";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK2", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EC6);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EC8);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK2_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1ECA);
		}
		virtual void Execute(int key) const
		{
			Point2D pixel = TacticalMap->Get_Relative_Tactical_Position();
			Scen->Views[1] = TacticalMap->Pixel_To_Cell(pixel);
		}
};

class SetView3CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SetView3";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK3", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EE1);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EE3);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK3_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EE5);
		}
		virtual void Execute(int key) const
		{
			Point2D pixel = TacticalMap->Get_Relative_Tactical_Position();
			Scen->Views[2] = TacticalMap->Pixel_To_Cell(pixel);
		}
};

class SetView4CommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "SetView4";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK4", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EFC);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1EFE);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SET_BOOKMARK4_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F00);
		}
		virtual void Execute(int key) const
		{
			Point2D pixel = TacticalMap->Get_Relative_Tactical_Position();
			Scen->Views[3] = TacticalMap->Pixel_To_Cell(pixel);
		}
};

class FollowCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "Follow";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_FOLLOW", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F17);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F19);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_FOLLOW_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F1B);
		}
		virtual void Execute(int key) const
		{
			if (CurrentObject.Count() != 0 && Map.Object_To_Follow() == NULL) {
				Map.Set_To_Follow(CurrentObject[0]);
			} else {
				Map.Break_Follow_Mode();
			}
		}
};

class MultiplayerDebugCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "MultiplayerDebug";
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return L"Debug";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return L"Multiplayer debug info";
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return L"Turns multiplayer debug on or off.";
		}
		virtual void Execute(int key) const
		{
			if (Session.EnableMultiplayerDebug) {
				Session.DrawMPDebugStats = !Session.DrawMPDebugStats;
			}
		}
};

class MultiplayerSyncCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ExtraSyncChecking";
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return L"Debug";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return L"Game sync logging";
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return L"Turns extra game sync logging on or off.";
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (YR::Spawn::Enabled() && !Session.EnableMultiplayerDebug) return;
#endif
			Game::EnableMPSyncDebug = !Game::EnableMPSyncDebug;
			if (Game::EnableMPSyncDebug) {
				Session.Messages.Add_Message(NULL, 0, Narrow_To_Wide("Extra sync info ON"), 3, TextPrintType(0x4046), 0x96, false);
			} else {
				Session.Messages.Add_Message(NULL, 0, Narrow_To_Wide("Extra sync info OFF"), 3, TextPrintType(0x4046), 0x96, false);
			}
		}
};

class ScreenCaptureCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "ScreenCapture";
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F87);
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_SCRNCAP", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F88);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_SCRNCAP_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1F89);
		}
		virtual void Execute(int key) const
		{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *surface = dynamic_cast<DSurface *>(VisibleSurface);
			if (!surface) return;
#if defined(YR_X64_DX11)
			// A menu or movie owns its own primary. A retired battlefield
			// never falls through to a raw screenshot of the old pixels.
			if (YR::Display::battleCapture.OwnsPrimary() && !YR::Display::battleCapture.Visible(surface)) return;
#endif
			AresScreenshot::Image image;
			if (MouseCursor) Hide_Mouse();
#if defined(YR_X64_DX11)
            const auto preferred = +[](HWND window, AresScreenshot::Image& output) {
                return YR::Display::Capture_Game_Screenshot(window, [&](const YR::Display::ScreenshotFrame& frame) {
                    return AresScreenshot::CopyBGRA(output, frame.pixels, frame.width, frame.height, frame.pitch);
                });
            };
            const bool captured = AresScreenshot::Capture(MainWindow, *surface, image, preferred);
#else
            const bool captured = AresScreenshot::Capture(MainWindow, *surface, image);
#endif
			if (MouseCursor) Show_Mouse();
			if (!captured || !AresScreenshot::Submit(image)) DebugString("Screen capture failed.\n");
#else
			RECT win_rect;
			
			if (GetClientRect(MainWindow, &win_rect)) {
			
				POINT upper_left;
				upper_left.x = win_rect.left;
				upper_left.y = win_rect.top;
			
				if (!ClientToScreen(MainWindow, &upper_left)) {
					return;
				}
			
				POINT lower_right;
				lower_right.x = win_rect.right;
				lower_right.y = win_rect.bottom;
			
				if (!ClientToScreen(MainWindow, &lower_right)) {
					return;
				}
			
				Rect dest_rect(upper_left.x, upper_left.y, win_rect.right + 1, win_rect.bottom + 1);
				dest_rect.Width = MIN(dest_rect.Width, HiddenSurface->Get_Width());
				dest_rect.Height = MIN(dest_rect.Height, HiddenSurface->Get_Height());
			
				Hide_Mouse();
			
				HiddenSurface->Blit_From(Rect(0, 0, HiddenSurface->Get_Width(), HiddenSurface->Get_Height()),
					*VisibleSurface, dest_rect);
			
				Show_Mouse();
			
				char fname[128];
				int index = -1;
			
				do {
					index++;
					sprintf(fname, "SCRN%04d.pcx", index);
				} while (CCFileClass(fname).Is_Available());
			
				CCFileClass file(fname);
				Write_PCX_File(file, *HiddenSurface, &GamePalette);
			}
#endif
		}
};

class PageUserCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "PageUser";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("TXT_PAGEUSER", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D8B);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D8D);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("TXT_PAGEUSER_DESC", NULL, "D:\\ra2mdpost\\Init.CPP", 0x1D8F);
		}
		virtual void Execute(int key) const
		{
			if (Session.Type == 4) {
				Queue_PageUser();
			}
		}
};

class CursorPositionCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "CursorCheat";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("GUI:CursorCheat", NULL, "D:\\ra2mdpost\\Init.CPP", 0x2027);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("GUI:Debug", NULL, "D:\\ra2mdpost\\Init.CPP", 0x2028);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("DESC:CursorCheat", NULL, "D:\\ra2mdpost\\Init.CPP", 0x2029);
		}
		virtual void Execute(int key) const
		{
			DAT_00A8F7D8 = !DAT_00A8F7D8;
		}
};

class DeleteCommandClass : public CommandClass
{
	public:
		virtual char const * Get_Unique_Name(void) const
		{
			return "Delete";
		}
		virtual wchar_t const * Get_Display_Name(void) const
		{
			return StringTable::LoadString("Cmnd:Delete", NULL, "D:\\ra2mdpost\\Init.CPP", 0x199F);
		}
		virtual wchar_t const * Get_Category(void) const
		{
			return StringTable::LoadString("TXT_INTERFACE", NULL, "D:\\ra2mdpost\\Init.CPP", 0x19A1);
		}
		virtual wchar_t const * Get_Description(void) const
		{
			return StringTable::LoadString("Cmnd:DeleteDesc", NULL, "D:\\ra2mdpost\\Init.CPP", 0x19A3);
		}
		virtual void Execute(int key) const
		{
			Delete_Command();
		}
};

// FUNCTION: GAMEMD 0x00532150
void Init_Commands(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Command registration precedes the lobby. QuickMatch still gates both actions at execution.
	if (Session.EnableMultiplayerDebug || YR::Spawn::clientOptions.mpDebug) {
#else
	if (Session.EnableMultiplayerDebug) {
#endif
		AllCommands.Add(new MultiplayerDebugCommandClass);
		AllCommands.Add(new MultiplayerSyncCommandClass);
	}

	AllCommands.Add(new FollowCommandClass);

	AllCommands.Add(new View1CommandClass);
	AllCommands.Add(new View2CommandClass);
	AllCommands.Add(new View3CommandClass);
	AllCommands.Add(new View4CommandClass);

	AllCommands.Add(new SetView1CommandClass);
	AllCommands.Add(new SetView2CommandClass);
	AllCommands.Add(new SetView3CommandClass);
	AllCommands.Add(new SetView4CommandClass);

	const CommandClass * optcmd = new OptionsCommandClass;
	AllCommands.Add(optcmd);

	AllCommands.Add(new SidebarUpCommandClass);
	AllCommands.Add(new SidebarDownCommandClass);

	const CommandClass * reventcmd = new CenterREventCommandClass;
	AllCommands.Add(reventcmd);

	AllCommands.Add(new BeaconPlacementCommandClass);
	AllCommands.Add(new ToggleSellCommandClass);
	AllCommands.Add(new ToggleRepairCommandClass);
	AllCommands.Add(new AllianceCommandClass);
	AllCommands.Add(new CenterBaseCommandClass);
	AllCommands.Add(new CenterViewCommandClass);
	AllCommands.Add(new ScatterCommandClass);
	AllCommands.Add(new GuardCommandClass);
	AllCommands.Add(new StopCommandClass);
	AllCommands.Add(new AllToCheerCommandClass);
	AllCommands.Add(new DeployCommandClass);
	AllCommands.Add(new PrevObjectCommandClass);
	AllCommands.Add(new NextObjectCommandClass);
	AllCommands.Add(new PlanningModeCommandClass);
	AllCommands.Add(new CombatantSelectCommandClass);
	AllCommands.Add(new TypeSelectCommandClass);
	AllCommands.Add(new HealthNavCommandClass);
	AllCommands.Add(new VeterancyNavCommandClass);
	AllCommands.Add(new SetStructureTabCommandClass);
	AllCommands.Add(new SetDefenseTabCommandClass);
	AllCommands.Add(new SetUnitTabCommandClass);
	AllCommands.Add(new SetInfantryTabCommandClass);

	AllCommands.Add(new CreateTeamCommandClass(1));
	AllCommands.Add(new CreateTeamCommandClass(2));
	AllCommands.Add(new CreateTeamCommandClass(3));
	AllCommands.Add(new CreateTeamCommandClass(4));
	AllCommands.Add(new CreateTeamCommandClass(5));
	AllCommands.Add(new CreateTeamCommandClass(6));
	AllCommands.Add(new CreateTeamCommandClass(7));
	AllCommands.Add(new CreateTeamCommandClass(8));
	AllCommands.Add(new CreateTeamCommandClass(9));
	AllCommands.Add(new CreateTeamCommandClass(10));

	AllCommands.Add(new SelectTeamCommandClass(1));
	AllCommands.Add(new SelectTeamCommandClass(2));
	AllCommands.Add(new SelectTeamCommandClass(3));
	AllCommands.Add(new SelectTeamCommandClass(4));
	AllCommands.Add(new SelectTeamCommandClass(5));
	AllCommands.Add(new SelectTeamCommandClass(6));
	AllCommands.Add(new SelectTeamCommandClass(7));
	AllCommands.Add(new SelectTeamCommandClass(8));
	AllCommands.Add(new SelectTeamCommandClass(9));
	AllCommands.Add(new SelectTeamCommandClass(10));

	AllCommands.Add(new AddTeamCommandClass(1));
	AllCommands.Add(new AddTeamCommandClass(2));
	AllCommands.Add(new AddTeamCommandClass(3));
	AllCommands.Add(new AddTeamCommandClass(4));
	AllCommands.Add(new AddTeamCommandClass(5));
	AllCommands.Add(new AddTeamCommandClass(6));
	AllCommands.Add(new AddTeamCommandClass(7));
	AllCommands.Add(new AddTeamCommandClass(8));
	AllCommands.Add(new AddTeamCommandClass(9));
	AllCommands.Add(new AddTeamCommandClass(10));

	AllCommands.Add(new CenterTeamCommandClass(1));
	AllCommands.Add(new CenterTeamCommandClass(2));
	AllCommands.Add(new CenterTeamCommandClass(3));
	AllCommands.Add(new CenterTeamCommandClass(4));
	AllCommands.Add(new CenterTeamCommandClass(5));
	AllCommands.Add(new CenterTeamCommandClass(6));
	AllCommands.Add(new CenterTeamCommandClass(7));
	AllCommands.Add(new CenterTeamCommandClass(8));
	AllCommands.Add(new CenterTeamCommandClass(9));
	AllCommands.Add(new CenterTeamCommandClass(10));

	AllCommands.Add(new TauntCommandClass(1));
	AllCommands.Add(new TauntCommandClass(2));
	AllCommands.Add(new TauntCommandClass(3));
	AllCommands.Add(new TauntCommandClass(4));
	AllCommands.Add(new TauntCommandClass(5));
	AllCommands.Add(new TauntCommandClass(6));
	AllCommands.Add(new TauntCommandClass(7));
	AllCommands.Add(new TauntCommandClass(8));

	AllCommands.Add(new ScreenCaptureCommandClass);
	AllCommands.Add(new PageUserCommandClass);
	AllCommands.Add(new CursorPositionCommandClass);

	const CommandClass * delcmd = new DeleteCommandClass;
	AllCommands.Add(delcmd);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the binding available even when the current map disables the action.
	AllCommands.Add(new TogglePowerCommandClass);
	class QuickSave final : public CommandClass {
	public:
		const char* Get_Unique_Name() const override { return "Quicksave"; }
		const wchar_t* Get_Display_Name() const override {
			return AresCSF::CommandText("TXT_QUICKSAVE",L"Quicksave",L"\u5feb\u901f\u5b58\u6863");
		}
		const wchar_t* Get_Category() const override {
			return AresCSF::CommandText("TXT_INTERFACE",L"Interface",L"\u754c\u9762");
		}
		const wchar_t* Get_Description() const override {
			return AresCSF::CommandText("TXT_QUICKSAVE_DESC",L"Save the current game.",L"\u4fdd\u5b58\u5f53\u524d\u6e38\u620f");
		}
		void Execute(int) const override {
			if (!GameActive || !PlayerPtr || Session.Play || YR::Spawn::Replay::Playing() ||
				YR::Spawn::SaveLoadDisabled() || Session.MultiplayerObserver) return;
			if (GameExtensions::MissionActions::RequestQuickSave()) return;
			if (Session.Type == GAME_IPX && YR::Spawn::NetworkConfig() &&
				OutList.Add(EventClass(PlayerPtr->HeapID,EventClass::SAVEGAME))) return;
			AresDebug::Message(AresCSF::CommandText("MSG:NotAvailableInMultiplayer",
				L"Quicksave unavailable.",L"\u65e0\u6cd5\u5feb\u901f\u5b58\u6863"));
		}
	};
	AllCommands.Add(new QuickSave);
	AresDebug::Register();
	if (GameExtensions::Lookup<PhobosMapVariablesV1>(PH_MAP_VARIABLES_SERVICE,1)) {
		class SaveVariables final : public CommandClass {
		public:
			const char* Get_Unique_Name() const override { return "Save Variables to File"; }
			const wchar_t* Get_Display_Name() const override {
				return AresCSF::CommandText("TXT_SAVE_VARIABLES",L"Save Variables to File",L"\u5bfc\u51fa\u53d8\u91cf");
			}
			const wchar_t* Get_Category() const override {
				return AresCSF::CommandText("TXT_DEVELOPMENT",L"Development",L"\u5f00\u53d1");
			}
			const wchar_t* Get_Description() const override {
				return AresCSF::CommandText("TXT_SAVE_VARIABLES_DESC",L"Save local and global variables to INI files.",
					L"\u5c06\u5c40\u90e8\u548c\u5168\u5c40\u53d8\u91cf\u5199\u5165 INI \u6587\u4ef6");
			}
			void Execute(int) const override {
				if (Rule && Rule->DebugKeysEnabled && GameExtensions::MapRules::Active())
					AresDebug::Message(GameExtensions::MapRules::ExportVariables(false) ?
						L"Variables saved." : L"Variable export failed.");
			}
		};
		AllCommands.Add(new SaveVariables);
	}
#if defined(YR_X64_DX11)
	YR::Display::RegisterZoomCommands();
	GameExtensions::Control::Register();
	if (auto* hud = GameExtensions::Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD", 1);
		hud && hud->hidden && RA2MDINI.Get_Bool("Kaleidoscope", "Sidebar.Modular", false)) {
		AllCommands.Add(new ToggleOverlaySidebarCommand);
		AllCommands.Add(new OverlayCategoryCommand(4));
		AllCommands.Add(new OverlayCategoryCommand(5));
	}
#endif
	fpsCommand = new YR::PerfHud::Command;
	AllCommands.Add(fpsCommand);
	GameExtensions::SWBar::RegisterCommands();
	if (GameExtensions::Lookup<PhobosPlacingV1>(PH_PLACING_SERVICE,1)) {
		class AutoPlaceCommand final : public CommandClass {
			bool combat;
		public:
			explicit AutoPlaceCommand(bool defense) : combat(defense) {}
			const char* Get_Unique_Name() const override { return combat ? "Auto Combat Building" : "Auto Building"; }
			const wchar_t* Get_Category() const override {
				return AresCSF::CommandText("TXT_INTERFACE",L"Interface",L"\u754c\u9762");
			}
			const wchar_t* Get_Display_Name() const override {
				return combat ? AresCSF::CommandText("TXT_AUTO_COMBAT_BUILDING",L"Auto Combat Building",L"\u81ea\u52a8\u653e\u7f6e\u9632\u5fa1\u5efa\u7b51") :
					AresCSF::CommandText("TXT_AUTO_BUILDING",L"Auto Building",L"\u81ea\u52a8\u653e\u7f6e\u666e\u901a\u5efa\u7b51");
			}
			const wchar_t* Get_Description() const override { return Get_Display_Name(); }
			void Execute(int) const override {
				if (!GameExtensions::RulesActive()) return;
				const bool on=GameExtensions::RuleViews::ToggleAutoBuilding(combat);
				wchar_t message[256]{};
				_snwprintf_s(message,_TRUNCATE,L"%ls %ls",Get_Display_Name(),on ? L"ON" : L"OFF");
				Session.Messages.Add_Message(nullptr,0,message,3,TextPrintType(0x4046),0x96,false);
			}
		};
		AllCommands.Add(new AutoPlaceCommand(false));
		AllCommands.Add(new AutoPlaceCommand(true));
        class YardPointCommand final : public CommandClass {
            bool second;
        public:
            explicit YardPointCommand(bool other) : second(other) {}
            const char* Get_Unique_Name() const override { return second ? "AssignSecondaryRallyPoint" : "AssignRallyPoint"; }
            const wchar_t* Get_Category() const override {
                return AresCSF::CommandText("TXT_CONTROL",L"Control",L"\u63a7\u5236");
            }
            const wchar_t* Get_Display_Name() const override {
                return second ? AresCSF::CommandText("TXT_ASSIGN_2ND_RALLY_POINT",L"Assign second rally point",L"\u8bbe\u7f6e\u7b2c\u4e8c\u96c6\u7ed3\u70b9") :
                    AresCSF::CommandText("TXT_ASSIGN_RALLY_POINT",L"Assign rally point",L"\u8bbe\u7f6e\u96c6\u7ed3\u70b9");
            }
            const wchar_t* Get_Description() const override { return Get_Display_Name(); }
            void Execute(int) const override {
                if (!PlayerPtr || !MouseCursor || !CurrentObject.Count() || !GameExtensions::RulesActive()) return;
                Cell cell; Coord coord; ObjectClass* object=nullptr;
                bool fog=false,shadow=false;
                const auto point=MouseCursor->Get_Mouse_Point()-TacticalRect.Top_Left();
                if (!Map.Resolve_Point(point,cell,coord,object,fog,shadow) || !Map.In_Radar(cell)) return;
                AbstractClass* dest=!shadow && !fog && object && object->Is_Techno() ?
                    static_cast<AbstractClass*>(object) : static_cast<AbstractClass*>(&Map[cell]);
                bool added=false;
                // Each selected factory owns an independent synced order.
                for (int i=0;i<CurrentObject.Count();++i) {
                    auto* o=CurrentObject[i];
                    if (!o || !o->IsActive || o->IsInLimbo || o->Fetch_RTTI()!=RTTI_BUILDING) continue;
                    auto* site=static_cast<BuildingClass*>(o);
                    if (site->House!=PlayerPtr || (second ?
                        !GameExtensions::RuleViews::HasSecondaryRallyPoint(site->Class) :
                        !site->Is_Move_Override())) continue;
                    if (OutList.Add(EventClass(PlayerPtr->HeapID,second ? EventClass::SECONDARY_RALLY : EventClass::ARCHIVE,
                        TargetClass(site),TargetClass(dest)))) added=true;
                }
                if (added) VoxClass::Play("EVA_NewRallyPointEstablished",-1,-1);
            }
        };
        AllCommands.Add(new YardPointCommand(false));
        AllCommands.Add(new YardPointCommand(true));
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Input::Register_Hotkey_Commands();
	YR::Input::Set_Default_Hotkey(delcmd,KN_DELETE);
	YR::Input::Set_Default_Hotkey(optcmd,KN_ESC);
	YR::Input::Set_Default_Hotkey(reventcmd,KN_SPACE);
	YR::Input::Set_Default_Hotkey(fpsCommand,KN_GRAVE);
#endif
	Init_Hotkeys();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::Input::Was_Hotkey_Configured(delcmd)) HotkeyCommands.Add_Index(KN_DELETE,delcmd);
	if (!YR::Input::Was_Hotkey_Configured(optcmd)) HotkeyCommands.Add_Index(KN_ESC,optcmd);
	if (!YR::Input::Was_Hotkey_Configured(reventcmd)) HotkeyCommands.Add_Index(KN_SPACE,reventcmd);
#else
	if (HotkeyCommands.Is_Present(KN_DELETE)) {
		HotkeyCommands.Remove_Index(KN_DELETE);
	}
	HotkeyCommands.Add_Index(KN_DELETE, delcmd);

	if (HotkeyCommands.Is_Present(KN_ESC)) {
		HotkeyCommands.Remove_Index(KN_ESC);
	}
	HotkeyCommands.Add_Index(KN_ESC, optcmd);

	if (HotkeyCommands.Is_Present(KN_SPACE)) {
		HotkeyCommands.Remove_Index(KN_SPACE);
	}
	HotkeyCommands.Add_Index(KN_SPACE, reventcmd);
#endif
}

// FUNCTION: GAMEMD 0x00533D20
bool Init_Hotkeys(void)
{
	CCINIClass ini;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CCFileClass file(YR::Spawn::KeyboardSource());
#else
	CCFileClass file("KEYBOARDMD.INI");
#endif

	if (ini.Load(file, false)) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Numbered team and taunt commands reuse a formatting buffer. Own
		// each name before the next Get_Unique_Name() overwrites it.
		std::unordered_map<std::string,const CommandClass*> commands;
		commands.reserve(AllCommands.Count());
		for (int i=0;i<AllCommands.Count();++i) commands.emplace(AllCommands[i]->Get_Unique_Name(),AllCommands[i]);
		std::vector<YR::Input::Bindings<CommandClass>::Entry> loaded;
		std::vector<const CommandClass*> configured;
		loaded.reserve(AllCommands.Count());
		const int count=ini.Entry_Count("Hotkey");
		for (int i=0;i<count;++i) {
			const char* name=ini.Get_Entry("Hotkey",i);
			if (!name || !_stricmp(name,"FPSCounter")) continue;
			const auto found=commands.find(name);
			if (found==commands.end()) continue;
			configured.push_back(found->second);
			const int key=ini.Get_Int("Hotkey",name,0);
			if (key && !(key & ~0x7ff)) loaded.push_back({key,found->second});
		}
		HotkeyCommands.Replace(loaded);
		// Stock KeyboardMD.ini contains Delete=110 (VK_DECIMAL). The old
		// game rebound Delete after loading. Preserve explicit rebindings,
		// unbound commands and other actions assigned to VK_DELETE.
		const auto deletion=commands.find("Delete");
		if (deletion!=commands.end() && HotkeyCommands.Key(deletion->second)==VK_DECIMAL &&
			!HotkeyCommands.Is_Present(KN_DELETE))
			HotkeyCommands.Add_Index(KN_DELETE,deletion->second);
		YR::Input::Clear_Configured_Hotkeys();
		for (const auto* command : configured) YR::Input::Mark_Configured_Hotkey(command);
		GameExtensions::SWBar::ClearHotkeys();
		for (const auto& binding : loaded) GameExtensions::SWBar::BindingChanged(binding.command,binding.key);
#else
		HotkeyCommands.Clear();

		for (int index = 0; index < ini.Entry_Count("Hotkey"); index++) {
			const char *entry = ini.Get_Entry("Hotkey", index);
			int id = ini.Get_Int("Hotkey", entry, 0);
			const CommandClass *command = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!_stricmp(entry, "FPSCounter")) continue;
#endif
			for (int cindex = 0; cindex < AllCommands.Count(); cindex++) {
				if (strcmp(AllCommands[cindex]->Get_Unique_Name(), entry) == 0) {
					command = AllCommands[cindex];
					break;
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (command) YR::Input::Mark_Configured_Hotkey(command);
#endif
			if ((command != NULL) && (id != 0)) {
				HotkeyCommands.Add_Index(id, command);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::SWBar::BindingChanged(command, id);
#endif
			}
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (fpsCommand && ini.Is_Present("Hotkey","FPSCounter")) {
			YR::Input::Mark_Configured_Hotkey(fpsCommand);
			if (const int key=ini.Get_Int("Hotkey","FPSCounter",0); key && !(key & ~0x7ff)) HotkeyCommands.Add_Index(key,fpsCommand);
		} else YR::PerfHud::Bind(fpsCommand);
		if (const auto* command=YR::Input::Attack_Move_Modifier(); command && !YR::Input::Was_Hotkey_Configured(command))
			HotkeyCommands.Add_Index(WWKEY_CTRL_BIT|WWKEY_SHIFT_BIT,command);
#endif
		return(true);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (fpsCommand && !YR::Input::Was_Hotkey_Configured(fpsCommand)) YR::PerfHud::Bind(fpsCommand);
	if (const auto* command=YR::Input::Attack_Move_Modifier(); command && !YR::Input::Was_Hotkey_Configured(command))
		HotkeyCommands.Add_Index(WWKEY_CTRL_BIT|WWKEY_SHIFT_BIT,command);
#endif
	DebugString("Unable to load KEYBOARDMD.INI\n");
	return(false);
}

// FUNCTION: GAMEMD 0x00533F50
void Execute_Command(char const * name)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Only the wheel dispatch goes through this entry. Direct hotkeys stay independent.
	const bool up = !strcmp(name,"SidebarUp");
	if (MouseCursor && (up || !strcmp(name,"SidebarDown"))) {
		const int x = MouseCursor->Get_Mouse_X();
		if (const auto* o = GameExtensions::RuleViews::Options(); o && o->input_options.present &&
			Keyboard && !GameExtensions::RuleViews::AllowWheel(o->input_options, x < TacticalRect.Width,
				Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2),
				Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2),
				Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2))) return;
		if (!GameExtensions::Battle::SidebarWheel(up,x,MouseCursor->Get_Mouse_Y())) return;
	}
#endif
	for (int command = 0; command < AllCommands.Count(); command++) {
		if (strcmp(AllCommands[command]->Get_Unique_Name(), name) == 0) {
			AllCommands[command]->Execute(0);
			break;
		}
	}
}

namespace Game { bool bVideoBackBuffer = true; }

static inline int System_Memory_Flag(bool system_memory)
{
	if (system_memory) {
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x00533FD0
bool Allocate_Surfaces(const Rect & hidden_rect, const Rect & composite_rect, const Rect & tile_rect, const Rect & sidebar_rect, bool hidden_first)
{
	DebugString("Allocating new surfaces\n");

	if (AlternateSurface != NULL) {
		DebugString("Deleting AlternateSurface\n");
		delete AlternateSurface;
		AlternateSurface = NULL;
	}

	if (HiddenSurface != NULL) {
		DebugString("Deleting HiddenSurface\n");
		delete HiddenSurface;
		HiddenSurface = NULL;
	}

	if (CompositeSurface != NULL) {
		DebugString("Deleting CompositeSurface\n");
		delete CompositeSurface;
		CompositeSurface = NULL;
	}

	if (TileSurface != NULL) {
		DebugString("Deleting TileSurface\n");
		delete TileSurface;
		TileSurface = NULL;
	}

	if (SidebarSurface != NULL) {
		DebugString("Deleting SidebarSurface\n");
		delete SidebarSurface;
		SidebarSurface = NULL;
	}

	bool tile_in_system = !Game::bVideoBackBuffer;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The scaled compositor needs both surfaces in memory for the scaled blit.
	bool sidebar_in_system = !Options.AllowVRAMSidebar || !YR::Display::Sidebar_Scale_Native();
#else
	bool sidebar_in_system = !Options.AllowVRAMSidebar;
#endif

	if (hidden_first && hidden_rect.Is_Valid()) {
		HiddenSurface = new DSurface(hidden_rect.Width, hidden_rect.Height, false, false);
		HiddenSurface->Fill(0);

		DebugString("HiddenSurface (%dx%d) %s\n", hidden_rect.Width, hidden_rect.Height,
					((DSurface *)HiddenSurface)->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	if (composite_rect.Is_Valid()) {
		CompositeSurface = new DSurface(composite_rect.Width, composite_rect.Height, System_Memory_Flag(tile_in_system), true);
		CompositeSurface->Fill(0);

		DebugString("CompositeSurface (%dx%d) %s ENABLE_3D\n", composite_rect.Width, composite_rect.Height,
					CompositeSurface->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	if (tile_rect.Is_Valid()) {
		TileSurface = new DSurface(tile_rect.Width, tile_rect.Height, System_Memory_Flag(tile_in_system), true);
		TileSurface->Fill(0);

		DebugString("TileSurface (%dx%d) %s ENABLE_3D\n", tile_rect.Width, tile_rect.Height,
					((DSurface *)TileSurface)->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	if ((CompositeSurface != NULL) && (TileSurface != NULL)) {
		bool is_composite_surf_in_vram = CompositeSurface->In_Video_Ram();
		bool is_tile_surf_in_vram = ((DSurface *)TileSurface)->In_Video_Ram();

		if (is_composite_surf_in_vram ^ is_tile_surf_in_vram) {
			delete CompositeSurface;
			delete TileSurface;
			DebugString("Moving TileSurface and CompositeSurface into system memory\n");
			CompositeSurface = new DSurface(composite_rect.Width, composite_rect.Height, true, true);
			TileSurface = new DSurface(tile_rect.Width, tile_rect.Height, true, true);
		}
	}

	if (sidebar_rect.Is_Valid()) {
		SidebarSurface = new DSurface(sidebar_rect.Width, sidebar_rect.Height, System_Memory_Flag(sidebar_in_system), false);
		SidebarSurface->Fill(0);

		DebugString("SidebarSurface (%dx%d) %s\n", sidebar_rect.Width, sidebar_rect.Height,
					((DSurface *)SidebarSurface)->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	if (!hidden_first && hidden_rect.Is_Valid()) {
		HiddenSurface = new DSurface(hidden_rect.Width, hidden_rect.Height, false, false);
		HiddenSurface->Fill(0);

		DebugString("HiddenSurface (%dx%d) %s\n", hidden_rect.Width, hidden_rect.Height,
					((DSurface *)HiddenSurface)->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	if (hidden_rect.Is_Valid()) {
		AlternateSurface = new DSurface(hidden_rect.Width, hidden_rect.Height, true, false);
		AlternateSurface->Fill(0);

		DebugString("AlternateSurface (%dx%d) %s\n", hidden_rect.Width, hidden_rect.Height,
					((DSurface *)AlternateSurface)->In_Video_Ram() ? "VRAM" : "SYSTEM MEMORY");
	}

	return(true);
}

void __fastcall SHPUnloadAll(void);
void __fastcall FUN_004C29E0(void);

#include "beacon.h"

#include "abstype.h"
#include "airstrike.h"
#include "bomb.h"
#include "capmgr.h"
#include "disklaser.h"
#include "parasite.h"
#include "radsite.h"
#include "spawnmgr.h"
#include "temporal.h"

extern DynamicVectorClass<AbstractClass *> ObjectsToDelete;
class BeaconManagerClass;
extern BeaconManagerClass BeaconManager;

extern DynamicVectorClass<AirstrikeClass *> Airstrikes;
extern DynamicVectorClass<BombClass *> Bombs;

// FUNCTION: GAMEMD 0x00534450
void Delete_All_Objects(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Engine::WorldDisposal disposal;
#endif
	ScenarioInit++;
	ObjectsToDelete.Reset_Active();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::ResetUI();
	GameExtensions::FactoryOverlay::Configure(nullptr);
	AresUI::ResetAssets();
	YR::BattleAssets::Clear();
#endif
	ObjectsToDelete.Clear();
	SHPUnloadAll();
	while (TargetTracker.Count()) {
		delete TargetTracker.Fetch_By_Position(0);
	}
	Process_Deferred_Deletion();
	while (Bullets.Count()) {
		Bullets[0]->Release();
	}
	Process_Deferred_Deletion();
	while (Objects.Count()) {
		delete Objects[0];
	}
	Process_Deferred_Deletion();
	while (Tags.Count()) {
		delete Tags[0];
	}
	Process_Deferred_Deletion();
	while (Triggers.Count()) {
		delete Triggers[0];
	}
	Process_Deferred_Deletion();
	while (Tubes.Count()) {
		delete Tubes[0];
	}
	Process_Deferred_Deletion();
	while (BuildingLights.Count()) {
		delete BuildingLights[0];
	}
	Process_Deferred_Deletion();
	while (Overlays.Count()) {
		delete Overlays[0];
	}
	Process_Deferred_Deletion();
	while (ParticleSystems.Count()) {
		delete ParticleSystems[0];
	}
	Process_Deferred_Deletion();
	while (Waves.Count()) {
		delete Waves[0];
	}
	Process_Deferred_Deletion();
	while (Factories.Count()) {
		delete Factories[0];
	}
	Process_Deferred_Deletion();
	while (Sides.Count()) {
		delete Sides[0];
	}
	Process_Deferred_Deletion();
	while (Teams.Count()) {
		delete Teams[0];
	}
	Process_Deferred_Deletion();
	while (Houses.Count()) {
		delete Houses[0];
	}
	Process_Deferred_Deletion();
	while (Anims.Count()) {
		delete Anims[0];
	}
	Process_Deferred_Deletion();
	while (Scripts.Count()) {
		delete Scripts[0];
	}
	Process_Deferred_Deletion();
	while (RadSites.Count()) {
		delete RadSites[0];
	}
	Process_Deferred_Deletion();
	while (LightSources.Count()) {
		delete LightSources[0];
	}
	Process_Deferred_Deletion();
	while (EMPulseClass::EMPulses.Count()) {
		delete EMPulseClass::EMPulses[0];
	}
	Process_Deferred_Deletion();
	while (CaptureManagerArray.Count()) {
		delete CaptureManagerArray[0];
	}
	Process_Deferred_Deletion();
	while (DiskLasers.Count()) {
		delete DiskLasers[0];
	}
	Process_Deferred_Deletion();
	while (Parasites.Count()) {
		delete Parasites[0];
	}
	Process_Deferred_Deletion();
	while (Temporals.Count()) {
		delete Temporals[0];
	}
	Process_Deferred_Deletion();
	while (Airstrikes.Count()) {
		delete Airstrikes[0];
	}
	Process_Deferred_Deletion();
	while (SpawnManagers.Count()) {
		delete SpawnManagers[0];
	}
	Process_Deferred_Deletion();
	while (Bombs.Count()) {
		delete Bombs[0];
	}
	Process_Deferred_Deletion();
	while (SpotLights.Count()) {
		delete SpotLights[0];
	}
	Process_Deferred_Deletion();
	while (FoggedObjectClass::FoggyObjects.Count()) {
		delete FoggedObjectClass::FoggyObjects[0];
	}
	Process_Deferred_Deletion();
	while (AlphaShapes.Count()) {
		delete AlphaShapes[0];
	}
	Process_Deferred_Deletion();
	while (Terrains.Count()) {
		delete Terrains[0];
	}
	Process_Deferred_Deletion();
	FUN_004C29E0();
	LineTrail::Delete_All();
	LaserDrawClass::All_Clear();
	while (AbstractTypes.Count()) {
		delete AbstractTypes[0];
	}
	Process_Deferred_Deletion();
	delete TacticalMap;
	TacticalMap = NULL;
	Map.MapClass::Free_Cells();
	Process_Deferred_Deletion();
	BeaconManager.Reset();
	ScenarioInit--;
}

MFCD * DAT_00884E0C;
MFCD * DAT_00884E08;
MFCD * DAT_00884E10;
MFCD * DAT_00884E20;
MFCD * DAT_00884E1C;
void __fastcall Set_Scheme_Table_Theater(TheaterType theater);

// FUNCTION: GAMEMD 0x005349C0
void __fastcall Init_Theater(TheaterType theater)
{
	struct {
		char fullname[16];
		char rootmd[16];
		char shortname[16];
		char palmd[16];
		char isofullname[16];
	} n;

	wsprintf(n.fullname, "%s.MIX", Theaters[theater].Root);
	wsprintf(n.isofullname, "%s.MIX", Theaters[theater].IsoRoot);
	wsprintf(n.shortname, "%s.MIX", Theaters[theater].Suffix);
	wsprintf(n.palmd, "%sMD.MIX", Theaters[theater].PaletteFileName);
	wsprintf(n.rootmd, "%sMD.MIX", Theaters[theater].Root);

	FUN_004068E0("Init theater %s\n", Theaters[theater].Name);

	Scen->Theater = theater;
	Session.Update_Progress(8);

	if (Scen->Theater != LastTheater) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using FrameCost::Local::LoadProbe;
		LoadProbe::Scope loadingAssets{LoadProbe::Archives};
#endif
		if (DAT_00884E0C != NULL) {
			delete DAT_00884E0C;
		}
		DAT_00884E0C = NULL;
		if (Scen->Theater == THEATER_SNOW) {
			DAT_00884E0C = new MFCD(n.rootmd, &FastKey);
			DAT_00884E0C->Cache((Buffer const *)NULL);
		}

		if (DAT_00884E08 != NULL) {
			delete DAT_00884E08;
		}
		DAT_00884E08 = new MFCD(n.fullname, &FastKey);

		if (DAT_00884E10 != NULL) {
			delete DAT_00884E10;
		}
		DAT_00884E10 = new MFCD(n.shortname, &FastKey);
		DAT_00884E10->Cache((Buffer const *)NULL);

		DAT_00884E08->Cache((Buffer const *)NULL);
		Session.Update_Progress(6);

		if (DAT_00884E20 != NULL) {
			delete DAT_00884E20;
		}
		DAT_00884E20 = new MFCD(n.palmd, &FastKey);

		if (DAT_00884E1C != NULL) {
			delete DAT_00884E1C;
		}
		DAT_00884E1C = new MFCD(n.isofullname, &FastKey);

		Session.Update_Progress(12);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		loadingAssets.Next(LoadProbe::Palettes);
#endif
		wsprintf(n.fullname, "%s.PAL", Theaters[theater].Root);

		unsigned char * ptr = (unsigned char *)FileSystem::LoadFile(n.fullname, false);
		if (ptr != NULL) {
			for (int color = 0; color < 256; color++) {
				unsigned char r = (unsigned char)((*ptr++)<<2);
				unsigned char g = (unsigned char)((*ptr++)<<2);
				unsigned char b = (unsigned char)((*ptr++)<<2);
				GamePalette[color] = RGBClass(r, g, b);
			}
		} else {
			for (int color = 0; color < 256; color++) {
				GamePalette[color] = RGBClass(color, 255 - color, ((color << 2) & 0xff));
			}
		}

		OriginalPalette = GamePalette;

		wsprintf(n.fullname, "UNIT%s.PAL", Theaters[theater].Suffix);
		PaletteClass * unitpal = (PaletteClass *)FileSystem::LoadFile(n.fullname, false);

		Call_Back();

		if (unitpal != NULL) {
			SchemePalette = *unitpal;
		}

		for (int index = 0; index < 256; index++) {
			SchemePalette[index] = RGBClass(
				(unsigned char)(SchemePalette[index].Get_Red()<<2),
				(unsigned char)(SchemePalette[index].Get_Green()<<2),
				(unsigned char)(SchemePalette[index].Get_Blue()<<2));
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		loadingAssets.Next(LoadProbe::Lighting);
#endif
		int last_percent = 12;
		int prog_step = ColorSchemes.Count() / (25 - 12);
		for (int s = 0; s < ColorSchemes.Count(); s++) {
			ColorSchemes[s]->Build_Light_Converters(SchemePalette, GamePalette);
			int percent = (min(12 + (s / prog_step), 25));
			if (percent != last_percent) {
				Session.Update_Progress(percent);
				last_percent = percent;
			}
			Call_Back();
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		loadingAssets.Stop();
#endif
		Set_Scheme_Table_Theater(theater);
		TechnoTypeClass::FUN_00717840();
		Session.Update_Progress(25);
	}
}

MFCD * DAT_00884E5C;
MFCD * DAT_00884E58;

// FUNCTION: GAMEMD 0x00534DE0
bool FUN_00534DE0(void)
{
	if (DAT_00884E5C != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E5C->Filename);
		delete DAT_00884E5C;
		DAT_00884E5C = NULL;
	}
	if (DAT_00884E58 != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E58->Filename);
		delete DAT_00884E58;
		DAT_00884E58 = NULL;
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00534E50
bool FUN_00534E50(void)
{
	bool ready = DAT_00884E5C == NULL || FUN_00534DE0();
	ready = ready && (DAT_00884E58 == NULL || FUN_00534DE0());
	if (!ready) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* neutralArchive = YR::Spawn::ReadName(YR_NAME_NEUTRAL_MIX);
#else
	const char* neutralArchive = "NTRLMD.MIX";
#endif
	DAT_00884E58 = new MFCD(neutralArchive, &FastKey);
	if (DAT_00884E58 == NULL) return false;
	DebugStringNoPrefix("LOADED %s", neutralArchive);
	DAT_00884E5C = new MFCD("NEUTRAL.MIX", &FastKey);
	if (DAT_00884E5C == NULL) return false;
	DebugStringNoPrefix("LOADED NEUTRAL.MIX");
	return true;
}

MFCD * DAT_00884E68;
MFCD * DAT_00884E70;
MFCD * DAT_00884E74;
MFCD * DAT_00884E78;
extern CCINIClass UIMDINI;
void Set_EVA_Index(int index);
void FUN_0072F350(void);
void __fastcall FUN_0072F440(int side);

#include "diskswap.h"

#include "cdfile.h"

// FUNCTION: GAMEMD 0x00534FA0
bool __fastcall Prep_For_Side(int side)
{
	char name[64];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int uiSide = side;
	if (side >= 0 && side < Sides.Count()) {
		const auto *config = Sides[side];
		Set_EVA_Index(*config->EVATag ? EVA_Index(config->EVATag) :
			!stricmp(config->Name(), "Nod") ? 1 : !stricmp(config->Name(), "ThirdSide") ? 2 : 0);
	} else Set_EVA_Index(side == 1 || side == 2 ? side : 0);
#else
	Set_EVA_Index(side);
#endif
	if (side == 2) {
		side = 1;
	}
	int disk = side;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const int mix = AresUI::ForSide(uiSide).mix) disk = mix - 1;
#endif
	if (side == -1) {
		int cd = DiskSwap::Get_Disk_ID(CDFileClass::Get_CD_Drive(), 0x3C);
		if (cd != 0 && cd != 1) {
			FUN_004068E0("     FAILED!  This was not disk one or two!!!\n");
			return(false);
		}
		disk = cd;
	}
	FUN_004068E0("Preparing Mixfiles for Side %02d.\n", disk);

	if (DAT_00884E68 != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E68->Filename);
		delete DAT_00884E68;
		DAT_00884E68 = NULL;
	}
	if (DAT_00884E74 != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E74->Filename);
		delete DAT_00884E74;
		DAT_00884E74 = NULL;
	}
	if (DAT_00884E70 != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E70->Filename);
		delete DAT_00884E70;
		DAT_00884E70 = NULL;
	}
	if (DAT_00884E78 != NULL) {
		FUN_004068E0("     Releasing %s\n", DAT_00884E78->Filename);
		delete DAT_00884E78;
		DAT_00884E78 = NULL;
	}

	sprintf(name, "SIDEC%02dMD.MIX", disk + 1);
	FUN_004068E0("     Initilizing %s\n", name);
	if (CCFileClass(name).Is_Available()) {
		DAT_00884E70 = new MFCD(name, &FastKey);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DAT_00884E70) DAT_00884E70->Cache();
#else
	DAT_00884E70->Cache();
#endif

	sprintf(name, "SIDEC%02d.MIX", disk + 1);
	FUN_004068E0("     Initilizing %s\n", name);
	if (CCFileClass(name).Is_Available()) {
		DAT_00884E74 = new MFCD(name, &FastKey);
		if (DAT_00884E74 == NULL) {
			FUN_004068E0("     FAILED!\n");
			return(false);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!DAT_00884E74 && !DAT_00884E70) return false;
#else
	if (DAT_00884E74 == NULL) {
		FUN_004068E0("     FAILED!\n");
		return(false);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DAT_00884E74) DAT_00884E74->Cache();
#else
	DAT_00884E74->Cache();
#endif

	sprintf(name, "SIDENC%02d.MIX", disk + 1);
	FUN_004068E0("     Initilizing %s\n", name);
	if (CCFileClass(name).Is_Available()) {
		DAT_00884E78 = new MFCD(name, &FastKey);
	}

	FUN_0072F350();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FUN_0072F440(uiSide < 0 ? disk : uiSide);
	AresUI::PrepareSide(uiSide < 0 ? disk : uiSide);
#else
	FUN_0072F440(disk);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::ResetUI();
	GameExtensions::FactoryOverlay::Configure(nullptr);
	GameExtensions::GameModule().InvalidateSidebar();
	CCFileClass uimd(YR::Spawn::Assets().ui);
#else
	CCFileClass uimd("UIMD.INI");
#endif
	if (UIMDINI.Load(uimd, false, false)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		UIMDINI.Load_Includes(YR::Spawn::Assets().ui);
		AresUI::DialogColors.Read(UIMDINI);
#endif
		Rule->Read_AdvancedCommandBar(UIMDINI, Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH);
		Map.TabClass::Init_For_House();
		return(true);
	}
	FUN_004068E0("Failed to load UIMD.INI!\n");
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/group_order.h"
#include "game/extensions/sea_coverage.h"
#if defined(YR_X64_DX11)
#include "game/pointer_read.h"
#endif
#include "game/extensions/client_presentation.h"
#include "game/extensions/yrpp_a_actions_api.h"
#include "game/extensions/yrpp_a_guard.h"
#include "game/extensions/service_lookup.h"
static bool GroupEnterEnabled(ObjectClass* target,uint32_t stage)
{
	if (!target || CurrentObject.Count()<2 || target->Fetch_RTTI()!=RTTI_UNIT || !PlayerPtr) return false;
	const auto* api=GameExtensions::Lookup<YR_GroupOrderV1>(YR_GROUP_ORDER_SERVICE,1);
	if (!api || !api->enter) return false;
	auto* unit=static_cast<UnitClass*>(target);
	if (!unit->Class || unit->Class->MaxPassengers<=0 || !unit->House || !unit->IsActive ||
		unit->IsInLimbo || unit->Strength<=0 || unit->DestructionSettled || !PlayerPtr->Is_Ally(unit->House)) return false;
	if (Keyboard && (Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2) ||
		Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2) ||
		Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2))) return false;
	GameExtensions::ReadOnlyScope guard;
	return api->enter(stage,CurrentObject.Count(),unit->Class->Fetch_Heap_ID(),
		unit->House==PlayerPtr,unit->In_Air())==1;
}
static ObjectClass* SelectionRepresentative(Cell const* cell,ObjectClass const* target,bool* canEnter
#if defined(YR_X64_DX11)
	, YR::Display::BattlePointRead* read = nullptr
#endif
)
#else
// FUNCTION: GAMEMD 0x005353D0
ObjectClass * __fastcall Best_Selected_Object(Cell const * cell, ObjectClass const * target)
#endif
{
	ObjectClass * best_obj = NULL;
	int best_value = -1;
	int best_distance = 0x7FFFFFFF;
#if defined(YR_X64_DX11)
	// Preserve the existing representative walk. A passenger policy or
	// virtual center can withdraw either a prior winner or the target.
	const auto sequence = TargetTracker.RegistrationSequence();
	const int live = TargetTracker.Count(), selected = CurrentObject.Count();
	const auto interrupted = [&](int index, const ObjectClass* item) {
		if (!read || (read->Registered() && sequence == TargetTracker.RegistrationSequence() &&
			live == TargetTracker.Count() && selected == CurrentObject.Count() && CurrentObject[index] == item))
			return false;
		read->Cancel();
		return true;
	};
#endif

	if (CurrentObject.Count() > 0) {
		for (int index = 0; index < CurrentObject.Count(); index++) {
			ObjectClass * obj = CurrentObject[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Reuse the representative pass. Only the first legal rider is
			// needed. A cached answer would go stale on capacity/owner changes.
			if (canEnter && !*canEnter && obj!=target && obj->Is_Foot()) {
				*canEnter = obj->What_Action(target,false) == ACTION_ENTER;
#if defined(YR_X64_DX11)
				if (interrupted(index, obj)) return nullptr;
#endif
			}
#endif
			int value = 0;

			if (obj->Is_Techno()) {
				value = 2;
				TechnoClass * tech = (TechnoClass *)obj;
				if (tech->Berzerk) {
					value = 0;
				} else if (tech->IsUnderEMP()) {
					value = 1;
				} else if (tech->Is_Weapon_Equipped()) {
					value = 3;
					if (tech->RTTI != RTTI_BUILDING) {
						value = 4;
						if (tech->Combat_Damage() > 0) {
							value = 5;
						}
					}
				}
			}

			if (value >= best_value) {
				int distance = 0x7FFFFFFF;
				bool has_cell = cell != NULL;
				if (has_cell || target != NULL) {
					Coord here = obj->Center_Coord();
#if defined(YR_X64_DX11)
					if (interrupted(index, obj)) return nullptr;
#endif
					Coord there;
					if (has_cell) {
						there = cell->As_Coord(0);
					} else {
						there = target->Center_Coord();
#if defined(YR_X64_DX11)
						if (interrupted(index, obj)) return nullptr;
#endif
					}
					distance = here.Distance_To(there);
				}
				if (value > best_value) {
					best_value = value;
					best_obj = obj;
					best_distance = distance;
				} else if (distance < best_distance) {
					best_obj = obj;
					best_distance = distance;
				}
			}
		}
	}
	return(best_obj);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
ObjectClass * __fastcall Best_Selected_Object(Cell const * cell, ObjectClass const * target)
{
	return SelectionRepresentative(cell,target,nullptr);
}

ActionType GameExtensions::GroupOrder::Hover(ObjectClass* target)
{
#if defined(YR_X64_DX11)
	return Hover(target, nullptr);
}

ActionType GameExtensions::GroupOrder::Hover(ObjectClass* target, YR::Display::BattlePointRead* read)
{
#endif
	bool enter=false;
	const bool group=GroupEnterEnabled(target,YR_GROUP_HOVER);
#if defined(YR_X64_DX11)
	if (read && !read->Registered()) return ACTION_NONE;
	auto* first=SelectionRepresentative(nullptr,target,group ? &enter : nullptr,read);
	if (!first && read) read->Cancel();
#else
	auto* first=SelectionRepresentative(nullptr,target,group ? &enter : nullptr);
#endif
	if (!first) return ACTION_NONE;
	const auto action=first->What_Action(target,false);
#if defined(YR_X64_DX11)
	if (read && !read->Registered()) return ACTION_NONE;
#endif
	// A mixed fleet's nearest representative may lack an ASW weapon.
	// Only a blocked hover over a detected enemy diver needs a second
	// look. Click dispatch still rechecks each recipient independently.
	const int count = CurrentObject.Count();
	if ((action == ACTION_NOMOVE || action == ACTION_NONE) && count > 1 && !enter &&
		target && target->RTTI == RTTI_UNIT && PlayerPtr && !PlayerPtr->Is_Ally(target)) {
		const auto& boat = *static_cast<const UnitClass*>(target);
		if (!Sea::Submerged(boat) || !Sea::Visible(boat, PlayerPtr)) return action;
		const auto sequence = TargetTracker.RegistrationSequence();
		const int live = TargetTracker.Count();
		for (int i = 0; i < count; ++i) {
			auto* member = CurrentObject[i];
			if (!member || member == first || member == target || !member->Is_Techno()) continue;
			const auto alternate = member->What_Action(target, false);
#if defined(YR_X64_DX11)
			if (read && !read->Registered()) return ACTION_NONE;
#endif
			if (sequence != TargetTracker.RegistrationSequence() || live != TargetTracker.Count() ||
				count != CurrentObject.Count() || member != CurrentObject[i]) {
#if defined(YR_X64_DX11)
				if (read) read->Cancel();
#endif
				return ACTION_NONE;
			}
			if (alternate == ACTION_ATTACK) return ACTION_ATTACK;
		}
	}
	return enter && (action==ACTION_NONE || action==ACTION_MOVE || action==ACTION_NOMOVE ||
		action==ACTION_NO_ENTER || action==ACTION_SELECT) &&
		GameExtensions::Client::Visual(YR_UI_GROUP_ENTER,1,1,action) ? ACTION_ENTER : action;
}

bool GameExtensions::GroupOrder::Dispatch(ObjectClass* target,ActionType action,PathType path,char waypoint)
{
	if (action!=ACTION_ENTER || !GroupEnterEnabled(target,YR_GROUP_CLICK)) return false;
	bool issued=false;
	// One pass replaces both native click loops. Never change waypoints,
	// patrol or voice feedback on an ineligible member.
	for (int i=0;i<CurrentObject.Count();++i) {
		auto* obj=CurrentObject[i];
		if (!obj || obj==target || !obj->Is_Foot() || obj->What_Action(target,false)!=ACTION_ENTER) continue;
		obj->Set_Waypoint_Path(path,waypoint);
		static_cast<TechnoClass*>(obj)->IsOnPatrol=false;
		obj->Active_Click_With(ACTION_ENTER,target,false);
		issued=true;
		AllowVoice=false;
	}
	if (!issued && !GameExtensions::Client::Visual(YR_UI_EMPTY_ENTER,1,1)) return false;
	AllowVoice=true;
	return true;
}
#endif

// FUNCTION: GAMEMD 0x005355C0
ThemeType Fetch_Main_Menu_Theme(void)
{
	return(Theme.From_Name("INTRO"));
}

extern IDirectDraw * DirectDrawObject;
int DAT_00825C8C = -1;
int FUN_004E6190(void);
int Get_RDTSC_CPU_Speed(void);
char const * Get_CPU_Type_Name(void);

// FUNCTION: GAMEMD 0x005355D0
int Get_Performance_Profile(void)
{
	if (DAT_00825C8C == -1) {
		DAT_00A8F394[0] = 0;
		DAT_00A8F314[0] = 0;
		DAT_00A8F4A0[0] = 0;
		DAT_00A8F420[0] = 0;
		DAT_00A8F520[0] = 0;

		int cpu_type = FUN_004E6190();
		int mhz = Get_RDTSC_CPU_Speed();
		int cpu_rating;
		int ram_rating;
		int vram_rating;
		cpu_rating = 5;
		switch (cpu_type) {
			case -1:
				break;
			case 3:
			case 5:
				cpu_rating = mhz / 100 + 1;
				break;
			case 4:
			case 7:
				cpu_rating = mhz / 100 + 2;
				break;
			case 6:
				cpu_rating = mhz / 100 + 3;
				break;
			default:
				cpu_rating = 1;
				break;
		}
		FUN_004068E0("Profile: CPU:%d (%dMhz %s)\n", cpu_rating, mhz, Get_CPU_Type_Name());
		sprintf(DAT_00A8F314, "CPU: %d Mhz %s", mhz, Get_CPU_Type_Name());

		MEMORYSTATUS memory;
		memory.dwLength = sizeof(memory);
		GlobalMemoryStatus(&memory);
		unsigned int ram = (memory.dwTotalPhys + 0xA0000) >> 20;
		ram_rating = 2;
		if (ram >= 64) {
			ram_rating = 5;
		}
		if (ram >= 128) {
			ram_rating += 2;
		}
		if (ram == 256) {
			ram_rating += 2;
		} else if (ram > 256) {
			ram_rating = 10;
		}
		FUN_004068E0("Profile: RAM:%d (%dMb)\n", ram_rating, ram);
		sprintf(DAT_00A8F4A0, "RAM reported: %d Mb", ram);

		unsigned int vram = 4;
		vram_rating = 5;
		if (DirectDrawObject != NULL) {
			DDCAPS_DX3 caps;
			caps.dwSize = 0x13C;
			if (DirectDrawObject->GetCaps((LPDDCAPS)&caps, NULL) == 0) {
				DWORD total = caps.dwVidMemTotal;
				if (total <= caps.dwVidMemFree) {
					total = caps.dwVidMemFree;
				}
				vram = (total + 0xFFFFF) >> 20;
			}
		}
		if (vram >= 32) {
			vram_rating = 10;
		} else if (vram >= 16) {
			vram_rating = 9;
		} else if (vram >= 8) {
			vram_rating = 7;
		} else if (vram >= 4) {
			vram_rating = 5;
		} else if (vram <= 2) {
			vram_rating = 3;
		}
		FUN_004068E0("Profile: VRAM:%d (%dMb)\n", vram_rating, vram);
		sprintf(DAT_00A8F420, "VRAM reported: %d Mb", vram);

		int blits = 0;
		int speed_rating = 5;
		if (TileSurface != NULL && ((DSurface *)TileSurface)->In_Video_Ram() && !((DSurface *)AlternateSurface)->In_Video_Ram()) {
			Rect area = TileSurface->Get_Rect();
			Rect other = AlternateSurface->Get_Rect();
			if (area.Width >= other.Width) {
				area.Width = other.Width;
			}
			if (area.Height >= other.Height) {
				area.Height = other.Height;
			}
			if (area.Width >= 480) {
				area.Width = 480;
			}
			if (area.Height >= 400) {
				area.Height = 400;
			}
			for (int pass = 0; pass < 4; pass++) {
				TileSurface->Blit_From(area, *AlternateSurface, area);
				AlternateSurface->Blit_From(area, *TileSurface, area);
				Sleep(0);
			}
			DWORD start = timeGetTime();
			if ((start & 0xFF000000) != 0xFF) {
				TileSurface->Blit_From(area, *AlternateSurface, area);
				AlternateSurface->Blit_From(area, *TileSurface, area);
				blits = 1;
				while (timeGetTime() - start <= 1000 && blits <= 5000) {
					TileSurface->Blit_From(area, *AlternateSurface, area);
					AlternateSurface->Blit_From(area, *TileSurface, area);
					blits++;
				}
				speed_rating = MAX(1, blits / 4);
			}
		}
		FUN_004068E0("Profile: VRAM speed:%d (%d blits per second)\n", speed_rating, blits * 2);
		sprintf(DAT_00A8F520, "%d blits per second\n", blits * 2);

		DAT_00825C8C = cpu_rating;
		if (DAT_00825C8C >= ram_rating) {
			DAT_00825C8C = ram_rating;
		}
		if (DAT_00825C8C >= vram_rating) {
			DAT_00825C8C = vram_rating;
		}
		if (DAT_00825C8C >= speed_rating) {
			DAT_00825C8C = speed_rating;
		}
		FUN_004068E0("Overall performance profile = %d\n", DAT_00825C8C);
		sprintf(DAT_00A8F394, "Profile: %d\n", DAT_00825C8C);
	}
	return(DAT_00825C8C);
}

// FUNCTION: GAMEMD 0x00535A60
// ??1CDFileClass@@UAE@XZ

// FUNCTION: GAMEMD 0x00535A70
// ??1CCFileClass@@UAE@XZ

// FUNCTION: GAMEMD 0x00535AA0
// INIClass::INIClass

// FUNCTION: GAMEMD 0x00535B30
// CCINIClass::CCINIClass

// FUNCTION: GAMEMD 0x00535BD0
// CommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x00535BE0
// CommandClass::ExtraTriggerCondition
// FUNCTION: GAMEMD 0x00535BF0
// CommandClass::Unknown1C
// FUNCTION: GAMEMD 0x00535C00
// CreateTeamCommandClass::CreateTeamCommandClass
// FUNCTION: GAMEMD 0x00535C20
// CreateTeamCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00535C40
// CreateTeamCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00535C70
// CreateTeamCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00535C90
// CreateTeamCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00535CC0
// CreateTeamCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00535CD0
// ??_GCreateTeamCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x00535CF0
// CommandClass::Get_Display_Name
// SYNTHETIC: GAMEMD 0x00535D00
// ??_GCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x00535D20
// SetStructureTabCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00535D30
// SetStructureTabCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00535D50
// SetStructureTabCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00535D70
// SetStructureTabCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00535D90
// SetStructureTabCommandClass::Execute
// FUNCTION: GAMEMD 0x00535DE0
// SetDefenseTabCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00535DF0
// SetDefenseTabCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00535E10
// SetDefenseTabCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00535E30
// SetDefenseTabCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00535E50
// SetDefenseTabCommandClass::Execute
// FUNCTION: GAMEMD 0x00535EA0
// SetInfantryTabCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00535EB0
// SetInfantryTabCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00535ED0
// SetInfantryTabCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00535EF0
// SetInfantryTabCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00535F10
// SetInfantryTabCommandClass::Execute
// FUNCTION: GAMEMD 0x00535F30
// SetUnitTabCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00535F40
// SetUnitTabCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00535F60
// SetUnitTabCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00535F80
// SetUnitTabCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00535FA0
// SetUnitTabCommandClass::Execute
// FUNCTION: GAMEMD 0x00535FC0
// SelectTeamCommandClass::SelectTeamCommandClass
// FUNCTION: GAMEMD 0x00535FE0
// SelectTeamCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536000
// SelectTeamCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536030
// SelectTeamCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536050
// SelectTeamCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536080
// SelectTeamCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00536090
// ??_GSelectTeamCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x005360B0
// AddTeamCommandClass::AddTeamCommandClass
// FUNCTION: GAMEMD 0x005360D0
// AddTeamCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005360F0
// AddTeamCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536120
// AddTeamCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536140
// AddTeamCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536170
// AddTeamCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00536180
// ??_GAddTeamCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x005361A0
// CenterTeamCommandClass::CenterTeamCommandClass
// FUNCTION: GAMEMD 0x005361C0
// CenterTeamCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005361E0
// CenterTeamCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536210
// CenterTeamCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536230
// CenterTeamCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536260
// CenterTeamCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00536270
// ??_GCenterTeamCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x00536290
// TauntCommandClass::TauntCommandClass
// FUNCTION: GAMEMD 0x005362B0
// TauntCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005362D0
// TauntCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536300
// TauntCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536320
// TauntCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536350
// TauntCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00536580
// ??_GTauntCommandClass@@UAEPAXI@Z
// FUNCTION: GAMEMD 0x005365A0
// NextObjectCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005365B0
// NextObjectCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005365D0
// NextObjectCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005365F0
// NextObjectCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536610
// NextObjectCommandClass::Execute
// FUNCTION: GAMEMD 0x005366A0
// PlanningModeCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005366B0
// PlanningModeCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005366D0
// PlanningModeCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005366F0
// PlanningModeCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536710
// PlanningModeCommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x00536730
// PlanningModeCommandClass::ExtraTriggerCondition
// FUNCTION: GAMEMD 0x00536740
// PlanningModeCommandClass::Unknown1C
// FUNCTION: GAMEMD 0x00536750
// PlanningModeCommandClass::Execute
// FUNCTION: GAMEMD 0x00536770
// CombatantSelectCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536780
// CombatantSelectCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005367A0
// CombatantSelectCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005367C0
// CombatantSelectCommandClass::Get_Description
// FUNCTION: GAMEMD 0x005367E0
// CombatantSelectCommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x005367F0
// CombatantSelectCommandClass::Execute
// FUNCTION: GAMEMD 0x00536810
// TypeSelectCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536820
// TypeSelectCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536840
// TypeSelectCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536860
// TypeSelectCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536880
// TypeSelectCommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x00536890
// TypeSelectCommandClass::ExtraTriggerCondition
// FUNCTION: GAMEMD 0x005368A0
// TypeSelectCommandClass::Unknown1C
// FUNCTION: GAMEMD 0x005368B0
// TypeSelectCommandClass::Execute
// FUNCTION: GAMEMD 0x005368D0
// HealthNavCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005368E0
// HealthNavCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536900
// HealthNavCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536920
// HealthNavCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536940
// HealthNavCommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x00536950
// HealthNavCommandClass::Execute
// FUNCTION: GAMEMD 0x00536970
// VeterancyNavCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536980
// VeterancyNavCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005369A0
// VeterancyNavCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005369C0
// VeterancyNavCommandClass::Get_Description
// FUNCTION: GAMEMD 0x005369E0
// VeterancyNavCommandClass::PreventCombinationOverride
// FUNCTION: GAMEMD 0x005369F0
// VeterancyNavCommandClass::Execute
// FUNCTION: GAMEMD 0x00536A10
// PrevObjectCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536A20
// PrevObjectCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536A40
// PrevObjectCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536A60
// PrevObjectCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536A80
// PrevObjectCommandClass::Execute
// FUNCTION: GAMEMD 0x00536B10
// StopCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536B20
// StopCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536B40
// StopCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536B60
// StopCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536B80
// StopCommandClass::Execute
// FUNCTION: GAMEMD 0x00536B90
// AllToCheerCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536BA0
// AllToCheerCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536BC0
// AllToCheerCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536BE0
// AllToCheerCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536C00
// AllToCheerCommandClass::Execute
// FUNCTION: GAMEMD 0x00536C10
// DeployCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536C20
// DeployCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536C40
// DeployCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536C60
// DeployCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536C80
// DeployCommandClass::Execute
// FUNCTION: GAMEMD 0x00536C90
// GuardCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536CA0
// GuardCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536CC0
// GuardCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536CE0
// GuardCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536D00
// GuardCommandClass::Execute
// FUNCTION: GAMEMD 0x00536D10
// ScatterCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536D20
// ScatterCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536D40
// ScatterCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536D60
// ScatterCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536D80
// ScatterCommandClass::Execute
// FUNCTION: GAMEMD 0x00536D90
// CenterViewCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536DA0
// CenterViewCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536DC0
// CenterViewCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536DE0
// CenterViewCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536E00
// CenterViewCommandClass::Execute
// FUNCTION: GAMEMD 0x00536E30
// CenterBaseCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536E40
// CenterBaseCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536E60
// CenterBaseCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536E80
// CenterBaseCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536EA0
// CenterBaseCommandClass::Execute
// FUNCTION: GAMEMD 0x00536EB0
// AllianceCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536EC0
// AllianceCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536EE0
// AllianceCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536F00
// AllianceCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536F20
// AllianceCommandClass::Execute
// FUNCTION: GAMEMD 0x00536F30
// ToggleRepairCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536F40
// ToggleRepairCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536F60
// ToggleRepairCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00536F80
// ToggleRepairCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00536FA0
// ToggleRepairCommandClass::Execute
// FUNCTION: GAMEMD 0x00536FB0
// ToggleSellCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00536FC0
// ToggleSellCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00536FE0
// ToggleSellCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537000
// ToggleSellCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537020
// ToggleSellCommandClass::Execute
// FUNCTION: GAMEMD 0x00537030
// BeaconPlacementCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537040
// BeaconPlacementCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537060
// BeaconPlacementCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537080
// BeaconPlacementCommandClass::Get_Description
// FUNCTION: GAMEMD 0x005370A0
// BeaconPlacementCommandClass::Execute
// FUNCTION: GAMEMD 0x005370C0
// CenterREventCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005370D0
// CenterREventCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005370F0
// CenterREventCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537110
// CenterREventCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537130
// CenterREventCommandClass::Execute
// FUNCTION: GAMEMD 0x00537140
// SidebarUpCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537150
// SidebarUpCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537170
// SidebarUpCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537190
// SidebarUpCommandClass::Get_Description
// FUNCTION: GAMEMD 0x005371B0
// SidebarUpCommandClass::Execute
// FUNCTION: GAMEMD 0x005371D0
// SidebarDownCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005371E0
// SidebarDownCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537200
// SidebarDownCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537220
// SidebarDownCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537240
// SidebarDownCommandClass::Execute
// FUNCTION: GAMEMD 0x00537260
// OptionsCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537270
// OptionsCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537290
// OptionsCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005372B0
// OptionsCommandClass::Get_Description
// FUNCTION: GAMEMD 0x005372D0
// OptionsCommandClass::Execute
// FUNCTION: GAMEMD 0x005372E0
// View1CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005372F0
// View1CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537310
// View1CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537330
// View1CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537350
// View1CommandClass::Execute
// FUNCTION: GAMEMD 0x005373D0
// View2CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005373E0
// View2CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537400
// View2CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537420
// View2CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537440
// View2CommandClass::Execute
// FUNCTION: GAMEMD 0x005374C0
// View3CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005374D0
// View3CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005374F0
// View3CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537510
// View3CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537530
// View3CommandClass::Execute
// FUNCTION: GAMEMD 0x005375B0
// View4CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005375C0
// View4CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005375E0
// View4CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537600
// View4CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537620
// View4CommandClass::Execute
// FUNCTION: GAMEMD 0x005376A0
// SetView1CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005376B0
// SetView1CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005376D0
// SetView1CommandClass::Get_Category
// FUNCTION: GAMEMD 0x005376F0
// SetView1CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537710
// SetView1CommandClass::Execute
// FUNCTION: GAMEMD 0x00537760
// SetView2CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537770
// SetView2CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537790
// SetView2CommandClass::Get_Category
// FUNCTION: GAMEMD 0x005377B0
// SetView2CommandClass::Get_Description
// FUNCTION: GAMEMD 0x005377D0
// SetView2CommandClass::Execute
// FUNCTION: GAMEMD 0x00537820
// SetView3CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537830
// SetView3CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537850
// SetView3CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537870
// SetView3CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537890
// SetView3CommandClass::Execute
// FUNCTION: GAMEMD 0x005378E0
// SetView4CommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005378F0
// SetView4CommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537910
// SetView4CommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537930
// SetView4CommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537950
// SetView4CommandClass::Execute
// FUNCTION: GAMEMD 0x005379A0
// FollowCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x005379B0
// FollowCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x005379D0
// FollowCommandClass::Get_Category
// FUNCTION: GAMEMD 0x005379F0
// FollowCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537A10
// FollowCommandClass::Execute
// FUNCTION: GAMEMD 0x00537A50
// MultiplayerDebugCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537A60
// MultiplayerDebugCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537A70
// MultiplayerDebugCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537A80
// MultiplayerDebugCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537A90
// MultiplayerDebugCommandClass::Execute
// FUNCTION: GAMEMD 0x00537AB0
// MultiplayerSyncCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537AC0
// MultiplayerSyncCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537AD0
// MultiplayerSyncCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537AE0
// MultiplayerSyncCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537AF0
// MultiplayerSyncCommandClass::Execute
// FUNCTION: GAMEMD 0x00537B40
// ScreenCaptureCommandClass::ScreenCaptureCommandClass
// FUNCTION: GAMEMD 0x00537B50
// ScreenCaptureCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537B60
// ScreenCaptureCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537B80
// ScreenCaptureCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537BA0
// ScreenCaptureCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537BC0
// ScreenCaptureCommandClass::Execute
// FUNCTION: GAMEMD 0x00537DD0
// PageUserCommandClass::PageUserCommandClass
// FUNCTION: GAMEMD 0x00537DE0
// PageUserCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537DF0
// PageUserCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537E10
// PageUserCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537E30
// PageUserCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537E50
// PageUserCommandClass::Execute
// FUNCTION: GAMEMD 0x00537E70
// CursorPositionCommandClass::CursorPositionCommandClass
// FUNCTION: GAMEMD 0x00537E80
// CursorPositionCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537E90
// CursorPositionCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537EB0
// CursorPositionCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537ED0
// CursorPositionCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537EF0
// CursorPositionCommandClass::Execute
// FUNCTION: GAMEMD 0x00537F10
// DeleteCommandClass::DeleteCommandClass
// FUNCTION: GAMEMD 0x00537F20
// DeleteCommandClass::Get_Unique_Name
// FUNCTION: GAMEMD 0x00537F30
// DeleteCommandClass::Get_Display_Name
// FUNCTION: GAMEMD 0x00537F50
// DeleteCommandClass::Get_Category
// FUNCTION: GAMEMD 0x00537F70
// DeleteCommandClass::Get_Description
// FUNCTION: GAMEMD 0x00537F90
// DeleteCommandClass::Execute
// SYNTHETIC: GAMEMD 0x00537FA0
// ??_GMultiplayerDebugCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00537FC0
// ??_GMultiplayerSyncCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00537FE0
// ??_GFollowCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538000
// ??_GView1CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538020
// ??_GView2CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538040
// ??_GView3CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538060
// ??_GView4CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538080
// ??_GSetView1CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005380A0
// ??_GSetView2CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005380C0
// ??_GSetView3CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005380E0
// ??_GSetView4CommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538100
// ??_GOptionsCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538120
// ??_GSidebarUpCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538140
// ??_GSidebarDownCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538160
// ??_GCenterREventCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538180
// ??_GBeaconPlacementCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005381A0
// ??_GToggleSellCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005381C0
// ??_GToggleRepairCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005381E0
// ??_GAllianceCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538200
// ??_GCenterBaseCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538220
// ??_GCenterViewCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538240
// ??_GScatterCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538260
// ??_GGuardCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538280
// ??_GStopCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005382A0
// ??_GAllToCheerCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005382C0
// ??_GDeployCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005382E0
// ??_GPrevObjectCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538300
// ??_GNextObjectCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538320
// ??_GPlanningModeCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538340
// ??_GCombatantSelectCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538360
// ??_GTypeSelectCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538380
// ??_GHealthNavCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005383A0
// ??_GVeterancyNavCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005383C0
// ??_GSetStructureTabCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005383E0
// ??_GSetDefenseTabCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538400
// ??_GSetUnitTabCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538420
// ??_GSetInfantryTabCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538440
// ??_GScreenCaptureCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538460
// ??_GPageUserCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538480
// ??_GCursorPositionCommandClass@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005384A0
// ??_GDeleteCommandClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x005384C0
// ?Clear@?$DynamicVectorClass@PAVCCINIClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x005384F0
// ?ID@?$DynamicVectorClass@PAVCCINIClass@@@@UAEHPBQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538510
// ?GetItem@?$VectorClass@PAVCCINIClass@@@@UBEPAVCCINIClass@@H@Z
// TEMPLATE: GAMEMD 0x00538520
// ??8?$VectorClass@PAVCCINIClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x00538560
// ?Resize@?$VectorClass@PAVCCINIClass@@@@UAE_NHPBQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538610
// ?Clear@?$VectorClass@PAVCCINIClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00538640
// ?ID@?$VectorClass@PAVCCINIClass@@@@UAEHABQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538680
// ?ID@?$VectorClass@PAVCCINIClass@@@@UAEHPBQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x005386A0
// ?Resize@?$DynamicVectorClass@PAVCCINIClass@@@@UAE_NHPBQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538750
// ?ID@?$DynamicVectorClass@PAVCCINIClass@@@@UAEHABQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538780
// ?Add@?$DynamicVectorClass@PBVCommandClass@@@@QAE_NABQBVCommandClass@@@Z

// TEMPLATE: GAMEMD 0x005387D0
// ?Add_Index@?$IndexClass@HPBVCommandClass@@@@QAE_NABHABQBVCommandClass@@@Z
// TEMPLATE: GAMEMD 0x005388A0
// ?Remove_Index@?$IndexClass@HPBVCommandClass@@@@QAE_NABH@Z
// TEMPLATE: GAMEMD 0x00538980
// ?Is_Present@?$IndexClass@HPBVCommandClass@@@@QBE_NABH@Z
// SYNTHETIC: GAMEMD 0x00538A20
// ??_E?$rc_ptr@VWDTTerritory@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538A90
// ??_G?$VectorClass@PAVCCINIClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00538AE0
// ??_G?$DynamicVectorClass@PAVCCINIClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00538B30
// ??0?$VectorClass@PAVCCINIClass@@@@QAE@HPBQAVCCINIClass@@@Z
// TEMPLATE: GAMEMD 0x00538B80
// ?Increase_Table_Size@?$IndexClass@HPBVCommandClass@@@@AAE_NH@Z

#include "pk.h"




static bool Init_CDROM_Access(void)
{
	if (!CCFileClass::Is_There_Search_Drives()) {
		FUN_004068E0("Calling Force_CD_Available\n");
		if (!CD().Force_Available(DISK_ANY)) {
			FUN_004068E0("Failed to find disk (user cancel)!\n");
			return false;
		}
		int error;
		do {
			char path[10240];
			char drive[200];
			path[0] = 0;
			for (int i = 0; i < CDList.CDCount; ) {
				sprintf(drive, "%c:\\", CDList.CDDrives[i] + 'A');
				strcat(path, drive);
				++i;
				if (i < CDList.CDCount) strcat(path, ";");
			}
			error = CCFileClass::Set_Search_Drives(path);
			switch (error) {
			case 1:
				if (!CD::Force_Available()) {
					FUN_004068E0("Failed to find disk (user cancel)!\n");
					return false;
				}
			case 2:
				Set_Palette(GamePalette, 0, 0);
				if (WWMessageBox().Process(
					StringTable::LoadString("TXT_CD_DIALOG_1", 0, "D:\\ra2mdpost\\Init.CPP", 0x10b4),
					StringTable::LoadString("TXT_OK", 0, "D:\\ra2mdpost\\Init.CPP", 0x10b4),
					StringTable::LoadString("TXT_CANCEL", 0, "D:\\ra2mdpost\\Init.CPP", 0x10b4), 0, false) == 1) {
					FUN_004068E0("Failed to find disk (user cancel)!\n");
					return false;
				}
				break;
			default:
				if (!CD::Force_Available()) {
					FUN_004068E0("Failed to find disk (user cancel)!\n");
					return false;
				}
				break;
			}
		} while (error);
		CD::Set_Required_Disk(DISK_ANY);
	} else {
		FUN_004068E0("-CD parameter was specified. No CD init - all files must be local\n");
		CD::Set_Required_Disk(DISK_LOCAL);
	}
	return true;
}

static bool Bootstrap(void)
{
	int index;

	if (!HicolorFlag) {
		Set_Palette(BlackPalette, 0, 0);
	}

	if (CD::Is_Override_Swap() == true) {
		CD::Set_Required_Disk(DISK_LOCAL);
	}

	do {
		Keyboard->Check();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (YR::Spawn::clientOptions.runInBackground) break;
#endif
	} while (!GameInFocus);

	SurfacesRestored = false;
	FUN_005BC450(4)->Reset();

	if (!Init_Bootstrap_Mixfiles()) {
		FUN_004068E0("Failed to initialize bootstrap mixfiles!\n");
		return false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A configured INI may itself live in RA2MD, CACHEMD or LOCALMD.
	YR::Spawn::ResolveStartupAssets(false);
#endif
	BitText::Instance = new BitText;
	FUN_0060D430();
	Load_All_Art();
	FUN_00406B10(DAT_00840A70);
	Keyboard->Clear();

	memmove(&SchemePalette[0], FileSystem::LoadFile("UNITSNO.PAL", false), sizeof(SchemePalette));
	for (index = 0; index < 256; index++) {
		SchemePalette[index] = RGBClass(
			(unsigned char)(SchemePalette[index].Get_Red() << 2),
			(unsigned char)(SchemePalette[index].Get_Green() << 2),
			(unsigned char)(SchemePalette[index].Get_Blue() << 2));
	}

	memmove(&GamePalette[0], FileSystem::LoadFile("TEMPERAT.PAL", false), sizeof(GamePalette));
	for (index = 0; index < 256; index++) {
		GamePalette[index] = RGBClass(
			(unsigned char)(GamePalette[index].Get_Red() << 2),
			(unsigned char)(GamePalette[index].Get_Green() << 2),
			(unsigned char)(GamePalette[index].Get_Blue() << 2));
	}
	OriginalPalette = GamePalette;
	CCPalette = GamePalette;
	WhitePalette[0] = BlackPalette[0];

	memmove(&WaypointPalette[0], FileSystem::LoadFile("WAYPOINT.PAL", false), sizeof(WaypointPalette));
	for (index = 0; index < 256; index++) {
		WaypointPalette[index] = RGBClass(
			(unsigned char)(WaypointPalette[index].Get_Red() << 2),
			(unsigned char)(WaypointPalette[index].Get_Green() << 2),
			(unsigned char)(WaypointPalette[index].Get_Blue() << 2));
	}

	CCFileClass vplfile("voxels.vpl");
	VoxelDrawSystem::Load_VPL_File(vplfile);
	for (int i = 0; i < 256; i++) {
		VoxelPalette[i] = RGBClass(VoxelRGBColors[i].Red, VoxelRGBColors[i].Green,
			VoxelRGBColors[i].Blue);
	}
	UseVoxelCache = true;
	Set_Voxel_Camera_Angle(DefaultCameraAngle);
	Set_Voxel_Light_Angle(DefaultLightAngle);
	VoxelDrawSystem::EnableLighting = 1;
	VoxelDrawSystem::EnableZBuffer = 0;
	Init_Voxel_Matrices();

	TerrainDrawer = new ConvertClass(GamePalette, GamePalette, *VisibleSurface, 0x35, false);

	PaletteClass pal;
	memmove(&pal[0], FileSystem::LoadFile("ANIM.PAL", false), sizeof(pal));
	for (index = 0; index < 256; index++) {
		pal[index] = RGBClass((unsigned char)(pal[index].Get_Red() << 2), (unsigned char)(pal[index].Get_Green() << 2),
			(unsigned char)(pal[index].Get_Blue() << 2));
	}
	AnimDrawer = new ConvertClass(pal, GamePalette, *VisibleSurface, 0x35, false);

	memmove(&pal[0], FileSystem::LoadFile("PALETTE.PAL", false), sizeof(pal));
	for (index = 0; index < 256; index++) {
		pal[index] = RGBClass((unsigned char)(pal[index].Get_Red() << 2), (unsigned char)(pal[index].Get_Green() << 2),
			(unsigned char)(pal[index].Get_Blue() << 2));
	}
	NormalDrawer = new ConvertClass(pal, GamePalette, *VisibleSurface, 0x35, false);

	memmove(&pal[0], FileSystem::LoadFile("UNITSNO.PAL", false), sizeof(pal));
	for (index = 0; index < 256; index++) {
		pal[index] = RGBClass((unsigned char)(pal[index].Get_Red() << 2), (unsigned char)(pal[index].Get_Green() << 2),
			(unsigned char)(pal[index].Get_Blue() << 2));
	}
	VoxelDrawer = new ConvertClass(pal, GamePalette, *VisibleSurface, 0x35, false);

	memmove(&pal[0], FileSystem::LoadFile("CAMEO.PAL", false), sizeof(pal));
	for (index = 0; index < 256; index++) {
		pal[index] = RGBClass((unsigned char)(pal[index].Get_Red() << 2), (unsigned char)(pal[index].Get_Green() << 2),
			(unsigned char)(pal[index].Get_Blue() << 2));
	}
	CameoDrawer = new ConvertClass(pal, GamePalette, *VisibleSurface, 0x35, false);

	memmove(&pal[0], FileSystem::LoadFile("MOUSEPAL.PAL", false), sizeof(pal));
	for (index = 0; index < 256; index++) {
		pal[index] = RGBClass((unsigned char)(pal[index].Get_Red() << 2), (unsigned char)(pal[index].Get_Green() << 2),
			(unsigned char)(pal[index].Get_Blue() << 2));
	}
	MouseDrawer = new ConvertClass(pal, GamePalette, *VisibleSurface, 1, false);

	TiberiumDrawer = VoxelDrawer;

	CCFileClass palfile("GRFXTXT.PAL");
	if (palfile.Is_Available()) {
		FileSystem::GRFXTXT_PAL = static_cast<unsigned char *>(Load_Alloc_Data(palfile));
		palfile.Close();
		for (index = 0; index < 256; index++) {
			(*(PaletteClass *)FileSystem::GRFXTXT_PAL)[index] = RGBClass(
				(unsigned char)((*(PaletteClass *)FileSystem::GRFXTXT_PAL)[index].Get_Red() << 2),
				(unsigned char)((*(PaletteClass *)FileSystem::GRFXTXT_PAL)[index].Get_Green() << 2),
				(unsigned char)((*(PaletteClass *)FileSystem::GRFXTXT_PAL)[index].Get_Blue() << 2));
		}
	}
	if (FileSystem::GRFXTXT_PAL != 0) {
		FileSystem::GRFXTXT_Convert = new ConvertClass(*(PaletteClass *)FileSystem::GRFXTXT_PAL,
			GamePalette, *VisibleSurface, 1, false);
	}

	CCFileClass shpfile("GRFXTXT.SHP");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FileSystem::GRFXTXT_SHP = Load_Endgame_Shape(shpfile);
#else
	if (shpfile.Is_Available()) {
		FileSystem::GRFXTXT_SHP = static_cast<SHPStruct *>(Load_Alloc_Data(shpfile));
		shpfile.Close();
	}
#endif

	Init_Expansion_Files();
	return true;
}

bool NoExceptionHandler = false;

const char * DAT_00825C68 = "all1";

const char * DAT_00825C6C = "sov1";

const char * DAT_00825C70 = "tut1";

char DAT_00A8F5B4[128];

CheatEntryStruct OriginalCheats[] = {
	{ &VisceroidsAsSnoBees, "PENGO", " PG", false },
	{ &Just4Fun, "THETEAM", NULL, false },
	{ &Options.AllowHiResModes, "HIRES", " RS", false },
	{ &Debug_IngameModeChange, "TOGGLE", NULL, true },
};
