// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/factory_overlay.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/hotkey_settings.h"
#include "game/spawn.h"
#include "game/debug_log.h"
#include "game/ecs/parallel.h"
#include "simulation_fp.h"
#include "game/client_assets.h"
#include "game/file_names.h"
#include "game/client_icons.h"
#include "game/client_options.h"
#include "game/spawn_process.h"
#include "game/sidebar_scale.h"
#include "simd/planes.h"
#endif
#include "rect.h"
#include "geometry.h"
#if defined(YR_X64_DX11)
#include "display/game_display.h"
#include "display/game_color_settings.h"
#endif
#include "_alpha.h"
#include "_command.h"
#include "_convert.h"
#include "_font.h"
#include "_keyboar.h"
#include "_mixfile.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_zbuffer.h"
#include "aircraft.h"
#include "airctype.h"
#include "airstrike.h"
#include "aitrig.h"
#include "alphashp.h"
#include "anim.h"
#include "animtype.h"
#include "app.h"
#include "assert.h"
#include "blight.h"
#include "brain.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "campaign.h"
#include "capmgr.h"
#include "cd.h"
#include "cdcntrl.h"
#include "cell.h"
#include "classfactory.h"
#include "command.h"
#include "conquer.h"
#include "cstream.h"
#include "data.h"
#include "dbgprint.h"
#include "dllver.h"
#include "drive.h"
#include "droppod.h"
#include "dsaudio.h"
#include "dsurface.h"
#include "empulse.h"
#include "except.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game_exit.h"
#include "exception_report.h"
#include "game/extensions/extension_host.h"
#include "game/extensions/render_host.h"
#include "game/extensions/loose_asset_index.h"
#include "game/extensions/archive_file.h"
#include "game/extensions/techno_ref.h"
#include "game/extensions/simulation_bridge.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_a_refs.h"
#include "game/extensions/yrpp_b.h"
#include "game/extensions/ini_keys.h"
#include "game/extensions/rules_session.h"
#endif
#include "factory.h"
#include "fly.h"
#include "fog.h"
#include "goptions.h"
#include "house.h"
#include "houstype.h"
#include "hover.h"
#include "rocket.h"
#include "iblowfish.h"
#include "infantry.h"
#include "infatype.h"
#include "init.h"
#include "ionblast.h"
#include "ipxmgr.h"
#include "isotype.h"
#include "jumpjet.h"
#include "language\language.h"
#include "levitate.h"
#include "light.h"
#include "lightcon.h"
#include "mech.h"
#include "mixfile.h"
#include "movie.h"
#include "msgloop.h"
#include "netdlg.h"
#include "overlay.h"
#include "parasite.h"
#include "bomb.h"
#include "radsite.h"
#include "disklaser.h"
#include "overtype.h"
#include "ovrlight.h"
#include "particle.h"
#include "partsys.h"
#include "playcd.h"
#include "psystype.h"
#include "ptype.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "script.h"
#include "session.h"
#include "shapeset.h"
#include "side.h"
#include "sidebar.h"
#include "slavemgr.h"
#include "smudge.h"
#include "smudtype.h"
#include "spawnmgr.h"
#include "sun.h"
#include "super.h"
#include "suprtype.h"
#include "surface.h"
#include "tactical.h"
#include "taction.h"
#include "tag.h"
#include "tagtype.h"
#include "taskforc.h"
#include "team.h"
#include "teamtype.h"
#include "teleport.h"
#include "terrain.h"
#include "terrtype.h"
#include "tevent.h"
#include "temporal.h"
#include "theme.h"
#include "tiberium.h"
#include "trigger.h"
#include "trigtype.h"
#include "trim.h"
#include "tube.h"
#include "tunnel.h"
#include "unit.h"
#include "unittype.h"
#include "vanim.h"
#include "vanimtype.h"
#include "vector.h"
#include "walk.h"
#include "warhead.h"
#include "wave.h"
#include "waypoint.h"
#include "weapon.h"
#include "win.h"
#include "winstub.h"
#include "wwfont.h"
#include "wwmous.h"
#include "zbuffer.h"
#include <conio.h>
#include <io.h>
#include <cfloat>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <cstdio>
#endif

// SYNTHETIC: GAMEMD 0x006BB050 SYMBOL
// _$E2

#include "msanim.h"

// SYNTHETIC: GAMEMD 0x006BB070 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006BB0A0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006BB0C0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006BB0E0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006BB100 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006BB120 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006BB140 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006BB180 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006BB1B0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006BB1E0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006BB210 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006BB220 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006BB240 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x006BB260 SYMBOL
// _$E325
// SYNTHETIC: GAMEMD 0x006BB2A0 SYMBOL
// _$E323

namespace DirectDrawWrap { extern bool DoSmth; void DisposeOfStuff(void); }
void FUN_004C19B0(void);
extern int ReadyToQuit;

DWORD dwRegisterMap = -1;

DynamicVectorClass<DWORD> RegisteredClasses;

// FUNCTION: GAMEMD 0x006BB2E0
bool SetRegKeyValue(const LPCSTR pszKey, const LPCSTR pszSubkey, const LPCSTR pszValue)
{
	bool bOk = FALSE;
	LONG ec;
	HKEY hKey;
	TCHAR szKey[260];

	lstrcpy(szKey, pszKey);

	if (NULL != pszSubkey)
	{
		lstrcat(szKey, TEXT("\\"));
		lstrcat(szKey, pszSubkey);
	}

	ec = RegCreateKeyEx(HKEY_CLASSES_ROOT, szKey, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL, &hKey, NULL);

	if (ERROR_SUCCESS == ec)
	{
		if (NULL != pszValue)
		{
			ec = RegSetValueEx(hKey, NULL, 0, REG_SZ, (BYTE *)pszValue, (lstrlen(pszValue) + 1) * sizeof(TCHAR));
		}
		if (ERROR_SUCCESS == ec)
			bOk = TRUE;
		RegCloseKey(hKey);
	}

	return(bOk);
}

// FUNCTION: GAMEMD 0x006BB390
HRESULT RegisterServer(void)
{
	HRESULT hr = NOERROR;
	TCHAR szID[39 + 1];
	TCHAR szCLSID[48];
	TCHAR szLibID[39 + 1];
	WCHAR temp[39 + 1];
	TCHAR szModulePath[MAX_PATH];

	GetModuleFileName(ProgramInstance, szModulePath, sizeof(szModulePath) / sizeof(TCHAR));
	StringFromGUID2(CLSID_TiberianSun, temp, (sizeof(temp) / sizeof(WCHAR)) - 1);
	WideCharToMultiByte(0, 0, temp, -1, szID, (sizeof(temp) / sizeof(WCHAR)) - 1, 0, 0);
	StringFromGUID2(LIBID_TiberianSun, temp, (sizeof(temp) / sizeof(WCHAR)) - 1);
	WideCharToMultiByte(0, 0, temp, -1, szLibID, (sizeof(temp) / sizeof(WCHAR)) - 1, 0, 0);

	lstrcpy(szCLSID, TEXT("CLSID\\"));
	lstrcat(szCLSID, szID);

	SetRegKeyValue(TEXT(GAME_PROGID), NULL, GAME_VERNAME);
	SetRegKeyValue(TEXT(GAME_PROGID), TEXT("CLSID"), szID);

	SetRegKeyValue(TEXT(GAME_VPROGID), NULL, GAME_VERNAME);
	SetRegKeyValue(TEXT(GAME_VPROGID), TEXT("CurVer"), TEXT(GAME_PROGID));
	SetRegKeyValue(TEXT(GAME_VPROGID), TEXT("CLSID"), szID);

	SetRegKeyValue(szCLSID, NULL, GAME_VERNAME);
	SetRegKeyValue(szCLSID, TEXT("ProgID"), TEXT(GAME_PROGID));
	SetRegKeyValue(szCLSID, TEXT("VersionIndependentProgID"), TEXT(GAME_VPROGID));
	SetRegKeyValue(szCLSID, TEXT("NotInsertable"), NULL);
	SetRegKeyValue(szCLSID, TEXT("InprocServer32"), szModulePath);
	SetRegKeyValue(szCLSID, TEXT("Typelib"), szLibID);

	ITypeLib * pITypeLib = NULL;
	LoadTypeLib(L"RA2.TLB", &pITypeLib);
	if (pITypeLib != NULL) {
		pITypeLib->Release();
	}

	return(hr);
}

// FUNCTION: GAMEMD 0x006BB760
HRESULT UnregisterServer(void)
{
	HRESULT hr = NOERROR;
	TCHAR szCLSID[39 + 1 + 32];
	TCHAR szID[39 + 1];
	TCHAR szTemp[300];
	WCHAR temp[39 + 1];

	StringFromGUID2(CLSID_TiberianSun, temp, (sizeof(temp) / sizeof(WCHAR)) - 1);
	WideCharToMultiByte(0, WC_SEPCHARS, temp, -1, szID, (sizeof(temp) / sizeof(WCHAR)) - 1, 0, 0);
	lstrcpy(szCLSID, TEXT("CLSID\\"));
	lstrcat(szCLSID, szID);

	RegDeleteKey(HKEY_CLASSES_ROOT, TEXT(GAME_CURVER));
	RegDeleteKey(HKEY_CLASSES_ROOT, TEXT(GAME_VCLSID));
	RegDeleteKey(HKEY_CLASSES_ROOT, TEXT(GAME_VPROGID));

	RegDeleteKey(HKEY_CLASSES_ROOT, TEXT(GAME_CLSID));
	RegDeleteKey(HKEY_CLASSES_ROOT, TEXT(GAME_PROGID));

	wsprintf(szTemp, TEXT("%s\\%s"), szCLSID, TEXT("ProgID"));
	RegDeleteKey(HKEY_CLASSES_ROOT, szTemp);

	wsprintf(szTemp, TEXT("%s\\%s"), szCLSID, TEXT("VersionIndependentProgID"));
	RegDeleteKey(HKEY_CLASSES_ROOT, szTemp);

	wsprintf(szTemp, TEXT("%s\\%s"), szCLSID, TEXT("NotInsertable"));
	RegDeleteKey(HKEY_CLASSES_ROOT, szTemp);

	wsprintf(szTemp, TEXT("%s\\%s"), szCLSID, TEXT("InprocServer32"));
	RegDeleteKey(HKEY_CLASSES_ROOT, szTemp);

	wsprintf(szTemp, TEXT("%s\\%s"), szCLSID, TEXT("Typelib"));
	RegDeleteKey(HKEY_CLASSES_ROOT, szTemp);

	RegDeleteKey(HKEY_CLASSES_ROOT, szCLSID);

	return(hr);
}

// FUNCTION: GAMEMD 0x006BB8E0
// DirectDrawWrap::DisposeOfStuff
void DirectDrawWrap::DisposeOfStuff(void)
{
	static bool surfaces_reset = false;

#if !defined(YR_X64_DX11)
	if (DirectDrawWrap::DoSmth) {
		FUN_004C19B0();
	}
#endif

	if (!surfaces_reset) {
		if (HiddenSurface) {
			delete HiddenSurface;
			HiddenSurface = NULL;
		}
		if (AlternateSurface) {
			delete AlternateSurface;
			AlternateSurface = NULL;
		}
		if (TileSurface) {
			delete TileSurface;
			TileSurface = NULL;
		}
		if (SidebarSurface) {
			delete SidebarSurface;
			SidebarSurface = NULL;
		}
		if (CompositeSurface) {
			delete CompositeSurface;
			CompositeSurface = NULL;
		}
		if (VisibleSurface) {
			delete VisibleSurface;
			VisibleSurface = NULL;
		}

		Reset_Video_Mode();

		surfaces_reset = true;
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void Trace_Startup(char const *stage, HRESULT result = S_OK)
{
	DWORD saved_error = GetLastError();
	if (YR::DebugLog::enabled) YR::DebugLog::Write("engine: %s (0x%08lX)",stage,static_cast<unsigned long>(result));
	char path[MAX_PATH];
	DWORD length = GetEnvironmentVariableA("YR_X64_STARTUP_TRACE", path, sizeof(path));
	if (length != 0 && length < sizeof(path)) {
		FILE *trace = NULL;
		if (fopen_s(&trace, path, "a") == 0) {
			fprintf(trace, "%s: 0x%08lX\n", stage, static_cast<unsigned long>(result));
			fclose(trace);
		}
	}
	SetLastError(saved_error);
}

static void Report_Startup_Exception(EXCEPTION_POINTERS *e_info)
{
	Exception_Handler(e_info && e_info->ExceptionRecord ? e_info->ExceptionRecord->ExceptionCode : 0, e_info);
}

LONG WINAPI Top_Level_Exception_Filter(EXCEPTION_POINTERS *e_info)
{
	GameExit::Abort(e_info, Report_Startup_Exception);
}
#else
// FUNCTION: GAMEMD 0x006BB990
LONG Top_Level_Exception_Filter(EXCEPTION_POINTERS *e_info)
{
	return(Exception_Handler(e_info->ExceptionRecord->ExceptionCode, e_info));
}
#endif

struct VirtualObject { virtual ~VirtualObject(); };
#include "bitfont.h"
#include "filesystem.h"
extern CCINIClass AIINI, UIMDINI, DAT_00887058, RA2MDINI;
#include "buff.h"
Buffer * DAT_00A83DB8;
HANDLE DAT_00B0BCE8;
DWORD DAT_00B0BCEC;
namespace Unsorted { HANDLE AppMutex; }
#include "stringtable.h"
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
namespace CopyProtection { void ShutDown(void); }
#endif
MixFileClass * DAT_00884E00;
MixFileClass * DAT_00884E04;
void Mono_Window_Shutdown(void);
void FUN_005F77F0(void);
void FUN_0060D440(void);
void Planning_Shutdown(void);
void FUN_0072AC40(void);
void FUN_00730970(void);
void Audio_Shutdown(void);

#include "_pk.h"
#include "ldprgmgr.h"
#include "misc.h"
#include "ramfile.h"
#include "revent.h"
#include "ship.h"
#include "winfix.h"
#include "wolopt.h"
#include <wchar.h>

void __cdecl FUN_004068E0(char const *, ...);
extern TiberianSunClassFactory TibSunFactory;
int DAT_00A8F784;
namespace Game { extern bool bDirect3DIsUseable; extern bool bVideoBackBuffer; }
int __fastcall Wide_Message_Box(HWND, wchar_t const *, wchar_t const *, UINT);
int __fastcall Audio_File_Init(int, int);
int __fastcall Audio_File_Record(char const *);
int __fastcall Audio_File_Open_Stream(char const *);
void Free_Game_Modes(void);
void __cdecl Prog_End(void);
void Emergency_Exit(void);
#define START_TEXT(label, line) StringTable::LoadString(label, 0, "D:\\ra2mdpost\\Startup.CPP", line)
const struct RegStruct {
	const GUID *clsid;
	const char *name;
} RegisterTheseDLLs[] = {
	{ &CLSID_BlowfishObject, "blowfish.dll" }
};

static void Init_Keys(void)
{
	FUN_004068E0("Init_Keys - declarations\n");
	RAMFileClass file((void *)Keys, strlen(Keys));
	INIClass ini;
	FUN_004068E0("Init_Keys - Load\n");
	ini.Load(file);
	FUN_004068E0("Init_Keys - Init fast key\n");
	FastKey = ini.Get_PKey(true);
}

extern "C" const CLSID CLSID_AirstrikeClass, CLSID_BombClass;
extern const CLSID CLSID_DiskLaserClass;
extern "C" const CLSID CLSID_SpawnManagerClass, CLSID_SlaveManagerClass, CLSID_CaptureManagerClass;
void SchemeLibrary_Destroy(void);
void Free_Mouse_Shapes(void);
void Net2Shutdown_Network(void);
void Free_Vocs(void);
extern DynamicVectorClass<MixFileClass *> ExpandMix;
extern DynamicVectorClass<MixFileClass *> ExpandSpeechMix;

static bool RegisterClasses(void)
{
	bool failed = false;
#ifndef NO_BLOWFISH_DLL
	for (int i = 0; i < ARRAY_SIZE(RegisterTheseDLLs); i++) {
		IUnknownPtr ptr;
		HRESULT result = ptr.CreateInstance(*RegisterTheseDLLs[i].clsid, NULL, CLSCTX_ALL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Create Blowfish COM instance", result);
#endif
		failed = FAILED(result);
		if (failed) {
			failed = false;
			HINSTANCE hModule = LoadLibrary(RegisterTheseDLLs[i].name);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Trace_Startup("Load Blowfish DLL", hModule ? S_OK : HRESULT_FROM_WIN32(GetLastError()));
#endif
			if (hModule != NULL) {
				FARPROC fprocDllReg = (FARPROC)GetProcAddress(hModule, "DllRegisterServer");
				if (!fprocDllReg || (fprocDllReg(), FAILED(ptr.CreateInstance(*RegisterTheseDLLs[i].clsid, NULL, CLSCTX_ALL)))) {
					failed = true;
				}
				FreeLibrary(hModule);
			} else {
				failed = true;
			}
		}
		if (failed) {
			break;
		}
		ptr.Release();
	}
#endif

	RegisterServer();

	DWORD dwRegister;
	IClassFactory *factory;

	#define REGISTER_CLASS(_class, _clsid) \
		{ \
			factory = new TClassFactory<_class>; \
			CoRegisterClassObject(_clsid, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &dwRegister); \
			RegisteredClasses.Add(dwRegister); \
		}

	#define REGISTER_FACT_CLASS(_class, _fact, _clsid) \
		{ \
			factory = _fact; \
			CoRegisterClassObject(_clsid, factory, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &dwRegister); \
			RegisteredClasses.Add(dwRegister); \
		}

	REGISTER_FACT_CLASS(TiberianSunClassFactory, &TibSunFactory, CLSID_TiberianSun);

	REGISTER_CLASS(CStreamClass, CLSID_CompressStream);
	REGISTER_CLASS(WaveClass, CLSID_WaveClass);
	REGISTER_CLASS(TerrainTypeClass, CLSID_TerrainTypeClass);
	REGISTER_CLASS(TerrainClass, CLSID_TerrainClass);
	REGISTER_CLASS(SuperWeaponTypeClass, CLSID_SuperWeaponTypeClass);
	REGISTER_CLASS(SuperClass, CLSID_SuperWeaponClass);
	REGISTER_CLASS(Tactical, CLSID_TacticalMapClass);
	REGISTER_CLASS(CellClass, CLSID_CellClass);
	REGISTER_CLASS(EMPulseClass, CLSID_EMPulseClass);
	REGISTER_CLASS(LightSourceClass, CLSID_LightSource);
	REGISTER_CLASS(SideClass, CLSID_SideClass);
	REGISTER_CLASS(TiberiumClass, CLSID_TiberiumClass);
	REGISTER_CLASS(TubeClass, CLSID_TubeClass);
	REGISTER_CLASS(CampaignClass, CLSID_CampaignClass);
	REGISTER_CLASS(BuildingLightClass, CLSID_BuildingLightClass);
	REGISTER_CLASS(WaypointPathClass, CLSID_WaypointPath);
	REGISTER_CLASS(TemporalClass, CLSID_TemporalClass);
	REGISTER_CLASS(AirstrikeClass, CLSID_AirstrikeClass);
	REGISTER_CLASS(SpawnManagerClass, CLSID_SpawnManagerClass);
	REGISTER_CLASS(SlaveManagerClass, CLSID_SlaveManagerClass);
	REGISTER_CLASS(CaptureManagerClass, CLSID_CaptureManagerClass);
	REGISTER_CLASS(DiskLaserClass, CLSID_DiskLaserClass);
	REGISTER_CLASS(ParasiteClass, CLSID_ParasiteClass);
	REGISTER_CLASS(BombClass, CLSID_BombClass);
	REGISTER_CLASS(RadSiteClass, CLSID_RadSiteClass);
	REGISTER_CLASS(TEventClass, CLSID_EventClass);
	REGISTER_CLASS(VoxelAnimTypeClass, CLSID_VoxelAnimTypeClass);
	REGISTER_CLASS(VoxelAnimClass, CLSID_VoxelAnimClass);
	REGISTER_CLASS(TActionClass, CLSID_ActionClass);
	REGISTER_CLASS(TriggerClass, CLSID_TriggerClass);
	REGISTER_CLASS(TriggerTypeClass, CLSID_TriggerTypeClass);
	REGISTER_CLASS(ScriptClass, CLSID_ScriptClass);
	REGISTER_CLASS(ScriptTypeClass, CLSID_ScriptTypeClass);
	REGISTER_CLASS(TagClass, CLSID_TagClass);
	REGISTER_CLASS(TagTypeClass, CLSID_TagTypeClass);
	REGISTER_CLASS(TeamClass, CLSID_TeamClass);
	REGISTER_CLASS(TeamTypeClass, CLSID_TeamTypeClass);
	REGISTER_CLASS(TaskForceClass, CLSID_TaskForceClass);
	REGISTER_CLASS(UnitTypeClass, CLSID_UnitTypeClass);
	REGISTER_CLASS(BuildingTypeClass, CLSID_BuildingTypeClass);
	REGISTER_CLASS(AircraftTypeClass, CLSID_AircraftTypeClass);
	REGISTER_CLASS(InfantryTypeClass, CLSID_InfantryTypeClass);
	REGISTER_CLASS(BulletTypeClass, CLSID_BulletTypeClass);
	REGISTER_CLASS(IsometricTileTypeClass, CLSID_IsometricTileTypeClass);
	REGISTER_CLASS(OverlayTypeClass, CLSID_OverlayTypeClass);
	REGISTER_CLASS(SmudgeTypeClass, CLSID_SmudgeTypeClass);
	REGISTER_CLASS(UnitClass, CLSID_UnitClass);
	REGISTER_CLASS(BuildingClass, CLSID_BuildingClass);
	REGISTER_CLASS(AircraftClass, CLSID_AircraftClass);
	REGISTER_CLASS(InfantryClass, CLSID_InfantryClass);
	REGISTER_CLASS(AnimClass, CLSID_AnimClass);
	REGISTER_CLASS(AnimTypeClass, CLSID_AnimTypeClass);
	REGISTER_CLASS(HouseTypeClass, CLSID_HouseTypeClass);
	REGISTER_CLASS(HouseClass, CLSID_HouseClass);
	REGISTER_CLASS(DriveLocomotionClass, CLSID_DriveLocomotion);
	REGISTER_CLASS(JumpjetLocomotionClass, CLSID_JumpjetLocomotion);
	REGISTER_CLASS(HoverLocomotionClass, CLSID_HoverLocomotion);
	REGISTER_CLASS(RocketLocomotionClass, LocomotionClass::CLSIDs::Rocket);
	REGISTER_CLASS(TunnelLocomotionClass, CLSID_TunnelLocomotion);
	REGISTER_CLASS(WalkLocomotionClass, CLSID_WalkLocomotion);
	REGISTER_CLASS(DropPodLocomotionClass, CLSID_BallisticLocomotion);
	REGISTER_CLASS(FlyLocomotionClass, CLSID_FlyerLocomotion);
	REGISTER_CLASS(TeleportLocomotionClass, CLSID_TeleportLocomotion);
	REGISTER_CLASS(MechLocomotionClass, CLSID_MechLocomotion);
	REGISTER_CLASS(ShipLocomotionClass, CLSID_ShipLocomotion);
	REGISTER_CLASS(BulletClass, CLSID_BulletClass);
	REGISTER_CLASS(FactoryClass, CLSID_FactoryClass);
	REGISTER_CLASS(WarheadTypeClass, CLSID_WarheadTypeClass);
	REGISTER_CLASS(WeaponTypeClass, CLSID_WeaponTypeClass);
	REGISTER_CLASS(ParticleClass, CLSID_ParticleClass);
	REGISTER_CLASS(ParticleTypeClass, CLSID_ParticleTypeClass);
	REGISTER_CLASS(ParticleSystemClass, CLSID_ParticleSystemClass);
	REGISTER_CLASS(ParticleSystemTypeClass, CLSID_ParticleSystemTypeClass);
	REGISTER_CLASS(AITriggerTypeClass, CLSID_AITriggerTypeClass);
	REGISTER_CLASS(NeuronClass, CLSID_NeuronClass);
	REGISTER_CLASS(FoggedObjectClass, CLSID_FoggedObjectClass);
	REGISTER_CLASS(AlphaShapeClass, CLSID_AlphaShapeClass);

	RegisterActiveObject((IUnknown *)&ApplicationInstance, CLSID_TiberianSun, ACTIVEOBJECT_WEAK, &DAT_00B0BCEC);

	if (failed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The string table is loaded only after this initialization succeeds.
		MessageBoxA(NULL, "Unable to initialize the encryption component (Blowfish).\n"
			"This game build requires native 64-bit Blowfish support.",
			"Red Alert 2: Yuri's Revenge - x64 startup", MB_OK | MB_ICONERROR);
#else
		Wide_Message_Box(NULL, START_TEXT("TXT_PREPARECOM_FAILED", 0x652), START_TEXT("TXT_SHORT_TITLE", 0x652), MB_ICONEXCLAMATION);
#endif
	}

	return(failed);
}

static void Read_Setup_Options(RawFileClass *config_file)
{
	RA2MDINI.Load(*config_file, false, false);
	Game::bVideoBackBuffer = RA2MDINI.Get_Bool("Video", "VideoBackBuffer", true);
	Debug_IngameModeChange = RA2MDINI.Get_Bool("Video", "AllowModeToggle", false);
	Options.ScreenWidth = RA2MDINI.Get_Int("Video", "ScreenWidth", Options.ScreenWidth);
	Options.ScreenHeight = RA2MDINI.Get_Int("Video", "ScreenHeight", Options.ScreenHeight);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The sidebar surface is allocated before the full options load.
	Options.SidebarScale = RA2MDINI.Get_Int("Video", "SidebarScale", Options.SidebarScale);
#endif
	int socket = RA2MDINI.Get_Int("Network", "Socket", 0);
	if (socket > 0) {
		socket += 0x4000;
		if (socket >= 0x4000 && socket < 0x8000) {
			Ipx.Set_Socket(socket);
		}
	}
	char netbuf[INIClass::MAX_LINE_LENGTH];
	memset(netbuf, 0, sizeof(netbuf));
	char *netptr = netbuf;
	bool found = RA2MDINI.Get_String("Network", "DestNet", 0, netbuf, sizeof(netbuf)) != 0;
	if (found && netptr != NULL && strlen(netbuf)) {
		NetNumType net;
		NetNodeType node;
		int i = 0;
		char *p = strtok(netbuf, ".");
		int x;
		while (p) {
			sscanf(p, "%x", &x);
			if (i < 4) {
				net[i] = (char)x;
			} else {
				node[i - 4] = (char)x;
			}
			i++;
			p = strtok(NULL, ".");
		}
		if (i >= 4) {
			Session.IsBridge = 1;
			memset(node, 0xff, 6);
			Session.BridgeNet = IPXAddressClass(net, node, 0);
		}
	}
}

extern int SidebarWidth;
namespace Powerups { extern bool Naval[19]; }
int Get_Performance_Profile(void);
extern "C" void __cdecl set_control_word(void);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
namespace CopyProtection { bool IsLauncherRunning(void); bool NotifyLauncher(void); }
#endif
void __cdecl Start_Mouse_Thread(void);
void __fastcall Mono_Window_Init(HINSTANCE, HWND, bool);
void Planning_Reset(void);
void FUN_0052CB80(void);
int FUN_004C1600(void);
int FUN_004C16A0(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void Audio_File_Shutdown(void);
static bool Startup_Ole_Initialized = false;

// Only claim the output directory after reading the player profile.
// Keep the first bootstrap diagnostics until -LOG can open the actual log.
static char EarlyExtensionLog[4][256];
static unsigned EarlyExtensionCount;

static void __cdecl Log_Native_Extension(void *, const char * message)
{
	if (AresDebug::Logging && !YR::DebugLog::enabled && EarlyExtensionCount < 4)
		strncpy_s(EarlyExtensionLog[EarlyExtensionCount++], message, _TRUNCATE);
	Trace_Startup(message);
	OutputDebugStringA(message);
	OutputDebugStringA("\n");
}

static int32_t __cdecl Publish_Game_Services(const YR_ServicesV1* registry)
{
	return registry->publish(registry->context, YR_RENDER_DEVICE_SERVICE, 1,
        GameExtensions::Rendering::Device(), sizeof(YR_RenderDeviceV1)) ||
        registry->publish(registry->context, YR_RENDER_PASS_SERVICE, 1,
            GameExtensions::Rendering::Passes(), sizeof(YR_RenderPassV1)) ||
        registry->publish(registry->context, YR_TECHNO_READER_SERVICE, 1,
		GameExtensions::TechnoRefs::Reader(), sizeof(YR_TechnoReaderV1)) ||
		registry->publish(registry->context, YR_INI_KEYS_SERVICE, 1,
			GameExtensions::IniKeys(), sizeof(YR_IniKeysV1)) ||
		registry->publish(registry->context, YR_EFFECT_COMMANDS_SERVICE, 1,
			GameExtensions::SimulationBridge::Effects(), sizeof(YR_EffectCommandsV1)) ||
		registry->publish(registry->context, YR_SCENARIO_VARIABLES_SERVICE, 1,
			GameExtensions::SimulationBridge::Variables(), sizeof(YR_ScenarioUpsertV1)) ||
		registry->publish(registry->context, YR_MODULES_SERVICE, 1,
            GameExtensions::Modules::Service(), sizeof(YR_ModulesV1)) ||
        registry->publish(registry->context, YR_MODULE_SYNC_SERVICE, 1,
            GameExtensions::Modules::SyncService(), sizeof(YR_ModuleSyncV1)) ||
        registry->publish(registry->context, YR_DICTIONARY_SERVICE, 1,
            GameExtensions::Modules::Dictionary(), sizeof(YR_DictionaryV1)) ||
        registry->publish(registry->context, YR_REFERENCES_SERVICE, 1,
            GameExtensions::References::Service(), sizeof(YR_ReferencesV1)) ||
        registry->publish(registry->context, YR_ACTIONS_SERVICE, 1,
            GameExtensions::Modules::Actions(), GameExtensions::Modules::Actions()->struct_size) ||
        registry->publish(registry->context, YR_SPACE_SERVICE, 1,
            GameExtensions::Modules::SpaceService(), sizeof(YR_SpaceV1)) ||
        registry->publish(registry->context, YR_WORLD_SERVICE, 1,
            GameExtensions::Modules::World(), sizeof(YR_WorldV1)) ||
        registry->publish(registry->context,YR_STANCE_SERVICE,1,
            GameExtensions::Battle::StanceService(),sizeof(YR_StanceV1)) ||
        registry->publish(registry->context, YR_B_EVENTS_SERVICE, 1,
            GameExtensions::Battle::Service(), sizeof(YR_BEventsV1)) ||
        registry->publish(registry->context, YR_B_OPERATIONS_SERVICE, 1,
            GameExtensions::Battle::Operations(), GameExtensions::Battle::Operations()->struct_size) ||
        registry->publish(registry->context,YR_BOUNCE_SERVICE,1,
            GameExtensions::Battle::BounceService(),sizeof(YR_BBounceV1)) ||
        registry->publish(registry->context, YR_SIMULATION_SERVICE, 1,
			GameExtensions::SimulationBridge::Service(), sizeof(YR_SimulationV1));
}

static bool Game_Extension_Lifecycle(GameExtensions::Module::Stage stage) noexcept
{
    return GameExtensions::Rendering::Lifecycle(stage) && GameExtensions::Modules::Lifecycle(stage);
}

static GameExtensions::Module Game_Extension(Log_Native_Extension, nullptr, Publish_Game_Services, GameExtensions::CheckControlSkin,
	GameExtensions::SimulationBridge::WatchLocal, Game_Extension_Lifecycle);

GameExtensions::Module& GameExtensions::GameModule()
{
	return Game_Extension;
}

void GameExtensions::After_Logic(uint32_t frame)
{
	Game_Extension.After_Logic(frame);
}

static int Main_Game_With_Extension(int argc, char * argv[])
{
	Game_Extension.Load_Configured();
	return Main_Game(argc, argv);
}

static int Finish_Startup(int exit_status)
{
	// The same cleanup is registered for startup paths that call exit().
	if (!Startup_Ole_Initialized) return exit_status;
	Startup_Ole_Initialized = false;

	ReadyToQuit = 1;
	GameActive = false;
	GameExtensions::ResetUI();
	GameExtensions::LooseAssets::resolve=nullptr;
	GameExtensions::LooseAssets::Publish();
	Game_Extension.Stop();
	if (!Stop_Mouse_Polling()) {
		YR::DebugLog::Message("Mouse polling did not stop during shutdown.\n");
		GameExit::Terminate(ERROR_TIMEOUT);
	}
	if (MouseCursor) MouseCursor->Release_Mouse();
	Audio_File_Shutdown();
	Theme.Free_Themes();
	Audio_Shutdown();
#if defined(YR_X64_DX11)
	YR::Display::Stop_Game_Display();
#endif
	// All display work was detached and drained above. Simulation batches
	// finish at their owning call site. Only final process shutdown retires
	// the pool, never a scenario transition or a device reset.
	YR::ECS::ShutdownParallelWork();
	if (YR::DebugLog::enabled && YR::ECS::SimulationConfigured()) {
		const auto report = [](const char* name, const YR::ECS::WorkTotals& work) {
			YR::DebugLog::Write("ecs-work: group=%s limit=%u batches=%llu submissions=%llu assisted=%llu items=%llu offloaded=%llu",
				name, YR::Workers::SimulationLimit(), work.batches, work.submissions,
				work.assisted, work.items, work.offloaded);
		};
		report("navigation", YR::ECS::navigationWork);
		report("assault", YR::ECS::assaultWork);
		report("fog", YR::ECS::fogWork);
		report("shroud", YR::ECS::shroudWork);
	}
	if (!YR::Workers::ShutdownWorkers())
		YR::DebugLog::Message("Worker shutdown deferred due to outstanding work handles.\n");
	if (!GameExit::Close_Window(MainWindow, ReadyToQuit)) exit_status = EXIT_FAILURE;

	Free_Game_Modes();
	if (dwRegisterMap != -1) {
		RevokeActiveObject(dwRegisterMap, NULL);
		dwRegisterMap = -1;
	}
	Prog_End();
	CoDisconnectObject((LPUNKNOWN)&ApplicationInstance, 0);
	OleUninitialize();
	return exit_status;
}

static void __cdecl Finish_Startup_At_Exit(void)
{
	Finish_Startup(EXIT_SUCCESS);
}

#endif
// FUNCTION: GAMEMD 0x006BB9A0
int CALLBACK WinMain(HINSTANCE instance, HINSTANCE, char *command_line, int command_show)
{
	int argc;
	char *argv[20];
	char path_to_exe[132];
	wchar_t buffer[512];
	ProgramInstance = instance;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Trace_Startup("WinMain");
	MainThread = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(GetCurrentThreadId()));
#else
	MainThread = (HANDLE)GetCurrentThreadId();
#endif
	FUN_004068E0("%d-%d\n", 1660, sizeof(CrateData));
	FUN_004068E0("%d-%d\n", 1661, sizeof(CrateShares));
	FUN_004068E0("%d-%d\n", 1662, sizeof(CrateAnims));
	FUN_004068E0("%d-%d\n", 1663, sizeof(Powerups::Naval));
	FUN_004068E0("%d-%d\n", 1664, sizeof(Tactical));
	FUN_004068E0("%d-%d\n", 1665, sizeof(AircraftClass));
	FUN_004068E0("%d-%d\n", 1666, sizeof(AircraftTypeClass));
	FUN_004068E0("%d-%d\n", 1667, sizeof(AITriggerTypeClass));
	FUN_004068E0("%d-%d\n", 1668, sizeof(AnimClass));
	FUN_004068E0("%d-%d\n", 1669, sizeof(AnimTypeClass));
	FUN_004068E0("%d-%d\n", 1670, sizeof(BaseClass));
	FUN_004068E0("%d-%d\n", 1671, sizeof(BuildingClass));
	FUN_004068E0("%d-%d\n", 1672, sizeof(BuildingTypeClass));
	FUN_004068E0("%d-%d\n", 1673, sizeof(BulletClass));
	FUN_004068E0("%d-%d\n", 1674, sizeof(BulletTypeClass));
	FUN_004068E0("%d-%d\n", 1675, sizeof(CellClass));
	FUN_004068E0("%d-%d\n", 1676, sizeof(FactoryClass));
	FUN_004068E0("%d-%d\n", 1677, sizeof(HouseClass));
	FUN_004068E0("%d-%d\n", 1678, sizeof(HouseTypeClass));
	FUN_004068E0("%d-%d\n", 1679, sizeof(InfantryClass));
	FUN_004068E0("%d-%d\n", 1680, sizeof(InfantryTypeClass));
	FUN_004068E0("%d-%d\n", 1681, sizeof(LayerClass));
	FUN_004068E0("%d-%d\n", 1682, sizeof(MouseClass));
	FUN_004068E0("%d-%d\n", 1683, sizeof(Tactical));
	FUN_004068E0("%d-%d\n", 1684, sizeof(OverlayClass));
	FUN_004068E0("%d-%d\n", 1685, sizeof(OverlayTypeClass));
	FUN_004068E0("%d-%d\n", 1686, sizeof(SmudgeClass));
	FUN_004068E0("%d-%d\n", 1687, sizeof(SmudgeTypeClass));
	FUN_004068E0("%d-%d\n", 1688, sizeof(TaskForceClass));
	FUN_004068E0("%d-%d\n", 1689, sizeof(TeamClass));
	FUN_004068E0("%d-%d\n", 1690, sizeof(TeamTypeClass));
	FUN_004068E0("%d-%d\n", 1691, sizeof(TerrainClass));
	FUN_004068E0("%d-%d\n", 1692, sizeof(TerrainTypeClass));
	FUN_004068E0("%d-%d\n", 1693, sizeof(TriggerClass));
	FUN_004068E0("%d-%d\n", 1694, sizeof(TriggerTypeClass));
	FUN_004068E0("%d-%d\n", 1695, sizeof(TagTypeClass));
	FUN_004068E0("%d-%d\n", 1696, sizeof(TagClass));
	FUN_004068E0("%d-%d\n", 1697, sizeof(UnitClass));
	FUN_004068E0("%d-%d\n", 1698, sizeof(UnitTypeClass));
	FUN_004068E0("%d-%d\n", 1699, sizeof(ScenarioClass));
	FUN_004068E0("%d-%d\n", 1700, sizeof(SuperWeaponTypeClass));
	FUN_004068E0("%d-%d\n", 1701, sizeof(SuperClass));
	FUN_004068E0("%d-%d\n", 1702, sizeof(Ground));
	FUN_004068E0("%d-%d\n", 1703, sizeof(RulesClass));
	FUN_004068E0("%d-%d\n", 1704, sizeof(MissionControl));
	FUN_004068E0("%d-%d\n", 1705, 1);
	FUN_004068E0("%d-%d\n", 1706, sizeof(TechnoClass));
	FUN_004068E0("%d-%d\n", 1707, sizeof(RadioClass));
	FUN_004068E0("%d-%d\n", 1708, sizeof(MissionClass));
	FUN_004068E0("%d-%d\n", 1709, 8);
	FUN_004068E0("%d-%d\n", 1710, sizeof(StageClass));
	FUN_004068E0("%d-%d\n", 1711, 4);
	FUN_004068E0("%d-%d\n", 1712, 8);
	FUN_004068E0("%d-%d\n", 1713, sizeof(StorageClass));
	FUN_004068E0("%d-%d\n", 1714, sizeof(DelayTimerClass));
	FUN_004068E0("%d-%d\n", 1715, sizeof(FacingClass));
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (!CopyProtection::IsLauncherRunning()) {
		FUN_004068E0("Launcher not running....Bail!\n");
		return(EXIT_SUCCESS);
	}
	Unsorted::AppMutex = ::CreateMutex(NULL, FALSE, "29e3bb2a-2f36-11d3-a72c-0090272fa661");
	if (::GetLastError() == ERROR_ALREADY_EXISTS) {
		HWND main_wnd = ::FindWindow("29e3bb2a-2f36-11d3-a72c-0090272fa661", NULL);
		if (main_wnd != NULL) {
			::SetForegroundWindow(main_wnd);
			::ShowWindow(main_wnd, SW_RESTORE);
		}
		if (Unsorted::AppMutex != NULL) {
			CloseHandle(Unsorted::AppMutex);
			Unsorted::AppMutex = NULL;
		}
		FUN_004068E0("TibSun is already running...Bail!\n");
		return(EXIT_SUCCESS);
	} else {
		FUN_004068E0("Create AppMutex okay.\n");
		do {
			DAT_00B0BCE8 = ::OpenMutex(MUTEX_ALL_ACCESS, FALSE, "01AF9993-3492-11d3-8F6F-0060089C05B1");
			if (DAT_00B0BCE8 != NULL) {
				FUN_004068E0("Waiting for Autoplay to quit!\n");
				if (::WaitForSingleObject(DAT_00B0BCE8, 30000) == WAIT_FAILED) {
					FUN_004068E0("Failed waiting for AutoPlayMutex\n");
					::CloseHandle(DAT_00B0BCE8);
					DAT_00B0BCE8 = NULL;
				}
			}
			if (DAT_00B0BCE8 == NULL) {
				DAT_00B0BCE8 = CreateMutex(NULL, FALSE, "01AF9993-3492-11d3-8F6F-0060089C05B1");
				if (GetLastError() == ERROR_ALREADY_EXISTS) {
					CloseHandle(DAT_00B0BCE8);
					DAT_00B0BCE8 = NULL;
					Sleep(2500);
				} else {
					FUN_004068E0("Create AutoPlayMutex.\n");
				}
			}
		} while (DAT_00B0BCE8 == NULL);
		FUN_004068E0("Got AutoPlayMutex okay.\n");
	}
#endif
	_controlfp(_RC_CHOP, MCW_RC);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::RestoreSimulationFP();
#endif
	set_control_word();
	GetModuleFileName(instance, &path_to_exe[0], sizeof(path_to_exe));
	argc = 1;
	argv[0] = &path_to_exe[0];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	std::string args[ARRAY_SIZE(argv)];
	argc = YR::Spawn::WindowArguments(GetCommandLineW(),argv,args,YR::Spawn::explicitIcon);
	if (!argc) return EXIT_FAILURE;
#else
	char *token = strtok(command_line, " ");
	while (argc < ARRAY_SIZE(argv) && token != NULL) {
		argv[argc++] = strtrim(token);
		token = strtok(NULL, " ");
	}
#endif
	char drive[_MAX_DRIVE];
	char path[_MAX_PATH];
	char dir[_MAX_DIR];
	_splitpath(argv[0], drive, dir, NULL, NULL);
	_makepath(path, drive, dir, NULL, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	wchar_t game_dir[MAX_PATH];
	const DWORD game_dir_length = GetEnvironmentVariableW(L"YR_X64_GAME_DIR", game_dir, ARRAYSIZE(game_dir));
	if (game_dir_length != 0) {
		if (game_dir_length >= ARRAYSIZE(game_dir) || !SetCurrentDirectoryW(game_dir)) {
			MessageBoxW(nullptr, L"Cannot open the game directory specified by YR_X64_GAME_DIR.",
				L"Yuri's Revenge x64", MB_ICONERROR);
			return EXIT_FAILURE;
		}
		Trace_Startup("Configured game directory selected");
	} else
#endif
	SetCurrentDirectory(path);
	int retval = EXIT_FAILURE;
	if (Parse_Command_Line(argc, argv)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!NoExceptionHandler) {
			ExceptionReport::RememberGameDirectory();
			GameExit::Prepare_Thread();
			SetUnhandledExceptionFilter(Top_Level_Exception_Filter);
		}
#endif
		HRESULT result;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR_BootstrapNamesV1 names{};
		Game_Extension.Prepare_Startup(names);
		if (!YR::Files::startup.Configure(names))
			Log_Native_Extension(nullptr, "Conflicting or invalid startup file names. Using engine defaults.");
		RawFileClass *cfile = new RawFileClass(YR::Files::Settings());
#else
		RawFileClass *cfile = new RawFileClass("RA2MD.INI");
#endif
		Read_Setup_Options(cfile);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Resolve the actual game directory and -SPAWN before consulting
		// the client's profile. Claim the instance before creating the window.
		auto& preferences = YR::Spawn::clientOptions;
		preferences = YR::Spawn::ClientOptions::Read(YR::Spawn::Enabled(),
			Options.ScreenWidth, Options.ScreenHeight, YR::Spawn::commandLineWindowed);
		WindowedMode = preferences.windowed;
		YR::Spawn::secondaryInstance = !YR::Spawn::gameOutputs.Claim();
		const auto claim = YR::Spawn::secondaryInstance && !preferences.skipCreateAppMutex
			? YR::Spawn::InstanceResult::AlreadyRunning
			: YR::Spawn::ClaimInstance(preferences.skipCreateAppMutex,
			Unsorted::AppMutex, DAT_00B0BCE8, L"29e3bb2a-2f36-11d3-a72c-0090272fa661",
			L"01AF9993-3492-11d3-8F6F-0060089C05B1");
		if (claim != YR::Spawn::InstanceResult::Ready) {
			delete cfile;
			if (claim == YR::Spawn::InstanceResult::AlreadyRunning) {
				if (HWND window = FindWindowW(L"Yuri's Revenge", nullptr)) {
					if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
					SetForegroundWindow(window);
				}
				return EXIT_SUCCESS;
			}
			Trace_Startup("Cannot create application mutex", E_FAIL);
			return EXIT_FAILURE;
		}
		if (AresDebug::Logging) {
			if (YR::DebugLog::Start()) {
				YR::DebugLog::Write("startup: build=%s %s spawn=%d resolution=%dx%d frame_cost=on",
					__DATE__, __TIME__, int(YR::Spawn::Enabled()), Options.ScreenWidth, Options.ScreenHeight);
				for (unsigned i = 0; i < EarlyExtensionCount; ++i)
					YR::DebugLog::Write("bootstrap: %s", EarlyExtensionLog[i]);
				if (names.struct_size)
					YR::DebugLog::Write("bootstrap: settings=%s suffix=%s fallback=%d expand=%s",
						YR::Files::Settings(), YR::Files::startup.suffix, int(YR::Files::startup.fallback),
						YR::Files::startup.Get(YR_NAME_EXPAND));
			} else {
				AresDebug::Logging = false;
				MessageBoxW(nullptr,L"Cannot create or archive Debug\\debug.log. Logging disabled.",
					L"Yuri's Revenge x64", MB_ICONWARNING);
			}
		}
		if (!YR::Spawn::ApplyAffinity(preferences.singleProcAffinity))
			Trace_Startup("SingleProcAffinity unavailable; keeping the current CPU mask", E_FAIL);
		char simdMode[32] = "Auto";
		RA2MDINI.Get_String("Performance", "SIMD", "Auto", simdMode, sizeof(simdMode));
		const auto simd = YR::Simd::Initialize(simdMode);
		if (AresDebug::Logging)
			YR::DebugLog::Write("SIMD: depth(row/large)=%s/%s alpha(row/large)=%s/%s tint=%s blend=%s shroud=%s fog=%s copy8=%s copy16=%s glyph=%s changes=%s match(row/large)=%s/%s shadow=%s",
				simd.depthRow, simd.depthLarge, simd.alphaRow, simd.alphaLarge,
				simd.tint, simd.blend, simd.replace, simd.darken, simd.copy8, simd.copy16, simd.glyph, simd.changes,
				simd.matchRow, simd.matchLarge, simd.shadow);
#endif
		Keyboard = new KeyboardClass();
		if (Disk_Space_Available() < INIT_FREE_DISK_SPACE) {
			swprintf(buffer, START_TEXT("TXT_CRITICALLY_LOW", 0x78b), INIT_FREE_DISK_SPACE / (1024 * 1024));
			int reply = Wide_Message_Box(NULL, buffer, START_TEXT("TXT_SHORT_TITLE", 0x78c), MB_ICONQUESTION | MB_YESNO);
			if (reply == IDNO) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				delete cfile;
				delete Keyboard;
				Keyboard = NULL;
#else
				OleUninitialize();
#endif
				return(EXIT_FAILURE);
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(OleInitialize(NULL))) {
			delete cfile;
			delete Keyboard;
			Keyboard = NULL;
			return EXIT_FAILURE;
		}
		Startup_Ole_Initialized = true;
#else
		OleInitialize(NULL);
#endif
		if (RegisterClasses()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Trace_Startup("COM initialization failed", E_FAIL);
#endif
			exit(EXIT_FAILURE);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("COM initialized");
#endif
		FUN_004068E0("Init Encryption Keys.\n");
		Init_Keys();
		DiskID cur_cd = CD::Get_Required_Disk();
		CD::Set_Required_Disk(DISK_LOCAL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		extern void Load_Modern_Expansion_Mixfiles();
		Load_Modern_Expansion_Mixfiles();
		DAT_00884E04 = new MixFileClass(YR::Spawn::ReadName(YR_NAME_LANGUAGE_MIX), &FastKey);
#else
		DAT_00884E04 = new MixFileClass("LANGMD.MIX", &FastKey);
#endif
		DAT_00884E00 = new MixFileClass("LANGUAGE.MIX", &FastKey);
		CD::Set_Required_Disk(cur_cd);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Language MIX setup returned");
		YR::ECS::BindParallelLifetime();
#if defined(YR_X64_DX11)
		YR::Display::Bind_Preparation_Lifetime();
#endif
		atexit(Finish_Startup_At_Exit);
#else
		atexit(Prog_End);
#endif
		Start_Mouse_Thread();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* stringTable = YR::Spawn::ReadName(YR_NAME_STRING_TABLE);
		if (names.struct_size && YR::DebugLog::enabled)
			YR::DebugLog::Write("bootstrap: string table=%s", stringTable);
		if (!StringTable::LoadFile(YR::Files::startup.Has(YR_NAME_STRING_TABLE) ? stringTable : "ra2md.str")) {
#else
		if (!StringTable::LoadFile("ra2md.str")) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Trace_Startup("String table initialization failed", E_FAIL);
			if (YR::Files::startup.Has(YR_NAME_STRING_TABLE)) {
				char error[192];
				sprintf_s(error, "Unable to initialize '%s'. Check the language files and configured file names.", stringTable);
				MessageBoxA(nullptr, error, "Yuri's Revenge x64", MB_ICONERROR);
			} else
#endif
			MessageBoxA(NULL, "Unable to initialize 'ra2.csf', please reinstall Red Alert.\nKeine Initialisierung von 'ra2.csf' m\xf6glich. Bitte installieren Sie Red Alert erneut.\nInitialisation de 'ra2.csf' impossible. Veuillez r\xe9installer Red Alert.", "Red Alert 2", MB_ICONERROR);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			delete cfile;
			return Finish_Startup(EXIT_FAILURE);
#else
			return(EXIT_SUCCESS);
#endif
		}
		if (!Init_Language_Resources(true)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			delete cfile;
			return Finish_Startup(EXIT_FAILURE);
#else
			return(EXIT_SUCCESS);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Language initialized");
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (!GetSystemMetrics(SM_MOUSEPRESENT) || !GetSystemMetrics(SM_CMOUSEBUTTONS)) {
			Wide_Message_Box(NULL, START_TEXT("TXT_MOUSE_REQUIRED", 0x7cf), START_TEXT("TXT_SHORT_TITLE", 0x7cf), MB_ICONERROR);
			exit(EXIT_FAILURE);
		}
#endif
		if (GetDllVersion("comctl32.dll") < PACKVERSION(4, 70)) {
			swprintf(buffer, START_TEXT("TXT_DLL_INVALID", 0x7d9), "comctl32.dll", 4, 70, "comctl32.dll");
			Wide_Message_Box(NULL, buffer, START_TEXT("TXT_SHORT_TITLE", 0x7da), MB_ICONERROR);
			exit(EXIT_FAILURE);
		}
		RegisterActiveObject((IUnknown *)&Map, CLSID_TiberianSun, ACTIVEOBJECT_WEAK, &dwRegisterMap);
		if (Options.ScreenWidth == -1 || Options.ScreenHeight == -1) {
			if (WinVersion.Is_WinNTx() || GetVideoMemory() > 0x200000) {
				Options.ScreenWidth = 800;
				Options.ScreenHeight = 600;
			} else {
				Options.ScreenWidth = 640;
				Options.ScreenHeight = 480;
			}
		}
		BOOL video_success = FALSE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The client never enters the shell. Center the HWND at the final size
		// before ShowWindow; keep the logical movie/load surfaces independent.
		const bool directWindow = YR::Spawn::Enabled() && WindowedMode &&
			Options.ScreenWidth >= 640 && Options.ScreenHeight >= 480;
		Create_Main_Window(instance, command_show,
			directWindow ? Options.ScreenWidth : (Debug_IngameModeChange ? 640 : Options.ShellWidth),
			directWindow ? Options.ScreenHeight : (Debug_IngameModeChange ? 480 : Options.ShellHeight));
		if (!MainWindow) {
			delete cfile;
			return Finish_Startup(EXIT_FAILURE);
		}
		Trace_Startup("Main window created");
#endif
		if (Debug_IngameModeChange) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			Create_Main_Window(instance, command_show, 640, 480);
#endif
			Prep_Direct_Draw();
			if (WindowedMode) {
				Rect rect(0, 0, 640, 480);
				VisibleRect = rect;
				VideoModeWidth = VisibleRect.Width;
				VideoModeHeight = VisibleRect.Height;
				VideoModeBitsPerPixel = HicolorFlag ? 16 : 8;
			} else {
				video_success = Set_Video_Mode(MainWindow, 640, 480, HicolorFlag ? 16 : 8);
				Rect rect(0, 0, 640, 480);
				VisibleRect = rect;
				if (!video_success) {
					Destroy_Direct_Draw();
					Wide_Message_Box(MainWindow, START_TEXT("TXT_VIDEO_ERROR", 0x86f), START_TEXT("TXT_SHORT_TITLE", 0x870), MB_ICONWARNING);
					exit(EXIT_FAILURE);
				}
			}
		} else {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			Create_Main_Window(instance, command_show, Options.ShellWidth, Options.ShellHeight);
#endif
			Prep_Direct_Draw();
			if (WindowedMode) {
				Rect rect(0, 0, Options.ShellWidth, Options.ShellHeight);
				VisibleRect = rect;
				VideoModeWidth = Options.ShellWidth;
				VideoModeHeight = Options.ShellHeight;
				VideoModeBitsPerPixel = HicolorFlag ? 16 : 8;
			} else {
				video_success = Set_Video_Mode(MainWindow, Options.ShellWidth, Options.ShellHeight, HicolorFlag ? 16 : 8);
				Rect rect(0, 0, Options.ShellWidth, Options.ShellHeight);
				VisibleRect = rect;
				if (!video_success) {
					if (Options.ScreenWidth != 640 || Options.ScreenHeight != 480) {
						Options.ScreenWidth = 640;
						Options.ScreenHeight = 480;
						video_success = Set_Video_Mode(MainWindow, Options.ScreenWidth, Options.ScreenHeight, HicolorFlag ? 16 : 8);
						Rect rect(0, 0, Options.ScreenWidth, Options.ScreenHeight);
						VisibleRect = rect;
					}
					if (!video_success) {
						Destroy_Direct_Draw();
						Wide_Message_Box(MainWindow, START_TEXT("TXT_VIDEO_ERROR", 0x8a7), START_TEXT("TXT_SHORT_TITLE", 0x8a8), MB_ICONWARNING);
						exit(EXIT_FAILURE);
					}
				}
			}
		}
		if (DAT_00A8F784 && Audio_File_Init(1000, 102400)) {
			if (DAT_00A8F784 == 1) {
				Audio_File_Record("session.ipb");
			} else if (DAT_00A8F784 == 2) {
				Audio_File_Open_Stream("session.ipb");
			}
		}
		VisibleSurface = DSurface::Create_Primary();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Primary surface created", VisibleSurface ? S_OK : E_FAIL);
		int bpp = VisibleSurface ? VisibleSurface->Bytes_Per_Pixel() : 0;
#else
		int bpp = VisibleSurface->Bytes_Per_Pixel();
#endif
		HicolorFlag = bpp == 2;
		if (!HicolorFlag) {
			Wide_Message_Box(MainWindow, START_TEXT("TXT_INVALIDMODE", 0x8c5), START_TEXT("TXT_SHORT_TITLE", 0x8c5), MB_ICONEXCLAMATION);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			delete cfile;
			return Finish_Startup(EXIT_FAILURE);
#else
			Emergency_Exit();
#endif
		}
#if defined(YR_X64_DX11)
		const HRESULT display_result = YR::Display::Start_Game_Display(MainWindow,
			VisibleSurface->Get_Width(), VisibleSurface->Get_Height(), YR::Display::Video_Renderer(RA2MDINI), Read_Window_Frame);
		YR::RestoreSimulationFP();
		Trace_Startup("Game display attached", display_result);
		if (FAILED(display_result)) {
			Wide_Message_Box(MainWindow, START_TEXT("TXT_VIDEO_ERROR", 0x8a7),
				START_TEXT("TXT_SHORT_TITLE", 0x8a8), MB_ICONWARNING);
			delete cfile;
			return Finish_Startup(EXIT_FAILURE);
		}
		YR::Display::Prepare_Game_Colors(YR::Display::Video_Color_Override(RA2MDINI));
#endif
		for (;;) {
			Windows_Message_Handler();
			if (GameInFocus) {
				break;
			}
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (!CopyProtection::NotifyLauncher()) {
			FUN_004068E0("Failed to notify launcher\n");
			exit(EXIT_FAILURE);
		}
#endif
		for (;;) {
			Windows_Message_Handler();
			if (GameInFocus) {
				break;
			}
		}
		SurfacesRestored = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) {
			VideoModeBitsPerPixel = 16;
			DirectDrawWrap::DoSmth = false;
		}
#endif
		if (!WindowedMode) {
			VisibleSurface->Fill(0);
		}
		Mono_Window_Init(ProgramInstance, MainWindow, WindowedMode);
		Planning_Reset();
		FUN_0052CB80();
#if defined(YR_X64_DX11)
		Game::bDirect3DIsUseable = false;
#else
		if (DirectDrawWrap::DoSmth) {
			if ((result = FUN_004C1600()) != DD_OK) {
				FUN_004C19B0();
				DirectDrawWrap::DoSmth = false;
				Game::bDirect3DIsUseable = false;
			}
		} else {
			Game::bDirect3DIsUseable = false;
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Display::Apply_Sidebar_Scale(Options.SidebarScale, VisibleRect.Width, VisibleRect.Height);
		const int sidebar_screen_width = YR::Display::Sidebar_Screen_Width();
		const int sidebar_virtual_height = YR::Display::Sidebar_Virtual_Height(VisibleRect.Height);
#else
		const int sidebar_screen_width = SidebarWidth;
		const int sidebar_virtual_height = VisibleRect.Height;
#endif
		Allocate_Surfaces(VisibleRect,
			Rect(0, 0, VisibleRect.Width - sidebar_screen_width, VisibleRect.Height),
			Rect(0, 0, VisibleRect.Width - sidebar_screen_width, VisibleRect.Height),
			Rect(0, 0, SidebarWidth, sidebar_virtual_height), false);
#if !defined(YR_X64_DX11)
		if (DirectDrawWrap::DoSmth && (result = FUN_004C16A0()) != DD_OK) {
			FUN_004C19B0();
			DirectDrawWrap::DoSmth = false;
			Game::bDirect3DIsUseable = false;
		}
#endif
		LogicalSurface = HiddenSurface;
		Update_Visible_Surface(true, HiddenSurface);
		ZBuffer *zbuf = DepthBuffer = new ZBuffer(Rect(TacticalRect.X, TacticalRect.Y, 480, 480 - TacticalRect.Y));
		zbuf->Set_Scroll(ZBUFFER_MAX);
		AlphaBuffer = new ABuffer(Rect(TacticalRect.X, TacticalRect.Y, 480, 480 - TacticalRect.Y));
		WWMouseClass *mouse = new WWMouseClass(static_cast<DSurface *>(VisibleSurface), MainWindow);
		MouseCursor = mouse;
		mouse->Hide_Mouse();
		CDFileClass::Set_CD_Drive(CDList.Get_First_CD_Drive());
		Get_Performance_Profile();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Special.IsFromInstall = !YR::Spawn::Enabled() && RA2MDINI.Get_Bool("Intro", "Play", true);
#else
		Special.IsFromInstall = RA2MDINI.Get_Bool("Intro", "Play", true);
#endif
		WOLOptionsClass wolopt;
		if (!wolopt.Is_Bit0_Clear() && !wolopt.Is_Bit2_Clear() && !wolopt.Is_Bit1_Clear()) {
			Special.Bit3 = true;
		}
		if (Special.IsFromInstall == true) {
			RA2MDINI.Put_Bool("Intro", "Play", false);
			cfile->Close();
			cfile->Open();
			RA2MDINI.Save(*cfile, false);
		}
		cfile->Close();
		delete cfile;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Trace_Startup("Main_Game");
		retval = GameExit::Run(Main_Game_With_Extension, argc, argv, NoExceptionHandler ? nullptr : Report_Startup_Exception);
		Trace_Startup("Main_Game returned", retval == EXIT_SUCCESS ? S_OK : E_FAIL);
		if (retval == EXIT_SUCCESS && MainWindow && MouseCursor && HiddenSurface && VisibleSurface) {
			Hide_Mouse();
			HiddenSurface->Fill(0);
			Update_Visible_Surface(true, HiddenSurface);
		}
		return Finish_Startup(retval);
#else
		if (NoExceptionHandler) {
			Main_Game(argc, argv);
		} else {
			__try {
				FUN_004068E0("Main_Game\n");
				Main_Game(argc, argv);
			} __except(Exception_Handler(GetExceptionCode(), GetExceptionInformation())) {}
			SetUnhandledExceptionFilter((LPTOP_LEVEL_EXCEPTION_FILTER)&Top_Level_Exception_Filter);
		}
		Hide_Mouse();
		HiddenSurface->Fill(0);
		Update_Visible_Surface(true, HiddenSurface);
		ReadyToQuit = 1;
		Theme.Free_Themes();
		Audio_Shutdown();
		PostMessage(MainWindow, WM_DESTROY, 0, 0);
		do { Windows_Message_Handler(); } while (ReadyToQuit == 1);
		retval = EXIT_SUCCESS;
#endif
	}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Free_Game_Modes();
	RadarEventClass::Clear();
	Map.TabClass::DisposeOfArt();
	SchemeLibrary_Destroy();
	Mono_Window_Shutdown();
	FUN_005F77F0();
	FUN_0060D440();
	Planning_Shutdown();
	FUN_0072AC40();
	FUN_00730970();
	LoadProgressMgr::Destroy();
	Free_Mouse_Shapes();
	Net2Shutdown_Network();
	if (dwRegisterMap != -1) {
		RevokeActiveObject(dwRegisterMap, NULL);
		dwRegisterMap = -1;
	}
	CoDisconnectObject((LPUNKNOWN)&ApplicationInstance, 0);
	OleUninitialize();
#endif
	return(retval);
}

#include "convert.h"
extern ConvertClass * SidebarDrawer;
extern ConvertClass * DAT_0087F6D0;
extern MixFileClass * DAT_00884DD8;
extern MixFileClass * DAT_00884DDC;
extern MixFileClass * DAT_00884DF8;
extern MixFileClass * DAT_00884DFC;
extern MixFileClass * DAT_00884E08;
extern MixFileClass * DAT_00884E0C;
extern MixFileClass * DAT_00884E10;
extern MixFileClass * DAT_00884E14;
extern MixFileClass * DAT_00884E18;
extern MixFileClass * DAT_00884E1C;
extern MixFileClass * DAT_00884E20;
extern MixFileClass * DAT_00884E24;
extern MixFileClass * DAT_00884E28;
extern MixFileClass * DAT_00884E2C;
VirtualObject * DAT_00884E30;
extern MixFileClass * DAT_00884E34;
extern MixFileClass * DAT_00884E38;
extern MixFileClass * DAT_00884E3C;
extern MixFileClass * DAT_00884E40;
extern MixFileClass * DAT_00884E44;
extern MixFileClass * DAT_00884E48;
extern MixFileClass * DAT_00884E4C;
extern MixFileClass * DAT_00884E50;
extern MixFileClass * DAT_00884E54;
extern MixFileClass * DAT_00884E58;
extern MixFileClass * DAT_00884E5C;
extern MixFileClass * DAT_00884E60;
extern MixFileClass * DAT_00884E64;
extern MixFileClass * DAT_00884E68;
VirtualObject * DAT_00884E6C;
extern MixFileClass * DAT_00884E70;
extern MixFileClass * DAT_00884E74;
extern MixFileClass * DAT_00884E78;
VirtualObject * DAT_00887320;
#include "bsurface.h"
extern BSurface * CloakingSurface;
extern ConvertClass * EightBitDrawer;
extern HINSTANCE LanguageResources;
void Speech_Free_All(void);
void Delete_All_Objects(void);
void SHPFreeAll(void);
void SHPUnloadAll(void);


void SchemeLibrary_Destroy(void);

void Free_Mouse_Shapes(void);
void Net2Shutdown_Network(void);
void Shutdown_Network(void);
void Audio_File_Shutdown(void);
void FUN_007B86B0(void);

// FUNCTION: GAMEMD 0x006BE1C0
void __cdecl Prog_End(void)
{
	int i;

	GameActive = false;

	if (FileSystem::GRFXTXT_SHP != NULL) {
		delete FileSystem::GRFXTXT_SHP;
		FileSystem::GRFXTXT_SHP = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::FactoryOverlay::Configure(nullptr);
	AresUI::ResetAssets();
#endif
	if (FileSystem::GRFXTXT_Convert != NULL) {
		delete FileSystem::GRFXTXT_Convert;
		FileSystem::GRFXTXT_Convert = NULL;
	}
	if (FileSystem::GRFXTXT_PAL != NULL) {
		delete FileSystem::GRFXTXT_PAL;
		FileSystem::GRFXTXT_PAL = NULL;
	}

	Session.Free_Scenario_Descriptions();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Object teardown can still access remap converters on the house colour schemes.
	Delete_All_Objects();
#endif
	while (ColorSchemes.Count()) {
		delete ColorSchemes[0];
	}
	ColorSchemes.Clear();

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Delete_All_Objects();
#endif
	SHPFreeAll();
	SHPUnloadAll();
	MixFileClass::DestroyCache();

	while (Movies.Count()) {
		free((void *)Movies[0]);
		Movies.Delete_Index(0);
	}
	Movies.Clear();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Input::Clear_Hotkey_State();
#endif
	for (i = 0; i < AllCommands.Count(); i++) {
		delete AllCommands[i];
	}
	AllCommands.Clear();

	if (RuleINI != NULL) {
		delete RuleINI;
		RuleINI = NULL;
	}
	AIINI.Clear();
	ArtINI.Clear();
	UIMDINI.Clear();
	DAT_00887058.Clear();
	RA2MDINI.Clear();
	RA2MDINI.Clear();

	SpotLightClass::Clear_All();
	IonBlastClass::Clear_All();
	if (MouseCursor != NULL) {
		delete MouseCursor;
		MouseCursor = NULL;
	}

	Map.Free_Cells();
	Map.Clear_Radar();
	DirectDrawWrap::DisposeOfStuff();

	if (DepthBuffer != NULL) {
		delete DepthBuffer;
		DepthBuffer = NULL;
	}
	if (AlphaBuffer != NULL) {
		delete AlphaBuffer;
		AlphaBuffer = NULL;
	}
	if (BitText::Instance != NULL) {
		delete BitText::Instance;
		BitText::Instance = NULL;
	}

	if (TerrainDrawer != NULL) {
		delete TerrainDrawer;
		TerrainDrawer = NULL;
	}
	if (AnimDrawer != NULL) {
		delete AnimDrawer;
		AnimDrawer = NULL;
	}
	if (NormalDrawer != NULL) {
		delete NormalDrawer;
		NormalDrawer = NULL;
	}
	if (VoxelDrawer != NULL) {
		delete VoxelDrawer;
		VoxelDrawer = NULL;
	}
	if (MouseDrawer != NULL) {
		delete MouseDrawer;
		MouseDrawer = NULL;
	}
	if (SidebarDrawer != NULL) {
		delete SidebarDrawer;
		SidebarDrawer = NULL;
	}
	if (DAT_0087F6D0 != NULL) {
		delete DAT_0087F6D0;
		DAT_0087F6D0 = NULL;
	}
	if (CameoDrawer != NULL) {
		delete CameoDrawer;
		CameoDrawer = NULL;
	}
	if (EightBitDrawer != NULL) {
		delete EightBitDrawer;
		EightBitDrawer = NULL;
	}
	if (EightBitSurface != NULL) {
		delete EightBitSurface;
		EightBitSurface = NULL;
	}
	if (CloakingSurface != NULL) {
		delete CloakingSurface;
		CloakingSurface = NULL;
	}
	if (BuildingTypeClass::BuildingZShape != NULL) {
		delete (unsigned char *)BuildingTypeClass::BuildingZShape;
		BuildingTypeClass::BuildingZShape = NULL;
	}

	Map.Shutdown();

	for (i = 0; i < TileDrawers.Count(); i++) {
		delete TileDrawers[i];
	}
	TileDrawers.Clear();

	if (DAT_00884E08 != NULL) {
		delete DAT_00884E08;
		DAT_00884E08 = NULL;
	}
	if (DAT_00884E0C != NULL) {
		delete DAT_00884E0C;
		DAT_00884E0C = NULL;
	}
	if (DAT_00884E10 != NULL) {
		delete DAT_00884E10;
		DAT_00884E10 = NULL;
	}
	if (DAT_00884E14 != NULL) {
		delete DAT_00884E14;
		DAT_00884E14 = NULL;
	}
	if (DAT_00884E18 != NULL) {
		delete DAT_00884E18;
		DAT_00884E18 = NULL;
	}
	if (DAT_00884E1C != NULL) {
		delete DAT_00884E1C;
		DAT_00884E1C = NULL;
	}
	if (DAT_00884E20 != NULL) {
		delete DAT_00884E20;
		DAT_00884E20 = NULL;
	}
	if (DAT_00884E24 != NULL) {
		delete DAT_00884E24;
		DAT_00884E24 = NULL;
	}
	if (DAT_00884E28 != NULL) {
		delete DAT_00884E28;
		DAT_00884E28 = NULL;
	}
	if (IsometricTileTypeClass::CellShadowShapes != NULL) {
		delete IsometricTileTypeClass::CellShadowShapes;
		IsometricTileTypeClass::CellShadowShapes = NULL;
	}
	if (SlopeZShapes[0] != NULL) {
		delete SlopeZShapes[0];
		SlopeZShapes[0] = NULL;
	}
	if (SlopeZShapes[1] != NULL) {
		delete SlopeZShapes[1];
		SlopeZShapes[1] = NULL;
	}
	if (SlopeZShapes[2] != NULL) {
		delete SlopeZShapes[2];
		SlopeZShapes[2] = NULL;
	}
	if (SlopeZShapes[3] != NULL) {
		delete SlopeZShapes[3];
		SlopeZShapes[3] = NULL;
	}
	if (DAT_00887320 != NULL) {
		delete DAT_00887320;
		DAT_00887320 = NULL;
	}
	if (DAT_00884E2C != NULL) {
		delete DAT_00884E2C;
		DAT_00884E2C = NULL;
	}
	if (DAT_00884E30 != NULL) {
		delete DAT_00884E30;
		DAT_00884E30 = NULL;
	}
	if (DAT_00884E34 != NULL) {
		delete DAT_00884E34;
		DAT_00884E34 = NULL;
	}
	if (DAT_00884E3C != NULL) {
		delete DAT_00884E3C;
		DAT_00884E3C = NULL;
	}
	if (DAT_00884E38 != NULL) {
		delete DAT_00884E38;
		DAT_00884E38 = NULL;
	}
	if (DAT_00884E44 != NULL) {
		delete DAT_00884E44;
		DAT_00884E44 = NULL;
	}
	if (DAT_00884E40 != NULL) {
		delete DAT_00884E40;
		DAT_00884E40 = NULL;
	}
	while (ExpandMix.Count() > 0) {
		delete ExpandMix[0];
		ExpandMix.Delete_Index(0);
	}
	if (DAT_00884E4C != NULL) {
		delete DAT_00884E4C;
		DAT_00884E4C = NULL;
	}
	if (DAT_00884E48 != NULL) {
		delete DAT_00884E48;
		DAT_00884E48 = NULL;
	}
	if (DAT_00884E54 != NULL) {
		delete DAT_00884E54;
		DAT_00884E54 = NULL;
	}
	if (DAT_00884E50 != NULL) {
		delete DAT_00884E50;
		DAT_00884E50 = NULL;
	}
	if (DAT_00884E5C != NULL) {
		delete DAT_00884E5C;
		DAT_00884E5C = NULL;
	}
	if (DAT_00884E58 != NULL) {
		delete DAT_00884E58;
		DAT_00884E58 = NULL;
	}
	if (DAT_00884E68 != NULL) {
		delete DAT_00884E68;
		DAT_00884E68 = NULL;
	}
	if (DAT_00884E6C != NULL) {
		delete DAT_00884E6C;
		DAT_00884E6C = NULL;
	}
	while (ExpandSpeechMix.Count() > 0) {
		delete ExpandSpeechMix[0];
		ExpandSpeechMix.Delete_Index(0);
	}
	if (DAT_00884E64 != NULL) {
		delete DAT_00884E64;
		DAT_00884E64 = NULL;
	}
	if (DAT_00884E60 != NULL) {
		delete DAT_00884E60;
		DAT_00884E60 = NULL;
	}
	if (DAT_00884DDC != NULL) {
		delete DAT_00884DDC;
		DAT_00884DDC = NULL;
	}
	if (DAT_00884DD8 != NULL) {
		delete DAT_00884DD8;
		DAT_00884DD8 = NULL;
	}
	if (DAT_00884E74 != NULL) {
		delete DAT_00884E74;
		DAT_00884E74 = NULL;
	}
	if (DAT_00884E70 != NULL) {
		delete DAT_00884E70;
		DAT_00884E70 = NULL;
	}
	if (DAT_00884E78 != NULL) {
		delete DAT_00884E78;
		DAT_00884E78 = NULL;
	}
	if (DAT_00884DFC != NULL) {
		delete DAT_00884DFC;
		DAT_00884DFC = NULL;
	}
	if (DAT_00884DF8 != NULL) {
		delete DAT_00884DF8;
		DAT_00884DF8 = NULL;
	}
	if (DAT_00884E00 != NULL) {
		delete DAT_00884E00;
		DAT_00884E00 = NULL;
	}
	if (DAT_00884E04 != NULL) {
		delete DAT_00884E04;
		DAT_00884E04 = NULL;
	}

	if (TacticalMap != NULL) {
		delete TacticalMap;
		TacticalMap = NULL;
	}

	RadarEventClass::Clear();
	Map.TabClass::DisposeOfArt();
	SchemeLibrary_Destroy();
	Mono_Window_Shutdown();
	FUN_005F77F0();
	FUN_0060D440();
	Planning_Shutdown();
	FUN_0072AC40();
	FUN_00730970();
	LoadProgressMgr::Destroy();
	Free_Mouse_Shapes();
	Net2Shutdown_Network();
	Free_Vocs();
	Speech_Free_All();
	CDFileClass::Clear_Search_Drives();

	if (Keyboard != NULL) {
		delete Keyboard;
		Keyboard = NULL;
	}

	Shutdown_Network();

	if (DAT_00A83DB8 != NULL) {
		delete DAT_00A83DB8;
		DAT_00A83DB8 = NULL;
	}
	if (Rule != NULL) {
		delete Rule;
		Rule = NULL;
	}
	if (Scen != NULL) {
		delete Scen;
		Scen = NULL;
	}

	for (i = 0; i < RegisteredClasses.Count(); i++) {
		CoRevokeClassObject(RegisteredClasses[i]);
	}
	RegisteredClasses.Clear();

	RevokeActiveObject(DAT_00B0BCEC, NULL);

	if (LanguageResources != NULL) {
		FreeLibrary(LanguageResources);
	}
	if (DAT_00B0BCE8 != NULL) {
		CloseHandle(DAT_00B0BCE8);
		DAT_00B0BCE8 = NULL;
	}
	if (Unsorted::AppMutex != NULL) {
		CloseHandle(Unsorted::AppMutex);
		Unsorted::AppMutex = NULL;
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Audio_File_Shutdown();
	Theme.Free_Themes();
	Audio_Shutdown();
#endif
	StringTable::Unload();
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	CopyProtection::ShutDown();
#endif
	FUN_007B86B0();
}

// FUNCTION: GAMEMD 0x006BEC50
void Exit_Process(int code)
{
	exit(code);
}

extern ShapeSet const * DAT_00B0BCF0;
bool DAT_00B0BCF4;

// FUNCTION: GAMEMD 0x006BEC60
void Emergency_Exit(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Finish_Startup(EXIT_FAILURE);
#else
	ReadyToQuit = 1;

	PostMessage(MainWindow, WM_DESTROY, 0, 0);

	while (MainWindow) {
		Windows_Message_Handler();
		if (ReadyToQuit != 1) {
			break;
		}
	}

	if (dwRegisterMap != -1) {
		RevokeActiveObject(dwRegisterMap, NULL);
		dwRegisterMap = -1;
	}

	CoDisconnectObject((LPUNKNOWN)&ApplicationInstance, 0);

	OleUninitialize();

	if (MouseCursor) {
		MouseCursor->Release_Mouse();
		delete MouseCursor;
	}
	MouseCursor = NULL;

	if (DAT_00B0BCF4) {
		if (DAT_00B0BCF0) {
			delete [] reinterpret_cast<SHPReference const *>(DAT_00B0BCF0);
		}
		DAT_00B0BCF4 = false;
	}

	PostQuitMessage(EXIT_SUCCESS);

	Shutdown_Network();

	Prog_End();
#endif
}

// TEMPLATE: GAMEMD 0x006BED50
// ?Clear@?$DynamicVectorClass@K@@UAEXXZ
// TEMPLATE: GAMEMD 0x006BED80
// ?ID@?$DynamicVectorClass@K@@UAEHPBK@Z
// TEMPLATE: GAMEMD 0x006BEDA0
// ?GetItem@?$VectorClass@K@@UBEKH@Z

// TEMPLATE: GAMEMD 0x006BEE40
// ??0?$TClassFactory@VCStreamClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BEE50
// ?QueryInterface@?$TClassFactory@VCStreamClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BEEC0
// ?AddRef@?$TClassFactory@VCStreamClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BEEE0
// ?Release@?$TClassFactory@VCStreamClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BEF10
// ?CreateInstance@?$TClassFactory@VCStreamClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BEF90
// ?LockServer@?$TClassFactory@VCStreamClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BEFC0
// ??0?$TClassFactory@VWaveClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BEFD0
// ?QueryInterface@?$TClassFactory@VWaveClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF040
// ?AddRef@?$TClassFactory@VWaveClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF060
// ?Release@?$TClassFactory@VWaveClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF090
// ?CreateInstance@?$TClassFactory@VWaveClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF110
// ?LockServer@?$TClassFactory@VWaveClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF140
// ??0?$TClassFactory@VTerrainTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF150
// ?QueryInterface@?$TClassFactory@VTerrainTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF1C0
// ?AddRef@?$TClassFactory@VTerrainTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF1E0
// ?Release@?$TClassFactory@VTerrainTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF210
// ?CreateInstance@?$TClassFactory@VTerrainTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF290
// ?LockServer@?$TClassFactory@VTerrainTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF2C0
// ??0?$TClassFactory@VTerrainClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF2D0
// ?QueryInterface@?$TClassFactory@VTerrainClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF340
// ?AddRef@?$TClassFactory@VTerrainClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF360
// ?Release@?$TClassFactory@VTerrainClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF390
// ?CreateInstance@?$TClassFactory@VTerrainClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF410
// ?LockServer@?$TClassFactory@VTerrainClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF440
// ??0?$TClassFactory@VSuperWeaponTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF450
// ?QueryInterface@?$TClassFactory@VSuperWeaponTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF4C0
// ?AddRef@?$TClassFactory@VSuperWeaponTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF4E0
// ?Release@?$TClassFactory@VSuperWeaponTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF510
// ?CreateInstance@?$TClassFactory@VSuperWeaponTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF590
// ?LockServer@?$TClassFactory@VSuperWeaponTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF5C0
// ??0?$TClassFactory@VSuperClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF5D0
// ?QueryInterface@?$TClassFactory@VSuperClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF640
// ?AddRef@?$TClassFactory@VSuperClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF660
// ?Release@?$TClassFactory@VSuperClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF690
// ?CreateInstance@?$TClassFactory@VSuperClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF710
// ?LockServer@?$TClassFactory@VSuperClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF740
// ??0?$TClassFactory@VTactical@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF750
// ?QueryInterface@?$TClassFactory@VTactical@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF7C0
// ?AddRef@?$TClassFactory@VTactical@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF7E0
// ?Release@?$TClassFactory@VTactical@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF810
// ?CreateInstance@?$TClassFactory@VTactical@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF890
// ?LockServer@?$TClassFactory@VTactical@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BF8C0
// ??0?$TClassFactory@VCellClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BF8D0
// ?QueryInterface@?$TClassFactory@VCellClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BF940
// ?AddRef@?$TClassFactory@VCellClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF960
// ?Release@?$TClassFactory@VCellClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BF990
// ?CreateInstance@?$TClassFactory@VCellClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFA10
// ?LockServer@?$TClassFactory@VCellClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BFA40
// ??0?$TClassFactory@VEMPulseClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BFA50
// ?QueryInterface@?$TClassFactory@VEMPulseClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFAC0
// ?AddRef@?$TClassFactory@VEMPulseClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFAE0
// ?Release@?$TClassFactory@VEMPulseClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFB10
// ?CreateInstance@?$TClassFactory@VEMPulseClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFB90
// ?LockServer@?$TClassFactory@VEMPulseClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BFBC0
// ??0?$TClassFactory@VLightSourceClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BFBD0
// ?QueryInterface@?$TClassFactory@VLightSourceClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFC40
// ?AddRef@?$TClassFactory@VLightSourceClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFC60
// ?Release@?$TClassFactory@VLightSourceClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFC90
// ?CreateInstance@?$TClassFactory@VLightSourceClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFD10
// ?LockServer@?$TClassFactory@VLightSourceClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BFD40
// ??0?$TClassFactory@VSideClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BFD50
// ?QueryInterface@?$TClassFactory@VSideClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFDC0
// ?AddRef@?$TClassFactory@VSideClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFDE0
// ?Release@?$TClassFactory@VSideClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFE10
// ?CreateInstance@?$TClassFactory@VSideClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFE90
// ?LockServer@?$TClassFactory@VSideClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BFEC0
// ??0?$TClassFactory@VTiberiumClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006BFED0
// ?QueryInterface@?$TClassFactory@VTiberiumClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006BFF40
// ?AddRef@?$TClassFactory@VTiberiumClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFF60
// ?Release@?$TClassFactory@VTiberiumClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006BFF90
// ?CreateInstance@?$TClassFactory@VTiberiumClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0010
// ?LockServer@?$TClassFactory@VTiberiumClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0040
// ??0?$TClassFactory@VTubeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0050
// ?QueryInterface@?$TClassFactory@VTubeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C00C0
// ?AddRef@?$TClassFactory@VTubeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C00E0
// ?Release@?$TClassFactory@VTubeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0110
// ?CreateInstance@?$TClassFactory@VTubeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0190
// ?LockServer@?$TClassFactory@VTubeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C01C0
// ??0?$TClassFactory@VCampaignClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C01D0
// ?QueryInterface@?$TClassFactory@VCampaignClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0240
// ?AddRef@?$TClassFactory@VCampaignClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0260
// ?Release@?$TClassFactory@VCampaignClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0290
// ?CreateInstance@?$TClassFactory@VCampaignClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0310
// ?LockServer@?$TClassFactory@VCampaignClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0340
// ??0?$TClassFactory@VBuildingLightClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0350
// ?QueryInterface@?$TClassFactory@VBuildingLightClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C03C0
// ?AddRef@?$TClassFactory@VBuildingLightClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C03E0
// ?Release@?$TClassFactory@VBuildingLightClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0410
// ?CreateInstance@?$TClassFactory@VBuildingLightClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0490
// ?LockServer@?$TClassFactory@VBuildingLightClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006BEDB0
// ?CreateInstance@?$_com_ptr_t@V?$_com_IIID@UIUnknown@@$1?_GUID_00000000_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@QAEJABU_GUID@@PAUIUnknown@@K@Z

// TEMPLATE: GAMEMD 0x006C04C0
// ??0?$TClassFactory@VWaypointPathClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C04D0
// ?QueryInterface@?$TClassFactory@VWaypointPathClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0540
// ?AddRef@?$TClassFactory@VWaypointPathClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0560
// ?Release@?$TClassFactory@VWaypointPathClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0590
// ?CreateInstance@?$TClassFactory@VWaypointPathClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0610
// ?LockServer@?$TClassFactory@VWaypointPathClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0640
// ??0?$TClassFactory@VTemporalClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0650
// ?QueryInterface@?$TClassFactory@VTemporalClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C06C0
// ?AddRef@?$TClassFactory@VTemporalClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C06E0
// ?Release@?$TClassFactory@VTemporalClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0710
// ?CreateInstance@?$TClassFactory@VTemporalClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0790
// ?LockServer@?$TClassFactory@VTemporalClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C07C0
// ??0?$TClassFactory@VAirstrikeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C07D0
// ?QueryInterface@?$TClassFactory@VAirstrikeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0840
// ?AddRef@?$TClassFactory@VAirstrikeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0860
// ?Release@?$TClassFactory@VAirstrikeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0890
// ?CreateInstance@?$TClassFactory@VAirstrikeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0910
// ?LockServer@?$TClassFactory@VAirstrikeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0940
// ??0?$TClassFactory@VSpawnManagerClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0950
// ?QueryInterface@?$TClassFactory@VSpawnManagerClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C09C0
// ?AddRef@?$TClassFactory@VSpawnManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C09E0
// ?Release@?$TClassFactory@VSpawnManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0A10
// ?CreateInstance@?$TClassFactory@VSpawnManagerClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0A90
// ?LockServer@?$TClassFactory@VSpawnManagerClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0AC0
// ??0?$TClassFactory@VSlaveManagerClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0AD0
// ?QueryInterface@?$TClassFactory@VSlaveManagerClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0B40
// ?AddRef@?$TClassFactory@VSlaveManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0B60
// ?Release@?$TClassFactory@VSlaveManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0B90
// ?CreateInstance@?$TClassFactory@VSlaveManagerClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0C10
// ?LockServer@?$TClassFactory@VSlaveManagerClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0C40
// ??0?$TClassFactory@VCaptureManagerClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0C50
// ?QueryInterface@?$TClassFactory@VCaptureManagerClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0CC0
// ?AddRef@?$TClassFactory@VCaptureManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0CE0
// ?Release@?$TClassFactory@VCaptureManagerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0D10
// ?CreateInstance@?$TClassFactory@VCaptureManagerClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0D90
// ?LockServer@?$TClassFactory@VCaptureManagerClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0DC0
// ??0?$TClassFactory@VDiskLaserClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0DD0
// ?QueryInterface@?$TClassFactory@VDiskLaserClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0E40
// ?AddRef@?$TClassFactory@VDiskLaserClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0E60
// ?Release@?$TClassFactory@VDiskLaserClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0E90
// ?CreateInstance@?$TClassFactory@VDiskLaserClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0F10
// ?LockServer@?$TClassFactory@VDiskLaserClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C0F40
// ??0?$TClassFactory@VParasiteClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C0F50
// ?QueryInterface@?$TClassFactory@VParasiteClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C0FC0
// ?AddRef@?$TClassFactory@VParasiteClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C0FE0
// ?Release@?$TClassFactory@VParasiteClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1010
// ?CreateInstance@?$TClassFactory@VParasiteClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1090
// ?LockServer@?$TClassFactory@VParasiteClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C10C0
// ??0?$TClassFactory@VBombClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C10D0
// ?QueryInterface@?$TClassFactory@VBombClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1140
// ?AddRef@?$TClassFactory@VBombClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1160
// ?Release@?$TClassFactory@VBombClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1190
// ?CreateInstance@?$TClassFactory@VBombClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1210
// ?LockServer@?$TClassFactory@VBombClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1240
// ??0?$TClassFactory@VRadSiteClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1250
// ?QueryInterface@?$TClassFactory@VRadSiteClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C12C0
// ?AddRef@?$TClassFactory@VRadSiteClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C12E0
// ?Release@?$TClassFactory@VRadSiteClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1310
// ?CreateInstance@?$TClassFactory@VRadSiteClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1390
// ?LockServer@?$TClassFactory@VRadSiteClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C13C0
// ??0?$TClassFactory@VTEventClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C13D0
// ?QueryInterface@?$TClassFactory@VTEventClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1440
// ?AddRef@?$TClassFactory@VTEventClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1460
// ?Release@?$TClassFactory@VTEventClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1490
// ?CreateInstance@?$TClassFactory@VTEventClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1510
// ?LockServer@?$TClassFactory@VTEventClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1540
// ??0?$TClassFactory@VVoxelAnimTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1550
// ?QueryInterface@?$TClassFactory@VVoxelAnimTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C15C0
// ?AddRef@?$TClassFactory@VVoxelAnimTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C15E0
// ?Release@?$TClassFactory@VVoxelAnimTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1610
// ?CreateInstance@?$TClassFactory@VVoxelAnimTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1690
// ?LockServer@?$TClassFactory@VVoxelAnimTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C16C0
// ??0?$TClassFactory@VVoxelAnimClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C16D0
// ?QueryInterface@?$TClassFactory@VVoxelAnimClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1740
// ?AddRef@?$TClassFactory@VVoxelAnimClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1760
// ?Release@?$TClassFactory@VVoxelAnimClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1790
// ?CreateInstance@?$TClassFactory@VVoxelAnimClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1810
// ?LockServer@?$TClassFactory@VVoxelAnimClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1840
// ??0?$TClassFactory@VTActionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1850
// ?QueryInterface@?$TClassFactory@VTActionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C18C0
// ?AddRef@?$TClassFactory@VTActionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C18E0
// ?Release@?$TClassFactory@VTActionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1910
// ?CreateInstance@?$TClassFactory@VTActionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1990
// ?LockServer@?$TClassFactory@VTActionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C19C0
// ??0?$TClassFactory@VTriggerClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C19D0
// ?QueryInterface@?$TClassFactory@VTriggerClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1A40
// ?AddRef@?$TClassFactory@VTriggerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1A60
// ?Release@?$TClassFactory@VTriggerClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1A90
// ?CreateInstance@?$TClassFactory@VTriggerClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1B10
// ?LockServer@?$TClassFactory@VTriggerClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1B40
// ??0?$TClassFactory@VTriggerTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1B50
// ?QueryInterface@?$TClassFactory@VTriggerTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1BC0
// ?AddRef@?$TClassFactory@VTriggerTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1BE0
// ?Release@?$TClassFactory@VTriggerTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1C10
// ?CreateInstance@?$TClassFactory@VTriggerTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1C90
// ?LockServer@?$TClassFactory@VTriggerTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1CC0
// ??0?$TClassFactory@VScriptClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1CD0
// ?QueryInterface@?$TClassFactory@VScriptClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1D40
// ?AddRef@?$TClassFactory@VScriptClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1D60
// ?Release@?$TClassFactory@VScriptClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1D90
// ?CreateInstance@?$TClassFactory@VScriptClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1E10
// ?LockServer@?$TClassFactory@VScriptClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1E40
// ??0?$TClassFactory@VScriptTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1E50
// ?QueryInterface@?$TClassFactory@VScriptTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1EC0
// ?AddRef@?$TClassFactory@VScriptTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1EE0
// ?Release@?$TClassFactory@VScriptTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C1F10
// ?CreateInstance@?$TClassFactory@VScriptTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C1F90
// ?LockServer@?$TClassFactory@VScriptTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C1FC0
// ??0?$TClassFactory@VTagClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C1FD0
// ?QueryInterface@?$TClassFactory@VTagClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2040
// ?AddRef@?$TClassFactory@VTagClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2060
// ?Release@?$TClassFactory@VTagClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2090
// ?CreateInstance@?$TClassFactory@VTagClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2110
// ?LockServer@?$TClassFactory@VTagClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2140
// ??0?$TClassFactory@VTagTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2150
// ?QueryInterface@?$TClassFactory@VTagTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C21C0
// ?AddRef@?$TClassFactory@VTagTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C21E0
// ?Release@?$TClassFactory@VTagTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2210
// ?CreateInstance@?$TClassFactory@VTagTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2290
// ?LockServer@?$TClassFactory@VTagTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C22C0
// ??0?$TClassFactory@VTeamClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C22D0
// ?QueryInterface@?$TClassFactory@VTeamClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2340
// ?AddRef@?$TClassFactory@VTeamClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2360
// ?Release@?$TClassFactory@VTeamClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2390
// ?CreateInstance@?$TClassFactory@VTeamClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2410
// ?LockServer@?$TClassFactory@VTeamClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2440
// ??0?$TClassFactory@VTeamTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2450
// ?QueryInterface@?$TClassFactory@VTeamTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C24C0
// ?AddRef@?$TClassFactory@VTeamTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C24E0
// ?Release@?$TClassFactory@VTeamTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2510
// ?CreateInstance@?$TClassFactory@VTeamTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2590
// ?LockServer@?$TClassFactory@VTeamTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C25C0
// ??0?$TClassFactory@VTaskForceClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C25D0
// ?QueryInterface@?$TClassFactory@VTaskForceClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2640
// ?AddRef@?$TClassFactory@VTaskForceClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2660
// ?Release@?$TClassFactory@VTaskForceClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2690
// ?CreateInstance@?$TClassFactory@VTaskForceClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2710
// ?LockServer@?$TClassFactory@VTaskForceClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2740
// ??0?$TClassFactory@VUnitTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2750
// ?QueryInterface@?$TClassFactory@VUnitTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C27C0
// ?AddRef@?$TClassFactory@VUnitTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C27E0
// ?Release@?$TClassFactory@VUnitTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2810
// ?CreateInstance@?$TClassFactory@VUnitTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2890
// ?LockServer@?$TClassFactory@VUnitTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C28C0
// ??0?$TClassFactory@VBuildingTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C28D0
// ?QueryInterface@?$TClassFactory@VBuildingTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2940
// ?AddRef@?$TClassFactory@VBuildingTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2960
// ?Release@?$TClassFactory@VBuildingTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2990
// ?CreateInstance@?$TClassFactory@VBuildingTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2A10
// ?LockServer@?$TClassFactory@VBuildingTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2A40
// ??0?$TClassFactory@VAircraftTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2A50
// ?QueryInterface@?$TClassFactory@VAircraftTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2AC0
// ?AddRef@?$TClassFactory@VAircraftTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2AE0
// ?Release@?$TClassFactory@VAircraftTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2B10
// ?CreateInstance@?$TClassFactory@VAircraftTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2B90
// ?LockServer@?$TClassFactory@VAircraftTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2BC0
// ??0?$TClassFactory@VInfantryTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2BD0
// ?QueryInterface@?$TClassFactory@VInfantryTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2C40
// ?AddRef@?$TClassFactory@VInfantryTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2C60
// ?Release@?$TClassFactory@VInfantryTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2C90
// ?CreateInstance@?$TClassFactory@VInfantryTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2D10
// ?LockServer@?$TClassFactory@VInfantryTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2D40
// ??0?$TClassFactory@VBulletTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2D50
// ?QueryInterface@?$TClassFactory@VBulletTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2DC0
// ?AddRef@?$TClassFactory@VBulletTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2DE0
// ?Release@?$TClassFactory@VBulletTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2E10
// ?CreateInstance@?$TClassFactory@VBulletTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2E90
// ?LockServer@?$TClassFactory@VBulletTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C2EC0
// ??0?$TClassFactory@VIsometricTileTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C2ED0
// ?QueryInterface@?$TClassFactory@VIsometricTileTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C2F40
// ?AddRef@?$TClassFactory@VIsometricTileTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2F60
// ?Release@?$TClassFactory@VIsometricTileTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C2F90
// ?CreateInstance@?$TClassFactory@VIsometricTileTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3010
// ?LockServer@?$TClassFactory@VIsometricTileTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3040
// ??0?$TClassFactory@VOverlayTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3050
// ?QueryInterface@?$TClassFactory@VOverlayTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C30C0
// ?AddRef@?$TClassFactory@VOverlayTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C30E0
// ?Release@?$TClassFactory@VOverlayTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3110
// ?CreateInstance@?$TClassFactory@VOverlayTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3190
// ?LockServer@?$TClassFactory@VOverlayTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C31C0
// ??0?$TClassFactory@VSmudgeTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C31D0
// ?QueryInterface@?$TClassFactory@VSmudgeTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3240
// ?AddRef@?$TClassFactory@VSmudgeTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3260
// ?Release@?$TClassFactory@VSmudgeTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3290
// ?CreateInstance@?$TClassFactory@VSmudgeTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3310
// ?LockServer@?$TClassFactory@VSmudgeTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3340
// ??0?$TClassFactory@VUnitClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3350
// ?QueryInterface@?$TClassFactory@VUnitClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C33C0
// ?AddRef@?$TClassFactory@VUnitClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C33E0
// ?Release@?$TClassFactory@VUnitClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3410
// ?CreateInstance@?$TClassFactory@VUnitClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3490
// ?LockServer@?$TClassFactory@VUnitClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C34C0
// ??0?$TClassFactory@VBuildingClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C34D0
// ?QueryInterface@?$TClassFactory@VBuildingClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3540
// ?AddRef@?$TClassFactory@VBuildingClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3560
// ?Release@?$TClassFactory@VBuildingClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3590
// ?CreateInstance@?$TClassFactory@VBuildingClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3610
// ?LockServer@?$TClassFactory@VBuildingClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3640
// ??0?$TClassFactory@VAircraftClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3650
// ?QueryInterface@?$TClassFactory@VAircraftClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C36C0
// ?AddRef@?$TClassFactory@VAircraftClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C36E0
// ?Release@?$TClassFactory@VAircraftClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3710
// ?CreateInstance@?$TClassFactory@VAircraftClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3790
// ?LockServer@?$TClassFactory@VAircraftClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C37C0
// ??0?$TClassFactory@VInfantryClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C37D0
// ?QueryInterface@?$TClassFactory@VInfantryClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3840
// ?AddRef@?$TClassFactory@VInfantryClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3860
// ?Release@?$TClassFactory@VInfantryClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3890
// ?CreateInstance@?$TClassFactory@VInfantryClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3910
// ?LockServer@?$TClassFactory@VInfantryClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3940
// ??0?$TClassFactory@VAnimClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3950
// ?QueryInterface@?$TClassFactory@VAnimClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C39C0
// ?AddRef@?$TClassFactory@VAnimClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C39E0
// ?Release@?$TClassFactory@VAnimClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3A10
// ?CreateInstance@?$TClassFactory@VAnimClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3A90
// ?LockServer@?$TClassFactory@VAnimClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3AC0
// ??0?$TClassFactory@VAnimTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3AD0
// ?QueryInterface@?$TClassFactory@VAnimTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3B40
// ?AddRef@?$TClassFactory@VAnimTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3B60
// ?Release@?$TClassFactory@VAnimTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3B90
// ?CreateInstance@?$TClassFactory@VAnimTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3C10
// ?LockServer@?$TClassFactory@VAnimTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3C40
// ??0?$TClassFactory@VHouseTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3C50
// ?QueryInterface@?$TClassFactory@VHouseTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3CC0
// ?AddRef@?$TClassFactory@VHouseTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3CE0
// ?Release@?$TClassFactory@VHouseTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3D10
// ?CreateInstance@?$TClassFactory@VHouseTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3D90
// ?LockServer@?$TClassFactory@VHouseTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3DC0
// ??0?$TClassFactory@VHouseClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3DD0
// ?QueryInterface@?$TClassFactory@VHouseClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3E40
// ?AddRef@?$TClassFactory@VHouseClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3E60
// ?Release@?$TClassFactory@VHouseClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3E90
// ?CreateInstance@?$TClassFactory@VHouseClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3F10
// ?LockServer@?$TClassFactory@VHouseClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C3F40
// ??0?$TClassFactory@VDriveLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C3F50
// ?QueryInterface@?$TClassFactory@VDriveLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C3FC0
// ?AddRef@?$TClassFactory@VDriveLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C3FE0
// ?Release@?$TClassFactory@VDriveLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4010
// ?CreateInstance@?$TClassFactory@VDriveLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4090
// ?LockServer@?$TClassFactory@VDriveLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C40C0
// ??0?$TClassFactory@VJumpjetLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C40D0
// ?QueryInterface@?$TClassFactory@VJumpjetLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4140
// ?AddRef@?$TClassFactory@VJumpjetLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4160
// ?Release@?$TClassFactory@VJumpjetLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4190
// ?CreateInstance@?$TClassFactory@VJumpjetLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4210
// ?LockServer@?$TClassFactory@VJumpjetLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4240
// ??0?$TClassFactory@VHoverLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4250
// ?QueryInterface@?$TClassFactory@VHoverLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C42C0
// ?AddRef@?$TClassFactory@VHoverLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C42E0
// ?Release@?$TClassFactory@VHoverLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4310
// ?CreateInstance@?$TClassFactory@VHoverLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4390
// ?LockServer@?$TClassFactory@VHoverLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C43C0
// ??0?$TClassFactory@VRocketLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C43D0
// ?QueryInterface@?$TClassFactory@VRocketLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4440
// ?AddRef@?$TClassFactory@VRocketLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4460
// ?Release@?$TClassFactory@VRocketLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4490
// ?CreateInstance@?$TClassFactory@VRocketLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4510
// ?LockServer@?$TClassFactory@VRocketLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4540
// ??0?$TClassFactory@VTunnelLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4550
// ?QueryInterface@?$TClassFactory@VTunnelLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C45C0
// ?AddRef@?$TClassFactory@VTunnelLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C45E0
// ?Release@?$TClassFactory@VTunnelLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4610
// ?CreateInstance@?$TClassFactory@VTunnelLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4690
// ?LockServer@?$TClassFactory@VTunnelLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C46C0
// ??0?$TClassFactory@VWalkLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C46D0
// ?QueryInterface@?$TClassFactory@VWalkLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4740
// ?AddRef@?$TClassFactory@VWalkLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4760
// ?Release@?$TClassFactory@VWalkLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4790
// ?CreateInstance@?$TClassFactory@VWalkLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4810
// ?LockServer@?$TClassFactory@VWalkLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4840
// ??0?$TClassFactory@VDropPodLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4850
// ?QueryInterface@?$TClassFactory@VDropPodLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C48C0
// ?AddRef@?$TClassFactory@VDropPodLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C48E0
// ?Release@?$TClassFactory@VDropPodLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4910
// ?CreateInstance@?$TClassFactory@VDropPodLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4990
// ?LockServer@?$TClassFactory@VDropPodLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C49C0
// ??0?$TClassFactory@VFlyLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C49D0
// ?QueryInterface@?$TClassFactory@VFlyLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4A40
// ?AddRef@?$TClassFactory@VFlyLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4A60
// ?Release@?$TClassFactory@VFlyLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4A90
// ?CreateInstance@?$TClassFactory@VFlyLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4B10
// ?LockServer@?$TClassFactory@VFlyLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4B40
// ??0?$TClassFactory@VTeleportLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4B50
// ?QueryInterface@?$TClassFactory@VTeleportLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4BC0
// ?AddRef@?$TClassFactory@VTeleportLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4BE0
// ?Release@?$TClassFactory@VTeleportLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4C10
// ?CreateInstance@?$TClassFactory@VTeleportLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4C90
// ?LockServer@?$TClassFactory@VTeleportLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4CC0
// ??0?$TClassFactory@VMechLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4CD0
// ?QueryInterface@?$TClassFactory@VMechLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4D40
// ?AddRef@?$TClassFactory@VMechLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4D60
// ?Release@?$TClassFactory@VMechLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4D90
// ?CreateInstance@?$TClassFactory@VMechLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4E10
// ?LockServer@?$TClassFactory@VMechLocomotionClass@@@@UAGJH@Z

#include "ship.h"

// TEMPLATE: GAMEMD 0x006C4E40
// ??0?$TClassFactory@VShipLocomotionClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4E50
// ?QueryInterface@?$TClassFactory@VShipLocomotionClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4EC0
// ?AddRef@?$TClassFactory@VShipLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4EE0
// ?Release@?$TClassFactory@VShipLocomotionClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C4F10
// ?CreateInstance@?$TClassFactory@VShipLocomotionClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C4F90
// ?LockServer@?$TClassFactory@VShipLocomotionClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C4FC0
// ??0?$TClassFactory@VBulletClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C4FD0
// ?QueryInterface@?$TClassFactory@VBulletClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5040
// ?AddRef@?$TClassFactory@VBulletClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5060
// ?Release@?$TClassFactory@VBulletClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5090
// ?CreateInstance@?$TClassFactory@VBulletClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5110
// ?LockServer@?$TClassFactory@VBulletClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5140
// ??0?$TClassFactory@VFactoryClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5150
// ?QueryInterface@?$TClassFactory@VFactoryClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C51C0
// ?AddRef@?$TClassFactory@VFactoryClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C51E0
// ?Release@?$TClassFactory@VFactoryClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5210
// ?CreateInstance@?$TClassFactory@VFactoryClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5290
// ?LockServer@?$TClassFactory@VFactoryClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C52C0
// ??0?$TClassFactory@VWarheadTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C52D0
// ?QueryInterface@?$TClassFactory@VWarheadTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5340
// ?AddRef@?$TClassFactory@VWarheadTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5360
// ?Release@?$TClassFactory@VWarheadTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5390
// ?CreateInstance@?$TClassFactory@VWarheadTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5410
// ?LockServer@?$TClassFactory@VWarheadTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5440
// ??0?$TClassFactory@VWeaponTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5450
// ?QueryInterface@?$TClassFactory@VWeaponTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C54C0
// ?AddRef@?$TClassFactory@VWeaponTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C54E0
// ?Release@?$TClassFactory@VWeaponTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5510
// ?CreateInstance@?$TClassFactory@VWeaponTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5590
// ?LockServer@?$TClassFactory@VWeaponTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C55C0
// ??0?$TClassFactory@VParticleClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C55D0
// ?QueryInterface@?$TClassFactory@VParticleClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5640
// ?AddRef@?$TClassFactory@VParticleClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5660
// ?Release@?$TClassFactory@VParticleClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5690
// ?CreateInstance@?$TClassFactory@VParticleClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5710
// ?LockServer@?$TClassFactory@VParticleClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5740
// ??0?$TClassFactory@VParticleTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5750
// ?QueryInterface@?$TClassFactory@VParticleTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C57C0
// ?AddRef@?$TClassFactory@VParticleTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C57E0
// ?Release@?$TClassFactory@VParticleTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5810
// ?CreateInstance@?$TClassFactory@VParticleTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5890
// ?LockServer@?$TClassFactory@VParticleTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C58C0
// ??0?$TClassFactory@VParticleSystemClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C58D0
// ?QueryInterface@?$TClassFactory@VParticleSystemClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5940
// ?AddRef@?$TClassFactory@VParticleSystemClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5960
// ?Release@?$TClassFactory@VParticleSystemClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5990
// ?CreateInstance@?$TClassFactory@VParticleSystemClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5A10
// ?LockServer@?$TClassFactory@VParticleSystemClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5A40
// ??0?$TClassFactory@VParticleSystemTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5A50
// ?QueryInterface@?$TClassFactory@VParticleSystemTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5AC0
// ?AddRef@?$TClassFactory@VParticleSystemTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5AE0
// ?Release@?$TClassFactory@VParticleSystemTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5B10
// ?CreateInstance@?$TClassFactory@VParticleSystemTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5B90
// ?LockServer@?$TClassFactory@VParticleSystemTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5BC0
// ??0?$TClassFactory@VAITriggerTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5BD0
// ?QueryInterface@?$TClassFactory@VAITriggerTypeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5C40
// ?AddRef@?$TClassFactory@VAITriggerTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5C60
// ?Release@?$TClassFactory@VAITriggerTypeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5C90
// ?CreateInstance@?$TClassFactory@VAITriggerTypeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5D10
// ?LockServer@?$TClassFactory@VAITriggerTypeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5D40
// ??0?$TClassFactory@VNeuronClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5D50
// ?QueryInterface@?$TClassFactory@VNeuronClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5DC0
// ?AddRef@?$TClassFactory@VNeuronClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5DE0
// ?Release@?$TClassFactory@VNeuronClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5E10
// ?CreateInstance@?$TClassFactory@VNeuronClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5E90
// ?LockServer@?$TClassFactory@VNeuronClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C5EC0
// ??0?$TClassFactory@VFoggedObjectClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C5ED0
// ?QueryInterface@?$TClassFactory@VFoggedObjectClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C5F40
// ?AddRef@?$TClassFactory@VFoggedObjectClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5F60
// ?Release@?$TClassFactory@VFoggedObjectClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C5F90
// ?CreateInstance@?$TClassFactory@VFoggedObjectClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C6010
// ?LockServer@?$TClassFactory@VFoggedObjectClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C6040
// ??0?$TClassFactory@VAlphaShapeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x006C6050
// ?QueryInterface@?$TClassFactory@VAlphaShapeClass@@@@UAGJABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C60C0
// ?AddRef@?$TClassFactory@VAlphaShapeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C60E0
// ?Release@?$TClassFactory@VAlphaShapeClass@@@@UAGKXZ
// TEMPLATE: GAMEMD 0x006C6110
// ?CreateInstance@?$TClassFactory@VAlphaShapeClass@@@@UAGJPAUIUnknown@@ABU_GUID@@PAPAX@Z
// TEMPLATE: GAMEMD 0x006C6190
// ?LockServer@?$TClassFactory@VAlphaShapeClass@@@@UAGJH@Z

// TEMPLATE: GAMEMD 0x006C61C0
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UIUnknown@@$1?_GUID_00000000_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEXXZ
// TEMPLATE: GAMEMD 0x006C61D0
// ??8?$VectorClass@K@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x006C6210
// ?Resize@?$VectorClass@K@@UAE_NHPBK@Z
// TEMPLATE: GAMEMD 0x006C62C0
// ?Clear@?$VectorClass@K@@UAEXXZ
// TEMPLATE: GAMEMD 0x006C62F0
// ?ID@?$VectorClass@K@@UAEHABK@Z
// TEMPLATE: GAMEMD 0x006C6330
// ?ID@?$VectorClass@K@@UAEHPBK@Z
// TEMPLATE: GAMEMD 0x006C6350
// ?Resize@?$DynamicVectorClass@K@@UAE_NHPBK@Z
// TEMPLATE: GAMEMD 0x006C6400
// ?Add@?$DynamicVectorClass@K@@QAE_NABK@Z
// TEMPLATE: GAMEMD 0x006C6450
// ?ID@?$DynamicVectorClass@K@@UAEHABK@Z
// TEMPLATE: GAMEMD 0x006C6480
// ??_G?$VectorClass@K@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x006C64D0
// ??_G?$DynamicVectorClass@K@@UAEPAXI@Z
