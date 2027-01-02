// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#include "game/actor_submit.h"
#include "display/game_cursor_clip.h"
#include "display/game_display.h"
#include "display/battle_samples.h"
#include "display/render_budget.h"
#include <chrono>
#endif
#include "mainloop.h"
#include "_bench.h"
#include "_command.h"
#include "_logic.h"
#include "_map.h"
#include "_palette.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_timer.h"
#include "_xmouse.h"
#include "bench.h"
#include "cctooltip.h"
#include "_tooltip.h"
#include "command.h"
#include "conquer.h"
#include "data.h"
#include "debug.h"
#include "dialog.h"
#include "dsaudio.h"
#include "dsurface.h"
#include "fog.h"
#include "globals.h"
#include "goptions.h"
#include "internet.h"
#include "ipxmgr.h"
#include "language\language.h"
#include "logic.h"
#include "misc.h"
#include "mpscore.h"
#include "msgbox.h"
#include "msgloop.h"
#include "mstimer.h"
#include "netdlg.h"
#include "nullmgr.h"
#include "pcx.h"
#include "queue.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "stats.h"
#include "stimer.h"
#include "surface.h"
#include "tactical.h"
#include "theme.h"
#include "timer.h"
#include "tracker.h"
#include "wonline.h"
#include "multiplayer.h"
#include "wsproto.h"
#include "bench.hh"
#include "special.hh"

#include <math.h>
#include "geometry.h"
#if defined(YR_X64_DX11)
#include "game/gpu_panel.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "../modern/game/frame_trace.h"
#include "game/frame_cost.h"
#include "game/battle_wait.h"
#if defined(YR_X64_DX11)
#include "game/battle_view.h"
#include "game/actor_motion.h"
#include "game/ecs/parallel.h"
#endif
#include "game/debug_log.h"
#include "audattr.h"
extern AudioAttribs * AudioVoiceAttribs;
extern AudioAttribs * AudioScoreAttribs;
extern AudioAttribs * AudioSoundAttribs;
#include "game/autosave.h"
#include "game/cpu_policy.h"
#include "game/type_select.h"
#include "persistence/autosave_job.h"
#include "animtype.h"
#include "game/spawn_save.h"
#include "game/spawn.h"
#include "game/client_options.h"
#include "game/instance_state.h"
#include "game/spawn_replay.h"
#include "game/spawn_replay_messages.h"
int __fastcall Play_Taunt(char taunt);
#include "game/spawn_playback.h"
#include "game/spawn_replay_reader.h"
#include "game/spawn_replay_controls.h"
#include "game/spawn_replay_bar.h"
#include "game/extensions/extension_ui.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/control_session.h"
#include "game/extensions/map_rules.h"
#include "index.h"
#include "stringtable.h"
#include "game/engine_commands.h"
#include "game/performance_hud.h"
#include "game_exit.h"
#include "game/extensions/extension_host.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/yrpp_b2_ui.inc"
#include "game/extensions/client_presentation.h"
#include "game/extensions/local_chat.h"
#include "game/extensions/battle_orders.h"
#include "game/extensions/mission_actions.h"
#include "game/engine_scenario.h"
#include "ccini.h"
extern CCINIClass RA2MDINI;
void Trace_Startup(char const * stage, HRESULT result);
#endif

void __fastcall WideToCharString(char * dest, wchar_t const * src, int count);

// SYNTHETIC: GAMEMD 0x0055C9E0 SYMBOL
// _$E2

// SYNTHETIC: GAMEMD 0x0055CA00 SYMBOL
// _$E107
// SYNTHETIC: GAMEMD 0x0055CA30 SYMBOL
// _$E110
// SYNTHETIC: GAMEMD 0x0055CA50 SYMBOL
// _$E113
// SYNTHETIC: GAMEMD 0x0055CA70 SYMBOL
// _$E116
// SYNTHETIC: GAMEMD 0x0055CA90 SYMBOL
// _$E119
// SYNTHETIC: GAMEMD 0x0055CAB0 SYMBOL
// _$E122
// SYNTHETIC: GAMEMD 0x0055CAD0 SYMBOL
// _$E125
// SYNTHETIC: GAMEMD 0x0055CB10 SYMBOL
// _$E128
// SYNTHETIC: GAMEMD 0x0055CB40 SYMBOL
// _$E131
// SYNTHETIC: GAMEMD 0x0055CB70 SYMBOL
// _$E134
// SYNTHETIC: GAMEMD 0x0055CBA0 SYMBOL
// _$E137
// SYNTHETIC: GAMEMD 0x0055CBB0 SYMBOL
// _$E140

bool DAT_00ABCD58;

// SYNTHETIC: GAMEMD 0x0055CBD0 SYMBOL
// _$E143

// FUNCTION: GAMEMD 0x0055CBF0
bool Main_Loop_Flag(void)
{
	return DAT_00ABCD58;
}

// FUNCTION: GAMEMD 0x0055CC00
void Enter_Main_Loop(void)
{
	DAT_00ABCD58 = true;
}

// FUNCTION: GAMEMD 0x0055CC10
void FUN_0055CC10(void)
{
	DAT_00ABCD58 = false;
}

// FUNCTION: GAMEMD 0x0055CC20
void Motion_Capture(void)
{
	if (Debug_MotionCapture) {
		static Surface ** _array = NULL;
		static int _sequence = 0;
		static int _seqsize = Rule->MovieTime * TICKS_PER_MINUTE;

		if (_array == NULL) {
			_array = new Surface * [_seqsize];
			memset(_array, '\0', _seqsize * sizeof(Surface*));
		}

		if (_array == NULL) {
			Debug_MotionCapture = false;
		}

		RECT client_rect;

		GetClientRect(MainWindow, &client_rect);

		POINT screen_pt;

		screen_pt.x = client_rect.left;
		screen_pt.y = client_rect.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!DSurface::Client_To_Surface(MainWindow, &screen_pt)) {
#else
		if (!ClientToScreen(MainWindow, &screen_pt)) {
#endif
			return;
		}

		POINT screen_pt2;
		screen_pt2.x = client_rect.right;
		screen_pt2.y = client_rect.bottom;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!DSurface::Client_To_Surface(MainWindow, &screen_pt2)) {
#else
		if (!ClientToScreen(MainWindow, &screen_pt2)) {
#endif
			return;
		}

		Rect rect(screen_pt.x, screen_pt.y, client_rect.right, client_rect.bottom);

		if (Map.ScreenX != 0 || Map.ScreenY != 0) {
			if (Map.ScreenX > 0) {
				rect.X += Map.ScreenX;
				rect.Width -= Map.ScreenX;
			} else if (Map.ScreenX < 0) {
				rect.Width += Map.ScreenX;
			}
			if (Map.ScreenY > 0) {
				rect.Y += Map.ScreenY;
				rect.Height -= Map.ScreenY;
			} else if (Map.ScreenY < 0) {
				rect.Height += Map.ScreenY;
			}
		}

		if (_sequence < _seqsize) {
			if (_array[_sequence] == NULL) {
				_array[_sequence] = new BSurface(rect.Width, rect.Height, 2);
			}

			if (_array[_sequence] != NULL) {
				_array[_sequence]->Blit_From(Rect(0, 0, rect.Width, rect.Height), *VisibleSurface, rect);
			}
			_sequence++;

		} else {
			Debug_MotionCapture = false;

			DSurface temp_page(rect.Width, rect.Height);

			for (int index = 0; index < _sequence; index++) {
				char filename[30];
				sprintf(filename, "cap%04d.pcx", index);
				CCFileClass file(filename);
				temp_page.Blit_From(*_array[index], false, true);
				Write_PCX_File(file, temp_page, & GamePalette);
			}

			_sequence = 0;
		}
	}
}

#include "ownertalk.h"
extern void __cdecl FUN_004068E0(char const * format, ...);
void Send_Port_Unreachable(void);

// FUNCTION: GAMEMD 0x0055CF10
void Disconnect_Gracefully(void)
{
	FUN_004068E0("Disconnect_Gracefully\n");
	if (Session.Type == GAME_INTERNET && PacketTransport && Session.ViaPacketRouter) {
		if (Ipx.LobbyChannel) {
			OwnerTalk.Send_Shutdown();
			CDTimerClass<SystemTimerClass> timer(480);
			while (timer()) {
				Call_Back();
				if (OwnerTalk.Wait_For_Router_Shutdown(10, false)) {
					break;
				}
			}
		}
		if (Session.MPGameMode == NULL || !Session.MPGameMode->vt_entry_08()) {
			Send_Port_Unreachable();
		}
	}
}

extern unsigned char DAT_00A8F900;
void __fastcall Reload_Art_Set(void);
void __fastcall Send_Statistics_Packet(bool);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
namespace CopyProtection { bool CheckProtectedData(void); }
#endif

static inline void Report_End_Game_Statistics(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Spawn::FinishStatistics(Session.SawGameCompletion || PlayerWins);
#endif
	if (Session.Type == GAME_INTERNET && !DAT_00A8F900) {
		if (WestwoodOnline_Tournament) {
			Session.SawGameCompletion = true;
		}
		Register_Game_End_Time();
		Send_Statistics_Packet(false);
	}
}

// FUNCTION: GAMEMD 0x0055CFD0
bool __fastcall Main_Loop_End(void)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if ((Frame & 1023) == 0 && !CopyProtection::CheckProtectedData()) {
		OutList.Add(EventClass(PlayerPtr->HeapID, EventClass::DESTRUCT));
	}
#endif

	if (PlayerWins || PlayerLoses || PlayerRestarts || PlayerAborts) {
#if defined(YR_X64_DX11)
		YR::Display::Reset_Battlefield_Zoom();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		NativeSave::WaitForAutoSave(false);
		FrameCost::Flush();
		YR::DebugLog::Write("match end: frame=%d result=%s",int(Frame),
			PlayerWins ? "win" : PlayerLoses ? "loss" : PlayerRestarts ? "restart" : "abort");
#endif
		++Session.Suspended;
		Lock_Scenario_Input();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!PlayerWins && !PlayerLoses) GameExtensions::Control::AbortRecords(PlayerRestarts);
#endif
		if (PlayerWins || PlayerLoses) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::MapRules::ExportVariables(true);
			GameExtensions::Control::FinishRecords(PlayerWins);
#endif
			if (ToolTips != NULL) {
				ToolTips->Activate(false);
			}

			if (PlayerWins || PlayerLoses) {
				if (Session.MPGameMode != NULL && (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET)) {
					Session.MPGameMode->vt_entry_A0(PlayerWins);
				}

				if (PlayerWins) {
					Report_End_Game_Statistics();
					PlayerLoses = false;
					PlayerWins = false;
					PlayerRestarts = false;
					PlayerAborts = false;
					Reload_Art_Set();
					Session.Pause();
					Do_Win();
					Session.Resume();
					DAT_00ABCD58 = false;
					if (ToolTips != NULL) {
						ToolTips->Activate(Options.ToolTips);
					}
					goto done;
				} else if (PlayerLoses) {
					Report_End_Game_Statistics();
					PlayerWins = false;
					PlayerLoses = false;
					PlayerRestarts = false;
					PlayerAborts = false;
					Reload_Art_Set();
					Session.Pause();
					Do_Lose();
					Session.Resume();
					DAT_00ABCD58 = false;
					if (ToolTips != NULL) {
						ToolTips->Activate(Options.ToolTips);
					}
					goto done;
				}
			}
		}

		if (PlayerRestarts) {
			PlayerWins = false;
			PlayerLoses = false;
			PlayerRestarts = false;
			PlayerAborts = false;
			Session.Pause();
			Do_Restart();
			Session.Resume();
			DAT_00ABCD58 = false;
		} else if (PlayerAborts) {
			PlayerWins = false;
			PlayerLoses = false;
			PlayerRestarts = false;
			PlayerAborts = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExit::Quick_Exit_Requested())
#endif
				Reload_Art_Set();
			Session.Pause();
			Do_Abort();
			Session.Resume();
			DAT_00ABCD58 = false;
			Disconnect_Gracefully();
		}
	done:
		--Session.Suspended;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A campaign can continue after a result took precedence over the confirmed exit.
		if (GameActive && !GameExit::Quick_Exit_Requested() && GameExit::Is_Application_Exit_Queued() && !Queue_Exit()) {
			GameExit::Set_Match_Close_Enabled(true);
		}
#endif
	}
	return(!GameActive);
}

extern bool UserInputLocked;
extern bool GameInFocus;
#if defined(YR_X64_DX11)
int __fastcall FUN_0053E720(void);

// An unattended, local session.ipb run may own its thread's active window
// on a non-interactive desktop. Never grant it physical cursor ownership.
bool Isolated_Input_Playback()
{
	if (FUN_0053E720() != 2 || Session.Play || YR::Spawn::Replay::Playing() ||
		(Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH)) return false;
	static const bool enabled = [] {
		char flag[2]{};
		return GetEnvironmentVariableA("YR_X64_ISOLATED_PLAYBACK", flag, sizeof flag) == 1 && flag[0] == '1';
	}();
	return enabled && GetActiveWindow() == MainWindow && GetFocus() == MainWindow && !IsIconic(MainWindow);
}
#endif

static bool Has_Game_Input()
{
#if defined(YR_X64_DX11)
	return GameInFocus && (WindowPresentation::DesktopCursor::Owns_Input(MainWindow) || Isolated_Input_Playback());
#else
	return GameInFocus;
#endif
}

#if defined(YR_X64_DX11)
extern bool WindowedMode;
static bool Background_Draw_Due()
{
	// Keep a second window observable without paying for a draw on every
	// simulation tick, particularly at uncapped speed. Never delay the clock.
	if (!WindowedMode || !GameActive || !ScenarioActive || !TacticalActive) return false;
	static DWORD lastCheck = 0;
	const DWORD now = GetTickCount();
	if (now - lastCheck < 67) return false;
	lastCheck = now;
	return IsWindowVisible(MainWindow) && !IsIconic(MainWindow);
}
#endif

unsigned DAT_00ABCE14;
extern unsigned FramesThisSecond;
namespace FPSCounter {
unsigned CurrentFrameRate;
unsigned TotalFramesElapsed;
unsigned TotalTimeElapsed;
}

#include "saveload.h"
#include "cell.h"
#include "object.h"
#include "target.h"
#include "_keyboar.h"
int DAT_00ABCE04;
extern bool DAT_00A8EDDC;
int DAT_0082A030 = 21;
float DAT_0082A034 = 2.5f;
extern int DAT_00B07784;
int TeamEvent;
int TeamNumber;
extern bool Debug_Trap_Check_Heap;
void Release_Scenario(void);
int FUN_00407000(void);
void FUN_0053B560(void);
void Planning_Free_Nodes(void);
void Planning_Update(void);

static inline void Do_Record_Playback()
{
	int count;
	int tgt;
	int i;
	Point2D coord;
	ObjectClass *obj;
	unsigned int sum;
	unsigned int sum2;
	unsigned int ltgt;

	if (Session.Record) {
		coord = TacticalMap->Get_Tactical_Position();
		Session.RecordFile.Write(&coord, sizeof(coord));

		count = CurrentObject.Count();
		Session.RecordFile.Write(&count, sizeof(count));

		sum = 0;
		for (i = 0; i < count; i++) {
			ltgt = TargetClass(CurrentObject[i]).Encode();
			sum += ltgt;
		}
		Session.RecordFile.Write(&sum, sizeof(sum));

		for (i = 0; i < count; i++) {
			tgt = TargetClass(CurrentObject[i]).Encode();
			Session.RecordFile.Write(&tgt, sizeof(tgt));
		}

		Session.RecordFile.Write(&TeamEvent, sizeof(TeamEvent));
		Session.RecordFile.Write(&TeamNumber, sizeof(TeamNumber));
		TeamEvent = 0;
		TeamNumber = 0;
	}

	if (Session.Play) {
		if (Session.RecordFile.Read(&coord, sizeof(coord)) == sizeof(coord)) {
			TacticalMap->Set_Tactical_Position(coord);
		}

		if (Session.RecordFile.Read(&count, sizeof(count)) == sizeof(count)) {
			sum = 0;
			for (i = 0; i < CurrentObject.Count(); i++) {
				ltgt = TargetClass(CurrentObject[i]).Encode();
				sum += ltgt;
			}

			Session.RecordFile.Read(&sum2, sizeof(sum2));
			if (sum2 != sum) {
				Unselect_All();
			}

			AllowVoice = true;

			for (i = 0; i < count; i++) {
				if (Session.RecordFile.Read(&tgt, sizeof(tgt)) == sizeof(tgt)) {
					TargetClass tmp;
					tmp.Decode(tgt);
					obj = tmp.As_Object();
					if (obj && (sum2 != sum)) {
						obj->Select();
						AllowVoice = false;
					}
				}
			}

			AllowVoice = true;
		}

		Session.RecordFile.Read(&TeamEvent, sizeof(TeamEvent));
		Session.RecordFile.Read(&TeamNumber, sizeof(TeamNumber));

		Map.Flag_To_Redraw();
		Map.Render();
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
void PresentReplayMessages(const YR::Spawn::Config& config, const YR::Spawn::Replay::DecodedFrame& frame)
{
	using namespace YR::Spawn::Replay;
	if (!config.replayShowChatAndBeacons || frame.side.empty()) return;
	// Only records delivered to this recorder exist. Never reroute by the
	// currently selected player or submit presentation events to DoList.
	for (const auto& record : frame.side) {
		const int house = record.house;
		if (unsigned(house) >= unsigned(config.playerCount) || house >= Houses.Count() || !Houses[house]) continue;
		// Rebuild persistent markers, but do not emit a burst of old chat or taunts.
		if (navigation.Seeking() && (record.type == YR::Spawn::Replay::SideType::Chat ||
			record.type == YR::Spawn::Replay::SideType::Taunt)) continue;
		if (record.type == YR::Spawn::Replay::SideType::Chat) {
			ChatLine line;
			if (!line.Read(record, ColorSchemes.Count()) || !ColorSchemes[record.aux]) continue;
			Session.Messages.Add_Message(line.name, house, line.text, record.aux,
				TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW),
				int(Rule->MessageDelay * TICKS_PER_MINUTE), false);
		} else if (record.type == YR::Spawn::Replay::SideType::Taunt) {
			Play_Taunt(static_cast<char>(record.aux));
		} else {
			PlayBeacon(record);
		}
	}
}

struct ReplayView : YR::Spawn::Replay::Controls {
	std::uint64_t generation = 0;
	bool initialized = false;
	int fraction = 0;
	DWORD deadline = 0, next_preview = 0;
	bool skipped_draw = false;
	Point2D camera{}, applied_camera{};
	bool has_camera = false, camera_applied = false;
	bool checkpoint_failed = false;
	bool lock_viewport = false, show_selections = false;
	bool detached_view = false, has_selection = false, selection_pending = false;
	unsigned view_pressed = 0;
	std::vector<int> selection_ids;

	void ResetPacing()
	{
		fraction = 0;
		deadline = timeGetTime();
	}

	void Begin()
	{
		const auto current = YR::Common::Scenario().generation;
		auto& nav = YR::Spawn::Replay::navigation;
		if (initialized && generation == current && !nav.restarting) return;
		nav.restarting = false;
		YR::Spawn::Replay::ClearBarLayout();
		next_preview = timeGetTime();
		skipped_draw = false;
		initialized = true;
		generation = current;
		has_camera = camera_applied = checkpoint_failed = false;
		has_selection = selection_pending = false;
		selection_ids.clear();
		view_pressed = 0;
		const auto* cfg = YR::Spawn::Current();
		detached_view = cfg && (cfg->replaySpectator || cfg->ViewIndex() != 0);
		lock_viewport = cfg && !detached_view && !cfg->replayFreeCamera;
		show_selections = cfg && !detached_view && cfg->replayShowSelections;
		Reset(cfg ? cfg->gameSpeed : 0, cfg ? cfg->replayPlaybackSpeed : 0);
		paused = nav.paused;
		if (const auto* saved = YR::Spawn::Replay::TakeRestoredView()) {
			if (!overridden) fps = saved->fps;
			has_camera = saved->camera;
			camera = Point2D(saved->x, saved->y);
			has_selection = selection_pending = saved->selection;
			selection_ids = saved->ids;
		}
		ResetPacing();
	}

	YR::Spawn::Replay::BarState BarStateNow() const
	{
		using namespace YR::Spawn::Replay;
		return {navigation.visible && !navigation.restarting, paused && !navigation.Seeking(),
			Frame, navigation.last, fps, navigation.target, CheckpointFrame(), checkpoint_failed};
	}
	void UpdateBar() { YR::Spawn::Replay::bar = BarStateNow(); }

	// Skipped draws can hide a whole series of invalidations while replay
	// simulation keeps its current generation. Retire presentation data
	// once per gap at the existing redraw, including arrival while paused.
	void RefreshAfterSeek()
	{
		if (skipped_draw) YR::ECS::RetireWorldViews();
		skipped_draw = false;
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}

	void Change(Action action, unsigned bit, bool down)
	{
		auto& nav = YR::Spawn::Replay::navigation;
		if (!Key(bit, down, action)) return;
		if (action == Action::Pause) nav.singleStep = false;
		if (action == Action::Pause && nav.Seeking()) {
			nav.target = -1;
			paused = true;
			RefreshAfterSeek();
		}
		ResetPacing();
	}

	void StepFrame(bool forward)
	{
		if (!YR::Spawn::Replay::navigation.RequestStep(Frame, forward)) return;
		paused = true;
		ResetPacing();
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}

	void Click()
	{
		using namespace YR::Spawn::Replay;
		// Replay drains the keyboard directly, outside GadgetClass::Input.
		const YR::Display::NativeHudPress click(true);
		const auto hit = HitBar(Keyboard->MouseQX, Keyboard->MouseQY, BarStateNow());
		if (hit.action == BarAction::Seek) {
			SeekTo(Frame, hit.frame);
		} else if (hit.action == BarAction::StepBack || hit.action == BarAction::StepForward) {
			StepFrame(hit.action == BarAction::StepForward);
		} else if (hit.action != BarAction::None) {
			const auto action = hit.action == BarAction::Pause ? Action::Pause :
				hit.action == BarAction::Faster ? Action::Faster : Action::Slower;
			Change(action, 128, true);
			Change(action, 128, false);
		}
	}

	bool DrawThisTick()
	{
		// Continue every logic/queue tick. Limit expensive intermediate presents
		// while seeking and invalidate the entire view after skipped dirty areas.
		if (YR::Spawn::Replay::navigation.Seeking()) {
			const DWORD now = timeGetTime();
			if (static_cast<LONG>(now - next_preview) < 0) {
				skipped_draw = true;
				return false;
			}
			next_preview = now + 100;
		}
		if (skipped_draw) RefreshAfterSeek();
		return true;
	}

	bool ExitRequested()
	{
		Windows_Message_Handler();
		if (GameExit::Has_Match_Close_Request() || GameExit::Is_Application_Exit_Queued()) return true;
		if (YR::Spawn::Replay::navigation.exitRequested) return true;
		if (!Has_Game_Input()) { pressed = view_pressed = 0; return false; }
		// Only the replay window owns Escape. Buffered keys may be synthetic.
		for (int i = 0; i < 64 && Keyboard->Check(); ++i) {
			const auto key = Keyboard->Get();
			const auto plain = key & ~(WWKEY_SHIFT_BIT | WWKEY_ALT_BIT | WWKEY_CTRL_BIT | WWKEY_VK_BIT | KN_RLSE_BIT);
			auto& nav = YR::Spawn::Replay::navigation;
			if (plain == KN_LMOUSE) {
				if (!(key & KN_RLSE_BIT)) Click();
				if (nav.restarting) break;
				continue;
			}
			const unsigned nav_bit = plain == KN_H ? 4u : plain == KN_COMMA ? 8u :
				plain == KN_PERIOD ? 16u : plain == KN_HOME ? 32u :
				plain == KN_B ? 0x8000u : plain == KN_BACKSPACE ? 0x10000u :
				plain == KN_LBRACKET ? 0x20000u : plain == KN_RBRACKET ? 0x40000u :
				plain == KN_END ? 0x80000u :
				plain >= KN_F1 && plain <= KN_F9 ? 64u << (plain - KN_F1) : 0u;
			if (nav_bit) {
				if (key & KN_RLSE_BIT) view_pressed &= ~nav_bit;
				else if (!(key & (WWKEY_ALT_BIT | WWKEY_CTRL_BIT)) && !(view_pressed & nav_bit)) {
					view_pressed |= nav_bit;
					const auto* cfg = YR::Spawn::Current();
					if (plain == KN_B) {
						checkpoint_failed = !YR::Spawn::Replay::CaptureCheckpoint(camera.X, camera.Y,
							fps, has_camera, has_selection, selection_ids);
						nav.visible = true;
						Map.Flag_To_Redraw();
						ResetPacing();
					} else if (plain == KN_BACKSPACE) {
						const int frame = YR::Spawn::Replay::CheckpointFrame();
						if (frame > 0) YR::Spawn::Replay::SeekTo(Frame, frame);
					} else if (plain == KN_H) {
						nav.visible = !nav.visible;
						YR::Spawn::Replay::InvalidateBarActions();
						Map.Flag_To_Redraw();
					} else if (plain == KN_HOME || plain == KN_END)
						YR::Spawn::Replay::SeekTo(Frame, plain == KN_HOME ? 0 : nav.last);
					else if (plain == KN_LBRACKET || plain == KN_RBRACKET)
						StepFrame(plain == KN_RBRACKET);
					else if (plain == KN_COMMA || plain == KN_PERIOD) {
						const auto delta = 10LL * RecordedFPS(cfg ? cfg->gameSpeed : 0);
						const auto base = nav.Seeking() ? nav.target : Frame;
						YR::Spawn::Replay::SeekTo(Frame, plain == KN_PERIOD ? base + delta : base - delta);
					} else if (cfg) nav.Switch(Frame, plain == KN_F9 ? -1 : plain - KN_F1, *cfg);
				}
				if (nav.restarting) break;
				continue;
			}
			const unsigned view_bit = plain == KN_V ? 1u : plain == KN_U ? 2u : 0u;
			if (view_bit) {
				if (key & KN_RLSE_BIT) view_pressed &= ~view_bit;
				else if (!(key & (WWKEY_ALT_BIT | WWKEY_CTRL_BIT)) && !(view_pressed & view_bit)) {
					view_pressed |= view_bit;
					// The recorder's viewport and selections do not belong to a
					// different player's seat or to the virtual observer.
					if (!detached_view) {
						if (plain == KN_V) {
							lock_viewport = !lock_viewport;
							camera_applied = false;
						}
						else { show_selections = !show_selections; selection_pending = true; }
						nav.follow = lock_viewport;
						nav.selections = show_selections;
						// Restore immediately, including while paused without a new delta.
						if (const auto* cfg = YR::Spawn::Current()) Apply(*cfg, {});
					}
				}
				continue;
			}
			unsigned bit = 0;
			Action action = Action::Pause;
			switch (plain) {
			case KN_0: bit = 1; break;
			case KN_SPACE: bit = 2; break;
			case KN_PAUSE: bit = 4; break;
			case KN_EQUAL: bit = 8; action = Action::Faster; break;
			case KN_KEYPAD_PLUS: bit = 16; action = Action::Faster; break;
			case KN_MINUS: bit = 32; action = Action::Slower; break;
			case KN_KEYPAD_MINUS: bit = 64; action = Action::Slower; break;
			}
			// Alt/Ctrl combinations belong to window/system shortcuts. Always
			// release an existing latch even if modifiers changed while held.
			if (bit && (!(key & (WWKEY_ALT_BIT | WWKEY_CTRL_BIT)) || (key & KN_RLSE_BIT)))
				Change(action, bit, !(key & KN_RLSE_BIT));
		}
		return false;
	}

	void Apply(const YR::Spawn::Config& cfg, const YR::Spawn::Replay::DecodedFrame& data)
	{
		if (Recorded(data.speed)) ResetPacing();
		if (data.camera) {
			camera = Point2D(data.x, data.y);
			camera_applied = false;
			has_camera = true;
		}
		if (data.selection && !detached_view) {
			selection_ids = data.ids;
			has_selection = true;
			selection_pending = show_selections;
		}
		if (cfg.replaySpectator || cfg.ViewIndex() != 0 || YR::Spawn::Replay::Spectating()) {
			detached_view = true;
			lock_viewport = show_selections = false;
		}

		DAT_00ABCE14 = 0;
		if (!lock_viewport && Has_Game_Input()) {
			if (Keyboard->Down(KN_LEFT)) DAT_00ABCE14 |= 0x100;
			if (Keyboard->Down(KN_RIGHT)) DAT_00ABCE14 |= 0x1000;
			if (Keyboard->Down(KN_UP)) DAT_00ABCE14 |= 0x01;
			if (Keyboard->Down(KN_DOWN)) DAT_00ABCE14 |= 0x10;
		} else if (lock_viewport && TacticalMap) {
			// Frames without a camera delta still follow the recorded viewport.
			const auto pos = TacticalMap->Get_Tactical_Position();
			if (has_camera && (!camera_applied || pos.X != applied_camera.X || pos.Y != applied_camera.Y)) {
				TacticalMap->Set_Tactical_Position(camera);
				// Clipping is local to this viewport. Keep the original delta for
				// restoring follow mode or the same replay at another resolution.
				applied_camera = TacticalMap->Get_Tactical_Position();
				camera_applied = true;
			}
		}

		if (!has_selection || !selection_pending) return;
		selection_pending = false;
		// Visit only the old/new selection on a delta or toggle, never all objects
		// per frame. Resolve IDs afresh so destruction cannot leave cached pointers.
		for (int i = 0; i < CurrentObject.Count(); ++i) {
			if (auto* object = CurrentObject[i]) object->IsSelected = false;
		}
		CurrentObject.Reset_Active();
		if (Map.Object_To_Follow()) Map.Set_To_Follow(nullptr);
		if (show_selections) {
			for (const int id : selection_ids) {
				const auto* node = TargetTracker.Find_Index(id);
				auto* object = node ? dynamic_cast<ObjectClass*>(node->Data) : nullptr;
				if (object && object->Is_Techno() && object->IsActive && !object->IsInLimbo &&
					!object->IsSelected && CurrentObject.Add(object)) object->IsSelected = true;
			}
		}
		GameExtensions::SelectionChanged();
		Map.Flag_To_Redraw();
	}

	void Wait()
	{
		// The final rung is deliberately uncapped, matching the spawner.
		if (paused || fps >= 2000 || YR::Spawn::Replay::navigation.Seeking()) { ResetPacing(); return; }
		// Keep sub-millisecond remainders, without modifying the game speed
		// option or feeding playback pacing back into simulation events.
		fraction += 1000;
		deadline += fraction / fps;
		fraction %= fps;
		for (;;) {
			const DWORD now = timeGetTime();
			const LONG remaining = static_cast<LONG>(deadline - now);
			if (remaining <= 0) {
				if (remaining < -1000 / fps) deadline = now; // no catch-up burst after a stall
				break;
			}
			Windows_Message_Handler();
			if (GameExit::Has_Match_Close_Request() || GameExit::Is_Application_Exit_Queued()) break;
			Sleep(static_cast<DWORD>(remaining < 10 ? remaining : 10));
		}
	}

	void DrawPaused()
	{
		const auto* cfg = YR::Spawn::Current();
		if (cfg) Apply(*cfg, {});
		if (cfg && !lock_viewport && Has_Game_Input()) {
			int scroll = DAT_0082A030;
			if (Keyboard->Down(KN_LEFT)) Map.Scroll_Map(FACING_W, scroll, true);
			if (Keyboard->Down(KN_RIGHT)) Map.Scroll_Map(FACING_E, scroll, true);
			if (Keyboard->Down(KN_UP)) Map.Scroll_Map(FACING_N, scroll, true);
			if (Keyboard->Down(KN_DOWN)) Map.Scroll_Map(FACING_S, scroll, true);
		}
		DAT_00ABCE14 = 0;
#if defined(YR_X64_DX11)
		YR::Display::Apply_Battlefield_Zoom();
#endif
		Map.Render();
		Call_Back();
		ResetPacing();
		Sleep(10);
	}
};
ReplayView replay_view;
}

static void Mission_Save()
{
	if (!YR::Common::Engine::CanSave()) return;
	wchar_t label[128];
	if (!GameExtensions::MissionActions::TakeSave(label)) return;
	FrameCost::Timer cost(FrameCost::AutoSave);
	const auto notify = [](const char* key) {
		const auto* message = StringTable::LoadString(key, nullptr, __FILE__, __LINE__);
		if (message && PlayerPtr && Rule) Session.Messages.Add_Message(nullptr, 0, message,
			PlayerPtr->Scheme, TPF_TEXT, int(Rule->MessageDelay * TICKS_PER_MINUTE), true);
	};
	// The trigger supplies a CSF label only. Never use it as a path.
	SYSTEMTIME now{};
	GetLocalTime(&now);
	char file[48];
	sprintf_s(file, "Map.%04u%02u%02u-%02u%02u%02u-%05u.sav", now.wYear, now.wMonth,
		now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
	notify("TXT_SAVING_GAME");
	const bool ok = Save_Game(file, label, false);
	notify(ok ? "TXT_GAME_WAS_SAVED" : "TXT_ERROR_SAVING_GAME");
}

static YR::Spawn::AutoSaveRotation rotation;
static NativeSave::AutoSaveJob autoSaveJob;

static void AutoSaveMessage(bool ok)
{
	const auto *message = StringTable::LoadString(ok ? "TXT_GAME_WAS_SAVED" : "TXT_ERROR_SAVING_GAME",
		nullptr, __FILE__, __LINE__);
	if (message) Session.Messages.Add_Message(nullptr, 0, message, PlayerPtr->Scheme, TPF_TEXT,
		int(Rule->MessageDelay * TICKS_PER_MINUTE), true);
}

void NativeSave::WaitForAutoSave(bool notify)
{
	if (autoSaveJob.Busy()) {
		const bool ok = autoSaveJob.Finish();
		if (const auto* cfg = YR::Spawn::Current()) {
			if (ok) rotation.Saved(*cfg);
			if (notify && rotation.generation == YR::Common::Scenario().generation && PlayerPtr)
				AutoSaveMessage(ok);
		}
	}
}
#endif

#ifdef YR_PATH_BENCHMARK
#include "game/path_bench.inc"
#endif
#if defined(YR_ZEP_BENCHMARK)
#include "game/zep_benchmark.inc"
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/battle_tick.inc"
namespace {
YR::Timing::BattleWait& Local_Battle_Wait()
{
	static YR::Timing::BattleWait clock;
	return clock;
}

bool Local_Pacing_Allowed()
{
	return (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH)
		&& GameActive && ScenarioActive && TacticalActive && GameInFocus && SpecialDialog == SDLG_NONE
		&& Scen && !Scen->HoldCount && !Scen->IsGamePaused && !Session.Play && !Session.Record
		&& !YR::Spawn::Replay::Playing() && !YR::Spawn::Replay::Active();
}

// Optional redraws have no input, logic, replay, extension or timer ownership.
// A tick can make a single offer. Every callback that could have changed the
// scenario, local audience, dialog or speed is followed by a validation.
struct LocalRenderWindow {
#if defined(YR_X64_DX11)
	YR::Timing::RenderInterval interval{};
	YR::ECS::BattleView viewer{};
	std::uint64_t ticket{};
	int speed{};
	bool fog{};

	LocalRenderWindow() = default;
	LocalRenderWindow(const LocalRenderWindow&) = delete;
	~LocalRenderWindow()
	{
		if (!ticket) return;
		if (YR::ECS::renderMotion) YR::ECS::renderMotion->End(ticket);
		YR::Display::Retire_Battle_Samples(ticket);
	}

	void Begin(const YR::Timing::LocalFrame& tick)
	{
		if (tick.mode != YR::Timing::PacingMode::Deadline) return;
		const auto hz = YR::Display::Battle_Sample_Rate();
		if (!hz || !Local_Pacing_Allowed()) return;
		interval = Local_Battle_Wait().Samples(tick, hz);
		if (!interval) return;
		viewer = YR::Display::CurrentBattleView();
		speed = Options.GameSpeed;
		fog = Scen->Special.IsFogOfWar;
		ticket = YR::Display::Arm_Battle_Samples(tick.frame);
		// Only an explicitly configured ECS and display clock can offer
		// motion. Logging is optional and never changes the presented pose.
		if (ticket && YR::ECS::SimulationConfigured()) {
			auto& motion = YR::ECS::renderMotion;
			if (!motion) motion.reset(new (std::nothrow) YR::ECS::RenderMotion);
			if (motion) motion->Begin(ticket, tick.generation, tick.frame, viewer);
		}
	}

	bool Current(const YR::Timing::LocalFrame& tick) const
	{
		return ticket && tick.mode == YR::Timing::PacingMode::Deadline && tick.frame + 1 == unsigned(Frame) &&
			tick.generation == YR::Common::Scenario().generation && Local_Pacing_Allowed() &&
			Options.GameSpeed == speed && speed > 0 && viewer == YR::Display::CurrentBattleView() &&
			fog == bool(Scen->Special.IsFogOfWar) && !PlayerWins && !PlayerLoses && !PlayerRestarts &&
			!PlayerAborts && !GameExit::Has_Match_Close_Request() && !GameExit::Is_Application_Exit_Queued();
	}
#endif

	bool Wait(YR::Timing::PacingSample& sample) const
	{
		auto& clock = Local_Battle_Wait();
#if defined(YR_X64_DX11)
		if (Current(sample.tick) && YR::Display::Battle_Samples_Ready(ticket)) {
			return clock.Wait(sample, interval, [&](YR::Timing::RenderPoint point) {
				if (!Current(sample.tick)) return false;
				if (auto* motion = YR::ECS::renderMotion.get()) {
					if (motion == YR::ECS::RenderMotion::active) {
						motion->Seal(ticket, sample.tick.generation, unsigned(Frame), viewer,
							[&](auto& slot) { return YR::Display::MotionEndpoint(slot, sample.tick.generation); });
						// Never spend a missed refresh on another composition.
						if (!interval.Timely(point, FrameCost::Now())) return true;
					}
					if (YR::DebugLog::enabled) motion->Sample(ticket, point.fraction);
				}
				return YR::Display::Draw_Battle_Sample(ticket, point.fraction);
			});
		}
#endif
		return clock.Wait(sample);
	}
};
}
static void Sync_Delay(const YR::Timing::LocalFrame& local, const LocalRenderWindow& visuals);
#endif

// FUNCTION: GAMEMD 0x0055D360
bool Main_Loop(void)
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
{
	return Main_Battle_Loop(nullptr);
}

bool Main_Battle_Loop(YR::Display::BattlePresentTail* previous)
#endif
{
	KeyNumType input;
	int y;
	int x;

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
	// Do not carry a device into an inactive/focus wait or playback.
	if (previous && *previous && (!Local_Pacing_Allowed() || Options.GameSpeed <= 0))
		previous->Finish();
#endif
	if (!GameActive) {
		return !GameActive;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool replay = YR::Spawn::Replay::Playing();
	if (replay) {
		auto& nav = YR::Spawn::Replay::navigation;
		replay_view.Begin();
		if (nav.Arrived(Frame)) {
			replay_view.RefreshAfterSeek();
			replay_view.ResetPacing();
		}
		if (replay_view.ExitRequested()) {
			YR::Spawn::Replay::Abort(nullptr, nav.exitRequested ? "Escape" : "window close");
			return true;
		}
		if (nav.restarting) {
			// Let Main_Game unwind normally. No current frame has been read.
			nav.paused = replay_view.paused;
			nav.overrideFPS = replay_view.overridden ? replay_view.fps : 0;
			YR::Spawn::Replay::bar = {};
			YR::Spawn::Replay::ClearBarLayout();
			replay_view.initialized = false;
			GameActive = false;
			return true;
		}
		replay_view.UpdateBar();
	}
#endif
	DAT_00ABCD58 = true;

	while (!GameInFocus) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (YR::Spawn::clientOptions.runInBackground &&
			(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH)) {
			Windows_Message_Handler();
			break;
		}
		FrameCost::Finish();
		YR::PerfHud::Pause();
		if (SpecialDialog == SDLG_NONE && GameExit::Has_Match_Close_Request()) {
			DAT_00ABCD58 = false;
			return false;
		}
		if (GameExit::Is_Application_Exit_Queued()) break;
#endif
		if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
			Sleep(500);
			Windows_Message_Handler();
		} else {
			Sleep(10);
			Windows_Message_Handler();
			break;
		}
	}

	if (Frame >= Session.TrapFrame) {
		Session.Trap_Object();
	}

	Session.ProcessTimer = timeGetTime();

	if (Session.TrapCheckHeap) {
		Debug_Trap_Check_Heap = true;
	}

	if (TacticalActive == true && FUN_00407000()) {
		ThemeType theme = Theme.What_Is_Playing();
		if (Options.InGameMusic) {
			if (theme == THEME_NONE) {
				Theme.Queue_Song(THEME_PICK_ANOTHER);
			}
		} else if (theme != THEME_QUIET) {
			Theme.Stop(true);
			Theme.Queue_Song(THEME_QUIET);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Timing::LocalFrame pacing{};
	LocalRenderWindow visuals{};
	const auto startLocal = [&](int requested) {
		const int delay = GameExtensions::Modules::LocalDelay(requested);
		FrameTimer = delay;
		if (Local_Pacing_Allowed() && requested > 0 && delay > 0 && delay <= 6)
			pacing = Local_Battle_Wait().Begin(YR::Common::Scenario().generation, unsigned(Frame), unsigned(delay));
		else
			Local_Battle_Wait().Reset();
	};
#endif
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && Session.CommProtocol == 2) {
		if (Session.Play) {
			FrameTimer = 0;
		} else {
			if (Session.DesiredFrameRate == 0) {
				FrameTimer = 2;
				NetFrameTimer = 33;
			} else {
				FrameTimer = 60 / Session.DesiredFrameRate;
				NetFrameTimer = 1000 / Session.DesiredFrameRate;
			}
			DAT_00ABCE04 = NetFrameTimer;

			int maxahead = Session.MaxAhead;
			int worst_latency = 0;
			if (Session.Type == GAME_INTERNET) {
				if (maxahead > 30) {
					for (int i = 0; i < Ipx.Num_Connections(); i++) {
						if (worst_latency <= Session.PlayerLatency[i]) {
							worst_latency = Session.PlayerLatency[i];
						}
					}
					if (worst_latency) {
						if (worst_latency >= maxahead / 4) {
							NetFrameTimer = NetFrameTimer + 10;
						}
						if (worst_latency >= maxahead / 2) {
							NetFrameTimer = NetFrameTimer + 10;
						}
						if (worst_latency >= (3 * maxahead) / 4) {
							NetFrameTimer = NetFrameTimer + 10;
						}
					}
				}
			}
		}
	} else if (Session.Type == GAME_NORMAL && !DAT_00A8EDDC) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!replay) Options.GameSpeed = 2;
#else
		Options.GameSpeed = 2;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		startLocal(2);
	} else {
		startLocal(Options.GameSpeed);
#else
		FrameTimer = 2;
	} else {
		FrameTimer = Options.GameSpeed;
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
	// Recheck after the local delay callback and before any held draw.
	// Benchmark rollover must never attribute the previous job to a new sample.
#if defined(YR_ZEP_BENCHMARK) || defined(YR_PATH_BENCHMARK)
	if (previous && *previous) previous->Finish();
#else
	if (previous && *previous && (!Local_Pacing_Allowed() || Options.GameSpeed <= 0))
		previous->Finish();
#endif
#endif
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		if (Scen->IsGamePaused && Scen->PauseTimer.Value() <= 0) {
			Scen->IsGamePaused = false;
			Release_Scenario();
		}
		if (Scen->HoldCount) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::Finish();
			YR::PerfHud::Pause();
#endif
			Windows_Message_Handler();
			Call_Back();
			FUN_0053B560();
			TacticalMap->AI();
			Map.Render();
			Sync_Delay();
			DAT_00ABCD58 = false;
			return !GameActive;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Paused/held passes above do not advance the simulation or the stream.
	if (replay) {
		if (!YR::Spawn::Replay::navigation.TakeTick(replay_view.paused)) {
			FrameCost::Finish();
			YR::PerfHud::Pause();
			replay_view.DrawPaused();
			DAT_00ABCD58 = false;
			return !GameActive;
		}
		const auto* request = YR::Spawn::Current();
		if (!request) {
			YR::Spawn::Replay::Abort(L"Missing replay configuration.");
			DAT_00ABCD58 = false;
			return true;
		}
		// Only the pass that consumes the next tick may save a keyframe.
		// Holding pause, redrawing or pumping window messages never resaves it.
		const int interval = request->replayKeyframeInterval;
		if (interval > 0 && Frame > 0 && Frame % interval == 0 &&
			YR::Spawn::Replay::CaptureAutoKeyframe(replay_view.camera.X, replay_view.camera.Y,
				replay_view.fps, replay_view.has_camera, replay_view.has_selection, replay_view.selection_ids))
			replay_view.ResetPacing();
		if (!YR::Spawn::Replay::PrepareFrame(Frame)) {
			DAT_00ABCD58 = false;
			return true;
		}
		const auto& data = YR::Spawn::Replay::FrameData();
		replay_view.Apply(*request, data);
		replay_view.UpdateBar();
		PresentReplayMessages(*request, data);
	}
#ifdef YR_PATH_BENCHMARK
	if (!replay && PathBench::Tick()) {
		FrameCost::Finish();
		DAT_00ABCD58 = false;
		GameActive = false;
		return true;
	}
#endif
#if defined(YR_ZEP_BENCHMARK)
	if (!replay && ZepBenchmark::Tick()) {
		FrameCost::Finish();
		DAT_00ABCD58 = false;
		GameActive = false;
		return true;
	}
#endif
	FrameCost::Begin(Frame, [](unsigned index) -> const char* {
		if (index >= static_cast<unsigned>(AnimTypes.Count()) || !AnimTypes[index]) return nullptr;
		return AnimTypes[index]->IniName;
	});
	if (FrameCost::Local::audioDue) {
		FrameCost::Local::AudioSnapshot sample;
		sample.setting = int(Options.SoundVolume * AUDIO_LEVEL_MAX);
		Theme.Sample_Playback(sample.track, sample.volume);
		auto read = [&](const AudioAttribs* source, int index) {
			if (!source) return;
			sample.available |= 1u << index;
			sample.gain[index*2] = source->VolumeLevel.level / (1 << AUDIO_LEVEL_SCALE);
			sample.gain[index*2+1] = source->VolumeLevel.newLevel / (1 << AUDIO_LEVEL_SCALE);
		};
		read(AudioSoundAttribs,0);
		read(AudioScoreAttribs,1);
		read(AudioVoiceAttribs,2);
		FrameCost::Local::Audio(sample);
	}
	if (FrameCost::active) {
		FrameCost::Add(FrameCost::ClientLaunch, YR::Spawn::Enabled());
		FrameCost::Add(FrameCost::GameSpeed, Options.GameSpeed);
	}
	FrameCost::Timer input_cost(FrameCost::Input);
#if defined(YR_X64_DX11)
	BattleTick tick(replay, previous);
#else
	BattleTick tick(replay);
#endif
#endif
	if (!Session.Play) {
		const bool interactive = SpecialDialog == 0 && Has_Game_Input();
#if defined(YR_X64_DX11)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!interactive && previous && *previous) previous->Finish();
#endif
		// Map.Input normally pumps the queue. Foreground ownership can change
		// before WM_ACTIVATEAPP, so skipping input must not strand that message.
		if (GameInFocus && !interactive && SpecialDialog == 0) Windows_Message_Handler();
		bool drawEveryTick = interactive;
#if defined(YR_ZEP_BENCHMARK)
		// A visible scripted run can start without owning desktop input.
		// Include construction captures during the unmeasured warmup so the
		// background throttle cannot change the photographed animation phase.
		// This grants no mouse or keyboard input to the benchmark.
		if (!interactive && (VxlBench::current || ZepBenchmark::buildingAudit.active) &&
			SpecialDialog == 0 && GameInFocus)
			drawEveryTick = IsWindowVisible(MainWindow) && !IsIconic(MainWindow);
#endif
		if (drawEveryTick || (SpecialDialog == 0 && Background_Draw_Due())) {
#else
		if (interactive) {
#endif
#if defined(YR_X64_DX11)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Settle a ready predecessor first. A busy one may keep drawing
			// while this thread records input and buttons in producer storage.
			YR::Display::BattlePresentScope battlePresent(drawEveryTick && tick.OwnsDisplay(), previous);
#endif
			YR::Display::SidebarInputScope sidebar_input(interactive && GameActive && ScenarioActive && TacticalActive);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::Timer input_part(FrameCost::InputMap);
			if (interactive && !replay) {
				auto& hold = YR::Input::typeSelect;
				if (hold.key && Keyboard) {
					const bool queued = Keyboard->Has_Queued_Input();
					hold.Sample(queued, !queued && Keyboard->Down(KeyNumType(hold.key)));
				}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Modules::LocalHover(nullptr);
#endif
			Map.Input(input, x, y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			input_part.Next(FrameCost::InputKeys);
#endif
			Keyboard_Process(input);
			if (Session.EnableMultiplayerDebug) {
				Multiplayer_Debug_Print(false);
			}
			if ((Frame & 7) == 7 && Session.Type == GAME_INTERNET) {
				Ipx.Store_Stats();
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			}
#if defined(YR_X64_DX11)
			// Capture the redraw request after input. The producer may stage
			// camera candidates and pure TMP commands, never consume the request.
			// GScreen still validates the actual redraw after the foreground returns.
			tick.BeforeScene(battlePresent, Map.DirtyOnly());
#endif
			input_part.Next(FrameCost::InputFog);
#endif
			Update_Fogged_Objects();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			input_part.Next(FrameCost::InputHud);
			// Count game frames once, excluding extra network wait redraws and menu presents.
			const bool netRate = Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && Session.CommProtocol == 2;
			const double targetFps = netRate ? (Session.DesiredFrameRate > 0 ? Session.DesiredFrameRate : 30)
				: YR::PerfHud::SpeedTarget(Options.GameSpeed);
#if defined(YR_X64_DX11)
			auto& renderEstimate=YR::Display::renderBudget;
			if (renderEstimate.observing) renderEstimate.SetTarget(replay ? replay_view.fps : targetFps,
				!replay && !netRate && Options.GameSpeed == 0);
#endif
			const auto hudInterval = YR::PerfHud::Tick(replay ? replay_view.fps : targetFps);
			if (FrameCost::active) FrameCost::RecordHud(hudInterval);
			input_part.Stop();
			input_cost.Stop();
			FrameCost::Timer render_cost(FrameCost::Render);
			YR::PerfHud::BattleDraw measureBattle;
#endif
#if defined(YR_X64_DX11)
			YR::Display::Apply_Battlefield_Zoom();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Display::BattleMouseHandoff handoff(battlePresent.Local());
#endif
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (replay ? replay_view.DrawThisTick() : !GameExtensions::Battle::SkipPresentation())
#endif
			{
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (pacing.mode == YR::Timing::PacingMode::Deadline && drawEveryTick &&
					battlePresent.Local() && tick.OwnsDisplay()) visuals.Begin(pacing);
				static thread_local unsigned cpuSampleTick{};
				const bool sampleCPU=renderEstimate.observing && !renderEstimate.actualGPU && cpuSampleTick++%6==0;
				const auto start=sampleCPU ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
#endif
				Map.Render();
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (sampleCPU && !renderEstimate.actualGPU)
					renderEstimate.Sample(std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-start).count());
#endif
			}
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
			// The frame borrow will release the mouse handoff before DXGI Present.
			render_cost.Stop();
			tick.Submit(battlePresent);
#endif
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	input_cost.Stop();
#endif
	drag_select_aborted = false;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!tick.Advance()) {
		FrameCost::Finish();
		YR::PerfHud::Pause();
		Windows_Message_Handler();
		Call_Back();
		Sleep(10);
		DAT_00ABCD58 = false;
		return !GameActive;
	}
	FrameCost::Timer tail_cost(FrameCost::MapScroll);
#else
	if (Session.Record || Session.Play) Do_Record_Playback();
	DisplayClass::Layer[2].Sort();
	if (Session.Type == GAME_NORMAL && !ScenarioClass::WasGameSaved) {
		wchar_t description[56];
		char name[261];
		ScenarioClass::WasGameSaved = true;
		strcpy(name, Scen->ScenarioName);
		name[260] = '\0';
		char *dot = strrchr(name, '.');
		if (dot != 0) {
			*dot = '\0';
		}
		strcat(name, ".sav");
		swprintf(description, L"[%s]", Scen->UINameLoaded);
		Save_Game(name, description, 0);
	}
	{
#ifdef YR_PATH_BENCHMARK
		PathBench::Traffic::Timer traffic_timer;
#endif
		Logic.AI();
	}
#endif

#if defined(YR_X64_DX11)
	// Key-up may be delivered to another window while simulation continues.
	if (DAT_00ABCE14 && !Has_Game_Input()) DAT_00ABCE14 = 0;
#endif
	int scroll = DAT_0082A030;
	if (Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2)) {
		scroll = scroll * DAT_0082A034;
	} else if (Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2)) {
		scroll = Map.PlayRect.Width > Map.PlayRect.Height ? Map.PlayRect.Width : Map.PlayRect.Height;
		scroll <<= 8;
	}
	if (DAT_00ABCE14 & 0x100) {
		Map.Scroll_Map(FACING_W, scroll, true);
	}
	if (DAT_00ABCE14 & 0x1000) {
		Map.Scroll_Map(FACING_E, scroll, true);
	}
	if (DAT_00ABCE14 & 0x01) {
		Map.Scroll_Map(FACING_N, scroll, true);
	}
	if (DAT_00ABCE14 & 0x10) {
		Map.Scroll_Map(FACING_S, scroll, true);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (replay) DAT_00ABCE14 = 0;
	tail_cost.Next(FrameCost::PlanningMessages);
#endif
	Planning_Free_Nodes();
	Session.Messages.Manage();

	// Shroud state is local to the viewer. It must never advance the
	// synchronized scenario RNG in a live x64 match or network replay.
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET)
		&& Session.MPGameMode != NULL && !Session.MPGameMode->vt_entry_04()) {
		CellClass *const &cell = Map.Array[(Map.PlayRect.Width + 5) * MAP_CELL_W + 7];
		if (cell && (cell->ShroudCounter != 1 || cell->IsMapped || cell->IsVisible)) {
			Scen->RandomNumber(0, 2);
		}
	}
#endif

	Session.ProcessTicks += min<int>(1000, timeGetTime() - Session.ProcessTimer);
	Session.ProcessFrames++;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tail_cost.Next(FrameCost::QueueAI);
#endif
	Queue_AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Playback cleanup clears the simulated win/loss flags before the trace
	// is written. Keep the actual outcome for diagnostics only.
	const auto replayOutcome=replay ? GameTrace::Outcome() : UINT32_MAX;
	if (replay) YR::Spawn::Replay::CompleteFrame();
	else if (YR::Spawn::Replay::Active()) YR::Spawn::Replay::EndFrame(Frame);
	tail_cost.Next(FrameCost::PlanningCleanup);
	YR::Common::Engine::DrainCaptures();
#endif
	Planning_Free_Nodes();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tail_cost.Next(FrameCost::Callback);
#endif
	Call_Back();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tail_cost.Stop();
#if defined(YR_X64_DX11)
	// Queue_AI or Call_Back can finish the match. Return any pending display
	// before clearing the main loop guard, even when Frame will not advance.
	tick.BeforeWait(pacing);
#endif
	FrameCost::EndWork();
	GameTrace::Capture_Frame(replayOutcome);
	if (replay && !GameActive) {
		DAT_00ABCD58 = false;
		return true;
	}
#endif

	if (!PlayerWins && !PlayerLoses && !PlayerRestarts && !PlayerAborts) {
		Frame++;
		if (DAT_00B07784 != 0 && DAT_00B07784 < Frame) {
#if defined(YR_X64_DX11) && defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Keyboard->Clear pumps messages twice. Leave a timer-driven cursor
			// repaint pending for the next battle draw, including after resume.
			YR::Display::BattlePresentScope deferUnlock(tick.OwnsDisplay());
#endif
			Unlock_Scenario_Input();
			DAT_00B07784 = 0;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Timer sync_cost(FrameCost::Sync);
		Sync_Delay(pacing, visuals);
		sync_cost.Stop();
#else
		Sync_Delay();
#endif
		Process_Deferred_Deletion();
		Planning_Update();
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
		tick.EndDisplay();
#endif
		DAT_00ABCD58 = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The snapshot resumes at the next simulation frame, after Queue_AI,
		// deferred deletions and planning cleanup have all finished.
		if (GameActive && Session.Type == GAME_IPX && !Session.Play) {
			if (const auto* cfg = YR::Spawn::NetworkConfig(); cfg &&
				YR::Spawn::networkSaves.Due(*cfg, YR::Common::Scenario().generation, unsigned(Frame))) {
				FrameCost::Timer save_cost(FrameCost::AutoSave);
				const auto* title = StringTable::LoadString("TXT_MULTIPLAYER_GAME", nullptr, __FILE__, __LINE__);
				const bool ok = Session.NumPlayers == cfg->playerCount &&
					Save_Game("SAVEGAME.NET", title ? title : L"Multiplayer", false);
				const auto* message = StringTable::LoadString(ok ? "TXT_GAME_WAS_SAVED" : "TXT_ERROR_SAVING_GAME",
					nullptr, __FILE__, __LINE__);
				if (message) Session.Messages.Add_Message(nullptr, 0, message, PlayerPtr->Scheme, TPF_TEXT,
					int(Rule->MessageDelay * TICKS_PER_MINUTE), true);
			}
		}
		tick.TraceReturn();
#endif
		return !GameActive;
	}

	DAT_00ABCD58 = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tick.TraceReturn();
#endif
	return true;
}

// FUNCTION: GAMEMD 0x0055DEE0
void Keyboard_Process(KeyNumType & input)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    YR::Common::Engine::InputScope localInput;
	// Chat, an input lock or a changed modifier may consume the release
	// before it reaches the bound command. Let normal dispatch run first.
	struct ReleaseGuard {
		int original;
		~ReleaseGuard() {
			auto& hold = YR::Input::typeSelect;
			if (hold.key && (original & (WWKEY_RLS_BIT | WWKEY_BTN_BIT)) == WWKEY_RLS_BIT &&
				static_cast<unsigned char>(original) == hold.key) hold.Cancel();
		}
	} release{input};
	// Movies consume Escape-up directly from the keyboard queue. Only
	// suppress it here, before it can request another options dialog.
	if (UserInputLocked && (input & (WWKEY_BTN_BIT | KN_RLSE_BIT | 0xff)) == (KN_ESC | KN_RLSE_BIT))
		return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if ((input & (KN_RLSE_BIT|WWKEY_BTN_BIT))==KN_RLSE_BIT)
        GameExtensions::Battle::ReleaseKey(unsigned(input & ~(WWKEY_SHIFT_BIT|WWKEY_ALT_BIT|WWKEY_CTRL_BIT|WWKEY_VK_BIT|KN_RLSE_BIT)));
#endif
	Message_Input(input);
	if (input == KN_NONE) {
		return;
	}

	KeyNumType key = KeyNumType(input & ~KN_RLSE_BIT);
	KeyNumType plain = KeyNumType(key & ~(WWKEY_SHIFT_BIT|WWKEY_ALT_BIT|WWKEY_CTRL_BIT|WWKEY_VK_BIT));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto bindings = HotkeyCommands.Resolve(key,plain);
	if (!bindings && GameInFocus && !UserInputLocked && !(input & (WWKEY_RLS_BIT|WWKEY_BTN_BIT)) &&
		(GameExtensions::Modules::LocalKey(unsigned(plain),unsigned(key ^ plain)) ||
		 GameExtensions::Modules::Input(unsigned(plain),unsigned(key ^ plain)) ||
		 GameExtensions::Battle::LocalKey(unsigned(plain),unsigned(key ^ plain)))) return;
	bool handled=false, suppressRepeat=false;
	const int trigger=input;
	bindings.Each([&](const CommandClass* command) {
		if (UserInputLocked) {
			const auto* category=command->Get_Category();
			if (!category || wcsicmp(category,L"Debug")) return;
		}
		handled=true;
		if (command->ExtraTriggerCondition(trigger)) command->Execute(trigger);
		suppressRepeat|=command->Unknown1C(trigger);
	});
	if (handled) {
		if (suppressRepeat) {
			int count=0;
			while (count<10 && (Keyboard->Check() & 0xffff)==trigger) { Keyboard->Get(); ++count; }
		}
		return;
	}
#else
	const CommandClass * cmd = HotkeyCommands[plain];
	if (cmd == NULL) {
		cmd = HotkeyCommands[key];
	} else if (!cmd->PreventCombinationOverride(key)) {
		cmd = HotkeyCommands[key];
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!cmd && GameInFocus && !UserInputLocked && !(input & (WWKEY_RLS_BIT|WWKEY_BTN_BIT)) &&
        (GameExtensions::Modules::LocalKey(unsigned(plain),unsigned(key ^ plain)) ||
         GameExtensions::Modules::Input(unsigned(plain),unsigned(key ^ plain)) ||
         GameExtensions::Battle::LocalKey(unsigned(plain),unsigned(key ^ plain)))) return;
#endif
	if (cmd != NULL && (!UserInputLocked || wcsicmp(cmd->Get_Category(), L"Debug") == 0)) {
		if (cmd->ExtraTriggerCondition(input)) {
			cmd->Execute(input);
		}
		if (cmd->Unknown1C(input)) {
			int count = 0;
			int next = Keyboard->Check() & 0xFFFF;
			if (next == input) {
				do {
					Keyboard->Get();
					next = Keyboard->Check() & 0xFFFF;
					count++;
				} while (count < 10 && next == input);
			}
		}
		return;
	}

#endif
	if (plain == KN_ESC) {
		Queue_Options();
	} else if (plain == KN_TAB) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (input & (KN_RLSE_BIT | WWKEY_ALT_BIT)) return;
		if (Session.Type == GAME_NORMAL) {
			SpecialDialog = SpecialDialogType(9); // Restate_Mission, as on the radar button.
			return;
		}
#endif
		Map.Zoom_Mode_Control();
	} else if (plain == KN_LEFT) {
		DAT_00ABCE14 = (input & KN_RLSE_BIT) ? (DAT_00ABCE14 & ~0x100) : (DAT_00ABCE14 | 0x100);
	} else if (plain == KN_RIGHT) {
		DAT_00ABCE14 = (input & KN_RLSE_BIT) ? (DAT_00ABCE14 & ~0x1000) : (DAT_00ABCE14 | 0x1000);
	} else if (plain == KN_UP) {
		DAT_00ABCE14 = (input & KN_RLSE_BIT) ? (DAT_00ABCE14 & ~1) : (DAT_00ABCE14 | 1);
	} else if (plain == KN_DOWN) {
		DAT_00ABCE14 = (input & KN_RLSE_BIT) ? (DAT_00ABCE14 & ~0x10) : (DAT_00ABCE14 | 0x10);
	}
}

// FUNCTION: GAMEMD 0x0055E160
void Sync_Delay(void)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
{
	Sync_Delay({}, {});
}

static void Sync_Delay(const YR::Timing::LocalFrame& local, const LocalRenderWindow& visuals)
#endif
{
	SpareTicks += FrameTimer;

#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_ZEP_BENCHMARK)
	// An offline throughput sample still draws once per logic tick. Skip only
	// its local delay, after all normal game events, never network pacing.
	if (VxlBench::Uncapped() && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH)
		&& !Session.Play && !Session.Record && !YR::Spawn::Replay::Active()) {
		YR_VXL_ADD(uncapped_wait, 1);
		// Still advance the normal once-per-second FPS bookkeeping below.
	} else
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Spawn::Replay::Playing() && !Scen->HoldCount && replay_view.fps > 0) {
		replay_view.Wait();
	} else
#endif
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		while (NetFrameTimer) {
			Call_Back();
			if (SpecialDialog == SDLG_NONE && Has_Game_Input()) {
				KeyNumType input = KN_NONE;
				int x, y;
				if (NetFrameTimer > 10) {
					Map.Input(input, x, y);
					Keyboard_Process(input);
					TacticalMap->AI();
#if defined(YR_X64_DX11)
					YR::Display::Apply_Battlefield_Zoom();
#endif
					Map.Render();
				} else {
					Sleep(0);
				}
				if (!NetFrameTimer()) {
					break;
				}
			}
			Sleep(0);
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The call site has already advanced Frame. Validate the token again
		// after callbacks, focus changes and autosaves. Paused draws have none.
		YR::Timing::PacingSample sample{};
		if (local.delay && local.frame + 1 == unsigned(Frame) && Local_Pacing_Allowed()
			&& local.generation == YR::Common::Scenario().generation)
			sample.tick = local;
		const bool original = !sample.tick.delay || !visuals.Wait(sample);
		if (original && FrameTimer) {
#else
		if (FrameTimer) {
#endif
			Wait_Blit();
			while (FrameTimer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				++sample.waits;
#endif
				Sleep(FrameTimer);
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (sample.tick.delay && FrameCost::active) {
			if (original) sample.wake = FrameCost::Now();
			FrameCost::RecordPacing(sample);
		}
#endif
	}

	static CDTimerClass<SystemTimerClass> fps_timer;
	if (!fps_timer) {
		FPSCounter::CurrentFrameRate = FramesThisSecond;
		FramesThisSecond = 0;
		FPSCounter::TotalFramesElapsed += FPSCounter::CurrentFrameRate;
		FPSCounter::TotalTimeElapsed++;
		if (FPSCounter::TotalFramesElapsed > 0x7FFFFFFF) {
			FPSCounter::TotalFramesElapsed = 0;
			FPSCounter::TotalTimeElapsed = 0;
		}
		fps_timer = TIMER_SECOND;
	}
}

// SYNTHETIC: GAMEMD 0x0055E410 SYMBOL
// _$E147

extern unsigned DAT_008373A0;

#include "_keyboar.h"
#include "houstype.h"
#include "dbgprint.h"
#include "beacon.h"
#include "txtlabel.h"
#include "ownertalk.h"
#include "stringtable.h"
extern BeaconManagerClass BeaconManager;
extern wchar_t IMEResultString[];
int DAT_00ABCE18;
extern char DAT_00B77E30[];
char * __fastcall FUN_007350C0(wchar_t const * text);
wchar_t * __fastcall Narrow_To_Wide(char const * text);
int __fastcall Parse_Page_Command(wchar_t * text);
int __fastcall Parse_Online_Command(wchar_t * text);
int __fastcall Reply_To_Last_Pager(wchar_t * text);
unsigned int Compute_Name_CRC_W(wchar_t * name);

namespace OwnerDraw {
extern wchar_t IMECompositionString[];
extern int IMEComposing;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Send_Spawn_Chat(const YR::Spawn::Config& config, int channel, const wchar_t* text)
{
	const int delay = int(Rule->MessageDelay * TICKS_PER_MINUTE);
	if (config.disableChat) {
		static int lastNotice = -90;
		if (Frame < lastNotice || int64_t(Frame) - lastNotice >= 90) {
			Session.Messages.Add_Message(nullptr, 0, L"Chat is disabled. Message not sent.",
				GadgetClass::Get_Color_Scheme(), TPF_TEXT, delay, true);
			lastNotice = Frame;
		}
		return;
	}
	if (!text || !*text || channel < 1 || channel > 3) return;
	const int local = config.players[0].house;
	if (local < 0 || local >= Houses.Count() || !Houses[local]) return;

	// Route once per active peer. Names can collide and observers must not
	// leak a private conversation to only part of the remaining players.
	IPXAddressClass* recipients[CONNECT_MAX]{};
	int count = 0;
	const unsigned allies = Houses[local]->Allied_House_Mask();
	const int connections = Ipx.Num_Connections();
	for (int i = 0; i < connections; ++i) {
		const auto delivery = config.ChatDelivery(channel, Ipx.Connection_ID(i), allies,
			Session.MultiplayerObserver, Session.PlayerChatEnabled);
		if (delivery == YR::Spawn::Config::Delivery::Reject) {
			Session.Messages.Add_Message(nullptr, 0,
				StringTable::LoadString("TXT_OBSERVER_CANT_SEND", nullptr, __FILE__, __LINE__),
				GadgetClass::Get_Color_Scheme(), TPF_TEXT, delay, true);
			return;
		}
		if (delivery == YR::Spawn::Config::Delivery::Send)
			recipients[count++] = Ipx.Connection_Address_At(i);
	}

	// The receiver resolves the UTF-16 name from the verified house slot.
	GlobalPacketType packet{};
	packet.Command = NET_MESSAGE;
	packet.Message.NameCRC = Compute_Name_CRC_W(Session.GameName);
	packet.Message.Color = config.slots[local].color;
	const size_t length = wcsnlen(text, MAX_MESSAGE_LENGTH);
	if (length == MAX_MESSAGE_LENGTH) return;
	memcpy(packet.Message.Buf, text, (length + 1) * sizeof(wchar_t));
	for (int i = 0; i < count; ++i)
		Ipx.Send_Global_Message(&packet, sizeof(packet), 1, recipients[i], 0, 0);
	if (count) Ipx.Service();

	wcscpy(Session.LastMessage, text);
	const auto* name = config.DisplayName(Houses[local]->UIName);
	const int scheme = Session.Color_Index_To_Scheme(packet.Message.Color);
	if (Session.Messages.Add_Message(name, packet.Message.Color, Session.LastMessage, scheme,
		TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), delay, false))
		YR::Spawn::Replay::RecordChat(local, scheme, name, Session.LastMessage);
}
#endif

// FUNCTION: GAMEMD 0x0055E420
void Message_Input(KeyNumType &input)
{
	int rc;
	int i;
	int count;
	wchar_t name[16];
	wchar_t command[64];
	wchar_t command2[64];
	wchar_t edit[162];
	wchar_t message[224];
	wchar_t prefix[112];
	wchar_t rest[224];
	wchar_t txt[224];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	static GameExtensions::Client::LocalDraft draft;
	const bool localChat = (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) &&
		PlayerPtr && Rule && !YR::Spawn::Replay::Active() && !YR::Spawn::Replay::Playing() && !UserInputLocked;
	if (draft.open) {
		const auto revision = GameExtensions::GameModule().ServiceRevision();
		const auto generation = YR::Common::Scenario().generation;
		const bool allowed = localChat && draft.epoch == revision && draft.generation == generation &&
			(!(input || *IMEResultString) || GameExtensions::Battle::LocalUI::Flag(YR_B_UI_CHAT));
		if (draft.CancelIfExpired(Session.Messages, allowed, revision, generation)) {
			IMEResultString[0] = 0;
			input = KN_NONE;
			Map.Flag_To_Redraw(GS_REDRAW_ALL);
			return;
		}
	}
#endif
	int len = wcslen(IMEResultString);
	if (len) {
		KeyNumType key = KN_NONE;
		for (int k = 0; k < len; k++) {
			Session.Messages.Input(key, IMEResultString[k]);
		}
		IMEResultString[0] = 0;
	}

	if (input == 0) {
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Local chat shares the edit control, never the network send path.
	if (localChat) {
		const auto style = TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW);
		const int key = input & 0xff;
		if (!Session.Messages.Is_Edit()) {
			if (!(input & (WWKEY_RLS_BIT | WWKEY_BTN_BIT)) &&
				(key == VK_RETURN || key == VK_HOME || key == VK_END || key == VK_OEM_5) &&
				GameExtensions::Battle::LocalUI::Flag(YR_B_UI_CHAT) &&
				GameExtensions::Client::Visual(YR_UI_CHAT_OPEN,1,1,key)) {
				_snwprintf_s(txt, 224, _TRUNCATE, L"%.40ls: ", PlayerPtr->UIName);
				if (Session.Messages.Add_Edit(PlayerPtr->Scheme, style, txt, 0, -1)) {
					draft = {GameExtensions::GameModule().ServiceRevision(), YR::Common::Scenario().generation, true};
					Session.Messages.EnableOverflow = true;
					input = KN_NONE;
					Map.Flag_To_Redraw();
				}
				return;
			}
		} else if (draft.open) {
			const int result = Session.Messages.Input(input, 0);
			draft.open = Session.Messages.Is_Edit() != 0;
			if (result == 3 || result == 4) {
				const auto* body = result == 3 ? Session.Messages.Get_Edit_Buf() : Session.Messages.Get_Overflow_Buf();
				wchar_t localName[41]{};
				wcsncpy_s(localName, PlayerPtr->UIName, _TRUNCATE);
				if (body && *body) Session.Messages.Add_Message(localName, Session.PrefColor, body,
					PlayerPtr->Scheme, style, int(Rule->MessageDelay * TICKS_PER_MINUTE), true);
				Session.Messages.Clear_Overflow_Buf();
			}
			if (result) Map.Flag_To_Redraw(GS_REDRAW_ALL);
			return;
		}
	}
#endif
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && !Session.Messages.Is_Edit()) {
		if (input & 0x8000) {
			return;
		}
		int ascii = (unsigned char)Keyboard->To_ASCII(input);
		if (ascii == '\r' || ascii == '\\' || ascii == '\b') {
			txt[0] = 0;
			bool beacon = BeaconManager.FindSelected(PlayerPtr->HeapID) != 0;
			if (beacon) {
				swprintf(txt, StringTable::LoadString("TXT_BEACON_MESSAGE", 0, "D:\\ra2mdpost\\MainLoop.CPP", 1863));
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				swprintf(txt, StringTable::LoadString("TXT_FROM", 0, "D:\\ra2mdpost\\MainLoop.CPP", 1865), YR::Spawn::MatchName(PlayerPtr->UIName));
#else
				swprintf(txt, StringTable::LoadString("TXT_FROM", 0, "D:\\ra2mdpost\\MainLoop.CPP", 1865), PlayerPtr->UIName);
#endif
				if (ascii == '\r') {
					DAT_00ABCE18 = 1;
				} else if (ascii == '\\') {
					DAT_00ABCE18 = 3;
				} else if (ascii == '\b') {
					DAT_00ABCE18 = 2;
				}
			}
			input = KN_NONE;
			int color = Session.Color_Index_To_Scheme(Session.PrefColor);
			TextLabelClass *label = Session.Messages.Add_Edit(color, TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), txt, 0, beacon ? 10000 : -1);
			if (beacon) {
				if (label) {
					label->SkipDraw = true;
				}
				Session.Messages.EnableOverflow = false;
				wcscpy(name, Narrow_To_Wide("_"));
				BeaconManager.EditBeaconMessage(name, -1, -1, false);
			} else {
				Session.Messages.EnableOverflow = true;
			}
			Map.Flag_To_Redraw();
			IMEResultString[0] = 0;
		}
	}

	KeyNumType copy_input = input;
	rc = Session.Messages.Input(input, 0);

	if (rc == 1 && Session.Type != GAME_NORMAL) {
		Map.Flag_To_Redraw();
	} else if (rc == 2 && Session.Type != GAME_NORMAL) {
		if (copy_input == KN_ESC) {
			Map.Flag_To_Redraw(GS_REDRAW_ALL);
			DAT_00ABCE18 = 0;
		} else {
			Map.Flag_To_Redraw();
		}
	}

	if ((BeaconManager.FindSelected(PlayerPtr->HeapID) && copy_input && rc == 1) || rc == 2 || rc == 4 || OwnerDraw::IMEComposing) {
		if (copy_input == KN_ESC) {
			BeaconManager.EditBeaconMessage(0, -1, -1, true);
		} else {
			wcsncpy(edit, Session.Messages.Get_Edit_Buf(), 162);
			edit[161] = 0;
			wcsncat(edit, OwnerDraw::IMECompositionString, 162);
			edit[161] = 0;
			wcsncat(edit, Narrow_To_Wide("_"), 162);
			edit[161] = 0;
			BeaconManager.EditBeaconMessage(edit, -1, -1, false);
		}
	}

	if ((rc == 3 || rc == 4) && Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		if (Session.Type == GAME_NULL_MODEM || Session.Type == GAME_MODEM) {
			SerialPacketType *packet = (SerialPacketType *)NullModem.BuildBuf;
			if (rc == 3 || rc == 4) {
				packet->Command = SERIAL_MESSAGE;
			}
			::WideToCharString(packet->Name, Session.Players[0]->Name, -1);
			packet->ID = (char)Session.PrefColor;
			if (rc == 3) {
				wcscpy(packet->Message.Message, Session.Messages.Get_Edit_Buf());
			} else if (rc == 4) {
				wcscpy(packet->Message.Message, Session.Messages.Get_Overflow_Buf());
				Session.Messages.Clear_Overflow_Buf();
			}
			NullModem.Send_Message(NullModem.BuildBuf, sizeof(SerialPacketType), 1);
			if (rc == 3 || rc == 4) {
				wcscpy(Session.LastMessage, packet->Message.Message);
			}
		} else if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
			if (BeaconManager.FindSelected(PlayerPtr->HeapID)) {
				BeaconManager.EditBeaconMessage(Session.Messages.Get_Edit_Buf(), -1, -1, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			} else if (const auto* config = YR::Spawn::NetworkConfig()) {
				Send_Spawn_Chat(*config, DAT_00ABCE18, rc == 3 ?
					Session.Messages.Get_Edit_Buf() : Session.Messages.Get_Overflow_Buf());
				if (rc == 4) Session.Messages.Clear_Overflow_Buf();
#endif
			} else {
				if (Session.Type == GAME_INTERNET) {
					if (rc == 3) {
						wcscpy(message, Session.Messages.Get_Edit_Buf());
					} else if (rc == 4) {
						wcscpy(message, Session.Messages.Get_Overflow_Buf());
					}
					int page = Parse_Page_Command(message);
					if (page) {
						if (page == 1) {
							int n = 0;
							wcscpy(command, StringTable::LoadString("TXT_PAGE_COMMAND", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2051));
							wchar_t *p = &message[wcslen(command)];
							while (*p != 0 && wcsncmp(p, L" ", 1) == 0) {
								p++;
							}
							while (*p != 0 && wcsncmp(p, L" ", 1) != 0 && n <= 10) {
								name[n++] = *p++;
							}
							name[n] = 0;
							while (*p != 0 && wcsncmp(p, L" ", 1) == 0) {
								p++;
							}
							if (wcslen(name) == 0) {
								Session.Messages.Add_Message(0, -1,
									StringTable::LoadString("TXT_NO_NAME_SPECIFIED", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2067),
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							} else if (wcslen(p) == 0) {
								Session.Messages.Add_Message(0, -1,
									StringTable::LoadString("TXT_CANT_SEND_BLANK_PAGE", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2072),
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							} else {
								swprintf(command2, L"%s > %s", Session.Players[0]->Name, name);
								Session.Messages.Add_Message(command2, Session.PrefColor, p,
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							}
							if (rc == 4) {
								wchar_t *buf = Session.Messages.Get_Edit_Buf();
								if (buf) {
									swprintf(prefix, StringTable::LoadString("TXT_FROM", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2091), PlayerPtr->UIName);
									swprintf(rest, L"%s%s %s", command, name, buf);
									Session.Messages.Remove_Edit();
									Session.Messages.Add_Edit(Session.PrefColor, TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), prefix, 0, -1);
									buf = Session.Messages.Get_Edit_Buf();
									if (buf) {
										wcscat(buf, rest);
									}
								}
							}
						}
						Session.Messages.Clear_Overflow_Buf();
						return;
					}
					if (Parse_Online_Command(message)) {
						Session.Messages.Clear_Overflow_Buf();
						return;
					}
					int reply = Reply_To_Last_Pager(message);
					if (reply) {
						if (reply == 1) {
							bool shortform = false;
							wcscpy(command, StringTable::LoadString("TXT_REPLY_COMMAND", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2121));
							wcscpy(command2, StringTable::LoadString("TXT_REPLY_COMMAND_SHORT", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2122));
							wchar_t *p;
							if (wcsncmp(message, command, wcslen(command)) == 0) {
								p = &message[wcslen(command)];
							} else {
								p = &message[wcslen(command2)];
								shortform = true;
							}
							while (*p != 0 && wcsncmp(p, L" ", 1) == 0) {
								p++;
							}
							swprintf(prefix, L"%s > %s", Session.Players[0]->Name, Narrow_To_Wide(DAT_00B77E30));
							if (wcslen(Narrow_To_Wide(DAT_00B77E30)) == 0) {
								Session.Messages.Add_Message(0, Session.PrefColor,
									StringTable::LoadString("TXT_NAME_NOT_SPECIFIED", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2136),
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							} else if (wcslen(p) > 0) {
								Session.Messages.Add_Message(prefix, Session.PrefColor, p,
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							} else {
								Session.Messages.Add_Message(0, Session.PrefColor,
									StringTable::LoadString("TXT_CANT_SEND_BLANK_PAGE", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2149),
									Session.Color_Index_To_Scheme(Session.PrefColor), TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
							}
							if (rc == 4) {
								wchar_t *buf = Session.Messages.Get_Edit_Buf();
								if (buf) {
									swprintf(edit, StringTable::LoadString("TXT_FROM", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2161), PlayerPtr->UIName);
									if (shortform) {
										swprintf(rest, L"%s %s", command2, buf);
									} else {
										swprintf(rest, L"%s %s", command, buf);
									}
									Session.Messages.Remove_Edit();
									Session.Messages.Add_Edit(Session.PrefColor, TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), edit, 0, -1);
									buf = Session.Messages.Get_Edit_Buf();
									if (buf) {
										wcscat(buf, rest);
									}
								}
							}
						}
						Session.Messages.Clear_Overflow_Buf();
						return;
					}
				}

				if (rc == 3 || rc == 4) {
					Session.GPacket.Command = NET_MESSAGE;
				}
				strcpy(Session.GPacket.Name, FUN_007350C0(Session.Players[0]->Name));
				Session.GPacket.Message.Color = Session.PrefColor;
				Session.GPacket.Message.NameCRC = Compute_Name_CRC_W(Session.GameName);
				Session.GPacket.Message.Recipients = 0;
				if (rc == 3) {
					wcscpy((wchar_t *)Session.GPacket.Message.Buf, Session.Messages.Get_Edit_Buf());
				} else if (rc == 4) {
					wcscpy((wchar_t *)Session.GPacket.Message.Buf, Session.Messages.Get_Overflow_Buf());
					Session.Messages.Clear_Overflow_Buf();
				}

				count = Houses.Count();
				if (Session.MultiplayerObserver && (DAT_00ABCE18 == 1 || DAT_00ABCE18 == 2)) {
					for (i = 0; i < count; i++) {
						HouseClass *house = Houses[i];
						if (house && house->Class->IsMultiplay
							&& ((!Session.PlayerChatEnabled[i] && DAT_00ABCE18 == 1)
								|| (!Houses[Session.Players[0]->Player.ID]->Is_Ally(house) && DAT_00ABCE18 == 2))) {
							int scheme = GadgetClass::Get_Color_Scheme();
							Session.Messages.Add_Message(0, 0,
								StringTable::LoadString("TXT_OBSERVER_CANT_SEND", 0, "D:\\ra2mdpost\\MainLoop.CPP", 2234),
								scheme, TPF_TEXT, (int)(Rule->MessageDelay * TICKS_PER_MINUTE), true);
							DAT_00ABCE18 = 0;
							break;
						}
					}
				}

				for (i = 0; i < count; i++) {
					HouseClass *house = Houses[i];
					if (house && house->Class->IsMultiplay
						&& ((Session.PlayerChatEnabled[i] && DAT_00ABCE18 == 1)
							|| (Houses[Session.Players[0]->Player.ID]->Is_Ally(house) && DAT_00ABCE18 == 2)
							|| DAT_00ABCE18 == 3)) {
						int connections = Ipx.Num_Connections();
						for (int j = 0; j < connections; j++) {
							int id = Ipx.Connection_ID(j);
							if (wcscmp(house->UIName, Ipx.Connection_Name(id)) == 0) {
								IPXAddressClass *address = Ipx.Connection_Address(id);
								if (Session.ViaPacketRouter) {
									Session.GPacket.Message.Recipients |= OwnerTalk.Mask_From_ID(id);
								} else {
									Ipx.Send_Global_Message(&Session.GPacket, sizeof(GlobalPacketType), 1, address, 0, 0);
									Ipx.Service();
								}
							}
						}
					}
				}

				if (Session.ViaPacketRouter && Session.GPacket.Message.Recipients) {
					DebugString("Sending chat, mask = %d\n", (unsigned char)Session.GPacket.Message.Recipients);
					Ipx.Send_Global_Message(&Session.GPacket, sizeof(GlobalPacketType), 1, &Session.Players[0]->Address, 0, 0);
					Ipx.Service();
				}

				wchar_t *from = Narrow_To_Wide(Session.GPacket.Name);
				Session.Messages.Add_Message(from, Session.GPacket.Message.Color,
					(wchar_t *)Session.GPacket.Message.Buf, Session.Color_Index_To_Scheme(Session.GPacket.Message.Color),
					TextPrintType(TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW), (int)(Rule->MessageDelay * TICKS_PER_MINUTE), false);
				wcscpy(Session.LastMessage, (wchar_t *)Session.GPacket.Message.Buf);
			}
		}
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}

	if (rc == 3) {
		DAT_00ABCE18 = 0;
	}
}

// FUNCTION: GAMEMD 0x0055F1E0
void Multiplayer_Debug_Print(bool)
{
	wchar_t buffer[256];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.DrawMPDebugStats && DAT_008373A0 != -1) {
#else
	if (DAT_008373A0 != -1) {
#endif
		double seconds = (double)DAT_008373A0 * 0.001;
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = Rect(0, 0, 500, 15);
			Point2D position(100, 0);
			Fancy_Text_Print_Wide(L"%.2f", CompositeSurface, &bounds, &position, ColorSchemes[GadgetClass::Get_Color_Scheme()], 0x1F, TextPrintType(6), seconds, Scen->ScenarioName);
		}
		#else
		Fancy_Text_Print_Wide(L"%.2f", CompositeSurface, &Rect(0, 0, 500, 15), &Point2D(100, 0), ColorSchemes[GadgetClass::Get_Color_Scheme()], 0x1F, TextPrintType(6), seconds, Scen->ScenarioName);
		#endif
	}

	if (Session.DrawMPDebugStats && Session.Type != GAME_NORMAL && Session.Type != GAME_MODEM && Session.Type != GAME_NULL_MODEM) {
		Surface * surface = CompositeSurface;
		MouseCursor->Hide_Mouse();
		surface->Fill_Rect(Rect(0, 300, 639, 230), 0);

		swprintf(buffer, L"Frame : %d", Frame);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 302);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 302), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"FPS : %d", FPSCounter::CurrentFrameRate);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 312);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 312), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"MaxAhead : %d", Session.MaxAhead);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 322);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 322), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"Resp Time : %d ms", (int)(Ipx.Response_Time() * 1000) / TIMER_SECOND);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 332);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 332), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"Req fps : %d", Session.DesiredFrameRate);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 342);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 342), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"Process : %d", Session.Players[0]->Player.ProcessTime);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 352);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 352), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"Rout resp: %d", (unsigned)(Session.RouterResponseTime * 1000) / TIMER_SECOND);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 362);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 362), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		swprintf(buffer, L"NFT : %d", static_cast<int>(NetFrameTimer));
#else
		swprintf(buffer, L"NFT : %d", NetFrameTimer);
#endif
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 372);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 372), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		swprintf(buffer, L"LNFT : %d", DAT_00ABCE04);
		#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		{
			Rect bounds = surface->Get_Rect();
			Point2D position(0, 382);
			Fancy_Text_Print_Wide(buffer, surface, &bounds, &position, Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		}
		#else
		Fancy_Text_Print_Wide(buffer, surface, &surface->Get_Rect(), &Point2D(0, 382), Fetch_Scheme_By_Name("Grey"), 0, TextPrintType(0x19));
		#endif

		Ipx.Multiplayer_Debug_Print();
		MouseCursor->Show_Mouse();
	}
}

// FUNCTION: GAMEMD 0x0055F690
// xTargetClass::Decode

// TEMPLATE: GAMEMD 0x0055F6C0
// ?Is_Archive_Same@?$IndexClass@HPBVCommandClass@@@@ABE_NABH@Z

// TEMPLATE: GAMEMD 0x0055F6E0
// ?Search_For_Node@?$IndexClass@HPBVCommandClass@@@@ABEPBUNodeElement@1@ABH@Z
