// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "saveload.h"
#include "game/engine_scenario.h"
#include "game/save_cost.h"
#include "game/frame_cost.h"
#include "game/debug_log.h"
#include "game/autosave.h"
#include "game/battle_assets.h"
#include "game/cpu_policy.h"
#include "ilinkstm.h"
#include "persiststream.h"
#include "saveformat.h"
#include "game/extensions/ordered_layers.h"
#include "savever.h"
#include "persistence/load_scenario.h"
#include "persistence/network_save.h"
#include "persistence/client_save.h"
#include "persistence/save_file.h"
#include "persistence/policy_block.h"
#include "persistence/line_snapshot.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/yrpp_a.h"
#include "persistence/module_snapshot.h"
#include "persistence/save_stream.h"
#include <optional>

extern "C" const CLSID CLSID_CompressStream;
void __cdecl FUN_004068E0(char const *format, ...);
_COM_SMARTPTR_TYPEDEF(ILinkStream, __uuidof(ILinkStream));

static bool ReadNativeGame(const char *file_name, ILockBytes *memory, NativeSave::NetworkLoad *network = nullptr,
	NativeSave::ClientSave *client = nullptr)
{
	// A notification is read-only. Reject reentry before constructing a
	// transition, otherwise rejection itself would recursively notify.
	if (!YR::Common::Engine::CanSwitch()) return false;
	NativeSave::WaitForAutoSave();
	FrameCost::FileOperation operation(true);
	FrameCost::FileTimer file_cost(FrameCost::FileStage::Prepare);
	YR::Common::Engine::Transition transition(YR::Common::Phase::Loading);
	std::wstring path;
	if (!memory && FAILED(NativeSave::FilePath(file_name, path))) return false;

	FUN_004068E0("\nLOADING GAME [%s]\n", file_name);

	NativeSave::PolicyBlock policy;
	NativeSave::LineSnapshot lines;
	NativeSave::ModuleSnapshot modules;
	NativeSave::ClientSave values;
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
		// The caller selects the permitted game type, never the file name.
		int type = info.Get_Game_Type();
		if (network) {
			const auto& expected = network->record;
			auto disk = expected;
			if (type != NativeSave::Network || !network->checkPlayers || !disk.Read(storage)) return false;
			if (memory) {
				// Replay archives supply the full recording stamp. Never activate
				// the live transport when restoring the simulation from memory.
				if (disk.map != expected.map || disk.frame != expected.frame || disk.crc != expected.crc ||
					disk.revision != expected.revision || disk.protocol != expected.protocol) return false;
				type = NativeSave::Skirmish;
			} else network->record = disk;
		} else if (!NativeSave::IsOffline(type)) return false;
		if (client && !values.Read(storage, type == NativeSave::Campaign)) return false;
		if (!policy.Read(storage, NativeSave::PolicyVersion(),NativeSave::VariableVersion())) return false;

		if (!modules.Read(storage) || !GameExtensions::Modules::Preflight(modules.bytes,!network || GameExtensions::Modules::NetworkState())) return false;
        if (!lines.Read(storage) || (!lines.words.empty() && !GameExtensions::Lines::Supported())) return false;
		IStreamPtr content;
		if (FAILED(storage->OpenStream(L"CONTENTS", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &content))) {
			return false;
		}

		file_cost.Next(FrameCost::FileStage::Preflight);
		const bool parallel = YR::Cpu::AllowWorker(L"YR_X64_SERIAL_PREFLIGHT");
		if (FAILED(NativeSave::ValidateCompressedContents(content, parallel))) return false;
		file_cost.Next(FrameCost::FileStage::Prepare);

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
		if (!memory && YR::DebugLog::enabled) {
			FrameCost::Flush();
			YR::DebugLog::BeginMatch("load",file_name);
		}
		pending.emplace();
		file_cost.Next(FrameCost::FileStage::Restore);
		NativeSave::BeginScenarioLoad(type);
		GameExtensions::LayerOrder::BeginRestore((uint64_t(policy.header.layerSerialHigh)<<32)|policy.header.layerSerialLow,
            (uint64_t(policy.header.weaponLeaseHigh)<<32)|policy.header.weaponLeaseLow);
		loaded = NativeSave::ReadScenario(stream, saved);
		file_cost.Next(FrameCost::FileStage::Unlink);
		const HRESULT unlinked = link->Unlink_Stream(nullptr);
		loaded = loaded && SUCCEEDED(unlinked);
	}
	// Validate restored players while the swizzle batch still owns the graph.
	// A failed match must revoke every resolved slot before disposal.
	const auto checkNetwork = [](const void* context) {
		const auto* request = static_cast<const NativeSave::NetworkLoad*>(context);
		return !request || request->checkPlayers(request->record.frame);
	};
	// Close the file first. Only transfer ownership once the restored roots
	// also belong to the scenario registries.
	file_cost.Next(FrameCost::FileStage::Fixups);
	if (loaded && saved) {
		NativeSave::PolicyRestore restoring(policy);
		loaded = SUCCEEDED(Swizzler.ResolveChecked([] {
			return NativeSave::ValidateScenarioRoots() && NativeSave::MatchesPolicyTypes(*NativeSave::restoringPolicy);
		}, checkNetwork, network));
	} else {
		loaded = false;
	}
	pending.reset();
	file_cost.Stop();
	if (!loaded) {
		GameExtensions::LayerOrder::Clear();
		NativeSave::DiscardScenarioRestore(NativeSave::RestoreOwnership::Pending);
		NativeSave::RestoreRandom(*previous);
		return false;
	}

	FrameCost::FileTimer activate_cost(FrameCost::FileStage::Activate);
	{
		NativeSave::PolicyRestore restoring(policy);
		const auto watermark=(uint64_t(policy.header.layerSerialHigh)<<32)|policy.header.layerSerialLow;
		if (!GameExtensions::LayerOrder::Restore(watermark) || !NativeSave::FinishScenarioLoad(lines) || !GameExtensions::Modules::Restore(modules.bytes,!network || GameExtensions::Modules::NetworkState())) {
			NativeSave::DiscardScenarioRestore(NativeSave::RestoreOwnership::Linked);
			NativeSave::RestoreRandom(*previous);
			return false;
		}
	}
	if (!memory) YR::BattleAssets::Prepare();
	// Constructors, pointer fixups and activation are outside simulation time.
	// Observers must see exactly the state at the saved frame.
	NativeSave::RestoreRandom(*saved);
	if (client) *client = values;
	transition.Commit();
	// Restored observers activate the module providers. Never ask for old
	// sampling positions while DLL-owned references are still being rebound.
	GameExtensions::Modules::RebuildRestoredRadar();
	operation.sample.success = true;
	FUN_004068E0("LOADING GAME [%s] - Complete\n\n", file_name);
	return true;
}

bool NativeSave::LoadNetworkCheckpoint(ILockBytes* memory, NetworkLoad& request)
{
	return memory && ReadNativeGame("network replay checkpoint", memory, &request);
}

bool NativeSave::LoadNetwork(const char* file, NetworkLoad& request)
{
	return ReadNativeGame(file, nullptr, &request);
}

bool NativeSave::LoadLocal(const char* path, ClientSave& values)
{
	return ReadNativeGame(path, nullptr, nullptr, &values);
}

bool Load_Game(const char *file_name)
{
	return ReadNativeGame(file_name, nullptr);
}

bool Load_Replay_Checkpoint(ILockBytes *memory)
{
	return memory && ReadNativeGame("replay checkpoint", memory);
}

#endif
