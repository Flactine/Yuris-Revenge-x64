// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/collection_ui.h"
#include "game/file_names.h"
#include "game/window_title.h"
#include "game/extensions/gesture_pixels.h"
#include "game/extensions/heading.h"
#include "game/extensions/yrpp_b_commands.h"
#include "game/spawn_playback.h"
#include "game/spawn_replay_bar.h"
#include "keyboard.h"
#endif
#include <windows.h>
#include <imm.h>
#include "ftimer.h"
#include "winstub.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_tooltip.h"
#include "ccfile.h"
#include "cctooltip.h"
#include "cdcntrl.h"
#include "convert.h"
#include "dbgprint.h"
#include "draw.h"
#include "dsaudio.h"
#include "dsurface.h"
#include "globals.h"
#include "init.h"
#include "misc.h"
#include "movie.h"
#include "movies.h"
#include "pcx.h"
#include "resource.h"
#include "theme.h"
#include "webbrowser.h"
#include "win.h"
#include "windlg.h"
#include "winfix.h"
#include "wsproto.h"
#include "wwmous.h"
#include "mainopt.h"
#include "conquer.h"
#include "bsurface.h"
#include <commctrl.h>
#include <math.h>
#include "geometry.h"
#if defined(YR_X64_DX11)
#include "display/game_cursor_clip.h"
#include "display/native_cursor.h"
#include "display/lighting_controls.h"
#include "session.h"
extern bool UserInputLocked;
extern bool Isolated_Input_Playback();
#include "display/game_dialog_viewport.h"
#include "display/game_display.h"
#include "game/battlefield_camera.h"
#include "game/distribution.h"
#include "game/client_options.h"
#include "game/extensions/local_scene.h"
#include "game/client_icons.h"
#include "game/type_select.h"
#include "game/spawn.h"
#include "game/sidebar_scale.h"
#include "game/gpu_sprite_batch.h"
#include "game/battle_capture.h"
#include "game/lighting_input.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "display/window_presentation.h"
#include "display/chat_ime.h"
#include "game/loading_notes.h"
#include "game_exit.h"
#include "resource_ids.h"
#include "window_data.h"
#endif

HINSTANCE ProgramInstance;

HWND MainWindow;

// SYNTHETIC: GAMEMD 0x007771B0 SYMBOL
// _$E2

// SYNTHETIC: GAMEMD 0x007771D0 SYMBOL
// _$E67
// SYNTHETIC: GAMEMD 0x00777200 SYMBOL
// _$E70
// SYNTHETIC: GAMEMD 0x00777220 SYMBOL
// _$E73
// SYNTHETIC: GAMEMD 0x00777240 SYMBOL
// _$E76
// SYNTHETIC: GAMEMD 0x00777260 SYMBOL
// _$E79
// SYNTHETIC: GAMEMD 0x00777280 SYMBOL
// _$E82
// SYNTHETIC: GAMEMD 0x007772A0 SYMBOL
// _$E85
// SYNTHETIC: GAMEMD 0x007772E0 SYMBOL
// _$E88
// SYNTHETIC: GAMEMD 0x00777310 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x00777340 SYMBOL
// _$E94
// SYNTHETIC: GAMEMD 0x00777370 SYMBOL
// _$E97
// SYNTHETIC: GAMEMD 0x00777380 SYMBOL
// _$E100

namespace Game { HIMC hIMC; }

void __cdecl FUN_004068E0(char const * format, ...);
void __fastcall Pause_Ingame_Movie(bool state);
void Audio_Focus_Lose(void);
void Audio_Focus_Regain(void);

extern Mouse * MouseCursor;
bool DAT_00B73560;

// SYNTHETIC: GAMEMD 0x007773A0 SYMBOL
// _$E103

// FUNCTION: GAMEMD 0x007773C0
void Focus_Loss(void)
{
	FUN_004068E0("Focus_Loss()\n");
	Pause_Ingame_Movie(true);
	Audio_Focus_Lose();
	if (MouseCursor) {
		DAT_00B73560 = MouseCursor->Is_Captured();
		FUN_004068E0("Focus_Loss(): _MouseCaptured = %s\n", DAT_00B73560 ? "true" : "false");
		MouseCursor->Release_Mouse();
	}
}


// FUNCTION: GAMEMD 0x00777420
void Focus_Restore(void)
{
	FUN_004068E0("Focus_Restore()\n");
	Audio_Focus_Regain();
	FUN_004068E0("Focus_Restore(): _MouseCaptured = %s\n", DAT_00B73560 ? "true" : "false");
	if (MouseCursor && DAT_00B73560 == true && !Debug_Map) {
		MouseCursor->Capture_Mouse();
	}
#if !defined(YR_X64_DX11)
	if (!WindowedMode) {
		if (AlternateSurface != NULL) {
			((DSurface *)AlternateSurface)->Restore_Check();
		}
		if (HiddenSurface != NULL) {
			((DSurface *)HiddenSurface)->Restore_Check();
		}
		if (CompositeSurface != NULL && ((DSurface *)CompositeSurface)->Restore_Check()) {
			if (!ScenarioActive || ::Frame > 16) {
				CompositeSurface->Fill(0);
			}
		}
		if (TileSurface != NULL && ((DSurface *)TileSurface)->Restore_Check()) {
			if (!ScenarioActive || ::Frame > 16) {
				TileSurface->Fill(0);
			}
		}
		if (SidebarSurface != NULL && ((DSurface *)SidebarSurface)->Restore_Check()) {
			Map.IsForceCompleteRedraw = true;
			if (!ScenarioActive || ::Frame > 16) {
				SidebarSurface->Fill(0);
			}
		}
		if (VisibleSurface != NULL && ((DSurface *)VisibleSurface)->Restore_Check()) {
			if (!ScenarioActive || ::Frame > 16) {
				VisibleSurface->Fill_Rect(VisibleRect, 0);
			}
		}
	}
#endif
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
	InvalidateRect(MainWindow, 0, 0);
	Pause_Ingame_Movie(false);
	if (WS_Top_Window()) {
		SetActiveWindow(WS_Top_Window());
		SetFocus(WS_Top_Window());
#if defined(YR_X64_DX11)
		if (HWND dialog = WS_Top_Window(); dialog && IsWindowVisible(dialog)) {
			RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
		}
#endif
	}
}

namespace Game { bool __fastcall IsMoviePlaying(void); void __fastcall BlitMovie(void); }
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL (WM_MOUSELAST+1)
#endif
#ifndef GET_WHEEL_DELTA_WPARAM
#define GET_WHEEL_DELTA_WPARAM(wParam) ((short)HIWORD(wParam))
#endif
bool _MouseWheel;
bool DAT_00A8ED81;
int IMEResult;
wchar_t IMEResultString[257];
extern Mouse * MouseCursor;

namespace OwnerDraw { int __fastcall ServiceIMEMessage(HWND window, UINT message, WPARAM wparam, LPARAM lparam); }

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static YR::Spawn::ClientIcons clientIcons;

static HWND Active_Main_Menu()
{
	return WS_Top_Window_ID() == IDD_MAIN_MENU ? WS_Top_Window() : nullptr;
}
#endif

#if defined(YR_X64_DX11)
extern int VideoModeWidth;
extern int VideoModeHeight;
void Trace_Startup(char const *stage, HRESULT result);

static WindowPresentation::GameCursorClip GameCursor;

// The main window deliberately has no CS_DBLCLKS: changing it would also
// reroute every second left or right press. Only track the middle button.
static struct {
	POINT position{};
	DWORD time{};
	bool pending{};
	YR::Display::BattleCapture::InputStamp view{};
} MiddleClick;

static bool Battlefield_Gesture(HWND hwnd, UINT message, WPARAM keys, LPARAM position)
{
	const bool wheel = message == WM_MOUSEWHEEL;
	const POINTS client = MAKEPOINTS(position);
	POINT screen{client.x, client.y};
	const bool previous = MiddleClick.pending && YR::Display::battleCapture.Accepts(MiddleClick.view);
	MiddleClick.pending = false;
	if (hwnd != MainWindow || !GameActive || !ScenarioActive || !TacticalActive) return false;
	if (!GameInFocus || SpecialDialog || WS_Top_Window() || Map.Is_Scrolling() ||
		(keys & (MK_LBUTTON | MK_RBUTTON)) || Game::IsMoviePlaying()) return wheel;

	if (!YR::Display::battleCapture.InputReady()) return true;
	// WM_MOUSEWHEEL has screen coordinates, button presses have client
	// coordinates. Resolve window scaling and reject black bars first.
	if (!wheel && !ClientToScreen(hwnd, &screen)) return false;
	POINT logical = screen;
	if (!WindowPresentation::GameWindow.Map_Hover_Point(hwnd, logical)) return wheel;
	if (YR::Spawn::Replay::Playing() && YR::Spawn::Replay::CoversBar(logical.x,logical.y)) return true;
	if (const auto* panel = YR::Display::Lighting_At(logical.x,logical.y)) {
		if (!wheel || !panel->Current()) return true;
		YR::Display::lightingPanel.Press(logical.x,logical.y,GET_WHEEL_DELTA_WPARAM(keys) > 0 ? 1 : -1);
		Map.Flag_To_Redraw();
		return true;
	}
	if (GameExtensions::UIModalShown()) {
		if (wheel) GameExtensions::UIWheel(logical.x, logical.y, GET_WHEEL_DELTA_WPARAM(keys) > 0);
		return true;
	}
	if (GameExtensions::Collections::Hit(logical.x,logical.y) || YR::Display::Battlefield_Control_Blocked(logical.x, logical.y)) return true;
	if (wheel && YR::Display::Scroll_Build_Grid(logical.x, logical.y, GET_WHEEL_DELTA_WPARAM(keys) > 0)) return true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (wheel && GameExtensions::UIWheel(logical.x, logical.y, GET_WHEEL_DELTA_WPARAM(keys) > 0)) return true;
#endif
	if (!YR::Display::Battlefield_Contains(logical.x, logical.y)) {
		// Only pass a battlefield wheel event on to the sidebar over its strip.
		return wheel && logical.x >= YR::Display::Battlefield_Screen_Left() &&
			logical.x < YR::Display::Battlefield_Screen_Left() + YR::Display::Battlefield_Screen_Width();
	}
	if (wheel) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (GameExtensions::Distribution::Scroll(GET_WHEEL_DELTA_WPARAM(keys))) return true;
#endif
		return YR::Display::Battlefield_Zoom_Input(logical.x, logical.y, GET_WHEEL_DELTA_WPARAM(keys), false,
			(keys & MK_CONTROL) != 0);
	}

	const DWORD time = static_cast<DWORD>(GetMessageTime());
	if (message == WM_MBUTTONDBLCLK || (previous && time - MiddleClick.time <= GetDoubleClickTime() &&
		abs(screen.x - MiddleClick.position.x) * 2 <= GetSystemMetrics(SM_CXDOUBLECLK) &&
		abs(screen.y - MiddleClick.position.y) * 2 <= GetSystemMetrics(SM_CYDOUBLECLK))) {
		YR::Display::Battlefield_Zoom_Input(logical.x, logical.y, 0, true);
	} else {
		MiddleClick = {screen, time, true, YR::Display::battleCapture.Input()};
	}
	return false; // Preserve existing middle-button bindings.
}

void WindowPresentation::Update_Game_Cursor_Clip(HWND window, bool captured, bool refresh)
{
	if (!window || window != MainWindow) return;
	const bool gameplay = captured && GameInFocus && GameActive && ScenarioActive && !ReadyToQuit
		&& !SpecialDialog && !WS_Top_Window();
	// Capture can predate scenario activation. Let the existing presentation
	// timer catch that transition without touching user32 on steady frames.
	static bool previous = false;
	static SIZE logical{};
	if (!refresh && previous == gameplay && logical.cx == VideoModeWidth && logical.cy == VideoModeHeight) return;
	previous = gameplay;
	logical = {VideoModeWidth, VideoModeHeight};
	GameCursor.Update(window, logical, gameplay && GameWindow.Is_Attached(window));
}

static bool Uses_Scaled_Dialogs()
{
	// A fullscreen host stays monitor-sized even on 800x600 front-end pages.
	return !WindowedMode || (GameActive && ScenarioActive);
}

static bool Can_Scale_Game_Window()
{
	return WindowedMode && GameActive && ScenarioActive && !SpecialDialog && !WS_Top_Window();
}

namespace OwnerDraw { bool Scroll_Reading_Text(HWND dialog, POINT point, int delta); }

bool YR::Display::Route_Game_Dialog_Mouse(MSG& msg)
{
	// Wheel messages go to the focused child (often the hotkey editor).
	// Hit-test the hovered text before Win32 or battlefield input consumes it.
	if (msg.message == WM_MOUSEWHEEL && !GetCapture() && GameInFocus) {
		const POINTS screen = MAKEPOINTS(msg.lParam);
		POINT point{screen.x, screen.y};
		if (Uses_Scaled_Dialogs()) {
			if (!WindowPresentation::GameWindow.Map_Hover_Point(MainWindow, point)) return false;
			ClientToScreen(MainWindow, &point);
		}
		if (OwnerDraw::Scroll_Reading_Text(WS_Top_Window(), point, GET_WHEEL_DELTA_WPARAM(msg.wParam))) return false;
	}
	if (!Uses_Scaled_Dialogs()) return true;
	return WindowPresentation::Route_Dialog_Mouse(MainWindow, WS_Top_Window(), {VideoModeWidth, VideoModeHeight}, msg);
}

bool YR::Display::Get_Dialog_Cursor(HWND control, POINT& point)
{
	if (!GetCursorPos(&point)) return false;
	if (Uses_Scaled_Dialogs() && IsChild(MainWindow, control)
		&& WindowPresentation::GameWindow.Map_Screen_Point(MainWindow, point)) {
		MapWindowPoints(MainWindow, control, &point, 1);
		return true;
	}
	return ScreenToClient(control, &point) != FALSE;
}

void YR::Display::Prepare_Game_Dialog_Window()
{
	Cover_Battle_Presentation();
	const HWND window = MainWindow;
	WindowPresentation::Update_Game_Cursor_Clip(window, false);
	if (WindowedMode) {
		WindowPresentation::Prepare_Dialog_Client(window, {VideoModeWidth, VideoModeHeight}, Uses_Scaled_Dialogs());
	}
}
#endif

// FUNCTION: GAMEMD 0x007775C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
LRESULT CALLBACK Windows_Procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
#else
LRESULT CALLBACK Windows_Procedure(HWND hwnd, UINT message, UINT wParam, LONG lParam)
#endif
{
#if defined(YR_X64_DX11)
	if (hwnd==MainWindow && (message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK || message==WM_LBUTTONUP) &&
		YR::LoadingNotes::Click(message!=WM_LBUTTONUP)) return 0;
	const bool cancelPointer = hwnd == MainWindow && WindowPresentation::Cancels_Game_Pointer(message, wParam);
	if (cancelPointer) {
		// Revoke queued down/up pairs before ReleaseCapture can reenter.
		// A normal WM_CAPTURECHANGED on button-up is not a cancellation.
		YR::Display::battleCapture.CancelPointer();
	}
	if (hwnd == MainWindow && GameActive && ScenarioActive) {
		// Windows may route hover and wheel messages to an inactive window.
		// Reject them before either the HUD, map or keyboard queue sees them.
		if (message >= WM_MOUSEMOVE && message <= WM_MOUSEHWHEEL &&
			(!GameInFocus || (!WindowPresentation::DesktopCursor::Owns_Input(hwnd) && !Isolated_Input_Playback()))) return 0;
		if (cancelPointer) {
			if (GetCapture() == hwnd) ReleaseCapture();
		}
	}
	if (hwnd == MainWindow && GameCursor.On_Message(hwnd, message, wParam)) {
		WindowPresentation::Update_Game_Cursor_Clip(hwnd, MouseCursor && MouseCursor->Is_Captured());
	}
    if(hwnd==MainWindow && (message==WM_KEYDOWN||message==WM_KEYUP||message==WM_KILLFOCUS)) {
        static bool weatherKeys[256]{};
        if(message==WM_KILLFOCUS) memset(weatherKeys,0,sizeof weatherKeys);
        else if(wParam<256) {
            auto& consumed=weatherKeys[wParam];
            if(consumed && (message==WM_KEYUP || (lParam&(1L<<30)))) {
                if(message==WM_KEYUP)consumed=false;
                return 0;
            }
            if(message==WM_KEYDOWN && GameInFocus && GameActive && ScenarioActive && TacticalActive &&
                !SpecialDialog && !WS_Top_Window() && !Game::IsMoviePlaying() && !Session.Messages.Is_Edit() && !UserInputLocked && !GetCapture() &&
                GameExtensions::LocalScene::Key(unsigned(wParam),(GetKeyState(VK_CONTROL)&0x8000)!=0,(GetKeyState(VK_SHIFT)&0x8000)!=0,true,false)) {
                consumed=true;Map.Flag_To_Redraw();return 0;
            }
        }
    }
	auto& lighting = YR::Display::lightingPanel;
	if (hwnd == MainWindow && lighting.pending &&
		(message == WM_CLOSE || message == WM_KILLFOCUS || message == WM_DESTROY))
		YR::Display::Save_Lighting_Settings();
	if (hwnd == MainWindow && (message == WM_KEYDOWN || message == WM_KEYUP) &&
		(lighting.open || (lighting.hardware && wParam == VK_HOME)) && GameInFocus && GameActive && ScenarioActive &&
		TacticalActive && !SpecialDialog && !WS_Top_Window() && !Game::IsMoviePlaying() &&
		!Session.Messages.Is_Edit() && !UserInputLocked && !GetCapture()) {
		const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
		const bool down = message == WM_KEYDOWN;
		if (wParam == VK_HOME && ctrl == YR::Spawn::Replay::Playing() && !(GetKeyState(VK_SHIFT) & 0x8000)) {
			if (down && !(lParam & (1L<<30))) {
				lighting.Toggle();
				if (!lighting.open) YR::Display::Save_Lighting_Settings();
				Map.Flag_To_Redraw();
			}
			return 0;
		}
		if (lighting.open && !ctrl && down && wParam >= VK_LEFT && wParam <= VK_DOWN) {
			if (wParam == VK_LEFT || wParam == VK_RIGHT) lighting.Adjust(wParam == VK_LEFT ? -1 : 1);
			else lighting.row = (lighting.row + (wParam == VK_UP ? -1 : 1) + lighting.Count()) % lighting.Count();
			Map.Flag_To_Redraw();
			return 0;
		}
	}
	if (hwnd == MainWindow && message == WM_KEYDOWN && wParam >= VK_F6 && wParam <= VK_F8 &&
		(GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000) &&
		GameInFocus && GameActive && ScenarioActive && TacticalActive && !SpecialDialog &&
		!WS_Top_Window() && !Game::IsMoviePlaying() && !GetCapture()) {
		if (!(lParam & (1L << 30))) {
			if (wParam == VK_F8) YR::Display::Toggle_Floating_Radar();
			else YR::Display::Change_Build_Grid(wParam == VK_F6);
		}
		return 0;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExit::Handle_Close_Request(hwnd, MainWindow, message, wParam, ReadyToQuit,
		Active_Main_Menu, GameActive && ScenarioActive, YR::Spawn::clientOptions.quickExit)) return 0;
	if (ReadyToQuit && message != WM_DESTROY) return DefWindowProc(hwnd, message, wParam, lParam);
	// Handle replay Escape before gameplay input filters (including chrono effects).
	if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && wParam == VK_ESCAPE &&
		hwnd == MainWindow && GameActive && !SpecialDialog && YR::Spawn::Replay::Playing()) {
		YR::Spawn::Replay::navigation.EscapeDown(GameInFocus && GetFocus() == hwnd, lParam);
		return 0;
	}
	if (hwnd == MainWindow && (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_KILLFOCUS)) {
		static bool capturedKeys[256]{};
		if (message == WM_KILLFOCUS) {
			GameExtensions::Battle::ReleaseKey(0);
			memset(capturedKeys, 0, sizeof(capturedKeys));
		} else if (wParam < 256) {
			auto& captured = capturedKeys[wParam];
			if (captured && (message == WM_KEYUP || (lParam & (1L << 30)))) {
				if (message == WM_KEYUP) captured = false;
				return 0;
			}
			if (message == WM_KEYDOWN && !(lParam & (1L << 30))) {
				captured = !WS_Top_Window() && !Game::IsMoviePlaying() && GameExtensions::UIShortcut(unsigned(wParam));
				if (captured) return 0;
			}
		}
	}
#endif
	if (PacketTransport) {
		if (message == (UINT) PacketTransport->Protocol_Event_Message(INVALID_SOCKET) || message == 0x475) {
			if (PacketTransport->Message_Handler(hwnd, message, wParam, lParam)) {
				return(DefWindowProc(hwnd, message, wParam, lParam));
			} else {
				return(0);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Map.Message_Handler acts immediately, before the keyboard queue is
	// drained. Give HUD presses a single owner and keep map-origin drags.
	static UINT hudRelease = 0;
#if defined(YR_X64_DX11)
	static YR::Display::BattleCapture::InputStamp capturedView{};
	static YR::Display::LightingInput slider{};
#endif
#if defined(YR_X64_DX11)
	if (cancelPointer || message == WM_CAPTURECHANGED) {
#else
	if (message == WM_CAPTURECHANGED || message == WM_CANCELMODE || message == WM_KILLFOCUS) {
#endif
		const bool owned = hudRelease != 0;
		hudRelease = 0;
		GameExtensions::CancelUIInput();
#if defined(YR_X64_DX11)
		YR::Display::Cancel_Grid_Control();
		if (lighting.held) {
			lighting.held = lighting.dragging = false;
			YR::Display::Save_Lighting_Settings();
			if (GetCapture() == hwnd) ReleaseCapture();
		}
#endif
		if (owned && GetCapture() == hwnd) ReleaseCapture();
	}
	LPARAM keyboard_position;
	WindowPresentation::MappedPoint mouse{};
	const POINTS client = MAKEPOINTS(lParam);
	const GameExtensions::Heading::GesturePixels rawPoint(client.x,client.y,message>=WM_MOUSEMOVE && message<=WM_MBUTTONDBLCLK);
	if (message >= WM_MOUSEMOVE && message <= WM_MBUTTONDBLCLK
		&& WindowPresentation::GameWindow.Map_Client_Point(hwnd, {client.x, client.y}, mouse)) {
		const bool press = message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK
			|| message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK
			|| message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK;
		const bool leftPress = message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK;
#if defined(YR_X64_DX11)
		// A two-click direction can be waiting without owning pointer
		// capture. Clear it before another panel consumes the new press.
		if (press && (GameExtensions::Heading::Dragging() || GameExtensions::Heading::AwaitingDirection())) {
			if (message==WM_RBUTTONDOWN || message==WM_RBUTTONDBLCLK) {
				Map.Message_Handler(hwnd,message,wParam,lParam);
				return 0;
			}
			if (leftPress && !GameExtensions::Heading::Dragging() &&
				(!mouse.inside || !YR::Display::Battlefield_Contains(mouse.logical.x,mouse.logical.y) ||
				lighting.Contains(mouse.logical.x,mouse.logical.y))) GameExtensions::Heading::CancelAim();
		}
		// Do not aim a new press through the previous view's layout. A
		// release still goes to its owner so capture and drags can unwind.
		if (press && GameActive && ScenarioActive && TacticalActive && !SpecialDialog &&
			!YR::Display::battleCapture.InputReady() && !WS_Top_Window() && !Game::IsMoviePlaying()) return 0;
		if (lighting.held) {
			if (mouse.inside && (message == WM_MOUSEMOVE || message == WM_LBUTTONUP) &&
				YR::Display::battleCapture.Accepts(capturedView) && slider.Current()) {
				lighting.Drag(mouse.logical.x);
				Map.Flag_To_Redraw();
			}
			if (message == WM_LBUTTONUP) {
				lighting.held = lighting.dragging = false;
				YR::Display::Save_Lighting_Settings();
				if (GetCapture() == hwnd) ReleaseCapture();
			}
			return 0;
		}
		// The recording controls are painted above the other HUD layers.
		// Preserve keyboard ordering (including H/seek) without dispatching
		// a second press to a production card or lighting slider underneath.
		if (press && mouse.inside && !hudRelease && YR::Spawn::Replay::Playing() &&
			YR::Spawn::Replay::CoversBar(mouse.logical.x,mouse.logical.y) &&
			!SpecialDialog && !GetCapture() && !WS_Top_Window() && !Game::IsMoviePlaying()) {
			if (Keyboard && (message==WM_LBUTTONDOWN || message==WM_LBUTTONDBLCLK))
				Keyboard->Message_Handler(hwnd,message,static_cast<UINT>(wParam),
					static_cast<LONG>(MAKELPARAM(mouse.client.x,mouse.client.y)));
			return 0;
		}
		const auto* light = mouse.inside ? YR::Display::Lighting_At(mouse.logical.x,mouse.logical.y) : nullptr;
		if (message == WM_MOUSEMOVE && light && light->Current() && lighting.step) {
			const int row=(mouse.logical.y-lighting.y)/lighting.step-2;
			if (row>=0 && row<lighting.Count() && lighting.row!=row) {
				lighting.row=row;
				Map.Flag_To_Redraw();
			}
		}
		if (press && light && GameActive && ScenarioActive && TacticalActive &&
			!SpecialDialog && !WS_Top_Window() && !GetCapture() && !UserInputLocked && !Game::IsMoviePlaying()) {
			if (!light->Current() || (message != WM_LBUTTONDOWN && message != WM_LBUTTONDBLCLK)) return 0;
			slider = *light;
			capturedView = YR::Display::battleCapture.Input();
			lighting.held = true;
			lighting.Press(mouse.logical.x,mouse.logical.y);
			SetCapture(hwnd);
			Map.Flag_To_Redraw();
			return 0;
		}
#endif
		if (hudRelease && (press || message == WM_LBUTTONUP || message == WM_RBUTTONUP)) {
			if (message == hudRelease) {
				hudRelease = 0;
				bool deliver = mouse.inside && !WS_Top_Window();
#if defined(YR_X64_DX11)
				deliver = deliver && YR::Display::battleCapture.Accepts(capturedView);
#endif
				if (deliver)
					GameExtensions::UIInput((message == WM_LBUTTONUP ? KN_LMOUSE : KN_RMOUSE) | KN_RLSE_BIT,
						mouse.logical.x, mouse.logical.y);
				else GameExtensions::CancelUIInput();
				if (GetCapture() == hwnd) ReleaseCapture();
			}
			return 0;
		}
		if (press && !mouse.inside) return 0;
#if defined(YR_X64_DX11)
		const bool right = message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK;
		const bool modal = press && GameExtensions::UIModalShown();
		const bool flyout = !modal && GameExtensions::Collections::Hit(mouse.logical.x,mouse.logical.y);
		if (press && !flyout && !GetCapture() && !WS_Top_Window() && GameActive && ScenarioActive && TacticalActive &&
			!SpecialDialog && !Game::IsMoviePlaying() &&
			(modal ? (message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK) :
				YR::Display::Battlefield_Control_Blocked(mouse.logical.x,mouse.logical.y))) return 0;
		if (!modal && !flyout && (right || message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_LBUTTONUP) &&
			GameActive && ScenarioActive && TacticalActive && !SpecialDialog && !WS_Top_Window() && !GetCapture() &&
			YR::Display::Pick_Grid_Control(mouse.inside ? mouse.logical.x : -1, mouse.inside ? mouse.logical.y : -1,
				(GetKeyState(VK_MENU) & 0x8000) != 0, right, message == WM_LBUTTONUP)) return 0;
#endif
		if ((leftPress || message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK) &&
			GameActive && Keyboard && !GetCapture() && !WS_Top_Window()) {
#if defined(YR_X64_DX11)
			// The press callback itself may open a page or change the view.
			const YR::Display::HudEvent event;
			const auto origin = event.input;
#endif
			const bool handled = GameExtensions::UIInput(leftPress ? KN_LMOUSE : KN_RMOUSE, mouse.logical.x, mouse.logical.y);
			if (handled && leftPress && GameExtensions::Heading::AwaitingDirection())
				GameExtensions::Heading::CancelAim();
#if defined(YR_X64_DX11)
			// Even an unhandled press cannot fall through to a *new* map.
			if (!event.Current() || (modal && !handled)) {
				GameExtensions::CancelUIInput();
				return 0;
			}
#endif
			if (handled) {
#if defined(YR_X64_DX11)
				capturedView = origin;
#endif
				hudRelease = leftPress ? WM_LBUTTONUP : WM_RBUTTONUP;
				SetCapture(hwnd);
				return 0;
			}
		}
		// Captured events are normally clamped to the viewport. The black
		// margin cannot specify a flight direction on the nearest map tile.
		const bool outsideAim=!mouse.inside && (message==WM_MOUSEMOVE || message==WM_LBUTTONUP) &&
			(GameExtensions::Heading::Dragging() || GameExtensions::Heading::AwaitingDirection());
		LPARAM logical_position = outsideAim ? MAKELPARAM(-1,-1) : MAKELPARAM(mouse.logical.x, mouse.logical.y);
		Map.Message_Handler(hwnd, message, wParam, logical_position);
		// Keyboard input maps the client position through WWMouseClass separately.
		keyboard_position = MAKELPARAM(mouse.client.x, mouse.client.y);
	} else {
		Map.Message_Handler(hwnd, message, wParam, lParam);
		keyboard_position = lParam;
	}
#else
	Map.Message_Handler(hwnd, message, wParam, lParam);
#endif

	if (MainWindow) {
		GetMenu(MainWindow);
	}

	if (OwnerDraw::ServiceIMEMessage(hwnd, message, wParam, lParam)) {
		FUN_004068E0("Default\n");
		return(IMEResult);
	}

	switch (message) {
#if defined(YR_X64_DX11)
		case WM_MBUTTONDOWN:
		case WM_MBUTTONDBLCLK:
			Battlefield_Gesture(hwnd, message, wParam, lParam);
			break;

		case WM_KILLFOCUS:
			YR::Input::typeSelect.Cancel();
			YR::Display::quickBar.drag = -1;
			MiddleClick.pending = false;
			break;
#endif
		case WM_SHOWWINDOW:
			return(0);

#if defined(YR_X64_DX11)
		case WM_GETDPISCALEDSIZE:
			if (hwnd == MainWindow && WindowedMode && lParam && !IsIconic(hwnd) && !IsZoomed(hwnd)) {
				return WindowData::Scale_Window_Frame(hwnd, static_cast<UINT>(wParam),
					*reinterpret_cast<SIZE *>(lParam));
			}
			break;

		case WM_DPICHANGED:
			if (hwnd == MainWindow && lParam && !IsIconic(hwnd) && !IsZoomed(hwnd)) {
				const auto& bounds = *reinterpret_cast<const RECT *>(lParam);
				if (!WindowedMode && WindowData::Cover_Monitor(hwnd, &bounds)) return 0;
				SetWindowPos(hwnd, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
					bounds.bottom - bounds.top, SWP_NOACTIVATE | SWP_NOZORDER);
				return 0;
			}
			break;

		case WM_TIMER:
			if (YR::Display::Handle_Game_Present_Timer(hwnd, wParam)) {
				WindowPresentation::Update_Game_Cursor_Clip(hwnd, MouseCursor && MouseCursor->Is_Captured(), false);
				return 0;
			}
			break;
#endif

		case WM_PAINT:
#if defined(YR_X64_DX11)
		{
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
			if (WindowPresentation::GameWindow.On_Paint(hwnd)) return 0;
			if (hwnd == MainWindow) {
				ValidateRect(hwnd, nullptr);
				return 0;
			}
#else
			if (hwnd == MainWindow && VisibleSurface) {
				auto *surface = static_cast<DSurface *>(VisibleSurface);
				if (surface->Uses_Window_Presentation()) {
					PAINTSTRUCT paint{};
					if (HDC dc = BeginPaint(hwnd, &paint)) {
						Paint_Window_Surface(*surface, dc, paint.rcPaint);
						EndPaint(hwnd, &paint);
					}
					return 0;
				}
			}
#endif
#endif
			if (SpecialDialog == 0) {
				if (GameInFocus == true || WindowedMode == true) {
					if (MouseCursor != NULL && VisibleSurface != NULL && HiddenSurface != NULL && CompositeSurface != NULL) {
						if (ScenarioActive == true) {
							Update_Visible_Surface(MouseCursor->Is_Captured(), CompositeSurface);
							Map.Blit_Sidebar(true);
							ValidateRect(hwnd, NULL);
							break;
						} else if (Game::IsMoviePlaying()) {
							Game::BlitMovie();
							ValidateRect(hwnd, NULL);
							break;
						} else if (!Is_Web_Browser_Visible()) {
							Update_Visible_Surface(MouseCursor->Is_Captured(), HiddenSurface);
						}
					}
				}
			}
			ValidateRect(hwnd, NULL);
			break;
#if defined(YR_X64_DX11)
		}
#endif

		case WM_ERASEBKGND:
			return(1);

		case WM_CREATE:
			ToolTips = new CCToolTip(hwnd);
			break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case WM_SIZE:
			WindowPresentation::GameWindow.On_Size(hwnd, wParam);
			break;
#endif

#if defined(YR_X64_DX11)
		case WM_DISPLAYCHANGE:
			if (hwnd == MainWindow && !WindowedMode && !IsIconic(hwnd)) WindowData::Cover_Monitor(hwnd);
			YR::Display::Refresh_Game_Color_Output(hwnd, true);
			break;
#endif
		case WM_MOVE:
#if defined(YR_X64_DX11)
			YR::Display::Refresh_Game_Color_Output(hwnd, false);
#endif
			if (WindowedMode == true && MouseCursor != NULL) {
				((WWMouseClass *)MouseCursor)->Calc_Confining_Rect();
			}
			break;

		case WM_DESTROY:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (MainWindow && hwnd != MainWindow) return DefWindowProc(hwnd, message, wParam, lParam);
			clientIcons.Reset(hwnd);
			WindowPresentation::GameWindow.Detach(hwnd);
			UnregisterHotKey(hwnd, 1);
			Game::hIMC = nullptr;
			DAT_00B73560 = false;
			GameInFocus = false;
			Set_Mouse_Focus(false);
#endif
			if (ToolTips != NULL) {
				delete ToolTips;
				ToolTips = NULL;
			}
			MainWindow = 0;
			switch (ReadyToQuit) {
				default:
				case 1:
					ReadyToQuit = 2;
					break;

				case 0:
					break;
			}
			return(0);

#if defined(YR_X64_DX11)
		case WM_NCHITTEST:
			if (hwnd == MainWindow && WindowedMode && !Can_Scale_Game_Window()) {
				const LRESULT hit = DefWindowProc(hwnd, message, wParam, lParam);
				return hit >= HTLEFT && hit <= HTBOTTOMRIGHT ? HTBORDER : hit;
			}
			break;
#endif

		case WM_SYSCOMMAND:
#if defined(YR_X64_DX11)
			if ((wParam & 0xfff0) == SC_SIZE && !Can_Scale_Game_Window()) return 0;
#endif
			switch (wParam) {
				case SC_CLOSE:
					return(0);

				case SC_MINIMIZE:
					DAT_00A8ED81 = true;
					break;

				case SC_RESTORE:
					DAT_00A8ED81 = false;
					break;

				case SC_SCREENSAVE:
					return(0);
			}
			break;

		case WM_ACTIVATEAPP:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (WindowData::Update_Activation(hwnd, MainWindow, wParam, ReadyToQuit, GameInFocus)) {
				Set_Mouse_Focus(GameInFocus);
#else
			if (hwnd == MainWindow && GameInFocus != (wParam != 0)) {
				GameInFocus = (wParam != 0);
#endif
				if (!GameInFocus) {
					Focus_Loss();
					FUN_004068E0("Focus lost\n");
				} else {
					Focus_Restore();
					FUN_004068E0("Focus gained\n");
				}
#if defined(YR_X64_DX11)
				if (WindowPresentation::GameWindow.Is_Attached(hwnd)) {
					Trace_Startup(GameInFocus ? "DX11 window focus regained" : "DX11 window focus lost", S_OK);
				}
				// The RGB565 surfaces survive activation. The legacy restore
				// path would replace composed menus with their bare backdrop.
#else
				SurfacesRestored = true;
#endif
			}
			return(0);

		case WM_RBUTTONUP:
			Map.Set_Scroll_Coasting_Allowed(false);
			break;

		case WM_MOVING:
			return(On_WM_MOVING(hwnd, wParam, lParam));

		case WM_MOUSEWHEEL:
#if defined(YR_X64_DX11)
			if (Battlefield_Gesture(hwnd, message, wParam, lParam)) return 0;
#endif
			if (!_MouseWheel) {
				_MouseWheel = true;
				if (GET_WHEEL_DELTA_WPARAM(wParam) < 0) {
					Execute_Command("SidebarDown");
				} else {
					Execute_Command("SidebarUp");
				}
				_MouseWheel = false;
			}
			break;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Keyboard && Keyboard->Message_Handler(hwnd, message, static_cast<UINT>(wParam), static_cast<LONG>(keyboard_position))) {
#else
	if (Keyboard->Message_Handler(hwnd, message, wParam, lParam)) {
#endif
		return(0);
	}

	if (message == WM_IME_CHAR) {
		int length = wcslen(IMEResultString);
		char mb[4];
		int wc;
		if (wParam & 0xFF00) {
			mb[0] = (char)(wParam >> 8);
			mb[1] = (char)wParam;
			mb[2] = 0;
		} else {
			mb[0] = (char)wParam;
			mb[1] = 0;
		}
	#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	wchar_t nativeCharacter = 0;
	int converted = MultiByteToWideChar(0, 0, mb, static_cast<int>(strlen(mb)), &nativeCharacter, 1);
	wc = nativeCharacter;
#else
	int converted = MultiByteToWideChar(0, 0, mb, strlen(mb), (LPWSTR)&wc, 1);
#endif
		IMEResultString[length] = (converted == 1) ? wc : 0;
		IMEResultString[length + 1] = 0;
		return(0);
	}

	return(DefWindowProc(hwnd, message, wParam, lParam));
}

// FUNCTION: GAMEMD 0x00777AB0
void Build_Info(void)
{
}

// FUNCTION: GAMEMD 0x00777AC0
void Build_Date_String(char * buffer, int buflen)
{
	SYSTEMTIME systime;

	if (FileTimeToSystemTime ((LPFILETIME)(&BuildDate[28]), &systime) ) {
		sprintf(buffer, "%02d/%02d/%04d - %02d:%02d:%02d", systime.wMonth, systime.wDay, systime.wYear, systime.wHour, systime.wMinute, systime.wSecond);
	}
}

// FUNCTION: GAMEMD 0x00777B30
char *Build_Number_String(char * buffer, int buflen)
{
	sprintf (buffer, "%d", *(unsigned int*)(&BuildNumber[28]));
	return(buffer);
}

// FUNCTION: GAMEMD 0x00777B50
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
int Channel_Version(void)
{
	return(*(unsigned int *)&BuildNumber[28]);
}
#endif

// FUNCTION: GAMEMD 0x00777B60
char *Build_By_String(char * buffer, int buflen)
{
	strncpy(buffer, &BuildNumber[32], 32);
	return(buffer);
}

// FUNCTION: GAMEMD 0x00777B80
char *Build_By_Initials(char * buffer, int buflen)
{
	buffer[0] = BuildNumber[32];
	buffer[1] = 0;
	buffer[2] = 0;

	char *lastname = strchr(&BuildNumber[32], '_');
	if (lastname) {
		buffer[1] = lastname[1];
	}
	return(buffer);
}

// FUNCTION: GAMEMD 0x00777BB0
char *Build_Version_String(char * buffer, int buflen)
{
	char _buffer1[128];
	char _buffer2[128];

	sprintf(buffer, "%s-%s", Build_By_Initials(_buffer2, sizeof(_buffer2)), Build_Number_String(_buffer1, sizeof(_buffer1)));
	return(buffer);
}

HICON ProgramIcon;
HCURSOR ProgramCursor;
int ShowCommand;
extern "C" unsigned int __cdecl _mbsnccnt(const unsigned char * string, unsigned int count);

namespace OwnerDraw {
	wchar_t IMECompositionString[257];
	int IMECompositionStringLength;
	int IMECompositionCursorPos;
	int IMEComposing;
	void CancelIMEComposition(void);
	void UpdateIMECompositionString(void);
}

// FUNCTION: GAMEMD 0x00777C30
void Create_Main_Window(HINSTANCE instance, int command_show, int width, int height)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (MainWindow) return;
	ReadyToQuit = 0;
	GameInFocus = false;
	Set_Mouse_Focus(false);
	SurfacesRestored = false;
#endif
	InitCommonControls();

	ProgramIcon = LoadIcon(instance, MAKEINTRESOURCE(93));
#if defined(YR_X64_DX11)
	ProgramCursor = WindowPresentation::Game_Pointer(instance);
#else
	ProgramCursor = LoadCursor(ProgramInstance, MAKEINTRESOURCE(104));
#endif

	WNDCLASS wndclass;
	wndclass.style = CS_HREDRAW | CS_VREDRAW;
	wndclass.lpfnWndProc = Windows_Procedure;
	wndclass.cbClsExtra = 0;
	wndclass.cbWndExtra = 0;
	wndclass.hInstance = instance;
	wndclass.hIcon = ProgramIcon;
	wndclass.hCursor = ProgramCursor;
	wndclass.hbrBackground = NULL;
	wndclass.lpszMenuName = NULL;
	wndclass.lpszClassName = "Yuri's Revenge";

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* title = YR::Files::startup.title;
	if (!YR::Files::RegisterMain<Windows_Procedure>(wndclass, title)) return;
#else
	RegisterClass(&wndclass);
#endif

	if (WindowedMode) {
#if defined(YR_X64_DX11)
		const DWORD style = YR::Spawn::clientOptions.frameless
			? WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_SYSMENU | WS_MINIMIZEBOX
			: WS_SYSMENU | WS_CAPTION | WS_MINIMIZEBOX | WS_THICKFRAME | WS_CLIPCHILDREN;
		MainWindow = YR::Files::CreateMain(instance, title, 0, style, 0, 0);
#else
		MainWindow = CreateWindowEx(0, "Yuri's Revenge", "Yuri's Revenge", WS_SYSMENU|WS_CAPTION|WS_MINIMIZEBOX|WS_CLIPCHILDREN, 0, 0, 0, 0, NULL, NULL, instance, NULL);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!MainWindow) return;
		WindowData::Resize_Centered(MainWindow, width, height);
#else
		RECT rect;
		SetRect(&rect, 0, 0, width, height);
		AdjustWindowRectEx(&rect, GetWindowLong(MainWindow, GWL_STYLE), GetMenu(MainWindow) != 0, GetWindowLong(MainWindow, GWL_EXSTYLE));
		MoveWindow(MainWindow, 0, 0, rect.right - rect.left, rect.bottom - rect.top, 1);
#endif
	} else {
#if defined(YR_X64_DX11)
		MainWindow = YR::Files::CreateMain(instance, title, 0,
			WS_POPUP | WS_CLIPCHILDREN, width, height);
		if (MainWindow && !WindowData::Cover_Monitor(MainWindow))
			WindowData::Resize_Centered(MainWindow, width, height);
#else
		MainWindow = CreateWindowEx(WS_EX_TOPMOST, "Yuri's Revenge", "Yuri's Revenge", WS_POPUP|WS_CLIPCHILDREN, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, instance, NULL);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!MainWindow) return;
	clientIcons.Apply(MainWindow, YR::Spawn::Enabled(),YR::Spawn::explicitIcon.c_str());
	Game::hIMC = ImmAssociateContext(MainWindow, nullptr);
#else
	Game::hIMC = ImmGetContext(MainWindow);
	ImmAssociateContext(MainWindow, NULL);
#endif

	ShowWindow(MainWindow, SW_NORMAL);
	ShowCommand = command_show;
	UpdateWindow(MainWindow);
	SetFocus(MainWindow);

	RegisterHotKey(MainWindow, 1, MOD_ALT|MOD_CONTROL|MOD_SHIFT, 'M');

#if defined(YR_X64_DX11)
	if (ProgramCursor) SetCursor(ProgramCursor);
#else
	SetCursor(LoadCursor(ProgramInstance, MAKEINTRESOURCE(104)));
#endif
}

// FUNCTION: GAMEMD 0x00777E00
void OwnerDraw::CancelIMEComposition(void)
{
	IMECompositionString[0] = 0;
	IMECompositionStringLength = 0;
	IMECompositionCursorPos = 0;
	IMEComposing = 0;
	IMEResultString[0] = 0;
	if (Game::hIMC) {
		ImmNotifyIME(Game::hIMC, 0x15, 4, 0);
	}
}

struct IMECandidateList {
	unsigned long Size;
	unsigned long Style;
	unsigned long Count;
	unsigned long Selection;
	unsigned long PageStart;
	unsigned long PageSize;
	unsigned long Offset[1];
};

// FUNCTION: GAMEMD 0x00777E40
void __fastcall IME_Get_Candidate_Text(HIMC context, unsigned int index, char * buffer, int length)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!buffer || length < 1) return;
#endif
	if (context) {
		unsigned int size = ImmGetCandidateListA(context, index, NULL, 0);
		if (size) {
			IMECandidateList * list = (IMECandidateList *)malloc(size);
			if (list) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const DWORD bytes = ImmGetCandidateListA(context, index, reinterpret_cast<CANDIDATELIST *>(list), size);
				constexpr size_t offsets = offsetof(IMECandidateList, Offset);
				if (bytes >= offsets && bytes <= size && list->Count <= (bytes - offsets) / sizeof(DWORD)
					&& list->Selection < list->Count) {
					const DWORD offset = list->Offset[list->Selection];
					if (offset >= offsets + list->Count * sizeof(DWORD) && offset < bytes) {
						const auto * candidate = reinterpret_cast<const char *>(list) + offset;
						const size_t used = strnlen_s(buffer, length);
						if (used < static_cast<size_t>(length)) {
							const size_t available = static_cast<size_t>(length) - used - 1;
							strncat_s(buffer, length, candidate, MIN(available, bytes - offset));
						}
					}
				}
#else
				if (list->Count && list->Selection < list->Count) {
					strncat(buffer, (char const *)list->Offset[list->Selection], length);
					buffer[length - 1] = 0;
				}
#endif
				free(list);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00777EA0
void OwnerDraw::UpdateIMECompositionString(void)
{
	IMECompositionString[0] = 0;
	IMECompositionStringLength = 0;
	IMECompositionCursorPos = 0;
	if (Game::hIMC) {
		char buffer[513];
		int size = ImmGetCompositionStringA(Game::hIMC, 8, buffer, 512);
		if (size > 0) {
			buffer[size] = 0;
			int wide = MultiByteToWideChar(0, 0, buffer, -1, IMECompositionString, 256);
			IMECompositionString[256] = 0;
			int length;
			if (wide < 0) {
				length = 0;
			} else {
				IMECompositionCursorPos = ImmGetCompositionStringA(Game::hIMC, 0x80, NULL, 0) & 0xFFFF;
				length = wcslen(IMECompositionString);
			}
			int cursor = _mbsnccnt((unsigned char *)buffer, IMECompositionCursorPos);
			IMECompositionCursorPos = cursor;
			IMECompositionString[length] = 0;
			IMECompositionStringLength = length;
			if (cursor > length) {
				IMECompositionCursorPos = length;
			} else if (cursor < 0) {
				IMECompositionCursorPos = 0;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00777F90
void __fastcall IME_Send_Result(HWND window)
{
	if (Game::hIMC) {
		char buffer[513];
		int size = ImmGetCompositionStringA(Game::hIMC, 0x800, buffer, 512);
		if (size > 0) {
			buffer[size] = 0;
			wchar_t wide[257];
			int count = MultiByteToWideChar(0, 0, buffer, strlen(buffer), wide, 256);
			if (count < 0) {
				count = 0;
			}
			wide[count] = 0;
			for (int i = 0; i < count; i++) {
				SendMessage(window, 0x4D9, wide[i], wide[i]);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00778030
int __fastcall OwnerDraw::ServiceIMEMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
#if defined(YR_X64_DX11)
	if (hwnd == MainWindow) WindowPresentation::chatIme.Message(message, wParam);
#endif
	switch (message) {
		case 0x10F:
			UpdateIMECompositionString();
			IMEResult = DefWindowProc(hwnd, 0x10F, wParam, lParam);
			return(1);

		case 0x10E:
			UpdateIMECompositionString();
			IMEComposing = 0;
			IMEResult = DefWindowProc(hwnd, 0x10E, wParam, lParam);
			return(1);

		case 0x10D:
			UpdateIMECompositionString();
			IMEResultString[0] = 0;
			IMEComposing = 1;
			IMEResult = DefWindowProc(hwnd, 0x10D, wParam, lParam);
			return(1);

		case 0x281:
			IMEResult = DefWindowProc(hwnd, 0x281, wParam, lParam);
			return(1);

		case 0x282:
		case 0x285:
		case 0x290:
		case 0x291:
			IMEResult = DefWindowProc(hwnd, message, wParam, lParam);
			return(1);
	}
	return(0);
}

extern int WideScreenThreshold;
void __fastcall Fill_Surface_Rect(Surface * surface, Rect const * rect, bool flag);
extern Rect __fastcall Get_Title_Screen_Area(void);

namespace OwnerDraw {
	int GetIMEResult(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	wchar_t ConvertIMECharToWide(WPARAM wparam, LPARAM lparam);
#else
	wchar_t ConvertIMECharToWide(unsigned int wparam, long lparam);
#endif
}

// FUNCTION: GAMEMD 0x00778120
int OwnerDraw::GetIMEResult(void)
{
	return(IMEResult);
}

// FUNCTION: GAMEMD 0x00778130
void IME_Close(void)
{
	if (Game::hIMC) {
		ImmSetOpenStatus(Game::hIMC, 0);
	}
}

// FUNCTION: GAMEMD 0x00778150
void IME_Close_Alt(void)
{
	if (Game::hIMC) {
		ImmSetOpenStatus(Game::hIMC, 1);
	}
}

// FUNCTION: GAMEMD 0x00778170
void FUN_00778170(void)
{
}

// FUNCTION: GAMEMD 0x00778180
void FUN_00778180(void)
{
	if (Game::hIMC) {
		ImmAssociateContext(MainWindow, Game::hIMC);
	}
}

// FUNCTION: GAMEMD 0x007781A0
void FUN_007781A0(void)
{
	ImmAssociateContext(MainWindow, NULL);
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
// FUNCTION: GAMEMD 0x007781B0
wchar_t OwnerDraw::ConvertIMECharToWide(unsigned int wparam, long lparam)
{
	char mb[4];
	int wc;
	if (wparam & 0xFF00) {
		mb[0] = (char)(wparam >> 8);
		mb[1] = (char)wparam;
		mb[2] = 0;
	} else {
		mb[0] = (char)wparam;
		mb[1] = 0;
	}
	int converted = MultiByteToWideChar(0, 0, mb, strlen(mb), (LPWSTR)&wc, 1);
	return (converted == 1) ? wc : 0;
}

#endif

// FUNCTION: GAMEMD 0x00778210
void __fastcall Load_Title_Screen(char const * name, Surface * surface, PaletteClass * palette)
{
	CCFileClass file(name);
	Surface * load_buffer = Read_PCX_File(file, palette);

	if (load_buffer) {
		int surface_width = surface->Get_Width();
		int surface_height = surface->Get_Height();
		Rect screen(0, 0, surface_width, surface_height);
		BSurface * black = new BSurface(surface_width, surface_height, 2);
		Fill_Surface_Rect(black, &screen, false);
		surface->Blit_From(*black, false, true);
		delete black;

		int x = 0;
		int y = 0;
		int width = load_buffer->Get_Width();
		int height = load_buffer->Get_Height();
		if (surface->Get_Width() > WideScreenThreshold) {
			Rect area = Get_Title_Screen_Area();
			x = (area.Width - width) / 2;
			y = (area.Height - height) / 2;
		}
		if (palette && load_buffer->Bytes_Per_Pixel() == 1) {
			ConvertClass * drawer = new ConvertClass(*palette, *palette, *surface);
			Blit_Block(*surface, *drawer, *load_buffer, load_buffer->Get_Rect(), Point2D(x, y), surface->Get_Rect());
			delete drawer;
		} else {
			surface->Blit_From(surface->Get_Rect(), Rect(x, y, load_buffer->Get_Width(), load_buffer->Get_Height()), *load_buffer, load_buffer->Get_Rect(), load_buffer->Get_Rect());
		}
		delete load_buffer;
	}
}

// SYNTHETIC: GAMEMD 0x007784A0
// ??_GCCToolTip@@UAEPAXI@Z

HWND	UnusedWindow;

HANDLE	MainThread;
