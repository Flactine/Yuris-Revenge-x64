// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "../modern/dialog_data.h"
#include "dialog_paint_budget.h"
#include "game/spawn.h"
#include "game/ares_csf.h"
#include "game/coop_briefing.h"
#include "game/pause_footer.h"
#include "game/extensions/service_lookup.h"
#include "msgbox.h"
#include "game/save_preview.h"
#include "resource_ids.h"
extern int VideoModeWidth, VideoModeHeight, SidebarWidth;
#endif
#include "goptions.h"
#include "_keyboar.h"
#include "_map.h"
#include "data.h"
#include "dbgprint.h"
#include "gamedlg.h"
#include "language\language.h"
#include "loaddlg.h"
#include "geometry.h"
#include "ownrdraw.h"
#include "queue.h"
#include "restate.h"
#include "scenario.h"
#include "wonline.h"
#include "special.hh"
#undef LoadString
#include "stringtable.h"

#include <math.h>


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
extern INT_PTR CALLBACK Game_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
extern BOOL CALLBACK Game_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
extern INT_PTR CALLBACK Abort_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
extern BOOL CALLBACK Abort_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
extern void __fastcall Restate_Mission(ScenarioClass * scen);
namespace UI { HWND __fastcall BeginDialog(int resource, DLGPROC proc, int param); }

extern int WestwoodOnline_Tournament;

// SYNTHETIC: GAMEMD 0x004F0ED0 SYMBOL
// _$E2

// SYNTHETIC: GAMEMD 0x004F0EF0 SYMBOL
// _$E70
// SYNTHETIC: GAMEMD 0x004F0F20 SYMBOL
// _$E73
// SYNTHETIC: GAMEMD 0x004F0F40 SYMBOL
// _$E76
// SYNTHETIC: GAMEMD 0x004F0F60 SYMBOL
// _$E79
// SYNTHETIC: GAMEMD 0x004F0F80 SYMBOL
// _$E82
// SYNTHETIC: GAMEMD 0x004F0FA0 SYMBOL
// _$E85
// SYNTHETIC: GAMEMD 0x004F0FC0 SYMBOL
// _$E88
// SYNTHETIC: GAMEMD 0x004F1000 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x004F1030 SYMBOL
// _$E94
// SYNTHETIC: GAMEMD 0x004F1060 SYMBOL
// _$E97
// SYNTHETIC: GAMEMD 0x004F1090 SYMBOL
// _$E100
// SYNTHETIC: GAMEMD 0x004F10A0 SYMBOL
// _$E103
// SYNTHETIC: GAMEMD 0x004F10C0 SYMBOL
// _$E106

// FUNCTION: GAMEMD 0x004F10E0
void Game_Options_Dialog(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SavePreview::MenuFrame preview(true);
#endif
	int rc = 0;

	HWND dialog;
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		dialog = UI::BeginDialogWithContext(181, Game_Options_Dialog_Proc, 0, &rc);
#else
		dialog = UI::BeginDialog(181, Game_Options_Dialog_Proc, 0);
#endif
	} else if (Session.Type == GAME_INTERNET) {
		if (Session.MultiplayerObserver) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			dialog = UI::BeginDialogWithContext(3002, Game_Options_Dialog_Proc, 0, &rc);
#else
			dialog = UI::BeginDialog(3002, Game_Options_Dialog_Proc, 0);
#endif
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			dialog = UI::BeginDialogWithContext(255, Game_Options_Dialog_Proc, 0, &rc);
#else
			dialog = UI::BeginDialog(255, Game_Options_Dialog_Proc, 0);
#endif
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		dialog = UI::BeginDialogWithContext(3002, Game_Options_Dialog_Proc, 0, &rc);
#else
		dialog = UI::BeginDialog(3002, Game_Options_Dialog_Proc, 0);
#endif
	}

	if (dialog) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, DWL_USER, (LONG)&rc);
#endif
		OwnerDraw::Display_Dialog(dialog);
		while (rc == 0) {
			if (UI::Updated() == true) {
				rc = IDOK;
			}
		}
		UI::EndDialog(dialog);
	}

	if (rc == 1004) {
		Restate_Mission(Scen);
	}

	Map.Flag_To_Redraw(GS_REDRAW_ALL);
}

void Game_Options_On_INITDIALOG(HWND window);

extern char const * DAT_00822730[];
char const * DAT_00823FD4[4] = {
	"TXT_WORST_CONNECTION", "TXT_POOR_CONNECTION", "TXT_GOOD_CONNECTION", "TXT_BEST_CONNECTION"
};
namespace Game { namespace Network { extern int Tournament; } }

static BOOL Game_Options_On_COMMAND(HWND window, WPARAM wparam)
{
	HWND handle;

	int code = HIWORD(wparam);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int * retval = DialogData::Context<int>(window);
#else
	int * retval = (int *)GetWindowLong(window, DWL_USER);
#endif

	static CDTimerClass<SystemTimerClass> SpeedTimer;
	static CDTimerClass<SystemTimerClass> LatencyTimer;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Type == GAME_IPX && !YR::Spawn::LocalMultiplayer() && LOWORD(wparam) == IDC_SAVE_GAME) {
		const auto* cfg = YR::Spawn::NetworkConfig();
		if (!cfg || !cfg->showMPSaveGameButton || Session.Play) return TRUE;
	}
	if (YR::Spawn::SaveLoadDisabled() && (LOWORD(wparam) == IDC_SAVE_GAME ||
		LOWORD(wparam) == IDC_LOAD_GAME || LOWORD(wparam) == IDC_DELETE_GAME)) return TRUE;
#endif
	switch (LOWORD(wparam)) {

		case IDC_DELETE_GAME:
			if (!code) {
				ShowWindow(window, SW_HIDE);
				LoadOptionsClass().Delete();
				Game_Options_On_INITDIALOG(window);
				ShowWindow(window, SW_SHOW);
				UpdateWindow(window);
			}
			break;

		case IDC_SAVE_GAME:
			if (!code) {
				if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					|| YR::Spawn::LocalMultiplayer()
#endif
				) {
					ShowWindow(window, SW_HIDE);
					wchar_t description[512];
					if (Session.Type == GAME_NORMAL) {
						swprintf(description, L"%s", Scen->UINameLoaded);
					} else {
						swprintf(description, L"%s", Scen->Description);
					}
					LoadOptionsClass().Save(description);
					Game_Options_On_INITDIALOG(window);
					ShowWindow(window, SW_SHOW);
					UpdateWindow(window);
				} else {
					OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::SAVEGAME));
					*retval = IDC_SAVE_GAME;
				}
			}
			break;

		case IDC_LOAD_GAME:
			if (!code) {
				ShowWindow(window, SW_HIDE);
				if (LoadOptionsClass().Load()) {
					*retval = IDC_LOAD_GAME;
				} else {
					ShowWindow(window, SW_SHOW);
					UpdateWindow(window);
				}
			}
			break;

		case IDC_BRIEFING:
			if (!code) {
				*retval = IDC_BRIEFING;
			}
			break;

		case IDC_RESUME_MISSION:
		case 0x686:
			if (!code) {
				if (Session.Type == GAME_INTERNET && !Session.MultiplayerObserver) {
					handle = GetDlgItem(window, IDC_CTRLWOL_CONNECTION);
					if (handle) {
						int fudge = 3 - SendMessage(handle, TBM_GETPOS, 0, 0);
						if (fudge != Session.LatencyFudge) {
							if (!LatencyTimer) {
								CDTimerClass<SystemTimerClass> fresh(900);
								LatencyTimer = fresh;
								OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::LATENCYFUDGE, fudge));
								DebugString("LATENCYFUDGE event created - %d\n", fudge);
							} else {
								DebugString("Ignoring latency change to avoid cheating\n");
							}
						}
					}
					handle = GetDlgItem(window, IDC_GAME_SPEED_SLIDER);
					if (handle) {
						int speed = 6 - SendMessage(handle, TBM_GETPOS, 0, 0);
						if (Options.GameSpeed != speed) {
							if (!SpeedTimer) {
								CDTimerClass<SystemTimerClass> fresh(900);
								SpeedTimer = fresh;
								OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::GAMESPEED, speed));
							} else {
								DebugString("Ignoring speed change to avoid cheating\n");
							}
						}
					}
				}
				*retval = IDOK;
			}
			break;

		case IDC_ABORT_MISSION:
			if (!code) {
				if (Session.Type == GAME_INTERNET) {
					SpecialDialog = SDLG_SURRENDER;
					if (!WestwoodOnline_Tournament) {
						SpecialDialog = SDLG_ABORT;
					}
				} else {
					SpecialDialog = SDLG_ABORT;
				}
				*retval = IDCANCEL;
			}
			break;

		case IDC_GAME_CONTROLS:
			if (!code) {
				SpecialDialog = SDLG_SETTINGS;
				*retval = IDOK;
			}
			break;

		default:
			break;
	}
	return FALSE;
}

// FUNCTION: GAMEMD 0x004F11B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static const YR_PauseInfoV1* Pause_Info()
{
	return GameExtensions::Lookup<YR_PauseInfoV1>(YR_PAUSE_INFO_SERVICE, 1);
}

static void Add_Coop_Briefing(HWND window, WORD resource)
{
	const auto* cfg = YR::Spawn::Current();
	if ((resource != IDD_OPT_CTRL_SP && resource != IDD_OPT_CTRL_MP) ||
		!YR::Spawn::Cooperative(cfg) || !cfg->coopBriefing[0] || GetDlgItem(window, YR::Spawn::CoopBriefingLabel)) return;
	RECT native{61, 45, 362, 310}; // Dialog 268, in dialog units.
	if (!MapDialogRect(window, &native)) return;
	const auto area = YR::Spawn::BriefingArea(VideoModeWidth, VideoModeHeight, SidebarWidth, native);
	if (IsRectEmpty(&area)) return;
	CreateWindowExA(WS_EX_TRANSPARENT, "Static", "GUI:Blank", WS_CHILD | WS_VISIBLE,
		area.left, area.top, area.right - area.left, area.bottom - area.top, window,
		reinterpret_cast<HMENU>(INT_PTR(YR::Spawn::CoopBriefingLabel)),
		reinterpret_cast<HINSTANCE>(GetWindowLongPtr(window, GWLP_HINSTANCE)), nullptr);
}

INT_PTR CALLBACK Game_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Game_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	// Register the label with the normal owner-drawn controls.
	if (message == WM_INITDIALOG && lparam) {
		Add_Coop_Briefing(window, *reinterpret_cast<const WORD*>(lparam));
		YR::PauseFooter::Add(window, Pause_Info());
	}
	if (message == WM_NCDESTROY) RemovePropA(window, YR::PauseFooter::Property);
	if (message == WM_COMMAND && YR::PauseFooter::Click(window, wparam, lparam)) {
		if (const auto* info = Pause_Info(); YR::PauseFooter::Valid(info)) {
			// The modal pump may close the menu. Never retain plugin storage across it.
			const auto text = *info;
			EnableWindow(window, FALSE);
			WWMessageBox(text.title).Process(text.message, text.back, nullptr, nullptr);
			if (IsWindow(window) && YR::PauseFooter::Button(window) == reinterpret_cast<HWND>(lparam)) {
				EnableWindow(window, TRUE);
				SetFocus(reinterpret_cast<HWND>(lparam));
			}
		}
		return TRUE;
	}
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
	if (message == WM_INITDIALOG) YR::PauseFooter::Finish(window, Pause_Info());
#else
	BOOL rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif

	HWND handle;

	if (rc) {
		return rc;
	}

	switch (message) {

		case 0x497:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto* cfg = YR::Spawn::Current(); YR::Spawn::Cooperative(cfg)) {
				if (auto label = GetDlgItem(window, YR::Spawn::CoopBriefingLabel)) {
					const auto* text = StringTable::LoadString(cfg->coopBriefing, nullptr, __FILE__, __LINE__);
					if (text && *text && wcsncmp(text, L"MISSING:", 8))
						SendMessage(label, 0x4b2, 0, reinterpret_cast<LPARAM>(text));
					else ShowWindow(label, SW_HIDE);
				}
			}
#endif
			Game_Options_On_INITDIALOG(window);
			break;

		case WM_COMMAND:
			return Game_Options_On_COMMAND(window, wparam);

		case WM_HSCROLL: {
			if (LOWORD(wparam) == SB_THUMBTRACK) {
				int pos = HIWORD(wparam);
				char const * textid;

				if ((HWND)lparam == GetDlgItem(window, IDC_GAME_SPEED_SLIDER)) {
					textid = DAT_00822730[pos];
					handle = GetDlgItem(window, IDC_GAME_SPEED_LABEL);
				} else if ((HWND)lparam == GetDlgItem(window, IDC_CTRLWOL_CONNECTION)) {
					textid = DAT_00823FD4[pos];
					handle = GetDlgItem(window, IDC_SCROLL_SPEED_LABEL);
				} else {
					break;
				}

				if (handle) {
					SendMessage(handle, 0x4b2, 0, (LPARAM)StringTable::LoadString(textid, NULL, "D:\\ra2mdpost\\GOptions.CPP", 0xC4));
				}
			}
			break;
		}

		default:
			break;
	}

	return FALSE;
}

// SYNTHETIC: GAMEMD 0x004F1700 SYMBOL
// _$E111
// SYNTHETIC: GAMEMD 0x004F1710 SYMBOL
// _$E110

// FUNCTION: GAMEMD 0x004F1720
void Game_Options_On_INITDIALOG(HWND window)
{
	HWND handle;

	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (YR::Spawn::SaveLoadDisabled()) {
			auto disable = [window](int id, const char* label, const wchar_t* english, const wchar_t* chinese) {
				if (auto button = GetDlgItem(window, id)) {
					const auto* text = AresCSF::CommandText(label, english, chinese);
					SendMessage(button, 0x4b2, 0, reinterpret_cast<LPARAM>(text));
					EnableWindow(button, FALSE);
				}
			};
			disable(IDC_SAVE_GAME, "GUI:CantSave", L"Cannot Save", L"\u65e0\u6cd5\u5b58\u6863");
			disable(IDC_LOAD_GAME, "GUI:CantLoad", L"Cannot Load", L"\u65e0\u6cd5\u8bfb\u6863");
			disable(IDC_DELETE_GAME, "GUI:CantDel", L"Cannot Delete", L"\u65e0\u6cd5\u5220\u9664");
			return;
		}
#endif
		bool present = LoadOptionsClass().Files_Present();

		handle = GetDlgItem(window, IDC_LOAD_GAME);
		if (handle) {
			EnableWindow(handle, present);
		}

		handle = GetDlgItem(window, IDC_DELETE_GAME);
		if (handle) {
			EnableWindow(handle, present);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (Session.Type == GAME_IPX) {
		const auto* cfg = YR::Spawn::NetworkConfig();
		if (auto button = GetDlgItem(window, IDC_SAVE_GAME))
			ShowWindow(button, (YR::Spawn::LocalMultiplayer() || (cfg && cfg->showMPSaveGameButton)) &&
				!YR::Spawn::SaveLoadDisabled() && !Session.Play
				? SW_SHOW : SW_HIDE);
#endif
	} else if (Session.Type == GAME_INTERNET && !Session.MultiplayerObserver) {
		handle = GetDlgItem(window, 0x3EF);
		if (handle) {
			int fudge = 3 - Session.LatencyFudge;
			Slider_SetRange(handle, 0, 3);
			Slider_SetPos(handle, fudge);
		}

		handle = GetDlgItem(window, 0x529);
		if (handle) {
			Slider_SetRange(handle, 0, 6);
			Slider_SetPos(handle, 6 - Options.GameSpeed);
		}
	}
}

// FUNCTION: GAMEMD 0x004F1840
int Abort_Dialog(void)
{
	int rc = 0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const DialogPaintBudget::Scope paintBudget(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH);
	HWND dialog = UI::BeginDialogWithContext(182, Abort_Dialog_Proc, 0, &rc);
#else
	HWND dialog = UI::BeginDialog(182, Abort_Dialog_Proc, 0);
#endif

	if (dialog) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, DWL_USER, (LONG)&rc);
#endif
		OwnerDraw::Display_Dialog(dialog);
		while (rc == 0) {
			if (UI::Updated() == true) {
				rc = IDOK;
			}
		}
		UI::EndDialog(dialog);
	}
	return rc;
}

int DAT_00A8EE7C;
int DAT_00A8EE80;
extern void __fastcall FUN_00603E40(HWND dialog, int value);

// FUNCTION: GAMEMD 0x004F18B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Abort_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Abort_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	HWND leave;
	HWND restart;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	BOOL rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc) {
		return rc;
	}

	switch (message) {
	case WM_COMMAND: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int * retval = DialogData::Context<int>(window);
#else
		int * retval = (int *)GetWindowLong(window, DWL_USER);
#endif
		if (HIWORD(wparam) == 0) {
			switch (LOWORD(wparam)) {
				case 1:
				case 0x686:
					*retval = 1;
					break;

				case 0x6C9:
					*retval = DAT_00A8EE7C;
					break;

				case 0x712:
					*retval = DAT_00A8EE80;
					break;
			}
		}
		break;
	}
	case 0x497:
		leave = GetDlgItem(window, 0x6C9);
		SendMessage(leave, 0x4b2, 0, (LPARAM)StringTable::LoadString("GUI:Leave", NULL, "D:\\ra2mdpost\\GOptions.CPP", 0x223));
		DAT_00A8EE7C = 2;
		restart = GetDlgItem(window, 0x712);
		DAT_00A8EE80 = 0;
		if (Session.Type == GAME_NORMAL) {
			SendMessage(restart, 0x4b2, 0, (LPARAM)StringTable::LoadString("GUI:Restart", NULL, "D:\\ra2mdpost\\GOptions.CPP", 0x22E));
			DAT_00A8EE80 = 5;
		} else if (Session.Type == GAME_SKIRMISH) {
			ShowWindow(restart, SW_HIDE);
		} else if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
			int humans = 0;
			for (int i = 0; i < Houses.Count(); i++) {
				if (Houses[i]->IsHuman && !Houses[i]->IsDefeated) {
					humans++;
				}
			}
			if (humans >= 2 && !PlayerPtr->IsDefeated) {
				DAT_00A8EE7C = 3;
				SendMessage(restart, 0x4b2, 0, (LPARAM)StringTable::LoadString("GUI:Observe", NULL, "D:\\ra2mdpost\\GOptions.CPP", 0x24A));
				DAT_00A8EE80 = 4;
			} else {
				ShowWindow(restart, SW_HIDE);
			}
		}
		FUN_00603E40(leave, DAT_00A8EE7C);
		FUN_00603E40(restart, DAT_00A8EE80);
		break;
	}
	return FALSE;
}

// TEMPLATE: GAMEMD 0x004F1AA0
// ?Add@?$QueueClass@VEventClass@@$0IA@@@QAEHABVEventClass@@@Z

// TEMPLATE: GAMEMD 0x004F1B00
// ??0?$CDTimerClass@VSystemTimerClass@@@@QAE@H@Z
// TEMPLATE: GAMEMD 0x004F1B20
// ??B?$CDTimerClass@VSystemTimerClass@@@@QBEHXZ
