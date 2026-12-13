// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "saveload.h"
#include "ilinkstm.h"
#include "persiststream.h"
#include "saveformat.h"
#include "savever.h"
#include "persistence/load_scenario.h"
#include "persistence/save_file.h"
#include "persistence/save_stream.h"

extern "C" const CLSID CLSID_CompressStream;
void __cdecl FUN_004068E0(char const *format, ...);
_COM_SMARTPTR_TYPEDEF(ILinkStream, __uuidof(ILinkStream));

bool Load_Game(const char *file_name)
{
	std::wstring path;
	if (FAILED(NativeSave::FilePath(file_name, path))) return false;

	FUN_004068E0("\nLOADING GAME [%s]\n", file_name);

	bool loaded;
	{
		IStoragePtr storage;
		if (FAILED(StgOpenStorage(path.c_str(), nullptr, STGM_READ | STGM_SHARE_DENY_WRITE, nullptr, 0, &storage))) {
			return false;
		}

		// Use a single handle so that the version check and payload refer to the same file.
		SaveVersionInfo info;
		if (FAILED(info.Load(storage)) || !SaveFormat::Accepts(info.Get_Version(), info.Get_Internal_Version())) {
			return false;
		}
		// This entry point reads an offline scenario (Get_All(stream, false)).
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
		SwizzleLoadScope swizzleScope;
		NativeSave::BeginScenarioLoad(type);
		loaded = NativeSave::ReadScenario(stream);
		const HRESULT unlinked = link->Unlink_Stream(nullptr);
		loaded = loaded && SUCCEEDED(unlinked) && SUCCEEDED(Swizzler.Reset());
	}
	// Both the file and pending swizzle slots are released before either outcome.
	if (!loaded) return false;

	NativeSave::FinishScenarioLoad();
	FUN_004068E0("LOADING GAME [%s] - Complete\n\n", file_name);
	return true;
}

#endif
