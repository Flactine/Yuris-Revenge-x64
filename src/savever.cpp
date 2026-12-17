// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "savever.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include <vector>
#include <limits>
#endif
#include "saveload.h"
#include "dbgprint.h"
#include <comdef.h>
#include "fastmath.h"

// FUNCTION: GAMEMD 0x00680FF0
SaveVersionInfo::SaveVersionInfo(void)
{
	InternalVersion = 0;
	Version = 0;
	CampaignNumber = -1;
	ScenarioNumber = 0;
	GameType = 0;
	ScenarioDescription[0] = 0;
	PlayerHouse[0] = 0;
	UnknownString[0] = 0;
	PlayerName[0] = 0;
	ExecutableName[0] = 0;
	StartTime.dwLowDateTime = 0;
	StartTime.dwHighDateTime = 0;
	PlayTime.dwLowDateTime = 0;
	PlayTime.dwHighDateTime = 0;
	LastSaveTime.dwLowDateTime = 0;
	LastSaveTime.dwHighDateTime = 0;
}

// FUNCTION: GAMEMD 0x00681060
void SaveVersionInfo::Set_Version(int num)
{
	Version = num;
}

// FUNCTION: GAMEMD 0x00681070
int SaveVersionInfo::Get_Version(void)
{
	return Version;
}

// FUNCTION: GAMEMD 0x00681080
void SaveVersionInfo::Set_Internal_Version(int num)
{
	InternalVersion = num;
}

// FUNCTION: GAMEMD 0x00681090
int SaveVersionInfo::Get_Internal_Version(void)
{
	return InternalVersion;
}

// FUNCTION: GAMEMD 0x006810A0
void SaveVersionInfo::Set_Scenario_Description(const wchar_t * desc)
{
	ScenarioDescription[ARRAY_SIZE(ScenarioDescription) - 1] = 0;
	wcsncpy(ScenarioDescription, desc, ARRAY_SIZE(ScenarioDescription) - 1);
}

// FUNCTION: GAMEMD 0x006810C0
const wchar_t * SaveVersionInfo::Get_Scenario_Description(void)
{
	return ScenarioDescription;
}

// FUNCTION: GAMEMD 0x006810D0
void SaveVersionInfo::Set_Player_House(const wchar_t * name)
{
	PlayerHouse[ARRAY_SIZE(PlayerHouse) - 1] = 0;
	wcsncpy(PlayerHouse, name, ARRAY_SIZE(PlayerHouse) - 1);
}

// FUNCTION: GAMEMD 0x00681100
const wchar_t * SaveVersionInfo::Get_Player_House(void)
{
	return PlayerHouse;
}

// FUNCTION: GAMEMD 0x00681110
void SaveVersionInfo::Set_Campaign_Number(int num)
{
	CampaignNumber = num;
}

// FUNCTION: GAMEMD 0x00681120
int SaveVersionInfo::Get_Campaign_Number(void)
{
	return CampaignNumber;
}

// FUNCTION: GAMEMD 0x00681130
void SaveVersionInfo::Set_Scenario_Number(int num)
{
	ScenarioNumber = num;
}

// FUNCTION: GAMEMD 0x00681140
int SaveVersionInfo::Get_Scenario_Number(void)
{
	return ScenarioNumber;
}

// FUNCTION: GAMEMD 0x00681150
void SaveVersionInfo::Set_Unknown_String(const char * name)
{
	UnknownString[ARRAY_SIZE(UnknownString) - 1] = 0;
	strncpy(UnknownString, name, ARRAY_SIZE(UnknownString) - 1);
}

// FUNCTION: GAMEMD 0x00681180
const char * SaveVersionInfo::Get_Unknown_String(void)
{
	return UnknownString;
}

// FUNCTION: GAMEMD 0x00681190
void SaveVersionInfo::Set_Player_Name(const char * name)
{
	PlayerName[ARRAY_SIZE(PlayerName) - 1] = 0;
	strncpy(PlayerName, name, ARRAY_SIZE(PlayerName) - 1);
}

// FUNCTION: GAMEMD 0x006811B0
const char * SaveVersionInfo::Get_Player_Name(void)
{
	return PlayerName;
}

// FUNCTION: GAMEMD 0x006811C0
void SaveVersionInfo::Set_Executable_Name(const char * name)
{
	ExecutableName[ARRAY_SIZE(ExecutableName) - 1] = 0;
	strncpy(ExecutableName, name, ARRAY_SIZE(ExecutableName) - 1);
}

// FUNCTION: GAMEMD 0x006811F0
const char * SaveVersionInfo::Get_Executable_Name(void)
{
	return ExecutableName;
}

// FUNCTION: GAMEMD 0x00681200
void SaveVersionInfo::Set_Start_Time(FILETIME &time)
{
	StartTime = time;
}

// FUNCTION: GAMEMD 0x00681220
FILETIME SaveVersionInfo::Get_Start_Time(void)
{
	return StartTime;
}

// FUNCTION: GAMEMD 0x00681240
void SaveVersionInfo::Set_Play_Time(FILETIME &time)
{
	PlayTime = time;
}

// FUNCTION: GAMEMD 0x00681260
FILETIME SaveVersionInfo::Get_Play_Time(void)
{
	return PlayTime;
}

// FUNCTION: GAMEMD 0x00681280
void SaveVersionInfo::Set_Last_Time(FILETIME &time)
{
	LastSaveTime = time;
}

// FUNCTION: GAMEMD 0x006812a0
FILETIME SaveVersionInfo::Get_Last_Time(void)
{
	return LastSaveTime;
}

// FUNCTION: GAMEMD 0x006812C0
void SaveVersionInfo::Set_Game_Type(int id)
{
	GameType = id;
}

// FUNCTION: GAMEMD 0x006812D0
int SaveVersionInfo::Get_Game_Type(void)
{
	return GameType;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// A single declaration supplies the OLE property and its independent stream.
// The values and converted strings live through the synchronous Save call.
template<PROPID Id>
struct MetadataField {
	PROPVARIANT property{};
	const void *bytes;
	ULONG size;

	explicit MetadataField(wchar_t *text) : bytes(text), size(ULONG((wcslen(text) + 1) * sizeof(wchar_t))) {
		property.vt = VT_LPWSTR;
		property.pwszVal = text;
	}
	explicit MetadataField(const int &number) : bytes(&number), size(sizeof(number)) {
		property.vt = VT_I4;
		property.lVal = number;
	}
	explicit MetadataField(const FILETIME &time) : bytes(&time), size(sizeof(time)) {
		property.vt = VT_FILETIME;
		property.filetime = time;
	}
};

template<PROPID... Ids>
HRESULT SaveMetadata(IStorage *storage, const MetadataField<Ids> &...fields)
{
	constexpr DWORD mode = STGM_SHARE_EXCLUSIVE | STGM_READWRITE;
	IPropertySetStoragePtr sets;
	HRESULT result = storage->QueryInterface(IID_IPropertySetStorage, (void **)&sets);
	if (SUCCEEDED(result)) {
		IPropertyStoragePtr summary;
		result = sets->Open(FMTID_SummaryInformation, mode, &summary);
		if (FAILED(result)) {
			result = sets->Create(FMTID_SummaryInformation, nullptr, PROPSETFLAG_DEFAULT, mode | STGM_CREATE, &summary);
			if (FAILED(result)) return result;
		}
		static constexpr PROPSPEC specs[] = {{PRSPEC_PROPID, {Ids}}...};
		const PROPVARIANT values[] = {fields.property...};
		result = summary->WriteMultiple(ARRAY_SIZE(specs), specs, values, PID_FIRST_USABLE);
		if (FAILED(result)) return result;
		result = summary->Commit(STGC_DEFAULT);
		if (FAILED(result)) return result;
	}

	// All field streams in a direct OLE docfile share a backing file. Check
	// each commit and require a full file commit before reporting success.
	// Keep default per-stream commits for stream-only or transacted stores.
	STATSTG stat{};
	const bool direct = sets && storage->Stat(&stat, STATFLAG_NONAME) == S_OK &&
		stat.type == STGTY_STORAGE && !(stat.grfMode & STGM_TRANSACTED);
	auto write = [&](PROPID id, const void *bytes, ULONG size) -> HRESULT {
		IStreamPtr stream;
		HRESULT hr = storage->CreateStream(Stream_Name_From_ID(id), mode, 0, 0, &stream);
		if (FAILED(hr)) return hr;
		hr = Write_Exact(stream, bytes, size);
		if (FAILED(hr)) return hr;
		return stream->Commit(direct ? STGC_DANGEROUSLYCOMMITMERELYTODISKCACHE : STGC_DEFAULT);
	};
	// Expand the fixed fields in order and stop at the first failed stream.
	if (!(SUCCEEDED(result = write(Ids, fields.bytes, fields.size)) && ...)) return result;
	return direct ? storage->Commit(STGC_DEFAULT) : S_OK;
}
}
#endif

// FUNCTION: GAMEMD 0x006812E0
HRESULT SaveVersionInfo::Save(IStorage *storage)
{
	if (storage == NULL) {
		return(E_POINTER);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	wchar_t executable[ARRAY_SIZE(ExecutableName)];
	wchar_t player[ARRAY_SIZE(PlayerName)];
	if (!MultiByteToWideChar(CP_ACP, 0, ExecutableName, -1, executable, ARRAY_SIZE(executable)) ||
		!MultiByteToWideChar(CP_ACP, 0, PlayerName, -1, player, ARRAY_SIZE(player))) {
		return STG_E_INVALIDHEADER;
	}

	return SaveMetadata(storage,
		MetadataField<PIDSI_SCEN_DESCRIP>(ScenarioDescription),
		MetadataField<PIDSI_PLAYER_HOUSE>(PlayerHouse),
		MetadataField<PIDSI_G_VERSION>(Version),
		MetadataField<PIDSI_INTERNAL_VER>(InternalVersion),
		MetadataField<PIDSI_G_START_TIME>(StartTime),
		MetadataField<PIDSI_LAST_SAVE_TIME>(LastSaveTime),
		MetadataField<PIDSI_G_PLAY_TIME>(PlayTime),
		MetadataField<PIDSI_EXEC_NAME>(executable),
		MetadataField<PIDSI_PLAYER_NAME1>(player),
		MetadataField<PIDSI_PLAYER_NAME2>(player),
		MetadataField<PIDSI_SCENARIO_NUM>(ScenarioNumber),
		MetadataField<PIDSI_CAMPAIGN_NUM>(CampaignNumber),
		MetadataField<PIDSI_GAME_TYPE>(GameType));
#else
	IPropertySetStoragePtr storageset;
	HRESULT res;

	res = storage->QueryInterface(IID_IPropertySetStorage, (void **)&storageset);
	if (SUCCEEDED(res)) {

		res = Save_String_Set(storageset, PIDSI_SCEN_DESCRIP, ScenarioDescription);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_String_Set(storageset, PIDSI_PLAYER_HOUSE, PlayerHouse);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Int_Set(storageset, PIDSI_G_VERSION, Version);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Int_Set(storageset, PIDSI_INTERNAL_VER, InternalVersion);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Time_Set(storageset, PIDSI_G_START_TIME, &StartTime);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Time_Set(storageset, PIDSI_LAST_SAVE_TIME, &LastSaveTime);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Time_Set(storageset, PIDSI_G_PLAY_TIME, &PlayTime);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_String_Set(storageset, PIDSI_EXEC_NAME, ExecutableName);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_String_Set(storageset, PIDSI_PLAYER_NAME1, PlayerName);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_String_Set(storageset, PIDSI_PLAYER_NAME2, PlayerName);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Int_Set(storageset, PIDSI_SCENARIO_NUM, ScenarioNumber);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Int_Set(storageset, PIDSI_CAMPAIGN_NUM, CampaignNumber);
		if (FAILED(res)) {
			return(res);
		}

		res = Save_Int_Set(storageset, PIDSI_GAME_TYPE, GameType);
		if (FAILED(res)) {
			return(res);
		}

	}

	res = Save_String(storage, PIDSI_SCEN_DESCRIP, ScenarioDescription);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_String(storage, PIDSI_PLAYER_HOUSE, PlayerHouse);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Int(storage, PIDSI_G_VERSION, Version);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Int(storage, PIDSI_INTERNAL_VER, InternalVersion);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Time(storage, PIDSI_G_START_TIME, &StartTime);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Time(storage, PIDSI_LAST_SAVE_TIME, &LastSaveTime);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Time(storage, PIDSI_G_PLAY_TIME, &PlayTime);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_String(storage, PIDSI_EXEC_NAME, ExecutableName);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_String(storage, PIDSI_PLAYER_NAME1, PlayerName);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_String(storage, PIDSI_PLAYER_NAME2, PlayerName);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Int(storage, PIDSI_SCENARIO_NUM, ScenarioNumber);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Int(storage, PIDSI_CAMPAIGN_NUM, CampaignNumber);
	if (FAILED(res)) {
		return(res);
	}

	res = Save_Int(storage, PIDSI_GAME_TYPE, GameType);
	if (FAILED(res)) {
		return(res);
	}

	return(S_OK);
#endif
}

// FUNCTION: GAMEMD 0x00681840
HRESULT SaveVersionInfo::Load(IStorage *storage)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	char buf[ARRAY_SIZE(ExecutableName)];
#else
	char buf[256];
#endif
	wchar_t wbuf[256];

	if (storage == NULL) {
		return(E_POINTER);
	}

	IPropertySetStoragePtr storageset;
	HRESULT res;

	if (SUCCEEDED(storage->QueryInterface(IID_IPropertySetStorage, (void **)&storageset))
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& SUCCEEDED(Load_String_Set(storageset, PIDSI_SCEN_DESCRIP, wbuf, ARRAY_SIZE(wbuf)))) {
#else
			&& SUCCEEDED(Load_String_Set(storageset, PIDSI_SCEN_DESCRIP, wbuf))) {
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (wcslen(wbuf) >= ARRAY_SIZE(ScenarioDescription)) return STG_E_INVALIDHEADER;
#endif
		wcscpy(ScenarioDescription, wbuf);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String_Set(storageset, PIDSI_PLAYER_HOUSE, wbuf, ARRAY_SIZE(wbuf));
#else
		res = Load_String_Set(storageset, PIDSI_PLAYER_HOUSE, wbuf);
#endif
		if (res < 0) {
			return(res);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (wcslen(wbuf) >= ARRAY_SIZE(PlayerHouse)) return STG_E_INVALIDHEADER;
#endif
		wcscpy(PlayerHouse, wbuf);

		res = Load_Int_Set(storageset, PIDSI_G_VERSION, &Version);
		if (res < 0) {
			return(res);
		}

		res = Load_Int_Set(storageset, PIDSI_INTERNAL_VER, &InternalVersion);
		if (res < 0) {
			return(res);
		}

		res = Load_Time_Set(storageset, PIDSI_G_START_TIME, &StartTime);
		if (res < 0) {
			return(res);
		}

		res = Load_Time_Set(storageset, PIDSI_LAST_SAVE_TIME, &LastSaveTime);
		if (res < 0) {
			return(res);
		}

		res = Load_Time_Set(storageset, PIDSI_G_PLAY_TIME, &PlayTime);
		if (res < 0) {
			return(res);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String_Set(storageset, PIDSI_EXEC_NAME, buf, ARRAY_SIZE(buf));
#else
		res = Load_String_Set(storageset, PIDSI_EXEC_NAME, buf);
#endif
		if (res < 0) {
			return(res);
		}
		strcpy(ExecutableName, buf);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String_Set(storageset, PIDSI_PLAYER_NAME1, buf, ARRAY_SIZE(buf));
#else
		res = Load_String_Set(storageset, PIDSI_PLAYER_NAME1, buf);
#endif
		if (res < 0) {
			return(res);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (strlen(buf) >= ARRAY_SIZE(PlayerName)) return STG_E_INVALIDHEADER;
#endif
		strcpy(PlayerName, buf);

		res = Load_Int_Set(storageset, PIDSI_SCENARIO_NUM, &ScenarioNumber);
		if (res < 0) {
			return(res);
		}

		res = Load_Int_Set(storageset, PIDSI_CAMPAIGN_NUM, &CampaignNumber);
		if (res < 0) {
			return(res);
		}

		res = Load_Int_Set(storageset, PIDSI_GAME_TYPE, &GameType);
		if (res < 0) {
			return(res);
		}

	} else {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String(storage, PIDSI_SCEN_DESCRIP, wbuf, ARRAY_SIZE(wbuf));
#else
		res = Load_String(storage, PIDSI_SCEN_DESCRIP, wbuf);
#endif
		if (res < 0) {
			return(res);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (wcslen(wbuf) >= ARRAY_SIZE(ScenarioDescription)) return STG_E_INVALIDHEADER;
#endif
		wcscpy(ScenarioDescription, wbuf);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String(storage, PIDSI_PLAYER_HOUSE, wbuf, ARRAY_SIZE(wbuf));
#else
		res = Load_String(storage, PIDSI_PLAYER_HOUSE, wbuf);
#endif
		if (res < 0) {
			return(res);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (wcslen(wbuf) >= ARRAY_SIZE(PlayerHouse)) return STG_E_INVALIDHEADER;
#endif
		wcscpy(PlayerHouse, wbuf);

		res = Load_Int(storage, PIDSI_G_VERSION, &Version);
		if (res < 0) {
			return(res);
		}

		res = Load_Int(storage, PIDSI_INTERNAL_VER, &InternalVersion);
		if (res < 0) {
			return(res);
		}

		res = Load_Time(storage, PIDSI_G_START_TIME, &StartTime);
		if (res < 0) {
			return(res);
		}

		res = Load_Time(storage, PIDSI_LAST_SAVE_TIME, &LastSaveTime);
		if (res < 0) {
			return(res);
		}

		res = Load_Time(storage, PIDSI_G_PLAY_TIME, &PlayTime);
		if (res < 0) {
			return(res);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String(storage, PIDSI_EXEC_NAME, buf, ARRAY_SIZE(buf));
#else
		res = Load_String(storage, PIDSI_EXEC_NAME, buf);
#endif
		if (res < 0) {
			return(res);
		}
		strcpy(ExecutableName, buf);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		res = Load_String(storage, PIDSI_PLAYER_NAME1, buf, ARRAY_SIZE(buf));
#else
		res = Load_String(storage, PIDSI_PLAYER_NAME1, buf);
#endif
		if (res < 0) {
			return(res);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (strlen(buf) >= ARRAY_SIZE(PlayerName)) return STG_E_INVALIDHEADER;
#endif
		strcpy(PlayerName, buf);

		res = Load_Int(storage, PIDSI_SCENARIO_NUM, &ScenarioNumber);
		if (res < 0) {
			return(res);
		}

		res = Load_Int(storage, PIDSI_CAMPAIGN_NUM, &CampaignNumber);
		if (res < 0) {
			return(res);
		}

		res = Load_Int(storage, PIDSI_GAME_TYPE, &GameType);
		if (res < 0) {
			return(res);
		}
	}

	return(S_OK);
}

// FUNCTION: GAMEMD 0x00682150
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT SaveVersionInfo::Load_String(IStorage *storage, int id, char *string, size_t capacity)
#else
HRESULT SaveVersionInfo::Load_String(IStorage *storage, int id, char *string)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!storage || !string || !capacity || capacity > INT_MAX) return E_INVALIDARG;
	*string = 0;
	std::vector<wchar_t> buffer(capacity);
	HRESULT result = Load_String(storage, id, buffer.data(), capacity);
	if (FAILED(result)) return result;
	return WideCharToMultiByte(CP_ACP, 0, buffer.data(), -1, string, static_cast<int>(capacity), 0, 0)
		? S_OK : STG_E_INVALIDHEADER;
#else
	*string = '\0';

	HRESULT res;
	IStreamPtr stm;

	res = storage->OpenStream(Stream_Name_From_ID(id), NULL, STGM_SHARE_EXCLUSIVE, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

	int i = 0;
	while (true) {
		WCHAR buf[128];
		res = stm->Read(&buf[i], sizeof(buf[i]), NULL);
		if (FAILED(res)) {
			return(res);
		}
		if (buf[i] == '\0') {
			WideCharToMultiByte(CP_ACP, 0, buf, -1, string, ARRAY_SIZE(buf) - 1, 0, 0);
			return(res);
		}
		i++;
	}

	return(S_OK);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT SaveVersionInfo::Load_String(IStorage *storage, int id, wchar_t *string, size_t capacity)
#else
// FUNCTION: GAMEMD 0x00682240
HRESULT SaveVersionInfo::Load_String(IStorage *storage, int id, wchar_t *string)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!storage || !string || !capacity) return E_INVALIDARG;
	*string = 0;
	IStreamPtr stream;
	HRESULT result = storage->OpenStream(Stream_Name_From_ID(id), NULL, STGM_SHARE_EXCLUSIVE, 0, &stream);
	if (FAILED(result)) return result;
	for (size_t i = 0; i < capacity; ++i) {
		result = Read_Exact(stream, &string[i], sizeof(string[i]));
		if (FAILED(result)) { string[0] = 0; return result; }
		if (string[i] == 0) return S_OK;
#else
	*string = '\0';

	HRESULT res;
	IStreamPtr stm;

	res = storage->OpenStream(Stream_Name_From_ID(id), NULL, STGM_SHARE_EXCLUSIVE, 0, &stm);
	if (FAILED(res)) {
		return(res);
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	string[0] = 0;
	return STG_E_INVALIDHEADER;
#else

	while (true) {
		res = stm->Read(string, sizeof(*string), NULL);
		if (FAILED(res)) {
			return(res);
		}
		if (*string == '\0') {
			return(res);
		}
		string++;
	}
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT SaveVersionInfo::Load_String_Set(IPropertySetStorage *storageset, int id, char *string, size_t capacity)
#else
// FUNCTION: GAMEMD 0x006822F0
HRESULT SaveVersionInfo::Load_String_Set(IPropertySetStorage *storageset, int id, char *string)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!storageset || !string || !capacity || capacity > INT_MAX) return E_INVALIDARG;
	*string = 0;
	std::vector<wchar_t> buffer(capacity);
	HRESULT result = Load_String_Set(storageset, id, buffer.data(), capacity);
	if (FAILED(result)) return result;
	return WideCharToMultiByte(CP_ACP, 0, buffer.data(), -1, string, static_cast<int>(capacity), 0, 0)
		? S_OK : STG_E_INVALIDHEADER;
#else
	*string = '\0';

	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		return(res);
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	res = storage->ReadMultiple(1, &propsec, &propvar);
	if (FAILED(res)) {
		return(res);
	}

	if (propvar.vt == VT_LPWSTR) {
		WideCharToMultiByte(CP_ACP, 0, propvar.pwszVal, -1, string, 128, 0, 0);
	}

	return(res);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT SaveVersionInfo::Load_String_Set(IPropertySetStorage *storageset, int id, wchar_t *string, size_t capacity)
#else
// FUNCTION: GAMEMD 0x006823D0
HRESULT SaveVersionInfo::Load_String_Set(IPropertySetStorage *storageset, int id, wchar_t *string)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!storageset || !string || !capacity) return E_INVALIDARG;
	*string = 0;
#else
	*string = '\0';

	HRESULT res;
#endif
	IPropertyStoragePtr storage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE | STGM_READ, &storage);
	if (FAILED(result)) return result;
	PROPSPEC spec = {};
	spec.ulKind = PRSPEC_PROPID;
	spec.propid = id;
	PROPVARIANT value;
	PropVariantInit(&value);
	result = storage->ReadMultiple(1, &spec, &value);
	if (SUCCEEDED(result)) {
		if (value.vt != VT_LPWSTR || !value.pwszVal || wcsnlen(value.pwszVal, capacity) == capacity) {
			result = STG_E_INVALIDHEADER;
		} else {
			wcscpy(string, value.pwszVal);
			result = S_OK;
		}
#else

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		return(res);
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PropVariantClear(&value);
	return result;
#else

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	res = storage->ReadMultiple(1, &propsec, &propvar);
	if (FAILED(res)) {
		return(res);
	}

	if (propvar.vt == VT_LPWSTR) {
		wcsncpy(string, propvar.pwszVal, 128);
	}

	return(res);
#endif
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#else

#endif
// FUNCTION: GAMEMD 0x006824B0
HRESULT SaveVersionInfo::Load_Int(IStorage *storage, int id, int *integer)
{
	*integer = 0;

	HRESULT res;
	IStreamPtr stm;

	res = storage->OpenStream(Stream_Name_From_ID(id), NULL, STGM_SHARE_EXCLUSIVE, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stm, integer, sizeof(*integer));
#else
	res = stm->Read(integer, sizeof(*integer), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682570
HRESULT SaveVersionInfo::Load_Int_Set(IPropertySetStorage *storageset, int id, int *integer)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	*integer = 0;
	IPropertyStoragePtr storage;
	HRESULT result = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE | STGM_READ, &storage);
	if (FAILED(result)) return result;
	PROPSPEC spec = {};
	spec.ulKind = PRSPEC_PROPID;
	spec.propid = id;
	PROPVARIANT value;
	PropVariantInit(&value);
	result = storage->ReadMultiple(1, &spec, &value);
	if (SUCCEEDED(result)) {
		if (result != S_OK || value.vt != VT_I4) result = STG_E_INVALIDHEADER;
		else *integer = value.lVal;
	}
	PropVariantClear(&value);
	return result;
#else
	*integer = 0;

	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		return(res);
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	res = storage->ReadMultiple(1, &propsec, &propvar);
	if (FAILED(res)) {
		return(res);
	}

	if (propvar.vt == VT_I4) {
		*integer = propvar.lVal;
	}

	return(res);
#endif
}

// FUNCTION: GAMEMD 0x00682640
HRESULT SaveVersionInfo::Save_String(IStorage *storage, int id, char *string)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WCHAR buf[260];
	if (!MultiByteToWideChar(CP_ACP, 0, string, -1, buf, ARRAY_SIZE(buf))) return STG_E_INVALIDHEADER;
#else
	WCHAR buf[128];

	MultiByteToWideChar(CP_ACP, 0, string, -1, buf, ARRAY_SIZE(buf));
#endif

	IStreamPtr stm(NULL);

	HRESULT res = storage->CreateStream(Stream_Name_From_ID(id), STGM_SHARE_EXCLUSIVE|STGM_READWRITE, 0, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stm, buf, static_cast<ULONG>(sizeof(WCHAR) * (wcslen(buf) + 1)));
#else
	res = stm->Write(buf, sizeof(WCHAR) * wcslen(buf) + 2, NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}
	res = stm->Commit(0);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682780
HRESULT SaveVersionInfo::Save_String(IStorage *storage, int id, const wchar_t *string)
{
	IStreamPtr stm(NULL);

	HRESULT res = storage->CreateStream(Stream_Name_From_ID(id), STGM_SHARE_EXCLUSIVE|STGM_READWRITE, 0, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stm, string, static_cast<ULONG>(sizeof(WCHAR) * (wcslen(string) + 1)));
#else
	res = stm->Write(string, sizeof(WCHAR) * wcslen(string) + 2, NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}
	res = stm->Commit(0);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682880
HRESULT SaveVersionInfo::Save_String_Set(IPropertySetStorage *storageset, int id, const char *string)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WCHAR buf[260];
	if (!MultiByteToWideChar(CP_ACP, 0, string, -1, buf, ARRAY_SIZE(buf))) return STG_E_INVALIDHEADER;
#else
	WCHAR buf[128];

	MultiByteToWideChar(CP_ACP, 0, string, -1, buf, ARRAY_SIZE(buf));
#endif

	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		res = storageset->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT, STGM_SHARE_EXCLUSIVE|STGM_READWRITE|STGM_CREATE, &storage);
		if (FAILED(res)) {
			return(res);
		}
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	propvar.vt = VT_LPWSTR;
	propvar.pwszVal = buf;

	res = storage->WriteMultiple(1, &propsec, &propvar, PID_FIRST_USABLE);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x006829A0
HRESULT SaveVersionInfo::Save_String_Set(IPropertySetStorage *storageset, int id, const wchar_t *string)
{
	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		res = storageset->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT, STGM_SHARE_EXCLUSIVE|STGM_READWRITE|STGM_CREATE, &storage);
		if (FAILED(res)) {
			return(res);
		}
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	propvar.vt = VT_LPWSTR;
	propvar.pwszVal = (wchar_t *)string;

	res = storage->WriteMultiple(1, &propsec, &propvar, PID_FIRST_USABLE);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682A90
HRESULT SaveVersionInfo::Save_Int(IStorage *storage, int id, int integer)
{
	IStreamPtr stm(NULL);

	HRESULT res = storage->CreateStream(Stream_Name_From_ID(id), STGM_SHARE_EXCLUSIVE|STGM_READWRITE, 0, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stm, &integer, sizeof(integer));
#else
	res = stm->Write(&integer, sizeof(integer), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}
	res = stm->Commit(STGM_READ);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682B80
HRESULT SaveVersionInfo::Save_Int_Set(IPropertySetStorage *storageset, int id, int integer)
{
	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		res = storageset->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT, STGM_SHARE_EXCLUSIVE|STGM_READWRITE|STGM_CREATE, &storage);
		if (FAILED(res)) {
			return(res);
		}
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	propvar.vt = VT_I4;
	propvar.lVal = integer;

	res = storage->WriteMultiple(1, &propsec, &propvar, PID_FIRST_USABLE);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682C70
HRESULT SaveVersionInfo::Load_Time(IStorage *storage, int id, FILETIME *time)
{
	time->dwLowDateTime = 0;
	time->dwHighDateTime = 0;

	HRESULT res;
	IStreamPtr stm;

	res = storage->OpenStream(Stream_Name_From_ID(id), NULL, STGM_SHARE_EXCLUSIVE, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stm, time, sizeof(*time));
#else
	res = stm->Read(time, sizeof(*time), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682D30
HRESULT SaveVersionInfo::Load_Time_Set(IPropertySetStorage *storageset, int id, FILETIME *time)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	*time = {};
	IPropertyStoragePtr storage;
	HRESULT result = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE | STGM_READ, &storage);
	if (FAILED(result)) return result;
	PROPSPEC spec = {};
	spec.ulKind = PRSPEC_PROPID;
	spec.propid = id;
	PROPVARIANT value;
	PropVariantInit(&value);
	result = storage->ReadMultiple(1, &spec, &value);
	if (SUCCEEDED(result)) {
		if (result != S_OK || value.vt != VT_FILETIME) result = STG_E_INVALIDHEADER;
		else *time = value.filetime;
	}
	PropVariantClear(&value);
	return result;
#else
	time->dwLowDateTime = 0;
	time->dwHighDateTime = 0;

	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		return(res);
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	res = storage->ReadMultiple(1, &propsec, &propvar);
	if (FAILED(res)) {
		return(res);
	}

	if (propvar.vt == VT_FILETIME) {
		*time = propvar.filetime;
	}

	return(res);
#endif
}

// FUNCTION: GAMEMD 0x00682E10
HRESULT SaveVersionInfo::Save_Time(IStorage *storage, int id, FILETIME *time)
{
	IStreamPtr stm(NULL);

	HRESULT res = storage->CreateStream(Stream_Name_From_ID(id), STGM_SHARE_EXCLUSIVE|STGM_READWRITE, 0, 0, &stm);
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stm, time, sizeof(*time));
#else
	res = stm->Write(time, sizeof(*time), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}
	res = stm->Commit(STGM_READ);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00682F00
HRESULT SaveVersionInfo::Save_Time_Set(IPropertySetStorage *storageset, int id, FILETIME *time)
{
	HRESULT res;
	IPropertyStoragePtr storage;

	res = storageset->Open(FMTID_SummaryInformation, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, &storage);
	if (FAILED(res)) {
		res = storageset->Create(FMTID_SummaryInformation, NULL, PROPSETFLAG_DEFAULT, STGM_SHARE_EXCLUSIVE|STGM_READWRITE|STGM_CREATE, &storage);
		if (FAILED(res)) {
			return(res);
		}
	}

	PROPSPEC propsec;
	propsec.ulKind = PRSPEC_PROPID;
	propsec.propid = id;
	PROPVARIANT propvar;

	propvar.vt = VT_FILETIME;
	propvar.filetime = *time;

	res = storage->WriteMultiple(1, &propsec, &propvar, PID_FIRST_USABLE);
	if (FAILED(res)) {
		return(res);
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00683000
const WCHAR *Stream_Name_From_ID(int id)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	switch (id) {
		case PIDSI_SCEN_DESCRIP: return L"Scenario Description";
		case PIDSI_PLAYER_HOUSE: return L"Player House";
		case PIDSI_G_VERSION: return L"Version";
		case PIDSI_INTERNAL_VER: return L"Internal Version";
		case PIDSI_G_START_TIME: return L"Start Time";
		case PIDSI_LAST_SAVE_TIME: return L"Last Save Time";
		case PIDSI_G_PLAY_TIME: return L"Play Time";
		case PIDSI_EXEC_NAME: return L"Executable Name";
		case PIDSI_PLAYER_NAME1: return L"Player Name";
		case PIDSI_PLAYER_NAME2: return L"Player Name2";
		case PIDSI_SCENARIO_NUM: return L"Scenario Number";
		case PIDSI_CAMPAIGN_NUM: return L"Campaign";
		case PIDSI_GAME_TYPE: return L"GameType";
		default: return nullptr;
	}
#else
	static struct pidsiStruct {
		int ID;
		WCHAR const *Name;
	} _ids[] = {
		{PIDSI_SCEN_DESCRIP,	L"Scenario Description"},
		{PIDSI_PLAYER_HOUSE,	L"Player House"},
		{PIDSI_G_VERSION,	L"Version"},
		{PIDSI_INTERNAL_VER,	L"Internal Version"},
		{PIDSI_G_START_TIME,	L"Start Time"},
		{PIDSI_LAST_SAVE_TIME,	L"Last Save Time"},
		{PIDSI_G_PLAY_TIME,		L"Play Time"},
		{PIDSI_EXEC_NAME,		L"Executable Name"},
		{PIDSI_PLAYER_NAME1,	L"Player Name"},
		{PIDSI_PLAYER_NAME2,	L"Player Name2"},
		{PIDSI_SCENARIO_NUM,	L"Scenario Number"},
		{PIDSI_CAMPAIGN_NUM,	L"Campaign"},
		{PIDSI_GAME_TYPE,		L"GameType"},
	};

	for (int i = 0; i < ARRAY_SIZE(_ids); i++) {
		if (_ids[i].ID == id) {
			return(_ids[i].Name);
		}
	}

	return(NULL);
#endif
}

// TEMPLATE: GAMEMD 0x00683030
// ??C?$_com_ptr_t@V?$_com_IIID@UIStream@@$1?_GUID_0000000c_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@QBEPAUIStream@@XZ

// TEMPLATE: GAMEMD 0x00683050
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UIPropertySetStorage@@$1?_GUID_0000013a_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x00683060
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UIStream@@$1?_GUID_0000000c_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEXXZ
