// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/file_names.h"
#endif
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "../modern/dialog_data.h"
#include "conquer.h"
#include "window_data.h"
#endif
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include <memory>
#include <utility>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/sidebar_scale.h"
#endif
#include "windlg.h"

#include "mainopt.h"

#include "_map.h"
#include "_mixfile.h"
#include "_rect.h"
#include "_surface.h"
#include "convert.h"
#include "data.h"
#include "dbgprint.h"
#include "dsaudio.h"
#include "dsurface.h"
#include "gamedlg.h"
#include "globals.h"
#include "init.h"
#include "language\language.h"
#include "misc.h"
#include "mixfile.h"
#include "msgbox.h"
#include "newmenu.h"
#include "ownrdraw.h"
#include "session.h"
#include "sidebar.h"
#include "sounddlg.h"
#include "techno.h"
#include "geometry.h"
#include "theme.h"
#include "stimer.h"
#include "surface.h"
#include "winfix.h"
#include "wspipx.h"
#include "wwmous.h"

#include "color.hh"

#undef LoadString
#include "stringtable.h"

#include <math.h>

// SYNTHETIC: GAMEMD 0x0055F760 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0055F780 SYMBOL
// _$E104
// SYNTHETIC: GAMEMD 0x0055F7B0 SYMBOL
// _$E107
// SYNTHETIC: GAMEMD 0x0055F7D0 SYMBOL
// _$E110
// SYNTHETIC: GAMEMD 0x0055F7F0 SYMBOL
// _$E113
// SYNTHETIC: GAMEMD 0x0055F810 SYMBOL
// _$E116
// SYNTHETIC: GAMEMD 0x0055F830 SYMBOL
// _$E119
// SYNTHETIC: GAMEMD 0x0055F850 SYMBOL
// _$E122
// SYNTHETIC: GAMEMD 0x0055F890 SYMBOL
// _$E125
// SYNTHETIC: GAMEMD 0x0055F8C0 SYMBOL
// _$E128
// SYNTHETIC: GAMEMD 0x0055F8F0 SYMBOL
// _$E131
// SYNTHETIC: GAMEMD 0x0055F920 SYMBOL
// _$E134
// SYNTHETIC: GAMEMD 0x0055F930 SYMBOL
// _$E137
// SYNTHETIC: GAMEMD 0x0055F950 SYMBOL
// _$E140
// SYNTHETIC: GAMEMD 0x0055F970 SYMBOL
// _$E143
GameOptionsClass TempOptions;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static const int * Find_Display_Mode(const int * modes, LRESULT index)
{
	if (!modes || index < 0) return nullptr;
	for (; modes[0] != 0; modes += 2) {
		if (index-- == 0) return modes;
	}
	return nullptr;
}
#endif

// FUNCTION: GAMEMD 0x0055F980
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Mode_Prompt_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Mode_Prompt_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x6CA)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int * result = DialogData::Context<int>(window);
		if (!result) return FALSE;
#else
		int * result = (int *)GetWindowLong(window, DWL_USER);
#endif
		switch (message) {
			case WM_COMMAND:
				switch (LOWORD(wparam)) {
					case 0x5C1:
						*result = 1;
						break;

					case 0x6CA:
						*result = 2;
						return(0);
				}
				break;

			case 0x497: {
				wchar_t const * text = StringTable::LoadString("TXT_ABOUT_TO_TRY_MODE", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0xA2);
				HWND item = GetDlgItem(window, 0x5DB);
				SendMessage(item, 0x4B2, 0, (LPARAM)text);
				return(0);
			}
		}
		return(0);
	}
	return(rc);
}

namespace UI {
	HWND __fastcall BeginDialog(int id, DLGPROC proc, int extra);
	void __fastcall EndDialog(HWND window);
}

// FUNCTION: GAMEMD 0x0055FA30
bool Mode_Prompt_Dialog(void)
{
	int res = -1;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = UI::BeginDialogWithContext(0xD9, Mode_Prompt_Dialog_Proc, 0, &res);
#else
	HWND dialog = UI::BeginDialog(0xD9, (DLGPROC)Mode_Prompt_Dialog_Proc, 0);
#endif
	if (dialog != NULL) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, DWL_USER, (LONG)&res);
#endif
		OwnerDraw::Display_Dialog(dialog);

		while (res < 0) {
			if (UI::Updated()) {
				break;
			}
			Title_Screen_Restore();
		}
		UI::EndDialog(dialog);
	}
	return(res == 1);
}

// FUNCTION: GAMEMD 0x0055FAA0
void Apply_Game_Settings(HWND window)
{
	HWND item = GetDlgItem(window, 0x52B);
	if (item) {
#if defined(YR_X64_DX11)
		int v = int(SendMessage(item, 0x400, 0, 0));
#else
		int v = SendMessage(item, 0x400, 0, 0) ? 2 : 0;
#endif
		if (Options.DetailLevel != v) {
			Options.DetailLevel = v;
			Map.Reinit_Cell_Drawers();
		}
	}

	item = GetDlgItem(window, 0x50F);
	if (item) {
		Options.Difficulty = SendMessage(item, 0x400, 0, 0);
	}

	item = GetDlgItem(window, 0x601);
	if (item) {
		Options.ActionLines = SendMessage(item, 0xF0, 0, 0) == 1;
		TechnoClass::Set_Action_Lines(Options.ActionLines);
	}

	item = GetDlgItem(window, 0x604);
	if (item) {
		Options.ShowHidden = SendMessage(item, 0xF0, 0, 0) == 1;
	}

	item = GetDlgItem(window, 0x602);
	if (item) {
		Options.ToolTips = SendMessage(item, 0xF0, 0, 0) == 1;
	}

	item = GetDlgItem(window, 0x52A);
	if (item) {
		Options.ScrollRate = 6 - SendMessage(item, 0x400, 0, 0);
	}

	item = GetDlgItem(window, 0x52F);
	if (item) {
		Options.Set_Score_Volume(SendMessage(item, 0x400, 0, 0) * 0.1, false);
		if (Options.ScoreVolume == 0.0f) {
			Theme.Queue_Song(Theme.What_Is_Playing());
			Theme.Stop(false);
		}
	}

	item = GetDlgItem(window, 0x532);
	if (item) {
		Options.Set_Sound_Volume(SendMessage(item, 0x400, 0, 0) * 0.1, false);
	}

	item = GetDlgItem(window, 0x536);
	if (item) {
		Options.Set_Voice_Volume(SendMessage(item, 0x400, 0, 0) * 0.1, false);
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK FUN_0055FDB0(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK FUN_0055FDB0(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK IPX_Options_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK IPX_Options_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif

// FUNCTION: GAMEMD 0x0055FC80
void Main_Options_Dialog(void)
{
	bool old_game_active = GameActive;
	GameActive = false;

	HWND handle;
	int rc;
	int in_rc;

	while (true) {
		do {
			TempOptions = Options;
			rc = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			handle = UI::BeginDialogWithContext(0xD5, FUN_0055FDB0, 0, &rc);
#else
			handle = UI::BeginDialog(0xD5, (DLGPROC)FUN_0055FDB0, 0);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!handle) {
				GameActive = old_game_active;
				return;
			}
#endif
		} while (handle == NULL);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(handle, DWL_USER, (LONG)&rc);
#endif
		OwnerDraw::Display_Dialog(handle);

		while (rc < 0) {
			if (UI::Updated() == true) {
				break;
			}
			Title_Screen_Restore();
		}

		Apply_Game_Settings(handle);
		UI::EndDialog(handle);

		switch (rc) {
			case 0x5CD:
				in_rc = -1;
				Session.Read_MultiPlayer_Settings();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				handle = UI::BeginDialogWithContext(0xD7, IPX_Options_Proc, 0, &in_rc);
#else
				handle = UI::BeginDialog(0xD7, (DLGPROC)IPX_Options_Proc, 0);
#endif
				if (handle) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
					SetWindowLong(handle, DWL_USER, (LONG)&in_rc);
#endif
					OwnerDraw::Display_Dialog(handle);

					while (in_rc < 0) {
						if (UI::Updated() == true) {
							break;
						}
						Title_Screen_Restore();
					}

					UI::EndDialog(handle);
				}
				break;

			case 0x5CE:
				Options.Hotkey_Dialog();
				break;

			default:
				Options.Save_Settings();
				GameActive = old_game_active;
				return;
		}
	}
}

namespace UI {
	int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}
extern char const * DAT_0082A248[];
extern char const * DAT_0082A254[];
extern char const * DAT_0082A260[];
extern int FUN_00407000(void);

// FUNCTION: GAMEMD 0x0055FDB0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK FUN_0055FDB0(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK FUN_0055FDB0(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	static int * _modes = NULL;
	static int _current_mode = -1;
	static bool _initialized = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int * result = DialogData::Context<int>(window);
		if (!result) return FALSE;
#else
		int * result = (int *)GetWindowLong(window, DWL_USER);
#endif
		switch (message) {
			case WM_COMMAND:
				switch (LOWORD(wparam)) {
					case 0x5CD:
					case 0x5CE:
						delete [] _modes;
						_modes = NULL;
						*result = LOWORD(wparam);
						break;
					case 0x686:
						if (HIWORD(wparam) == 0) {
							delete [] _modes;
							_modes = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							*result = 0x5CB;
#else
							*(int *)GetWindowLong(window, DWL_USER) = 0x5CB;
#endif
						}
						break;
					case 0x6ED:
						if (HIWORD(wparam) == 1) {
							Center_Window_Within_Window(window, MainWindow);
							HWND list = GetDlgItem(window, 0x6ED);
							if (list) {
								int selected = ComboBox_GetCurSel(list);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (selected == CB_ERR) break;
								const int * mode = Find_Display_Mode(_modes, ComboBox_GetItemData(list, selected));
								if (!mode) break;
								TempOptions.ScreenWidth = mode[0];
								TempOptions.ScreenHeight = mode[1];
#else
								int index = ComboBox_GetItemData(list, selected);
								TempOptions.ScreenWidth = _modes[2 * index];
								TempOptions.ScreenHeight = _modes[2 * index + 1];
#endif
								if (TempOptions.ScreenWidth != Options.ScreenWidth || TempOptions.ScreenHeight != Options.ScreenHeight) {
									Options.ScreenWidth = TempOptions.ScreenWidth;
									Options.ScreenHeight = TempOptions.ScreenHeight;
								}
							}
						}
						break;
				}
				break;
			case WM_DESTROY:
				if (_modes != NULL) {
					delete [] _modes;
					_modes = NULL;
				}
				break;
			case WM_HSCROLL:
				if (LOWORD(wparam) == SB_THUMBTRACK) {
					int index = HIWORD(wparam);
					char const * name;
					HWND handle = NULL;
					if ((HWND)lparam == GetDlgItem(window, 0x52B)) {
						int detail = index;
#if !defined(YR_X64_DX11)
						if (index) detail = 2;
#endif
						name = DAT_0082A248[detail];
						handle = GetDlgItem(window, 0x673);
					} else if ((HWND)lparam == GetDlgItem(window, 0x50F)) {
						name = DAT_0082A254[index];
						handle = GetDlgItem(window, 0x670);
					} else if ((HWND)lparam == GetDlgItem(window, 0x52A)) {
						name = DAT_0082A260[index];
						handle = GetDlgItem(window, 0x672);
					} else if ((HWND)lparam == GetDlgItem(window, 0x52F)) {
						if (_initialized) Options.Set_Score_Volume(SendMessage((HWND)lparam, 0x400, 0, 0) * 0.1, true);
					} else if ((HWND)lparam == GetDlgItem(window, 0x532)) {
						if (_initialized) Options.Set_Sound_Volume(SendMessage((HWND)lparam, 0x400, 0, 0) * 0.1, true);
					} else if ((HWND)lparam == GetDlgItem(window, 0x536)) {
						if (_initialized) Options.Set_Voice_Volume(SendMessage((HWND)lparam, 0x400, 0, 0) * 0.1, true);
					}
					if (handle) {
						wchar_t const * text = StringTable::LoadString(name, NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x229);
						SendMessage(handle, 0x4B2, 0, (LPARAM)text);
					}
				}
				break;
			case 0x497: {
				_initialized = false;
				HWND handle = GetDlgItem(window, 0x52B);
				if (handle) {
					SendMessage(handle, 0x4AC, 0, 0);
#if defined(YR_X64_DX11)
					Slider_SetRange(handle, 0, 2);
					Slider_SetPos(handle, Options.DetailLevel);
#else
					Slider_SetRange(handle, 0, 1);
					Slider_SetPos(handle, Options.DetailLevel != 0);
#endif
				}
				HWND list = GetDlgItem(window, 0x6ED);
				if (Options.AllowHiResModes) {
					_modes = EnumDisplayModes(640, 480, 4096, 4096, 16);
				} else {
					_modes = EnumDisplayModes(640, 480, 1024, 768, 16);
				}
				int * modes = _modes;
				int initial_mode = -1;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				int mode_index = 0;
#endif
				int item_index = 0;
				if (modes != NULL) {
					while (*modes != 0) {
						int width = *modes++;
						int height = *modes++;
						if (Options.AllowHiResModes || width == 640 || width == 800 || width == 1024) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							char buffer[64];
							sprintf(buffer, WindowedMode ? "%d x %d" : "%d x %d x 16", width, height);
							LRESULT index = SendMessage(list, 0x4BC, 0, (LPARAM)buffer);
							if (index >= 0) {
								ComboBox_SetItemData(list, index, item_index);
								if (width == TempOptions.ScreenWidth && height == TempOptions.ScreenHeight) initial_mode = static_cast<int>(index);
							}
#else
							if (width == TempOptions.ScreenWidth && height == TempOptions.ScreenHeight) initial_mode = mode_index;
							char buffer[64];
							sprintf(buffer, "%d x %d x 16", width, height);
							int index = SendMessage(list, 0x4BC, 0, (LPARAM)buffer);
							ComboBox_SetItemData(list, index, item_index);
							mode_index++;
#endif
							item_index++;
						} else {
							item_index++;
						}
					}
				}
				ComboBox_SetCurSel(list, initial_mode);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				EnableWindow(list, ComboBox_GetCount(list) > 0);
#endif
				_current_mode = initial_mode;
				handle = GetDlgItem(window, 0x50F);
				if (handle) {
					SendMessage(handle, 0x4AC, 0, 0);
					Slider_SetRange(handle, 0, 2);
					Slider_SetPos(handle, Options.Difficulty);
				}
				handle = GetDlgItem(window, 0x601);
				if (handle) Button_SetCheck(handle, Options.ActionLines != false);
				handle = GetDlgItem(window, 0x604);
				if (handle) Button_SetCheck(handle, Options.ShowHidden != false);
				handle = GetDlgItem(window, 0x602);
				if (handle) Button_SetCheck(handle, Options.ToolTips != false);
				handle = GetDlgItem(window, 0x52A);
				if (handle) {
					SendMessage(handle, 0x4AC, 0, 0);
					Slider_SetRange(handle, 0, 6);
					Slider_SetPos(handle, 6 - Options.ScrollRate);
				}
				int available = FUN_00407000();
				handle = GetDlgItem(window, 0x52F);
				if (handle) {
					SendMessage(handle, 0x4AE, 0, 0);
					Slider_SetRange(handle, 0, 10);
					Slider_SetPos(handle, (int)(Options.ScoreVolume * 10.0 + 0.5));
					EnableWindow(handle, available);
				}
				handle = GetDlgItem(window, 0x532);
				if (handle) {
					SendMessage(handle, 0x4AE, 0, 0);
					Slider_SetRange(handle, 0, 10);
					Slider_SetPos(handle, (int)(Options.SoundVolume * 10.0 + 0.5));
					EnableWindow(handle, available);
				}
				handle = GetDlgItem(window, 0x536);
				if (handle) {
					SendMessage(handle, 0x4AE, 0, 0);
					Slider_SetRange(handle, 0, 10);
					Slider_SetPos(handle, (int)(Options.VoiceVolume * 10.0 + 0.5));
					EnableWindow(handle, available);
				}
				_initialized = true;
				break;
			}
		}
		return 0;
	}
	return rc;
}


#include "ccini.h"
#include "rawfile.h"
#include "firewall.h"

extern WinsockInterfaceClass * PacketTransport;
extern CCINIClass RA2MDINI;

bool __fastcall Focus_Next_Tab_Item(HWND window, bool previous);

// FUNCTION: GAMEMD 0x00560480
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK IPX_Options_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK IPX_Options_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	static int _current_ipx = -1;

	HWND handle;
	int i;
	bool inited;
	int *result;
	char socket_string[16];
	char addr_string[32];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, IDCANCEL)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif

	if (rc == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		result = DialogData::Context<int>(window);
		if (!result) return FALSE;
#else
		result = (int *)GetWindowLong(window, DWL_USER);
#endif

		switch (message) {
			case 0x497: {
				char addr_str[64];
				HWND combobox = GetDlgItem(window, 0x5D4);

				inited = false;
				if (PacketTransport == NULL) {
					PacketTransport = new IPXInterfaceClass;
					PacketTransport->Init();
					inited = true;
				}

				if (PacketTransport != NULL) {
					DebugString("Creating IPX Interface\n");
					IPXInterfaceClass *ipxi = (IPXInterfaceClass *)PacketTransport;
					for (i = 0; i < 20; i++) {
						if (ipxi->Get_Network_Card_Address_As_String(i, addr_str, sizeof(addr_str))) {
							DebugString("Got address for network card %d\n", i);
							DebugString("Address is %s\n", addr_str);
							if (SendMessage(combobox, 0x4B8, 0, (LPARAM)addr_str) == -1) {
								SendMessage(combobox, 0x4BC, 0, (LPARAM)addr_str);
							}
						}
					}
				}

				if (inited) {
					delete PacketTransport;
					PacketTransport = NULL;
				}

				if (SendMessage(combobox, CB_GETCOUNT, 0, 0) == 0) {
					SendMessage(combobox, 0x4C2, 0, (LPARAM)StringTable::LoadString("TXT_NO_BOUND_NET_CARD", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x37E));
				}
				int netcard = Options.NetCard;
				if (netcard < 0 || netcard >= SendMessage(combobox, CB_GETCOUNT, 0, 0)) {
					netcard = 0;
				}
				SendMessage(combobox, CB_SETCURSEL, netcard, 0);
				SendMessage(window, 0x464, 0, 0);

				_current_ipx = -1;
				handle = GetDlgItem(window, 0x5D1);
				if (Options.Socket != 0xFFFF) {
					sprintf(socket_string, "%d", Options.Socket);
					SendMessage(handle, 0x4B4, 0, (LPARAM)socket_string);
				}
				SendMessage(handle, EM_LIMITTEXT, 5, 0);
				handle = GetDlgItem(window, 0x5D3);
				if (strlen(Options.DestNet)) {
					SendMessage(handle, 0x4B4, 0, (LPARAM)Options.DestNet);
				}
				SendMessage(handle, EM_LIMITTEXT, 11, 0);
				if (Session.SendDelay) {
					SendDlgItemMessage(window, 0x762, BM_SETCHECK, 1, 0);
				} else {
					SendDlgItemMessage(window, 0x762, BM_SETCHECK, 0, 0);
				}
				handle = GetDlgItem(window, 0x5D7);
				if (handle != (HWND)-1 && Session.PortNumberOverride) {
					sprintf(socket_string, "%d", Session.PortNumberOverride);
					SendMessage(handle, 0x4B4, 0, (LPARAM)socket_string);
				}
				return(0);
			}

			case 0x4DB:
				Focus_Next_Tab_Item((HWND)lparam, wparam != 0);
				return(0);

			case WM_COMMAND: {
				switch (LOWORD(wparam)) {
					case IDOK: {
						handle = GetDlgItem(window, 0x5D1);
						SendMessage(handle, 0x4B5, sizeof(socket_string), (LPARAM)socket_string);
						unsigned short socket;
						if (strlen(socket_string)) {
							socket = atoi(socket_string);
							if (strlen(socket_string) > 5 || socket > 16383) {
								WWMessageBox().Process(StringTable::LoadString("TXT_INVALID_SOCKET", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x3D7), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x3D7), NULL, NULL);
								return(0);
							}
						} else {
							socket = -1;
						}
						handle = GetDlgItem(window, 0x5D3);
						SendMessage(handle, 0x4B5, sizeof(addr_string), (LPARAM)addr_string);
						char dest_net[32];
						strncpy(dest_net, addr_string, sizeof(addr_string));

						if (strlen(addr_string)) {
							int i = 0;
							char *octet = strtok(addr_string, ".");
							int net[4];
							net[0] = -1;
							net[1] = -1;
							net[2] = -1;
							net[3] = -1;
							if (octet != NULL) {
								while (octet) {
									sscanf(octet, "%x", &net[i]);
									i++;
									octet = strtok(NULL, ".");
								}
							}
							if ((unsigned char)net[0] != net[0] || (unsigned char)net[1] != net[1] || (unsigned char)net[2] != net[2] || (unsigned char)net[3] != net[3]) {
								WWMessageBox().Process(StringTable::LoadString("TXT_DESTNET_ADDR_ERROR", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x3F9), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x3F9), NULL, NULL);
								return(0);
							}
						}

						handle = GetDlgItem(window, 0x5D4);
						Options.NetCard = SendMessage(handle, CB_GETCURSEL, 0, 0);
						Options.Socket = socket;
						strcpy(Options.DestNet, dest_net);

						handle = GetDlgItem(window, 0x5D7);
						char port_string[32];
						memset(port_string, 0, sizeof(port_string));
						SendMessage(handle, 0x4B5, 8, (LPARAM)port_string);
						char port_copy[32];
						strncpy(port_copy, port_string, sizeof(port_string));
						int port = atoi(port_copy);
						if (port > 0xFFFF) {
							WWMessageBox().Process(StringTable::LoadString("TXT_PORT_NUMBER_ERROR", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x422), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x422), NULL, NULL);
							return(0);
						}

						if (SendDlgItemMessage(window, 0x762, BM_GETCHECK, 0, 0) == 1) {
							if (!Session.SendDelay) {
								WWMessageBox().Process(StringTable::LoadString("TXT_FIREWALL_SETTINGS_WARNING1", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x42B), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x42B), NULL, NULL);
							}
							Session.SendDelay = true;
						} else {
							Session.SendDelay = false;
						}

						if (port > 0 && Session.PortNumberOverride == 0) {
							WWMessageBox().Process(StringTable::LoadString("TXT_FIREWALL_SETTINGS_WARNING2", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x436), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x436), NULL, NULL);
						}
						Session.PortNumberOverride = port;
						FirewallHelper.Clear();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						RawFileClass file(YR::Files::Settings());
#else
						RawFileClass file("RA2MD.INI");
#endif
						RA2MDINI.Put_Bool("MultiPlayer", "SendDelay", Session.SendDelay);
						RA2MDINI.Put_Int("MultiPlayer", "PortNumberOverride", Session.PortNumberOverride, 0);
						RA2MDINI.Save(file, false);
						break;
					}

					case IDCANCEL:
						break;

					case 0x5D4:
						handle = GetDlgItem(window, 0x5D4);
						_current_ipx = SendMessage(handle, CB_GETCURSEL, 0, 0);
						return(0);

					default:
						return(0);
				}
				*result = 2;
			}
		}
		rc = 0;
	}

	return(rc);
}

#include "filesystem.h"

extern int SidebarWidth;
Rect Get_Title_Screen_Area(void);
void Relayout_Interface_Art(int width, int height);
HWND WS_Next_Lower_Dialog(HWND window);
#if defined(YR_X64_DX11)
bool Replace_Window_Surface(DSurface *surface);
#endif

namespace OwnerDraw {
	void __fastcall UpdateControlPosition(HWND dialog, LPARAM lparam);
}

// FUNCTION: GAMEMD 0x00560BF0
bool Change_Display_Mode(int width, int height)
{
#if defined(YR_X64_DX11)
	YR::Display::Reset_Battlefield_Zoom();
#endif
	DebugString("About to set video mode\n");

	Point2D oldsize(VideoModeWidth, VideoModeHeight);

	int redleft = DSurface::Get_Red_Left();
	int redright = DSurface::Get_Red_Right();
	int greenleft = DSurface::Get_Green_Left();
	int greenright = DSurface::Get_Green_Right();
	int blueleft = DSurface::Get_Blue_Left();
	int blueright = DSurface::Get_Blue_Right();

#if defined(YR_X64_DX11)
	const HWND window = MainWindow;
	RECT old_window{};
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int previous_sidebar_scale = YR::Display::Sidebar_Scale_Percent();
	YR::Display::Apply_Sidebar_Scale(Options.SidebarScale, width, height);
	const int sidebar_gap = YR::Display::Sidebar_Screen_Width();
	const int sidebar_height = YR::Display::Sidebar_Virtual_Height(height);
#else
	const int sidebar_gap = VisibleRect.Width - Get_Title_Screen_Area().Width;
	const int sidebar_height = height;
#endif
	// A failed mode change leaves the old surfaces and their layout in place.
	const auto fail_mode = [&] {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Display::Set_Sidebar_Scale_Percent(previous_sidebar_scale);
#endif
		return false;
	};
	if (width <= sidebar_gap || height <= 32 || !GetWindowRect(window, &old_window)) return fail_mode();

	// Allocate every surface before changing the window, visible dimensions, or
	// the mouse's RGB565 target. An allocation failure leaves the old mode live.
	const int play_width = width - sidebar_gap;
	auto primary = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(width, height));
	auto hidden = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(width, height));
	auto alternate = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(width, height));
	auto composite = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(play_width, height));
	auto tile = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(play_width, height));
	auto sidebar = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(SidebarWidth, sidebar_height));
	if (!primary || !hidden || !alternate || !composite || !tile || !sidebar) return fail_mode();

	Hide_Mouse();
	if (!(WindowedMode ? WindowData::Resize_Centered(window, width, height)
	                   : WindowData::Cover_Monitor(window))) {
		Show_Mouse();
		return fail_mode();
	}
	if (!Set_Video_Mode(window, width, height, 16) || !Replace_Window_Surface(primary.get())) {
		Set_Video_Mode(window, oldsize.X, oldsize.Y, 16);
		SetWindowPos(window, nullptr, old_window.left, old_window.top,
			old_window.right - old_window.left, old_window.bottom - old_window.top, SWP_NOACTIVATE | SWP_NOZORDER);
		Show_Mouse();
		return fail_mode();
	}
	primary.release();
	VisibleRect = Rect(0, 0, width, height);
	delete std::exchange(HiddenSurface, hidden.release());
	delete std::exchange(AlternateSurface, alternate.release());
	delete std::exchange(CompositeSurface, composite.release());
	delete std::exchange(TileSurface, tile.release());
	delete std::exchange(SidebarSurface, sidebar.release());
	// Create_Memory_Surface zeroes both buffers before their roles are assigned.
	YR::Display::Note_Terrain_Clear(*CompositeSurface, 0);
	YR::Display::Note_Terrain_Clear(*TileSurface, 0);
#else
	Hide_Mouse();

	Wait_Blit();

	if (WindowedMode == true) {
		VisibleRect = Rect(0, 0, width, height);
		VideoModeWidth = width;
		VideoModeHeight = height;
		DebugString("VisibleRect: %dx%d\n", width, height);
	} else {
		if (MouseCursor != NULL) {
			DebugString("Removing mouse handler\n");
			delete MouseCursor;
			MouseCursor = NULL;
		}

		if (VisibleSurface != NULL) {
			DebugString("Deleting primary surface\n");
			delete VisibleSurface;
			VisibleSurface = NULL;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int old_depth = VideoModeBitsPerPixel;
		const bool mode_changed = Set_Video_Mode(MainWindow, width, height, 16);
		if (mode_changed) VisibleSurface = DSurface::Create_Primary();
		if (!VisibleSurface) {
			DebugString("New display mode or primary surface unavailable.\n");
			if (mode_changed && !Set_Video_Mode(MainWindow, oldsize.X, oldsize.Y, old_depth)) {
				Emergency_Exit();
				return false;
			}
#else
		if (!Set_Video_Mode(MainWindow, width, height, 16)) {
			DebugString("Set_Video_Mode failed.\n");
#endif

			DebugString("Restoring primary surface\n");
			VisibleSurface = DSurface::Create_Primary();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!VisibleSurface) {
				Emergency_Exit();
				return false;
			}
#endif

			DebugString("Restoring mouse handler\n");
			MouseCursor = new WWMouseClass((DSurface *)VisibleSurface, MainWindow);

			void const * mouseshp = FileSystem::LoadFile("MOUSE.SHA", false);
			if (mouseshp != NULL) {
				Point2D hotspot = Point2D(0, 0);
				Set_Mouse_Cursor(hotspot, (ShapeSet const *)mouseshp, 0);
			}

			Map.Set_Default_Mouse(MOUSE_NORMAL);
			Map.Override_Mouse_Shape(MOUSE_NORMAL);

			Show_Mouse();

			return(false);
		}

		DebugString("Mode apparently set OK\n");
		VisibleRect = Rect(0, 0, width, height);
		DebugString("VisibleRect: %dx%d\n", width, height);
	}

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

	if (CompositeSurface != NULL) {
		DebugString("Deleting CompositeSurface\n");
		delete CompositeSurface;
		CompositeSurface = NULL;
	}

	if (WindowedMode == false) {
		DebugString("Setting new window size to %dx%d\n", width, height);
		SetWindowPos(MainWindow, HWND_TOP, 0, 0, width, height, SWP_NOMOVE);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		DebugString("Creating primary surface\n");
		VisibleSurface = DSurface::Create_Primary();
#endif
	} else {
		DebugString("Setting new window size to %dx%d\n", width, height);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		WindowData::Resize_Centered(MainWindow, width, height);
#else
		RECT windowrect;
		SetRect(&windowrect, 0, 0, width, height);
		AdjustWindowRectEx(&windowrect, GetWindowLong(MainWindow, GWL_STYLE), GetMenu(MainWindow) != 0, GetWindowLong(MainWindow, GWL_EXSTYLE));
		MoveWindow(MainWindow, 0, 0, windowrect.right - windowrect.left, windowrect.bottom - windowrect.top, TRUE);
#endif
	}
#endif

	Rect temp = Get_Title_Screen_Area();

#if !defined(YR_X64_DX11)
	Allocate_Surfaces(VisibleRect, Rect(0, 0, temp.Width, VisibleRect.Height), Rect(0, 0, temp.Width, VisibleRect.Height), Rect(0, 0, SidebarWidth, VisibleRect.Height), false);
#endif
	LogicalSurface = HiddenSurface;

	DebugString("Recalc color remap tables\n");
	ConvertClass::Reinitialize_Hicolor_Tables(redleft, redright, greenleft, greenright, blueleft, blueright);

	if (MouseCursor == NULL) {
		MouseCursor = new WWMouseClass((DSurface *)VisibleSurface, MainWindow);

		void const * mouseshp = FileSystem::LoadFile("MOUSE.SHA", false);
		if (mouseshp != NULL) {
			Point2D hotspot = Point2D(0, 0);
			Set_Mouse_Cursor(hotspot, (ShapeSet const *)mouseshp, 0);
		}

		Map.Set_Default_Mouse(MOUSE_NORMAL);
		Map.Override_Mouse_Shape(MOUSE_NORMAL);

		Show_Mouse();
	} else {
		((WWMouseClass *)MouseCursor)->Calc_Confining_Rect();
	}

	Map.Set_View_Dimensions(temp);
	Relayout_Interface_Art(VideoModeWidth, VideoModeHeight);
	Map.Init_IO();
	Map.Activate(1);
	Map.Reposition_Sidebar();
	Map.Flag_To_Redraw(GS_REDRAW_ALL);

	HWND dialog = WS_Top_Window();
	while (dialog != NULL) {
		On_WM_NCDESTROY(dialog);
		OwnerDraw::UpdateControlPosition(dialog, (LPARAM)&oldsize);
		dialog = WS_Next_Lower_Dialog(dialog);
	}

	Show_Mouse();

	DebugString("Mode change complete.\n");

	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Confirm_Mode_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK Confirm_Mode_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
void __fastcall Darken_Surface(Surface * surface, bool flag);

// FUNCTION: GAMEMD 0x00561180
bool Test_Display_Mode_Dialog(int width, int height)
{
	int rc = -1;

	DebugString("Testing display mode @ %dx%d\n", width, height);
	Hide_Mouse();
	HiddenSurface->Fill(0);
	Update_Visible_Surface();

	if (!Change_Display_Mode(width, height)) {
#if defined(YR_X64_DX11)
		Show_Mouse();
#endif
		return(false);
	}

	HiddenSurface->Fill(0);
	Update_Visible_Surface();
	Show_Mouse();
	Darken_Surface(NULL, true);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = UI::BeginDialogWithContext(0xD9, Confirm_Mode_Dialog_Proc, 0, &rc);
	if (!dialog) {
		Change_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
		LogicalSurface = HiddenSurface;
		return false;
	}
#else
	HWND dialog = UI::BeginDialog(0xD9, (DLGPROC)Confirm_Mode_Dialog_Proc, 0);
#endif
	if (dialog) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, DWL_USER, (LONG)&rc);
#endif
		OwnerDraw::Display_Dialog(dialog);

		CDTimerClass<SystemTimerClass> timer = 10 * TIMER_SECOND;
		while (rc < 0) {
			if (UI::Updated() == true) {
				break;
			}
			Title_Screen_Restore();
			if (timer <= 0) {
				PostMessage(dialog, WM_COMMAND, 0x6CA, 0);
				timer = 5 * TIMER_SECOND;
			}
		}

		UI::EndDialog(dialog);
		if (rc != 1) {
			DebugString("Resetting display mode @ %dx%d\n", Options.ScreenWidth, Options.ScreenHeight);
			Change_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
			LogicalSurface = HiddenSurface;
			return(false);
		}
	}

	DebugString("Keeping display mode @ %dx%d\n", width, height);
	LogicalSurface = HiddenSurface;
	return(true);
}

// FUNCTION: GAMEMD 0x00561350
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Confirm_Mode_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Confirm_Mode_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x6CA)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int * result = DialogData::Context<int>(window);
		if (!result) return FALSE;
#else
		int * result = (int *)GetWindowLong(window, DWL_USER);
#endif
		switch (message) {
			case WM_COMMAND:
				switch (LOWORD(wparam)) {
					case 0x5C1:
						*result = 1;
						break;

					case 0x6CA:
						*result = 2;
						return(0);
				}
				break;

			case 0x497: {
				wchar_t const * text = StringTable::LoadString("GUI:ConfirmModeChange", NULL, "D:\\ra2mdpost\\MainOpt.cpp", 0x5DD);
				HWND item = GetDlgItem(window, 0x5DB);
				SendMessage(item, 0x4B2, 0, (LPARAM)text);
				return(0);
			}
		}
		return(0);
	}
	return(rc);
}


// FUNCTION: GAMEMD 0x00561400
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Display_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Display_Options_Dialog_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	enum {
		MIN_WIDTH = 640,
		MIN_HEIGHT = 480,
		MAX_WIDTH = 1024,
		MAX_HEIGHT = 768,
		MAX_HI_WIDTH = 4096,
		MAX_HI_HEIGHT = 4096,
	};

	static int * _modes = NULL;
	static int _current_mode = -1;
	static int _previous_mode = -1;
	static bool _initialized = true;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x686)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	int rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (rc != 0) {
		return(rc);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int * result = DialogData::Context<int>(window);
	if (!result) return FALSE;
#else
	int * result = (int *)GetWindowLong(window, DWL_USER);
#endif
	switch (message) {
		case WM_COMMAND:
			switch (LOWORD(wparam)) {
				case 0x5D9: {
					HWND list = GetDlgItem(window, 0x5D9);
					_current_mode = ListBox_GetCurSel(list);
				}
				break;

				case 1:
				case 0x6CB: {
					if (_previous_mode != _current_mode) {
						Center_Window_Within_Window(window, MainWindow);
						HWND list = GetDlgItem(window, 0x5D9);
						if (list) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (_current_mode != LB_ERR) {
								const int * mode = Find_Display_Mode(_modes, ListBox_GetItemData(list, _current_mode));
								if (mode) {
									TempOptions.ScreenWidth = mode[0];
									TempOptions.ScreenHeight = mode[1];
								}
							}
#else
							int index = ListBox_GetItemData(list, _current_mode);
							int * modes = &_modes[2 * index];
							TempOptions.ScreenWidth = modes[0];
							TempOptions.ScreenHeight = modes[1];
#endif
						}
					}
					HWND button = GetDlgItem(window, 0x674);
					if (button) {
						Options.StretchMovies = Button_GetCheck(button) == BST_CHECKED;
					}
					delete [] _modes;
					_modes = NULL;
					*result = 1;
				}
				break;

				case 0x686:
					delete [] _modes;
					_modes = NULL;
					*result = 2;
					break;
			}
			break;

		case 0x497: {
			HWND list = GetDlgItem(window, 0x5D9);
			if (Options.AllowHiResModes) {
				_modes = EnumDisplayModes(MIN_WIDTH, MIN_HEIGHT, MAX_HI_WIDTH, MAX_HI_HEIGHT, 16);
			} else {
				_modes = EnumDisplayModes(MIN_WIDTH, MIN_HEIGHT, MAX_WIDTH, MAX_HEIGHT, 16);
			}
			int * modes = _modes;
			int item_index = 0;
			int initial_mode = -1;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			int mode_index = 0;
#endif
			if (modes != NULL) {
				while (*modes != 0) {
					int width = *modes++;
					int height = *modes++;
					if (Options.AllowHiResModes || width == MIN_WIDTH || width == 800 || width == MAX_WIDTH) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						char buffer[64];
						sprintf(buffer, WindowedMode ? "%d x %d" : "%d x %d x 16", width, height);
						LRESULT index = SendMessage(list, 0x4C8, 0, (LPARAM)buffer);
						if (index >= 0) {
							ListBox_SetItemData(list, index, item_index);
							if (width == TempOptions.ScreenWidth && height == TempOptions.ScreenHeight) initial_mode = static_cast<int>(index);
						}
#else
						if (width == TempOptions.ScreenWidth && height == TempOptions.ScreenHeight) {
							initial_mode = mode_index;
						}
						char buffer[64];
						sprintf(buffer, "%d x %d x 16", width, height);
						int index = (int)SendMessage(list, 0x4C8, 0, (LPARAM)buffer);
						ListBox_SetItemData(list, index, item_index);
						mode_index++;
#endif
						item_index++;
					} else {
						item_index++;
					}
				}
			}
			ListBox_SetCurSel(list, initial_mode);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			EnableWindow(list, ListBox_GetCount(list) > 0);
#endif
			_initialized = true;
			_current_mode = initial_mode;
			_previous_mode = initial_mode;

			HWND button = GetDlgItem(window, 0x674);
			if (button) {
				bool stretch = Options.StretchMovies == true && DSurface::AllowStretchBlits == true;
				Button_SetCheck(button, stretch != false);
				EnableWindow(button, (BOOL)DSurface::AllowStretchBlits);
			}
		}
		break;

	}
	return(0);
}

char const * DAT_0082A248[3] = {
	"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH"
};

char const * DAT_0082A254[3] = {
	"TXT_EASY", "TXT_NORMAL", "TXT_HARD"
};

char const * DAT_0082A260[7] = {
	"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM", "TXT_FAST", "TXT_FASTER", "TXT_FASTEST"
};
