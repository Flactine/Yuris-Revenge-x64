// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "../modern/dialog_data.h"
#endif
#include "msgbox.h"
#include "_xmouse.h"
#include "globals.h"
#include "init.h"
#include <windows.h>
#undef LoadString

// SYNTHETIC: GAMEMD 0x005D3470 SYMBOL
// _$E2

class Surface;
void __fastcall Darken_Surface(Surface * surface, bool flag);

namespace OwnerDraw { void Display_Dialog(HWND window); }
namespace UI {
	HWND __fastcall BeginDialog(int resource, DLGPROC proc, int param);
	void __fastcall EndDialog(HWND window);
	bool Updated(void);
	int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}

bool On_WM_MOVING(HWND window, WPARAM wparam, LPARAM lparam);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
BOOL CALLBACK Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
void __fastcall Message_Box_On_WM_COMMAND(HWND window, int id, int control, int notify_code);
int FUN_00ABFC18;
int FUN_00ABFC1C;
int FUN_00ABFC20;
int FUN_00ABFC24;

// FUNCTION: GAMEMD 0x005D3490
int WWMessageBox::Process(wchar_t const * msg, wchar_t const * b1txt, wchar_t const * b2txt, wchar_t const * b3txt, bool preserve, char const * status_key)
{
	int retval = -1;
	int numbuttons = 0;

	int mousestate = MouseCursor->Get_Mouse_State();

	bool hasmsg = (msg != NULL && msg[0] != L'\0');
	bool has1 = (b1txt != NULL && b1txt[0] != L'\0');
	bool has2 = (b2txt != NULL && b2txt[0] != L'\0');
	bool has3 = (b3txt != NULL && b3txt[0] != L'\0');

	Darken_Surface(NULL, true);

	int id = 0xCE;
	if (has3) {
		id = 0x121;
	} else if (has2) {
		id = 0x120;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = UI::BeginDialogWithContext(id, Message_Box_Proc, 0, &retval);
#else
	HWND dialog = UI::BeginDialog(id, Message_Box_Proc, 0);
#endif
	if (dialog != NULL) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, DWL_USER, (LONG)&retval);
#endif

		if (hasmsg) {
			HWND item = GetDlgItem(dialog, 0x5B0);
			SendMessage(item, 0x4B2, 0, (LPARAM)msg);
		}
		if (has1) {
			HWND item = GetDlgItem(dialog, 0x5AE);
			SendMessage(item, 0x4B2, 0, (LPARAM)b1txt);
			numbuttons = 1;
		}
		if (has2) {
			HWND item = GetDlgItem(dialog, 2);
			SendMessage(item, 0x4B2, 0, (LPARAM)b2txt);
			numbuttons = 2;
		}
		if (has3) {
			HWND item = GetDlgItem(dialog, 0x5AF);
			SendMessage(item, 0x4B2, 0, (LPARAM)b3txt);
			numbuttons = 3;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (status_key && *status_key) SetPropA(dialog,"YR.MessageBox.StatusKey",const_cast<char*>(status_key));
#endif
		OwnerDraw::Display_Dialog(dialog);

		if (numbuttons > 0) {
			while (MouseCursor->Get_Mouse_State()) {
				MouseCursor->Show_Mouse();
			}
			while (retval < 0) {
				if (UI::Updated()) {
					break;
				}
				if (!GameActive) {
					Title_Screen_Restore(false);
				}
			}
		} else {
			retval = 0;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        RemovePropA(dialog,"YR.MessageBox.StatusKey");
#endif
		UI::EndDialog(dialog);
	}

	while (mousestate < MouseCursor->Get_Mouse_State()) {
		MouseCursor->Hide_Mouse();
	}

	return retval;
}

// FUNCTION: GAMEMD 0x005D36A0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
BOOL CALLBACK Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DialogData::Handle_Close_Command(window, message, wparam, IDCANCEL)) return TRUE;
	INT_PTR rc = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	BOOL rc = UI::StandardWndProc(window, message, wparam, lparam);
#endif

	if (rc == FALSE) {
		switch (message) {
			case WM_COMMAND:
				Message_Box_On_WM_COMMAND(window, LOWORD(wparam), 0, HIWORD(wparam));
				rc = FALSE;
				break;

			case WM_MOVING:
				rc = On_WM_MOVING(window, wparam, lparam);
				break;

			default:
				rc = FALSE;
				break;
		}
	}

	return rc;
}

// FUNCTION: GAMEMD 0x005D3760
void __fastcall Message_Box_On_WM_COMMAND(HWND window, int id, int control, int notify_code)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int * retval = DialogData::Context<int>(window);
	if (!retval) return;
#else
	int * retval = (int *)GetWindowLong(window, DWL_USER);
#endif

	switch (id) {
		case 1:
		case 2:
			if (notify_code == 0) {
				*retval = 1;
			}
			break;

		case 0x5AE:
			if (notify_code == 0) {
				*retval = 0;
			}
			break;

		case 0x5AF:
			if (notify_code == 0) {
				*retval = 2;
			}
			break;
	}
}
