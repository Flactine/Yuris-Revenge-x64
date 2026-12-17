// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "saveload.h"
#include "game/engine_scenario.h"
#include "ilinkstm.h"
#include "persiststream.h"
#include "saveformat.h"
#include "savever.h"
#include "persistence/load_scenario.h"
#include "persistence/save_file.h"
#include "persistence/save_stream.h"
#include <optional>

extern "C" const CLSID CLSID_CompressStream;
void __cdecl FUN_004068E0(char const *format, ...);
_COM_SMARTPTR_TYPEDEF(ILinkStream, __uuidof(ILinkStream));

static bool ReadOfflineGame(const char *file_name, ILockBytes *memory)
{
	// A notification is read-only. Reject reentry before constructing a
	// transition, otherwise rejection itself would recursively notify.
	if (!YR::Common::Engine::CanSwitch()) return false;
	YR::Common::Engine::Transition transition(YR::Common::Phase::Loading);
	std::wstring path;
	if (!memory && FAILED(NativeSave::FilePath(file_name, path))) return false;

	FUN_004068E0("\nLOADING GAME [%s]\n", file_name);

	bool loaded;
	std::optional<SwizzleLoadScope> pending;
	std::optional<NativeSave::RandomState> previous, saved;
	{
		IStoragePtr storage;
		const HRESULT opened = memory
			? StgOpenStorageOnILockBytes(memory, nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, nullptr, 0, &storage)
			: StgOpenStorage(path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &storage);
		if (FAILED(opened)) return false;

		// Use a single handle so that the version check and payload refer to the same file.
		SaveVersionInfo info;
		if (FAILED(info.Load(storage)) || !info.MatchesNativeFormat()) {
			return false;
		}
		// This entry point reads an offline scenario.
		// Reject renamed network saves before pausing or clearing the game.
		const int type = info.Get_Game_Type();
		if (!NativeSave::IsOffline(type)) return false;

		IStreamPtr content;
		if (FAILED(storage->OpenStream(L"CONTENTS", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &content))) {
			return false;
		}

		if (FAILED(NativeSave::ValidateCompressedContents(content))) return false;

		ILinkStreamPtr link;
		if (FAILED(link.CreateInstance(CLSID_CompressStream, nullptr, CLSCTX_INPROC_SERVER))) return false;

		IStreamPtr stream;
		if (FAILED(link->QueryInterface(IID_IStream, reinterpret_cast<void **>(&stream)))) return false;
		if (FAILED(link->Link_Stream(content))) return false;

		// The old scenario is only touched once all file and stream setup has succeeded.
		previous = NativeSave::CaptureRandom();
		if (!transition.Begin(type)) {
			link->Unlink_Stream(nullptr);
			return false;
		}
		pending.emplace();
		NativeSave::BeginScenarioLoad(type);
		loaded = NativeSave::ReadScenario(stream, saved);
		const HRESULT unlinked = link->Unlink_Stream(nullptr);
		loaded = loaded && SUCCEEDED(unlinked);
	}
	// Close the file first. Only transfer ownership once the restored roots
	// also belong to the scenario registries.
	loaded = loaded && saved && SUCCEEDED(Swizzler.ResolveChecked(NativeSave::ValidateScenarioRoots));
	pending.reset();
	if (!loaded) {
		NativeSave::DiscardScenarioRestore();
		NativeSave::RestoreRandom(*previous);
		return false;
	}

	NativeSave::FinishScenarioLoad();
	// Constructors, pointer fixups and activation are outside simulation time.
	// Observers must see exactly the state at the saved frame.
	NativeSave::RestoreRandom(*saved);
	transition.Commit();
	FUN_004068E0("LOADING GAME [%s] - Complete\n\n", file_name);
	return true;
}

bool Load_Game(const char *file_name)
{
	return ReadOfflineGame(file_name, nullptr);
}

bool Load_Replay_Checkpoint(ILockBytes *memory)
{
	return memory && ReadOfflineGame("replay checkpoint", memory);
}

#endif
