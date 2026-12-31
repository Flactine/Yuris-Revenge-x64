// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#endif
#include "conquer.h"
#include "_keyboar.h"
#include "_map.h"
#include "_palette.h"
#include "_rules.h"
#include "_source.h"
#include "_surface.h"
#include "_tactica.h"
#include "_theater.h"
#include "_tooltip.h"
#include "_wsproto.h"
#include "beacon.h"
#include "cctooltip.h"
#include "data.h"
#include "dbgprint.h"
#include "dsaudio.h"
#include "except.h"
#include "gamedlg.h"
#include "globals.h"
#include "houstype.h"
#include "incdec.h"
#include "init.h"
#include "internet.h"
#include "ipxmgr.h"
#include "keyboard.h"
#include "language\language.h"
#include "logic.h"
#include "mainloop.h"
#include "movie.h"
#include "movies.h"
#include "mplayer.h"
#include "msgloop.h"
#include "netdlg.h"
#include "netdlg2.h"
#include "netshare.h"
#include "nulldlg.h"
#include "nullmgr.h"
#include "progress.h"
#include "queue.h"
#include "rules.h"
#include "scenario.h"
#include "setpal.h"
#include "sidebar.h"
#include "sounddlg.h"
#include "stats.h"
#include "surface.h"
#include "tactical.h"
#include "theme.h"
#include "voc.h"
#include "vox.h"
#include "wolapi\wolapi.h"
#include "wonline.h"
#include "wsproto.h"
#include "special.hh"
#include "goptions.h"
#undef LoadString
#include "stringtable.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <direct.h>
#include <dos.h>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "dialog_paint_budget.h"
#include "dialog_escape.h"
#include "game_exit.h"
#include "game/performance_hud.h"
#if defined(YR_X64_DX11)
#include "display/lighting_controls.h"
#include "display/game_display.h"
#include "game/building_shadow.h"
#endif
#include "game/frame_cost.h"
#include "game/autosave.h"
#include "game/spawn.h"
#include "game/spawn_progress.h"
#include "game/spawn_replay.h"
#include "game/spawn_replay_messages.h"
#include "game/spawn_playback.h"
#endif

void __fastcall WideToCharString(char * dest, wchar_t const * src, int count);

// SYNTHETIC: GAMEMD 0x0048C690 SYMBOL
// _$E2

void __fastcall SetNavCycleMode(int mode);
extern BeaconManagerClass BeaconManager;

void __fastcall Audio_Update(void);
extern bool g_ConnectionLost;
extern int g_SuspendChatPump;
time_t DAT_0089E9B0;

// SYNTHETIC: GAMEMD 0x0048C6B0 SYMBOL
// _$E88
// SYNTHETIC: GAMEMD 0x0048C6E0 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x0048C700 SYMBOL
// _$E94
// SYNTHETIC: GAMEMD 0x0048C720 SYMBOL
// _$E97
// SYNTHETIC: GAMEMD 0x0048C740 SYMBOL
// _$E100
// SYNTHETIC: GAMEMD 0x0048C760 SYMBOL
// _$E103
// SYNTHETIC: GAMEMD 0x0048C780 SYMBOL
// _$E106
// SYNTHETIC: GAMEMD 0x0048C7C0 SYMBOL
// _$E109
// SYNTHETIC: GAMEMD 0x0048C7F0 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x0048C820 SYMBOL
// _$E115
// SYNTHETIC: GAMEMD 0x0048C850 SYMBOL
// _$E118
// SYNTHETIC: GAMEMD 0x0048C860 SYMBOL
// _$E121
// SYNTHETIC: GAMEMD 0x0048C880 SYMBOL
// _$E124

// FUNCTION: GAMEMD 0x0048C8A0
void Conquer_Nop(void)
{
}

namespace Game { extern int ObserverMode; }
void __fastcall Restate_Mission(ScenarioClass * scen);
namespace Unsorted {  }
namespace FPSCounter { extern unsigned TotalTimeElapsed; extern unsigned TotalFramesElapsed; }
extern bool UserInputLocked;
extern int TeamEvent;
extern int TeamNumber;
extern unsigned char DAT_00A8F900;
int DAT_00B0BDB8;
extern bool ConnectionLost;
bool __fastcall Main_Loop_End(void);
void __fastcall Reload_Art_Set(void);
void Print_MP_Stats(void);

// FUNCTION: GAMEMD 0x0048C8B0
void Ingame_Menu_Dialog(void)
{
	if (SpecialDialog != SDLG_NONE) {
		if (Session.Type != GAME_NORMAL) {
			if (PlayerPtr->IsToLose || PlayerPtr->IsToWin || PlayerPtr->IsToDie) {
				SpecialDialog = SDLG_NONE;
				return;
			}
			if (!_special_dialog_flag) {
				if (PlayerPtr->IsDefeated) {
					_special_dialog_flag = true;
				} else {
					SpecialDialog = SDLG_NONE;
					return;
				}
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const DialogPaintBudget::Scope paintBudget(true);
#endif
#if defined(YR_X64_DX11)
		if (YR::Display::Battlefield_Active()) {
			YR::Display::Reset_Battlefield_Zoom(true);
			Map.Render();
		}
#endif
		Pause_Scenario();
		MouseCursor->Release_Mouse();
		while (MouseCursor->Get_Mouse_State()) {
			MouseCursor->Show_Mouse();
		}

		while (SpecialDialog != SDLG_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExit::Quick_Exit_Requested()) {
				SpecialDialog = SDLG_NONE;
				break;
			}
#endif
			switch (SpecialDialog) {
				case 9:
					Restate_Mission(Scen);
					if (SpecialDialog == 9) {
						SpecialDialog = SDLG_NONE;
					}
					break;

				case 8:
					Map.FUN_006586D0();
					if (SpecialDialog == 8) {
						SpecialDialog = SDLG_NONE;
					}
					break;

				case 1:
					Game_Options_Dialog();
					if (SpecialDialog != 1) {
						break;
					}
					SpecialDialog = SDLG_NONE;
					break;

				case 5:
					GameControlsClass().Dialog();
					if (SpecialDialog != 5) {
						break;
					}
					SpecialDialog = SDLG_OPTIONS;
					break;

				case 6:
					SoundControlsClass().Dialog();
					SpecialDialog = SDLG_SETTINGS;
					break;

				case 4:
					Options.Hotkey_Dialog();
					SpecialDialog = SDLG_SETTINGS;
					break;

				case 3:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExit::Begin_Match_Exit_Confirmation();
#endif
					switch (Abort_Dialog()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						case DialogEscape::BackToOptions:
							SpecialDialog = SDLG_OPTIONS;
							continue;
#endif
						case 2:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (Queue_Exit()) GameExit::Note_Match_Exit_Queued();
#else
							Queue_Exit();
#endif
							break;

						case 3:
							OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::DESTRUCT));
							_special_dialog_flag = false;
							Queue_Exit();
							break;

						case 4:
							OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::DESTRUCT));
							_special_dialog_flag = false;
							break;

						case 5:
							PlayerRestarts = true;
							break;
					}
					SpecialDialog = SDLG_NONE;
					break;

				case 2:
					if (Game::ObserverMode) {
						Queue_Exit();
					} else if (!PlayerPtr->IsDefeated && !PlayerPtr->IsToWin && !PlayerPtr->IsToLose && !PlayerPtr->IsToDie && Surrender_Dialog(StringTable::LoadString("TXT_SURRENDER", NULL, "D:\\ra2mdpost\\Conquer.CPP", 0x1e7))) {
						OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::DESTRUCT));
						Queue_Exit();
						_special_dialog_flag = false;
					}
					SpecialDialog = SDLG_NONE;
					break;

				case 7:
					DoFindPage();
					SpecialDialog = SDLG_NONE;
					break;

				default:
					break;
			}
		}

		UpdateWindow(MainWindow);
		if (Scen->IsInputLocked) {
			MouseCursor->Hide_Mouse();
		}
		MouseCursor->Capture_Mouse();
		Session.Resume();
		Resume_Scenario();
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void YR::Spawn::QuickExit::Advance()
{
	if (queued || ScenarioInit || !GameActive || PlayerAborts || PlayerWins || PlayerLoses) return;
	if (Replay::Playing()) {
		Replay::Abort(nullptr, "window close");
		return;
	}
	if (Session.Play || Session.Type != GAME_IPX || !PlayerPtr ||
		unsigned(PlayerPtr->HeapID) >= unsigned(Houses.Count()) || Houses[PlayerPtr->HeapID] != PlayerPtr) {
		PlayerRestarts = false;
		PlayerAborts = true;
		return;
	}

	// Only a live participant surrenders. Leave the world untouched for
	// initial spectators and defeated players who stayed to watch.
	const bool surrender = !Session.MultiplayerObserver && !Game::ObserverMode &&
		!IsInitialObserver(PlayerPtr) && !PlayerPtr->IsDefeated && !PlayerPtr->IsToDie;
	// Keep the pair together even during a burst of commands. Queue_AI
	// drains the backlog while the normal lockstep loop continues to run.
	if (OutList.Count > MAX_EVENTS - (surrender ? 2 : 1)) return;
	if (surrender) OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::DESTRUCT));
	queued = Queue_Exit();
}
#endif

// FUNCTION: GAMEMD 0x0048CCC0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int Main_Game(int argc, char * argv[])
#else
void Main_Game(int argc, char * argv[])
#endif
{
	static bool fade = true;

	int ret = Init_Game(argc, argv);
	if (ret) {
		if (ret < 0) {
			char text[0x1400];
			char caption[0x800];
			MSGBOXPARAMS params;
			WideCharToMultiByte(0, 0, StringTable::LoadString("TXT_INITGAME_FAILED", NULL, "D:\\ra2mdpost\\Conquer.CPP", 0x236), -1, text, sizeof(text), 0, 0);
			WideCharToMultiByte(0, 0, StringTable::LoadString("TXT_SHORT_TITLE", NULL, "D:\\ra2mdpost\\Conquer.CPP", 0x237), -1, caption, sizeof(caption), 0, 0);
			params.cbSize = sizeof(MSGBOXPARAMS);
			params.hwndOwner = MainWindow;
			params.hInstance = ProgramInstance;
			params.lpszText = text;
			params.lpszCaption = caption;
			params.dwStyle = (MB_OK | MB_ICONSTOP | MB_SETFOREGROUND | MB_TOPMOST);
			params.lpszIcon = NULL;
			params.dwContextHelpId = NULL;
			params.lpfnMsgBoxCallback = NULL;
			params.dwLanguageId = MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT);
			MessageBoxIndirect(&params);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return EXIT_FAILURE;
#else
		return;
#endif
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	__asm {
		mov ExceptionReturnStack, esp
		mov ExceptionReturnFrame, ebp
		lea eax, ret_addr
		mov ExceptionReturnAddress, eax
	}

ret_addr:
	DebugString("ExceptionReturnStack = %08X\n", ExceptionReturnStack);
	DebugString("ExceptionReturnAddress = %08X\n", ExceptionReturnAddress);
#endif

	while (Select_Game(fade)) {
		ScenarioInit = 0;
		fade = true;

		Set_Palette(GamePalette, 15, NULL);
		Keyboard->Clear();
		if (Session.Play) {
			MouseCursor->Hide_Mouse();
			TeamEvent = 0;
			TeamNumber = 0;
		}

		if (Session.Type == GAME_INTERNET) {
			Register_Game_Start_Time();
			DAT_00A8F900 = 0;
			DAT_00B0BDB8 = 0;
			ConnectionLost = false;
		}

		if (ToolTips != NULL) {
			ToolTips->Activate(Options.ToolTips);
		}

		UserInputLocked = Scen->IsInputLocked;
		SpecialDialog = SDLG_NONE;
		_special_dialog_flag = true;
		Session.Resume();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::PerfHud::Reset();
#if defined(YR_X64_DX11)
		if (YR::Display::lightingPanel.open) YR::Display::lightingPanel.Toggle();
		YR::Display::sunLight.Begin(::Frame);
		YR::Display::cloudMotion.Begin(::Frame);
		YR::Display::Clear_Building_Shadows();
		YR::Display::BattlePresentTail previous;
#endif
		YR::Spawn::Replay::Begin();
		YR::Spawn::BeginStatistics();
		YR::Spawn::QuickExit quickExit;
		GameExit::Set_Match_Close_Enabled(!Session.Play && !YR::Spawn::Replay::Playing() && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH));
#endif
		for (;;) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExit::Quick_Exit_Requested()) {
#if defined(YR_X64_DX11)
				previous.Finish();
#endif
				quickExit.Advance();
				if (Main_Loop_End()) break;
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
			if (Main_Battle_Loop(&previous)) {
#else
			if (Main_Loop()) {
#endif
				if (Main_Loop_End()) {
					break;
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// This outer loop owns dialogs even when a nested pump received the close.
			if (SpecialDialog == SDLG_NONE && GameExit::Begin_Window_Close_Confirmation()) {
				SpecialDialog = SDLG_ABORT;
			}
			if (SpecialDialog != SDLG_NONE) {
#if defined(YR_X64_DX11)
				previous.Finish();
#endif
				FrameCost::Finish();
				YR::PerfHud::Pause();
			}
#endif
			Ingame_Menu_Dialog();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Rearm after cancellation or if the existing dialog guards declined it.
			GameExit::End_Match_Exit_Confirmation();
#endif
			if (Main_Loop_End()) {
				break;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#if defined(YR_X64_DX11)
		previous.Finish();
#endif
		NativeSave::WaitForAutoSave(false);
		YR::Spawn::FlushStatistics();
		YR::Spawn::Replay::Finish();
		const bool exitApplication = GameExit::Is_Application_Exit_Queued();
		const bool restartReplay = !exitApplication && YR::Spawn::Replay::Playing() &&
			YR::Spawn::Replay::navigation.restarting;
		if (!restartReplay) YR::Spawn::Replay::ClosePlayback();
		GameExit::Set_Match_Close_Enabled(false);
#endif
#if defined(YR_X64_DX11)
		YR::Display::Reset_Battlefield_Zoom();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExit::Quick_Exit_Requested())
#endif
			Reload_Art_Set();
		Session.Pause();
		ScenarioActive = false;
		TacticalActive = false;

		DebugString("Game loop finished. Average FPS = %d\n", FPSCounter::TotalTimeElapsed ? FPSCounter::TotalFramesElapsed / FPSCounter::TotalTimeElapsed : 0);

		Print_MP_Stats();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!GameExit::Quick_Exit_Requested())
#endif
		{
			if (!HicolorFlag) {
				Set_Palette(BlackPalette, 30, NULL);
			}
			Title_Screen_Restore(true);
		}

		if (Session.Record || Session.Play) {
			Session.RecordFile.Close();
		}

		if (Session.Type == GAME_NULL_MODEM || Session.Type == GAME_MODEM) {
			if (!Session.Play) {
				Modem_Signoff();
			}
		} else {
			if (Session.Type == GAME_IPX) {
				if (!Session.Play) {
					Shutdown_Network();
				}
			}
		}

		if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET || Session.Type == GAME_NULL_MODEM || Session.Type == GAME_MODEM) {
			if (!Session.Play) {
				Session.Write_Chat_Settings();
			}
		}

		if (Session.Play) {
			Session.Type = GAME_NORMAL;
			Session.Play = 0;
			MouseCursor->Show_Mouse();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (restartReplay) continue;
		if (exitApplication || YR::Spawn::Enabled()) break;
#endif
	}

	if (MouseCursor != NULL) {
		MouseCursor->Release_Mouse();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::Spawn::Failed() ? EXIT_FAILURE : EXIT_SUCCESS;
#endif
}

// FUNCTION: GAMEMD 0x0048CFD0
void Serial_Call_Back(void)
{
	int packetlen;
	SerialPacketType packet;

	if (Session.Type == GAME_NULL_MODEM || Session.ModemService) {
		NullModem.Service();
		if (Scen->IsReadingScenario) {
			while (NullModem.Get_Message(&packet, &packetlen) > 0) {
				if (packet.Command == SERIAL_PROGRESS_REPORT && packet.ID != Session.ModemType) {
					Progress.Set_Progress_Percent(1, packet.Progress.Percent);
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0048D080
void Call_Back(void)
{
	Audio_Update();
	if (IngameVQ.Count() > 0) {
		MovieHandle * movie = IngameVQ[0];
		if (movie != NULL) {
			movie->Waiting();
		}
	}

	if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
		IPX_Call_Back();
	}

	if (Session.Type == GAME_MODEM || Session.Type == GAME_NULL_MODEM) {
		Serial_Call_Back();
	}

	if (Session.Type == GAME_INTERNET) {
		if (!g_ConnectionLost && time(0) != DAT_0089E9B0) {
			if (g_pChat != NULL && !g_SuspendChatPump) {
				g_pChat->PumpMessages();
			}
			if (g_pNetUtil != NULL) {
				g_pNetUtil->PumpMessages();
			}
			DAT_0089E9B0 = time(0);
		}
	}
}

// FUNCTION: GAMEMD 0x0048D1D0
bool MapGen_Call_Back(void)
{
	Call_Back();
	return(false);
}

#include "wspudp.h"
#include "_timer.h"

char * __fastcall FUN_007350C0(wchar_t const * text);
wchar_t * __fastcall Narrow_To_Wide(char const * narrow);
void Windows_Message_Handler(void);
void Queue_Ipx_Clear(void);
void __fastcall Stamp_Their_Timing(int index);
unsigned int Compute_Name_CRC_W(wchar_t * name);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Global packets use one-based virtual node IDs. A beacon must belong
// to the verified sender, including when several observers are present.
static int Spawn_Packet_Sender(const YR::Spawn::Config& config)
{
	NetNodeType node{};
	Session.GAddress.Get_Node(node);
	const int house = int(node[3]) - 1;
	return house >= 0 && house < config.playerCount && house != config.players[0].house ? house : -1;
}

static bool Valid_Spawn_Beacon(bool text)
{
	const auto* config = YR::Spawn::NetworkConfig();
	if (!config) return true;
	constexpr auto offset = offsetof(GlobalPacketType, Beacon);
	const int needed = int(offset + (text ? sizeof(Session.GPacket.BeaconText) : sizeof(Session.GPacket.Beacon)));
	if (Session.GPacketlen < needed) return false;
	const int house = text ? Session.GPacket.BeaconText.House : Session.GPacket.Beacon.House;
	const int id = text ? Session.GPacket.BeaconText.ID : Session.GPacket.Beacon.ID;
	return house >= 0 && house == Spawn_Packet_Sender(*config) && unsigned(id) < 3;
}

static void Receive_Spawn_Chat(const YR::Spawn::Config& config)
{
	NetNodeType node{};
	Session.GAddress.Get_Node(node);
	const int slot = config.ChatSender(node[3], Session.PlayerChatEnabled);
	if (slot < 0 || slot >= Houses.Count() || !Houses[slot] ||
		Session.GPacketlen != sizeof(GlobalPacketType)) return;
	wchar_t text[MAX_MESSAGE_LENGTH];
	memcpy(text, Session.GPacket.Message.Buf, sizeof text);
	if (!text[0] || !wmemchr(text, 0, MAX_MESSAGE_LENGTH)) return;
	const int color = config.slots[slot].color;
	const auto* name = config.DisplayName(Houses[slot]->UIName);
	const int scheme = Session.Color_Index_To_Scheme(color);
	if (!Session.Messages.Add_Message(name, color, text, scheme,
		TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW),
		int(Rule->MessageDelay * TICKS_PER_MINUTE), false)) return;
	YR::Spawn::Replay::RecordChat(slot, scheme, name, text);
	wcscpy(Session.LastMessage, text);
	VocClass::PlayGlobal(Rule->IncomingMessage, 1.0f, 0x2000);
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
}
#endif
void Destroy_Connection(int id, int error);
bool Process_Global_Packet(GlobalPacketType * packet, IPXAddressClass * address);
int __fastcall Play_Taunt(char taunt);

#include "ownertalk.h"
int DAT_0081D4E4 = 1200;

static inline bool Same_Name(NodeNameType * a, NodeNameType * b)
{
	char * name = FUN_007350C0(a->Name);
	return stricmp(name, FUN_007350C0(b->Name)) == 0;
}

// FUNCTION: GAMEMD 0x0048D1E0
void IPX_Call_Back(void)
{
	static CDTimerClass<SystemTimerClass> _probe_timer(DAT_0081D4E4);

	Windows_Message_Handler();
	Ipx.Service();

	if (Session.Type == GAME_INTERNET && !Session.NetOpen) {
		if ((_probe_timer == 0 || Session.unknown_306C) && Session.Players.Count()) {
			Windows_Message_Handler();
			Ipx.Service();
			if (Ipx.Global_Num_Send() == 0) {
				GlobalPacketType packet;
				memset(&packet, 0, 0x5b);
				packet.Command = NET_PORT_PROBE;
				::WideToCharString(packet.Name, Session.Players[0]->Name, -1);
				Queue_Ipx_Clear();
				DebugString("Sending NET_PORT_PROBE packets in Call_Back\n");

				for (int i = 1; i < Session.Players.Count(); i++) {
					unsigned short port = Session.PlayerPorts[i];
					if (port) {
						DebugString("Sending to %s\n", FUN_007350C0(Session.Players[i]->Name));
						Ipx.Send_Global_Message(&packet, 0x5b, 0, &Session.Players[i]->Address, port, 0);
						Windows_Message_Handler();
						Ipx.Service();

						for (int index = 0; index < 8; index++) {
							if (Same_Name(Session.Slots[index], Session.Players[i])) {
								if (TickCount() - Session.LastPortProbeTime[index] > 2400) {
									DebugString("No PORT_PROBE from %s in the last 40 seconds\n", FUN_007350C0(Session.Players[i]->Name));
									if (Session.Players[i]->Slot.Port != port && Session.Players[i]->Slot.Port >= 0x400) {
										DebugString("Sending to %s on mangled port from pserver\n", FUN_007350C0(Session.Players[i]->Name));
										Ipx.Send_Global_Message(&packet, 0x5b, 0, &Session.Players[i]->Address, Session.Players[i]->Slot.Port, 0);
									}
								}
								break;
							}
						}
					}
				}

				CDTimerClass<SystemTimerClass> timer(120);
				while (Ipx.Global_Num_Send() > 0 && timer > 0) {
					Windows_Message_Handler();
					Ipx.Service();
				}

				_probe_timer = DAT_0081D4E4;
				Session.unknown_306C = false;
				Ipx.Global_Channel_Set_FieldC8();
			}
		}
	}

	if (!Session.NetOpen) {
		while (Ipx.Get_Global_Message(&Session.GPacket, &Session.GPacketlen, &Session.GAddress, &Session.GProductID)) {

			if (Session.GProductID == IPXGlobalConnClass::COMMAND_AND_CONQUER4) {

				switch (Session.GPacket.Command) {

					case NET_PROPOSE_KICK:
					{
						Kick_Packet_Received(Session.GPacket, Session.GAddress);
						break;
					}

					case NET_IM_STILL_HERE:
					{
						if (Session.Type == GAME_INTERNET && Session.ViaPacketRouter) {
							for (int i = 0; i < Ipx.Num_Connections(); i++) {
								if (Ipx.Connection_ID(i) == Session.GPacket.Chat.ID) {
									DebugString("Got NET_IM_STILL_HERE packet from %s.\n", FUN_007350C0(Ipx.Connection_Name(Session.GPacket.Chat.ID)));
									Stamp_Their_Timing(i);
									break;
								}
							}
						}
						break;
					}

					case NET_PORT_PROBE:
					{
						DebugString("Got NET_PORT_PROBE packet from %s - port = %d\n", Session.GPacket.Name, Session.GAddress.Get_Port());
						for (int i = 0; i < Session.Players.Count(); i++) {
							if (Session.Players[i]->Address.Is_Same_Node(Session.GAddress) && stricmp(FUN_007350C0(Session.Players[i]->Name), Session.GPacket.Name) == 0) {
								for (int index = 0; index < 8; index++) {
									if (Same_Name(Session.Slots[index], Session.Players[i])) {
										Session.LastPortProbeTime[index] = TickCount();
										break;
									}
								}
								unsigned short port = Session.GAddress.Get_Port();
								if (port != Session.Players[i]->Address.Get_Port() || port != Session.PlayerPorts[i]) {
									DebugString("Strange port number in PORT_PROBE packet\n");
									int old = Session.PlayerPorts[i];
									if (port == 0) {
										port = 1234;
									}
									Session.PlayerPorts[i] = port;
									Session.Players[i]->Address.Set_Port(port);
									DebugString("Adjusting port number for player %s from %d to %d\n", Session.GPacket.Name, old, port);
								}
							}
						}
						break;
					}

					case 32:
					{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!Valid_Spawn_Beacon(false)) break;
#endif
						BeaconManager.PlaceBeacon(Session.GPacket.Beacon.House, Coord(Session.GPacket.Beacon.X, Session.GPacket.Beacon.Y, Session.GPacket.Beacon.Z), Session.GPacket.Beacon.ID);
						break;
					}

					case 33:
					{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!Valid_Spawn_Beacon(false)) break;
#endif
						BeaconManager.DeleteBeacon(Session.GPacket.Beacon.House, Session.GPacket.Beacon.ID);
						break;
					}

					case 34:
					{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!Valid_Spawn_Beacon(true)) break;
						wchar_t text[128];
						memcpy(text, Session.GPacket.BeaconText.Text, sizeof text);
						text[127] = 0;
						BeaconManager.EditBeaconMessage(text, Session.GPacket.BeaconText.House, Session.GPacket.BeaconText.ID, false);
#else
						BeaconManager.EditBeaconMessage(Session.GPacket.BeaconText.Text, Session.GPacket.BeaconText.House, Session.GPacket.BeaconText.ID, false);
#endif
						break;
					}

					case NET_SIGN_OFF:
					{
						for (int i = 0; i < Ipx.Num_Connections(); i++) {
							int id = Ipx.Connection_ID(i);
							if (Session.GAddress == (*Ipx.Connection_Address(id))) {
								Destroy_Connection(id, 0);
							}
						}
						break;
					}

					case NET_PORT_UNREACHABLE:
					{
						DebugString("Got NET_PORT_UNREACHABLE message from %s\n", Session.GPacket.Name);
						if (Session.Type == GAME_INTERNET && PacketTransport != NULL) {
							NetNumType net;
							NetNodeType node;
							unsigned short port;
							IPXAddressClass * address = OwnerTalk.Address_From_Name(Session.GPacket.Name);
							address->Get_Address(net, node, &port);
							((UDPInterfaceClass *)PacketTransport)->Add_Peer(node, port);
						}
						break;
					}

					case NET_MESSAGE:
					{
						bool msg_ok = false;
						if (!Session.NetProtect) {
							msg_ok = true;
						} else {
							if (Session.GPacket.Message.NameCRC == Compute_Name_CRC_W(Session.GameName)) {
								msg_ok = true;
							} else {
								msg_ok = false;
							}
						}
						if (msg_ok && Session.ViaPacketRouter) {
							msg_ok = (Session.GPacket.Message.Recipients & OwnerTalk.Mask_From_ID(Session.Players[0]->Player.ID)) != 0;
						}

						if (msg_ok) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (const auto* config = YR::Spawn::NetworkConfig()) {
								Receive_Spawn_Chat(*config);
								break;
							}
#endif
							wchar_t * name = Narrow_To_Wide(Session.GPacket.Name);
							Session.Messages.Add_Message(name,
								Session.GPacket.Message.Color,
								(wchar_t *)Session.GPacket.Message.Buf,
								Session.Color_Index_To_Scheme(Session.GPacket.Message.Color),
								(TextPrintType)(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW),
								int(Rule->MessageDelay * TICKS_PER_MINUTE), false);

							VocClass::PlayGlobal(Rule->IncomingMessage, 1.0f, 0x2000);

							Map.Flag_To_Redraw(GS_REDRAW_ALL);

							wcscpy(Session.LastMessage, (wchar_t *)Session.GPacket.Message.Buf);
						}
						break;
					}

					case 29:
					{
						bool msg_ok = false;
						if (!Session.NetProtect) {
							msg_ok = true;
						} else {
							if (Session.GPacket.Taunt.NameCRC == Compute_Name_CRC_W(Session.GameName)) {
								msg_ok = true;
							} else {
								msg_ok = false;
							}
						}
						if (msg_ok && Session.ViaPacketRouter) {
							msg_ok = (Session.GPacket.Taunt.Recipients & OwnerTalk.Mask_From_ID(Session.Players[0]->Player.ID)) != 0;
						}
						if (msg_ok) {
							if ((Session.LANTaunts && Session.Type == GAME_IPX) || (Session.WOLTaunts && Session.Type == GAME_INTERNET)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (const auto* config = YR::Spawn::NetworkConfig()) {
									const int sender = Spawn_Packet_Sender(*config);
									if (sender < 0 || Session.GPacketlen != sizeof(GlobalPacketType)) break;
									YR::Spawn::Replay::RecordTaunt(sender, Session.GPacket.Taunt.ID);
								}
#endif
								Play_Taunt(Session.GPacket.Taunt.ID);
							}
						}
						break;
					}

					case NET_PROGRESS_REPORT:
					{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						YR::Spawn::LoadProgress::Receive(Progress, Session.GPacket, Session.GPacketlen,
							Session.GAddress, Session.Players, YR::Spawn::NetworkConfig() != nullptr);
#else
						DebugString("Processing NET_PROGRESS_REPORT\n");
						for (int i = 0; i < Session.Players.Count(); i++) {
							if (Session.Players[i]->Address.Is_Same_Node(Session.GAddress) && stricmp(FUN_007350C0(Session.Players[i]->Name), Session.GPacket.Name) == 0) {
								Progress.Set_Progress_Percent(i, Session.GPacket.Progress.Percent);
								break;
							}
						}
#endif
						break;
					}

					case NET_REQ_SCENARIO:
					{
						break;
					}

					case NET_READY_TO_GO:
					{
						break;
					}

					default:
						Process_Global_Packet(&Session.GPacket, &Session.GAddress);
						break;
				}
			}

			Windows_Message_Handler();
			Ipx.Service();
		}
	}
}

// SYNTHETIC: GAMEMD 0x0048DB70 SYMBOL
// _$E128

// FUNCTION: GAMEMD 0x0048DB80
SourceType Source_From_Name(char const * name)
{
	if (name) {
		for (SourceType source = SOURCE_FIRST; source < SOURCE_COUNT; source++) {
			if (stricmp(SourceName[source], name) == 0) {
				return(source);
			}
		}
	}
	return(SOURCE_NONE);
}

// FUNCTION: GAMEMD 0x0048DBC0
char const * Name_From_Source(SourceType source)
{
	if ((unsigned)source < SOURCE_COUNT) {
		return(SourceName[source]);
	}
	return("None");
}

// FUNCTION: GAMEMD 0x0048DBE0
TheaterType Theater_From_Name(char const * name)
{
	for (TheaterType index = THEATER_FIRST; index < THEATER_COUNT; index++) {
		if (stricmp(name, Theaters[index].Name) == 0) {
			return(index);
		}
	}
	return(THEATER_NONE);
}

// FUNCTION: GAMEMD 0x0048DC20
FacingType KN_To_Facing(int input)
{
	input &= ~(KN_ALT_BIT|KN_SHIFT_BIT|KN_CTRL_BIT);
	switch (input) {
		case KN_LEFT:
			return(FACING_W);

		case KN_RIGHT:
			return(FACING_E);

		case KN_UP:
			return(FACING_N);

		case KN_DOWN:
			return(FACING_S);

		case KN_UPLEFT:
			return(FACING_NW);

		case KN_UPRIGHT:
			return(FACING_NE);

		case KN_DOWNLEFT:
			return(FACING_SW);

		case KN_DOWNRIGHT:
			return(FACING_SE);

		default:
			break;
	}
	return(FACING_NONE);
}

// FUNCTION: GAMEMD 0x0048DC90
void Unselect_All(void)
{
	while (CurrentObject.Count()) {
		CurrentObject[0]->Unselect();
	}
	SetNavCycleMode(0);
	BeaconManager.ClearSelection();
}

// FUNCTION: GAMEMD 0x0048DCD0
TechnoTypeClass const * Fetch_Techno_Type(RTTIType type, int id)
{
	switch (type) {
		case RTTI_UNITTYPE:
		case RTTI_UNIT:
			return(TechnoTypeClass *)(UnitTypes[id]);

		case RTTI_BUILDINGTYPE:
		case RTTI_BUILDING:
			return(TechnoTypeClass *)(BuildingTypes[id]);

		case RTTI_INFANTRYTYPE:
		case RTTI_INFANTRY:
			return(TechnoTypeClass *)(InfantryTypes[id]);

		case RTTI_AIRCRAFTTYPE:
		case RTTI_AIRCRAFT:
			return(TechnoTypeClass *)(AircraftTypes[id]);

		default:
			break;
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0048DD50
unsigned int Disk_Space_Available(void)
{
	ULARGE_INTEGER freebytecount;
	ULARGE_INTEGER totalbytecount;
	ULARGE_INTEGER totalfreebytecount;
	unsigned int diskspace;

	bool (__stdcall *getfreediskspaceex) (LPCTSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);

	DebugString("Checking available disk space\n");

	HINSTANCE kernel = GetModuleHandle("KERNEL32.DLL");
	if (kernel != NULL) {
		getfreediskspaceex = (bool (_stdcall*) (LPCTSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER)) GetProcAddress (kernel, "GetDiskFreeSpaceExA");
		if (getfreediskspaceex != NULL) {
			DebugString("Using GetDiskFreeSpaceEx\n");

			if (!getfreediskspaceex(NULL, &freebytecount, &totalbytecount, &totalfreebytecount)) {
				DebugString("GetDiskFreeSpaceEx failed with error code %d - %s\n", GetLastError(), Last_Error_Text());
			} else {
				diskspace = int(((int)freebytecount.LowPart + ((int)freebytecount.HighPart * (double)((__int64)UINT_MAX + 1))) / (double)1024);
				DebugString("Free disk space is %d Mb\n", diskspace / 1024);
				return(diskspace);
			}
		} else {
			DebugString("GetProcAddress failed with error code %d - %s\n", GetLastError(), Last_Error_Text());
		}
	} else {
		DebugString("Failed to get module handle for KERNEL32.DLL\n");
	}

	DWORD sectorspercluster, bytespersector, freeclustercount, totalclustercount;

	if (GetDiskFreeSpace(NULL, &sectorspercluster, &bytespersector, &freeclustercount, &totalclustercount)) {
		diskspace = ((sectorspercluster * bytespersector) / 1024) * freeclustercount;
		DebugString("Free disk space is %d Mb\n", diskspace / 1024);
		return(diskspace);
	}

	return(0);
}

// FUNCTION: GAMEMD 0x0048DE70
CrateType Crate_From_Name(char const * name)
{
	if (name != NULL) {
		for (CrateType crate = CRATE_FIRST; crate < CRATE_COUNT; crate++) {
			if (stricmp(name, CrateNames[crate]) == 0) return(crate);
		}
	}
	return(CRATE_MONEY);
}

// FUNCTION: GAMEMD 0x0048DEB0
int Owner_From_Name(char const * text)
{
	int ownable = 0;
	HousesType h = HouseTypeClass::From_Name(text);
	if (h != HOUSE_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ownable |= YR::ECS::Country::Bit(h);
#else
		ownable |= (1 << h);
#endif
	}
	return(ownable);
}

// FUNCTION: GAMEMD 0x0048DED0
void Shake_The_Screen(int)
{
}

// FUNCTION: GAMEMD 0x0048DEE0
void List_Copy(Cell const * source, int len, Cell * dest)
{
	if (source == NULL || dest == NULL) {
		return;
	}

	while (len > 0) {
		*dest = *source;
		if (*dest == REFRESH_EOL) return;
		dest++;
		source++;
		len--;
	}

	*(dest-1) = REFRESH_EOL;
}

// FUNCTION: GAMEMD 0x0048DF30
VQType VQ_From_Name(char const * name)
{
	if (name != NULL && strcmpi("<none>", name)) {
		for (int movie = 0; movie < Movies.Count(); movie++) {
			if (stricmp(name, Movies[movie]) == 0) return(VQType(movie));
		}
	}
	return(VQ_NONE);
}

// FUNCTION: GAMEMD 0x0048DF80
LandType Land_From_Name(char const * name)
{
	if (strcmpi("<none>", name) && name != NULL) {
		for (LandType land = LAND_FIRST; land < LAND_COUNT; land++) {
			if (stricmp(LandName[land], name) == 0) return(land);
		}
	}
	return(LAND_NONE);
}

// FUNCTION: GAMEMD 0x0048DFD0
char const * Name_From_Land(LandType land)
{
	if ((unsigned)land < LAND_COUNT) {
		return(LandName[land]);
	}
	return("<none>");
}

// FUNCTION: GAMEMD 0x0048DFF0
SpeedType Speed_From_Name(char const * name)
{
	if (name != NULL) {
		for (SpeedType speed = SPEED_FIRST; speed < SPEED_COUNT; speed++) {
			if (stricmp(SpeedName[speed], name) == 0) return(speed);
		}
	}
	return(SPEED_NONE);
}

// FUNCTION: GAMEMD 0x0048E030
char const * Name_From_Speed(SpeedType speed)
{
	if ((unsigned)speed < SPEED_COUNT) {
		return(SpeedName[speed]);
	}
	return("<none>");
}

extern char const * LayerName[LAYER_COUNT];

// FUNCTION: GAMEMD 0x0048E050
LayerType Layer_From_Name(char const * name)
{
	if (name != NULL) {
		for (LayerType layer = LAYER_FIRST; layer < LAYER_COUNT; layer++) {
			if (stricmp(LayerName[layer], name) == 0) return(layer);
		}
	}
	return(LAYER_NONE);
}

// FUNCTION: GAMEMD 0x0048E090
char const * Name_From_Layer(LayerType layer)
{
	if ((unsigned)layer < LAYER_COUNT) {
		return(LayerName[layer]);
	}
	return("<none>");
}

// FUNCTION: GAMEMD 0x0048E0B0
void Print_MP_Stats(void)
{
	if (Session.Type == GAME_INTERNET) {
		FILE *file = fopen("mpstats.txt", "wt");
		if (file != NULL) {
			fprintf(file, "Frames: %d\n", Frame);

			fprintf(file, "Average FPS: %d\n", FPSCounter::TotalTimeElapsed != 0 ? FPSCounter::TotalFramesElapsed / FPSCounter::TotalTimeElapsed : 0);
			fprintf(file, "Max MaxAhead: %d\n", Session.MaxMaxAhead);
			fprintf(file, "Latency setting: %d\n", Session.LatencyFudge);
			fprintf(file, "Game speed setting: %d\n", Options.GameSpeed);

			if (PacketTransport != NULL) {
				for (int i = 0; i < PacketTransport->Get_Num_Local_Addresses(); i++) {
					unsigned char *addr = PacketTransport->Get_Local_Address(i);
					if (addr != NULL) {
						unsigned int a = *(unsigned int *)addr;
						fprintf(file, "Local address: %d.%d.%d.%d\n", (a) & 0xFF, (a >> 8) & 0xFF, (a >> 16) & 0xFF, (a >> 24) & 0xFF);
					}
				}
			}

			for (int i = 0; i < MAX_PLAYERS; i++) {
				MPStatsType &stats = Session.ConnectionStats[i];
				if (stats.Name[0] == '\0') {
					continue;
				}

				fprintf(file, "\nName: %s\n", stats.Name);
				fprintf(file, "Address: %s\n", stats.Address.As_String(0));
				fprintf(file, "Max avg round trip: %d\n", stats.MaxAvgRoundTrip);
				fprintf(file, "Max round trip: %d\n", stats.MaxRoundTrip);
				fprintf(file, "Resends: %d\n", stats.Resends);
				fprintf(file, "Frame sync stalls: %d\n", stats.FrameSyncStalls);
				fprintf(file, "Command cound stalls: %d\n", stats.CommandCountStalls);
				fprintf(file, "Lost: %d\n", stats.Lost);
				fprintf(file, "Percent lost: %d\n", stats.PercentLost);
			}

			fclose(file);
		}
	}
}

char const * const SourceName[SOURCE_COUNT] = {
	"North", "East", "South", "West", "Air",
};

char const * LayerName[LAYER_COUNT] = {
	"Underground", "Surface", "Ground", "Air", "Top",
};

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
unsigned int ExceptionReturnStack;
unsigned int ExceptionReturnAddress;
unsigned int ExceptionReturnFrame;
#endif
