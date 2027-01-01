// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
// Included by mainloop.cpp after the native game and optional benchmark bindings.
namespace {

// Simulation has no dependency on the display or on the timing of a worker.
// Scope exit restores the ECS command phase before a flip or extension observer
// can re-enter the window. Queue_AI has its own later command boundary.
void Run_Battle_Simulation()
{
	GameTrace::Begin();
	YR::Common::Engine::SimulationBatch batch;
	GameExtensions::Modules::Tick();
#ifdef YR_PATH_BENCHMARK
	PathBench::Traffic::Timer traffic_timer;
#endif
	Logic.AI();
	if (GameExtensions::Environment::scheduled) GameExtensions::Environment::Tick();
	GameExtensions::Battle::MusicTick();
	GameExtensions::Modules::AfterLogic();
	YR::Common::Engine::DrainCaptures();
}

// One lifetime per advancing or held tick. The clock, replay navigation and
// user input stay outside. Saving only retires this tick's pending output.
class BattleTick {
	const bool replay;
	bool firstSkirmish{};
#if defined(YR_X64_DX11)
	using Barrier = YR::Display::BattleBarrier;
	YR::Display::BattlePresentTail output;
	YR::Display::BattlePresentTail* const next;

	bool CanExtend() const
	{
		return OwnsDisplay() && GameInFocus && SpecialDialog == SDLG_NONE && !Scen->HoldCount &&
			!Session.Play && !Session.Record && !YR::Spawn::Replay::Active() &&
			!PlayerWins && !PlayerLoses && !PlayerRestarts && !PlayerAborts &&
			!GameExit::Has_Match_Close_Request() && !GameExit::Is_Application_Exit_Queued();
	}
#endif

	void FinishDisplay() noexcept
	{
#if defined(YR_X64_DX11)
		output.Finish();
#endif
	}

	void ClientAutosave(const YR::Spawn::Config& cfg);
	void SaveBeforeSimulation();

public:
#if defined(YR_X64_DX11)
	BattleTick(bool playing, YR::Display::BattlePresentTail* carry) : replay(playing), next(carry) {}
#else
	explicit BattleTick(bool playing) : replay(playing) {}
#endif
	BattleTick(const BattleTick&) = delete;
	BattleTick& operator=(const BattleTick&) = delete;

#if defined(YR_X64_DX11)
	// Re-evaluate at input unlock: a callback may have paused or ended play.
	bool OwnsDisplay() const
	{
		return !replay && GameActive && ScenarioActive && TacticalActive && Scen &&
			!Scen->IsGamePaused && Options.GameSpeed > 0 &&
			(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH);
	}

	// Never lengthen the input-to-present interval by sleeping with a
	// borrowed context. Only a busy, over-budget frame can reach the next tick.
	void BeforeWait(const YR::Timing::LocalFrame& pacing)
	{
		if (!output) return;
		// Still on the current frame. Input will be unlocked after Frame++.
		if (!output.CanContinue() || !CanExtend())
			output.Finish(Barrier::Commands);
		else if (FrameTimer || (pacing.mode == YR::Timing::PacingMode::Deadline && FrameCost::Now() < pacing.due)) {
			// This job must finish here, so no next-input producer will run.
			// Reuse only the remaining raster wait, never the pacing delay.
			YR::Display::Prepare_Paced_Actor_Commands(output);
			output.Finish(Barrier::Pacing);
		}
		else if (DAT_00B07784 != 0 && DAT_00B07784 <= Frame)
			output.Finish(Barrier::Unlock);
	}

	void EndDisplay()
	{
		if (output && !(next && CanExtend() && output.PassTo(*next))) output.Finish(Barrier::Handoff);
	}

	// The previous task owns the old scene and device only. A camera change
	// during presentation is checked again by the actual foreground visit.
	void BeforeScene(const YR::Display::BattlePresentScope& scope, bool incremental) const noexcept
	{
		if (!next || !*next) return;
		if (scope.Local() && CanExtend()) {
			// The real drawing pass takes precedence over speculative
			// projection. Skip the duplicate work while the owner can record.
			if (next->DeferToRecording()) return;
			YR::Display::Prepare_Battlefield_View(*next, incremental);
		}
		next->Finish(Barrier::Scene);
	}

	void Submit(const YR::Display::BattlePresentScope& scope)
	{
		// A skipped draw still owes the previous paint. An already joined
		// ticket is a no-op, even if the window pump replaced its work.
		if (next && *next) next->Finish(Barrier::Scene);
		if (!GameInFocus || SpecialDialog != SDLG_NONE || !GameActive || !ScenarioActive || !TacticalActive) return;
		// A pause or speed change inside input can still show the final UI,
		// but it may not leave work behind for a simulation that is now held.
		bool mayDefer = OwnsDisplay() && !Session.Record && !YR::Spawn::Replay::Active();
#if defined(YR_ZEP_BENCHMARK)
		mayDefer = mayDefer && (!VxlBench::current || ZepBenchmark::queueAllowed);
#endif
		scope.Present(mayDefer ? &output : nullptr);
	}
#endif

	void AfterSimulation()
	{
#if defined(YR_X64_DX11)
		// Legacy frame callbacks keep their original, fully drained context.
		// The synchronized module callbacks have already run in the batch.
		if (output) {
			if (!next || !output.CanContinue() || !CanExtend())
				output.Finish(Barrier::Simulation);
			else if (GameExtensions::GameModule().HasFrameObservers())
				output.Finish(Barrier::Observer);
		}
#endif
		if (firstSkirmish) Trace_Startup("Skirmish frame 0: logic returned", S_OK);

		// Legacy observers stay outside the simulation batch.
		if (!Session.Play && !YR::Spawn::Replay::PlayingNetwork() &&
			(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH)) {
			FrameCost::Timer extension_cost(FrameCost::AfterLogic);
			GameExtensions::After_Logic(static_cast<uint32_t>(Frame));
		}
	}

	// A held simulation still accepts input and presents its freshly drawn UI.
	// The caller owns the message pump and the pause wait.
	bool Advance()
	{
#if defined(YR_X64_DX11)
		// Also cover skipped draws and playback changes inside a callback.
		if (next && *next) next->Finish();
#endif
		if (!replay && GameExtensions::Modules::LocalHold()) {
			FinishDisplay();
			return false;
		}
		if (!replay && YR::Spawn::Replay::Active()) YR::Spawn::Replay::View();
		if (!replay && (Session.Record || Session.Play)) {
			FrameCost::Timer playback_cost(FrameCost::Playback);
			Do_Record_Playback();
		}
		{
			FrameCost::Timer sort_cost(FrameCost::LayerSort);
			DisplayClass::Layer[2].Sort();
		}
		SaveBeforeSimulation();

		firstSkirmish = Frame == 0 && Session.Type == GAME_SKIRMISH && !Session.Play;
		if (firstSkirmish) Trace_Startup("Skirmish frame 0: logic entered", S_OK);
		Run_Battle_Simulation();
		AfterSimulation();
		return true;
	}

	void TraceReturn() const
	{
		if (firstSkirmish) Trace_Startup("Skirmish frame 0: Main_Loop returned", S_OK);
	}
};

void BattleTick::ClientAutosave(const YR::Spawn::Config& cfg)
{
	if (cfg.LiveNetwork()) {
		auto& schedule = YR::Spawn::networkSaves;
		const auto generation = YR::Common::Scenario().generation;
		if (generation != schedule.generation) schedule.Begin(generation, unsigned(Frame));
		return;
	}
	if (autoSaveJob.Busy()) {
		if (!autoSaveJob.Ready()) return;
		FrameCost::Timer finish(FrameCost::AutoSave);
		NativeSave::WaitForAutoSave();
	}
	if (!cfg.autoSaveInterval || !cfg.autoSaveCount || Session.Play ||
		(Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && !cfg.LocalMultiplayer())) return;
	const auto slot = rotation.Due(cfg, YR::Common::Scenario().generation, unsigned(Frame));
	if (!slot) return;

	FinishDisplay();
	FrameCost::Timer cost(FrameCost::AutoSave);
	char file[32];
	wchar_t label[128];
	if (YR::Spawn::secondaryInstance)
		sprintf_s(file, "AUTO-%lu-%u.SAV", GetCurrentProcessId(), slot);
	else
		sprintf_s(file, "AUTOSAVE%u.SAV", slot);
	const auto *title = Session.Type == GAME_NORMAL ? Scen->UINameLoaded : Scen->Description;
	swprintf_s(label, L"[Autosave %u] %.44ls", slot, title);
	// Recording metadata is captured with the save image, before this tick's commands.
	if (!YR::Cpu::AllowWorker(L"YR_X64_SERIAL_AUTOSAVE")) {
		const bool ok = Save_Game(file, label, false);
		if (ok) rotation.Saved(cfg);
		AutoSaveMessage(ok);
	} else if (!NativeSave::StartAutoSave(autoSaveJob, file, label)) {
		AutoSaveMessage(false);
	}
}

void BattleTick::SaveBeforeSimulation()
{
	if (GameExtensions::MissionActions::SavePending()) {
		FinishDisplay();
		Mission_Save();
	}
	if (const auto* request = YR::Spawn::Current(); request && !replay) ClientAutosave(*request);
	if (replay || !GameExtensions::MissionActions::InitialSave(RA2MDINI, ScenarioClass::WasGameSaved)) return;
	FinishDisplay();
	FrameCost::Timer save_cost(FrameCost::AutoSave);
	wchar_t description[56];
	char name[sizeof(Scen->ScenarioName)+4];
	strcpy_s(name,Scen->ScenarioName);
	const auto slash = strrchr(name,'/');
	const auto backslash = strrchr(name,'\\');
	if (auto* dot = strrchr(name,'.'); dot && (!slash || slash < dot) && (!backslash || backslash < dot))
		*dot = 0;
	strcat_s(name,".sav");
	swprintf_s(description,L"[%.53ls]",Scen->UINameLoaded);
	Save_Game(name,description,0);
}

} // namespace
