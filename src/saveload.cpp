// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#endif
#include "ftimer.h"
#include "rect.h"
#include "saveload.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "saveformat.h"
#include "astar.h"
#include "persistence/path_graph.h"
#include "persistence/techno_order.h"
#include "game/transport_restore.h"
#include "game/extensions/upgrade_work.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/shields.h"
#include "persiststream.h"
#include "persistence/save_file.h"
#include "persistence/policy_block.h"
#include "persistence/line_snapshot.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/yrpp_a.h"
#include "persistence/module_snapshot.h"
#include "game/extensions/control_session.h"
#include "persistence/autosave_job.h"
#include "game/autosave.h"
#include "game/engine_disposal.h"
#include "game/save_cost.h"
#include "game/frame_cost.h"
#include "persistence/load_scenario.h"
#include "persistence/load_reference.h"
#include "game/ares_ui.h"
#include "game/common_rule_config.h"
#include "game/spawn_save.h"
#include "persistence/network_save.h"
#include "persistence/client_save.h"
extern unsigned int DAT_00AC51FC;
#include "game/spawn_replay.h"
#include "game/sidebar_scale.h"
#include "tracker.h"
#endif
#include "_logic.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_script.h"
#include "_tactica.h"
#include "_vanim.h"
#include "_warhead.h"
#include "_weapon.h"
#include "aircraft.h"
#include "airctype.h"
#include "aitrig.h"
#include "alphashp.h"
#include "anim.h"
#include "animtype.h"
#include "blight.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "dbgprint.h"
#include "empulse.h"
#include "enviro.h"
#include "factory.h"
#include "fog.h"
#include "globals.h"
#include "goptions.h"
#include "houstype.h"
#include "ilinkstm.h"
#include "infantry.h"
#include "infatype.h"
#include "init.h"
#include "ion.h"
#include "loaddlg.h"
#include "light.h"
#include "logic.h"
#include "overlay.h"
#include "overtype.h"
#include "ovrlight.h"
#include "particle.h"
#include "partsys.h"
#include "psystype.h"
#include "progress.h"
#include "ptype.h"
#include "revent.h"
#include "rules.h"
#include "savever.h"
#include "scenario.h"
#include "script.h"
#include "session.h"
#include "side.h"
#include "sidebar.h"
#include "smudtype.h"
#include "sun.h"
#include "super.h"
#include "suprtype.h"
#include "swizzle.h"
#include "tactical.h"
#include "taction.h"
#include "tag.h"
#include "tagtype.h"
#include "taskforc.h"
#include "team.h"
#include "teamtype.h"
#include "terrain.h"
#include "terrtype.h"
#include "tevent.h"
#include "tiberium.h"
#include "trigger.h"
#include "trigtype.h"
#include "tube.h"
#include "unit.h"
#include "unittype.h"
#include "vanim.h"
#include "vanimtype.h"
#include "vein.h"
#include "vox.h"
#include "warhead.h"
#include "wave.h"
#include "waypoint.h"
#include "weapon.h"
#include <math.h>
#include "geometry.h"
#include "airstrike.h"
#include "bomb.h"
#include "capmgr.h"
#include "parasite.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "temporal.h"
#include "disklaser.h"
#include "radsite.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "multiplayer.h"
#include "persistence/motion_hold.inc"
#include "_rect.h"
#include "_surface.h"
#include "game/save_preview.h"
#if defined(YR_X64_DX11)
#include "game/battle_capture.h"
#endif
#include "unicode_text.h"

SavePreview::Image SavePreview::Capture()
{
    auto* surface=CompositeSurface;
    if (!config.enabled || !surface || !TacticalMap || surface->Bytes_Per_Pixel()!=2) return {};
    const auto area=Intersect(TacticalRect,surface->Get_Rect());
    if (area.Width<16 || area.Height<16) return {};
    bool rgb565=true;
    if (surface->Is_Direct_Draw()) {
        auto* dd=surface->Get_DD_Surface();
        DDPIXELFORMAT fmt{};
        fmt.dwSize=sizeof fmt;
        if (!dd || FAILED(dd->GetPixelFormat(&fmt))) return {};
        rgb565=fmt.dwGBitMask==0x7e0;
        if ((!rgb565 && fmt.dwGBitMask!=0x3e0) || fmt.dwBBitMask!=31 || fmt.dwRBitMask!=(rgb565 ? 0xf800 : 0x7c00)) return {};
    }
    Image image;
#if defined(YR_X64_DX11)
    // A preflight rejection leaves the current composite intact. An accepted
    // load may reuse the exact same DSurface before the first new render.
    const auto stamp = YR::Display::battleCapture.Read();
    if (!YR::Display::battleCapture.Preview(surface)) return {};
    // Sample consumes the cropped source here. Only owned pixels enter the save.
    const auto* data=YR::Display::Lock_Frame_Copy(*surface,Point2D(area.X,area.Y));
#else
    auto* data=surface->Lock(Point2D(area.X,area.Y));
#endif
    if (!data) return {};
    const bool ok=Sample(image,data,surface->Stride(),area.Width,area.Height,config.width,rgb565);
    const Rect unchanged(0,0,0,0);
    if (!surface->Unlock_Region(&unchanged) || !ok) return {};
#if defined(YR_X64_DX11)
    if (stamp != YR::Display::battleCapture.Read()) return {};
#endif
    return image;
}

namespace {
struct SaveThumbnail final : NativeSave::AutoSaveSidecar {
    SavePreview::Path target;
    SavePreview::Image image;
    explicit SaveThumbnail(const std::string& name) : target(YR::Unicode::Wide(name)),image(SavePreview::Capture()) {}
    void Publish() noexcept override { SavePreview::Publish(target,image); }
};
}

#endif

// SYNTHETIC: GAMEMD 0x0067C480 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0067C4A0 SYMBOL
// _$E155
// SYNTHETIC: GAMEMD 0x0067C4D0 SYMBOL
// _$E158
// SYNTHETIC: GAMEMD 0x0067C4F0 SYMBOL
// _$E161
// SYNTHETIC: GAMEMD 0x0067C510 SYMBOL
// _$E164
// SYNTHETIC: GAMEMD 0x0067C530 SYMBOL
// _$E167
// SYNTHETIC: GAMEMD 0x0067C550 SYMBOL
// _$E170
// SYNTHETIC: GAMEMD 0x0067C570 SYMBOL
// _$E173
// SYNTHETIC: GAMEMD 0x0067C5B0 SYMBOL
// _$E176
// SYNTHETIC: GAMEMD 0x0067C5E0 SYMBOL
// _$E179
// SYNTHETIC: GAMEMD 0x0067C610 SYMBOL
// _$E182
// SYNTHETIC: GAMEMD 0x0067C640 SYMBOL
// _$E185
// SYNTHETIC: GAMEMD 0x0067C650 SYMBOL
// _$E188

#define	SAVE_BLOCK_SIZE	4096
#define	SAVEGAME_VERSION		(DESCRIP_MAX + 0x01000006)


// SYNTHETIC: GAMEMD 0x0067C670 SYMBOL
// _$E191

// FUNCTION: GAMEMD 0x0067C690
HRESULT Load_Vector(IStream * stream)
{
	int count;
	int index;
	LPVOID obj;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = Read_Object_Count(stream, count);
#else
	HRESULT result = stream->Read(&count, sizeof(count), NULL);
#endif
	if (FAILED(result)) return(result);
	for (index = 0; index < count; index++) {
		if (FAILED(result = OleLoadFromStream(stream, IID_IUnknown, &obj))) return(result);
	}
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0067C6E0
CRCEngine Object_CRCs(void)
{
	int i;
	CRCEngine crc;
	Scen->Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Config::AddSimulationRules(crc, *Rule);
#endif

#define DO_OBJ_CRC(VECTOR) \
	for (i = 0; i < VECTOR.Count(); i++) { \
		VECTOR[i]->Compute_CRC(crc); \
	} \

	DO_OBJ_CRC(HouseTypes);
	DO_OBJ_CRC(Houses);
	DO_OBJ_CRC(UnitTypes);
	DO_OBJ_CRC(Units);
	DO_OBJ_CRC(InfantryTypes);
	DO_OBJ_CRC(Infantry);
	DO_OBJ_CRC(BuildingTypes);
	DO_OBJ_CRC(Buildings);
	DO_OBJ_CRC(AircraftTypes);
	DO_OBJ_CRC(Aircraft);
	DO_OBJ_CRC(AITriggerTypes);
	DO_OBJ_CRC(Anims);
	DO_OBJ_CRC(AnimTypes);
	DO_OBJ_CRC(TaskForces);
	DO_OBJ_CRC(TeamTypes);
	DO_OBJ_CRC(Teams);
	DO_OBJ_CRC(ScriptTypes);
	DO_OBJ_CRC(Scripts);
	DO_OBJ_CRC(TagTypes);
	DO_OBJ_CRC(Tags);
	DO_OBJ_CRC(TriggerTypes);
	DO_OBJ_CRC(Triggers);
	DO_OBJ_CRC(Actions);
	DO_OBJ_CRC(Events);
	DO_OBJ_CRC(Factories);
	DO_OBJ_CRC(VoxelAnimTypes);
	DO_OBJ_CRC(VoxelAnims);
	DO_OBJ_CRC(Warheads);
	DO_OBJ_CRC(Weapons);
	DO_OBJ_CRC(ParticleTypes);
	DO_OBJ_CRC(Particles);
	DO_OBJ_CRC(ParticleSystems);
	DO_OBJ_CRC(ParticleSystemTypes);
	DO_OBJ_CRC(BulletTypes);
	DO_OBJ_CRC(Bullets);
	DO_OBJ_CRC(WaypointPaths);
	DO_OBJ_CRC(SmudgeTypes);
	DO_OBJ_CRC(OverlayTypes);
	DO_OBJ_CRC(LightSources);
	DO_OBJ_CRC(BuildingLights);
	DO_OBJ_CRC(Tubes);
	DO_OBJ_CRC(Sides);
	DO_OBJ_CRC(Tiberiums);
	DO_OBJ_CRC(EMPulseClass::EMPulses);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    DO_OBJ_CRC(RadSites);
    DO_OBJ_CRC(DiskLasers);
    DO_OBJ_CRC(Waves);
#endif
	DO_OBJ_CRC(SuperWeaponTypes);
	DO_OBJ_CRC(SuperWeapons);
	DO_OBJ_CRC(TerrainTypes);
	DO_OBJ_CRC(Terrains);

#undef DO_OBJ_CRC

	if (PlayerPtr != NULL) {
		crc(PlayerPtr->HeapID);
	}
	crc((int)Frame);
	crc(CurrentObject.Count());
	return(crc);
}

#include "bomblist.h"
#include "kamikaze.h"
#include "theme.h"

extern bool UserInputLocked;
extern int SidebarWidth;
extern DynamicVectorClass<BuildingClass *> DAT_008B41E0;
bool __fastcall Prep_For_Side(int side);
Rect __fastcall Get_Title_Screen_Area(void);
void __cdecl FUN_004068E0(char const * format, ...);
HRESULT __fastcall Static_Sounds_Load(IStream * stream);
HRESULT __fastcall Speech_Load(IStream * stream);

template<class T>
HRESULT Save_Vector(IStream * stream, const DynamicVectorClass<T> &list)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Save_Object_Vector(stream, list);
#else
	int count;
	int index;
	LPPERSISTSTREAM lpPS;

	count = list.Count();
	HRESULT result = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(result)) return(result);
	for (index = 0; index < count; index++) {
		lpPS = NULL;
		if (FAILED(result = list[index]->QueryInterface(IID_IPersistStream, (LPVOID *)&lpPS))) return(result);
		if (FAILED(result = OleSaveToStream(lpPS, stream))) return(result);
		if (FAILED(result = lpPS->Release())) return(result);
	}
	return(S_OK);
#endif
}

extern DynamicVectorClass<AirstrikeClass *> Airstrikes;
extern DynamicVectorClass<BombClass *> Bombs;
HRESULT __fastcall Voc_Static_Save(IStream * stream);
HRESULT __fastcall Speech_Save(IStream * stream);

_COM_SMARTPTR_TYPEDEF(ILinkStream, __uuidof(ILinkStream));
bool Put_All(IStream * stream, int save_net);

static void FillSaveInfo(SaveVersionInfo& info, const wchar_t* descr)
{
	info.Set_Internal_Version(ExpectedGameVersion);
	info.Set_Scenario_Description(descr);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	info.Set_Version(SaveFormat::Version);
#else
	info.Set_Version(1);
#endif
	info.Set_Player_House(PlayerPtr->Class->UIName);
	info.Set_Campaign_Number(Scen->Campaign);
	info.Set_Scenario_Number(Scen->Scenario);
	info.Set_Executable_Name("SUN.EXE");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	info.Set_Game_Type(Session.Type == GAME_IPX && YR::Spawn::LocalMultiplayer() ? GAME_SKIRMISH : Session.Type);
#else
	info.Set_Game_Type(Session.Type);
#endif

	FILETIME time;
	CoFileTimeNow(&time);
	info.Set_Last_Time(time);
	info.Set_Start_Time(time);
	info.Set_Play_Time(time);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool NativeSave::StartAutoSave(AutoSaveJob& job, const char* name, const wchar_t* label)
{
	if (!YR::Common::Engine::CanSave() || YR::Spawn::SaveLoadDisabled()) return false;
	const auto* cfg = YR::Spawn::Current();
	if (!cfg || !YR::Spawn::CheckSaveDirectory(*cfg, true)) return false;
	const auto target = YR::Spawn::SavePath(name, cfg);
	const ClientSave client{Session.Type == GAME_NORMAL ? cfg->customMissionID : 0, Options.GameSpeed};
	return job.Start(target.c_str(), client, [label,&target](SaveVersionInfo& info, IStream* stream, AutoSaveState& state) {
			FrameCost::Timer capture(FrameCost::SaveCapture);
			FrameCost::Timer phase(FrameCost::SavePolicy);
			FillSaveInfo(info, label);
			if (!GameExtensions::Modules::Capture(state.modules.bytes) || !CapturePolicy(state.policy) || !GameExtensions::Lines::Capture(state.lines)) return false;
			phase.Next(FrameCost::SaveObjects);
			if (!Put_All(stream, 0)) return false;
			try { state.sidecar=std::make_unique<SaveThumbnail>(target); }
			catch (...) {}
			if (YR::Spawn::Replay::Active()) {
				phase.Next(FrameCost::SaveCheckpoint);
				state.checkpoint = YR::Spawn::Replay::CaptureAutoSave();
			}
			return true;
		});
}
#endif

// FUNCTION: GAMEMD 0x0067CEF0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool WriteNativeGame(const char *file_name, const wchar_t *descr, ILockBytes *memory)
{
	if (!YR::Common::Engine::CanSave()) return false;
	if (!memory) NativeSave::WaitForAutoSave();
	FrameCost::FileOperation operation(false);
	FrameCost::FileTimer file_cost(FrameCost::FileStage::Prepare);
	NativeSave::PendingFile pending;
	std::string target;
	bool numbered = false;
	if (!memory) {
		if (YR::Spawn::SaveLoadDisabled()) return false;
		if (const auto* config = YR::Spawn::Current(); config && !YR::Spawn::CheckSaveDirectory(*config, true))
			return false;
		const auto* network = YR::Spawn::NetworkConfig();
		numbered = network && network->numberNetworkSaves && Session.Type == GAME_IPX &&
			file_name && !_stricmp(file_name,"SAVEGAME.NET");
		char basename[13];
		if (numbered) {
			auto& next = YR::Spawn::networkSaves.nextNumber;
			if (next < 0 && FAILED(NativeSave::NextNetworkNumber(
				YR::Spawn::SavePath("SVGM_???.NET").c_str(),next))) return false;
			if (next >= 1000) return false;
			sprintf_s(basename,"SVGM_%03d.NET",next);
		}
		target = YR::Spawn::SavePath(numbered ? basename : file_name);
		if (FAILED(pending.Prepare(target.c_str()))) return false;
	}
#else
bool Save_Game(char const * file_name, wchar_t const * descr, bool bargraph)
{
	WCHAR name[64];
#endif

	FUN_004068E0("\nSAVING GAME [%s - %s]\n", file_name, descr);

	IStoragePtr storage;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	MultiByteToWideChar(
		0, 0, file_name, -1, name,
		sizeof(name) / sizeof(WCHAR));
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	file_cost.Next(FrameCost::FileStage::CreateStorage);
	constexpr DWORD mode = STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE;
	HRESULT error = memory ? StgCreateDocfileOnILockBytes(memory, mode, 0, &storage)
		: StgCreateDocfile(pending.Path(), mode, 0, &storage);
#else
	HRESULT error = StgCreateDocfile(
		name,
		STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
		0, &storage);
#endif
	if (SUCCEEDED(error) == false) {
		return false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	file_cost.Next(FrameCost::FileStage::Metadata);
#endif
	SaveVersionInfo info;
	FillSaveInfo(info, descr);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(info.Save(storage))) return false;
	NativeSave::PolicyBlock policy;
	NativeSave::ModuleSnapshot modules;
    if (!GameExtensions::Modules::Capture(modules.bytes) || !modules.Write(storage)) return false;
    if (!NativeSave::CapturePolicy(policy) || !policy.Write(storage)) return false;
	NativeSave::LineSnapshot lines;
	if (!GameExtensions::Lines::Capture(lines) || !lines.Write(storage)) return false;
	static_assert(GAME_IPX == NativeSave::Network);
	NativeSave::NetworkRecord record{};
	if (Session.Type == GAME_IPX) {
		if (const auto* cfg = YR::Spawn::NetworkConfig()) {
			record = {cfg->networkKey, unsigned(PlayerPtr->HeapID),
				cfg->networkMap, unsigned(Frame), DAT_00AC51FC};
			if (memory || !record.Write(storage)) return false;
		}
	}
	// The client reads these streams without opening the simulation payload.
	if (const auto* spawn = YR::Spawn::Current(); spawn && !memory &&
		(NativeSave::IsOffline(Session.Type) || spawn->LocalMultiplayer())) {
		const NativeSave::ClientSave values{
			Session.Type == GAME_NORMAL ? spawn->customMissionID : 0, Options.GameSpeed};
		if (!values.Write(storage)) return false;
	}
	file_cost.Next(FrameCost::FileStage::LinkStream);
#else
	info.Save(storage);
#endif

	IStreamPtr content;
	error = storage->CreateStream(
		L"CONTENTS",
		STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
		0, 0, &content);
	if (SUCCEEDED(error) == false) {
		return false;
	}

	ILinkStreamPtr link;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	error = link.CreateInstance(
#else
	link.CreateInstance(
#endif
		CLSID_CompressStream, NULL,
		CLSCTX_INPROC | CLSCTX_LOCAL_SERVER);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(error)) return false;
#endif

	error = link->Link_Stream(content);
	if (SUCCEEDED(error) == false) {
		FUN_004068E0("\t***** FAILED!\n");
		return false;
	}

	IStreamPtr stream(link);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	file_cost.Next(FrameCost::FileStage::Serialize);
#endif
	bool result = Put_All(stream, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!result) return false;
	file_cost.Next(FrameCost::FileStage::Unlink);
#endif

	error = link->Unlink_Stream(NULL);
	if (SUCCEEDED(error) == false) {
		return false;
	}

	content.Release();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	file_cost.Next(FrameCost::FileStage::Commit);
#endif
	error = storage->Commit(0);
	if (SUCCEEDED(error) == false) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	file_cost.Next(FrameCost::FileStage::Release);
	stream.Release();
	link.Release();
	storage.Release();
	file_cost.Next(FrameCost::FileStage::Publish);
	if (!memory) {
		if (FAILED(pending.Publish(!numbered))) {
			if (numbered) YR::Spawn::networkSaves.nextNumber = -1;
			return false;
		}
		if (numbered) ++YR::Spawn::networkSaves.nextNumber;
		try {
			const SavePreview::Path save=YR::Unicode::Wide(target);
			if (SavePreview::config.enabled && SavePreview::menu) SavePreview::Publish(save,*SavePreview::menu);
			else SavePreview::Publish(save,SavePreview::Capture());
		} catch (...) {}
		if (YR::Spawn::Replay::Active()) YR::Spawn::Replay::GameSaved(pending.Target(), record.frame ? &record : nullptr);
	}
	file_cost.Stop();
	operation.sample.success = true;
#endif

	FUN_004068E0(
		"SAVING GAME [%s] - Complete\n\n",
		file_name, descr);
	return result;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Save_Game(const char *file_name, const wchar_t *descr, bool)
{
	return WriteNativeGame(file_name, descr, nullptr);
}

bool Save_Replay_Checkpoint(ILockBytes *memory)
{
	return memory && WriteNativeGame("replay checkpoint", L"Replay", memory);
}
#endif

// FUNCTION: GAMEMD 0x0067D300
bool Put_All(IStream * stream, int save_net)
{
	HRESULT res;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeSave::Motion::Scope motion;
	if (!YR::Common::Engine::CanSave() || FAILED(Scen->Save(stream))) return false;
#else
	Scen->Save(stream);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Environment.Save(stream))) return false;
#else
	Environment.Save(stream);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Rule->Save(stream))) return false;
#else
	Rule->Save(stream);
#endif

	res = Save_Vector(stream, AnimTypes);
	if (FAILED(res)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Map.Save(stream))) return false;
#else
	Map.Save(stream);
#endif

	res = Save_Vector(stream, Tubes);
	if (FAILED(res)) {
		return(false);
	}

	if (FAILED(Save_Misc_Values(stream))) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!NativeSave::PathGraph::Save(stream, Map) || FAILED(Logic.Save(stream))) return false;
#else
	Logic.Save(stream);
#endif

	if (FAILED(OleSaveToStream(TacticalMap, stream))) {
		return(false);
	}

	res = Save_Vector(stream, HouseTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Houses);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Units);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, UnitTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, InfantryTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Infantry);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, BuildingTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Buildings);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, AircraftTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Aircraft);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Anims);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, TaskForces);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, TeamTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Teams);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, ScriptTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Scripts);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, TagTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Tags);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, TriggerTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Triggers);
	if (FAILED(res)) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Save_Vector(stream, AITriggerTypes))) return false;
	if (FAILED(Save_Vector(stream, Actions))) return false;
#else
	Save_Vector(stream, AITriggerTypes);
	Save_Vector(stream, Actions);
#endif
	res = Save_Vector(stream, Events);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Factories);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, VoxelAnimTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, VoxelAnims);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Warheads);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Weapons);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, ParticleTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Particles);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, ParticleSystemTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, ParticleSystems);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, BulletTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Bullets);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, WaypointPaths);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, SmudgeTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, OverlayTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, LightSources);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, BuildingLights);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Sides);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Tiberiums);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, EMPulseClass::EMPulses);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, SuperWeaponTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, SuperWeapons);
	if (FAILED(res)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Save_Reference_Vector(stream, ShowTimers))) return false;
	if (FAILED(Save_Reference_Vector(stream, DAT_008B41E0))) return false;
#else
	{
	int count = ShowTimers.Count();
	res = stream->Write(&count, sizeof(count), NULL);
	if (SUCCEEDED(res)) {
		for (int i = 0; i < count; i++) {
			SuperClass * ptr = ShowTimers[i];
			res = stream->Write(&ptr, sizeof(ptr), NULL);
			if (FAILED(res)) {
				break;
			}
		}
	}
	}
	if (FAILED(res)) {
		return(false);
	}

	{
	int count = DAT_008B41E0.Count();
	res = stream->Write(&count, sizeof(count), NULL);
	if (SUCCEEDED(res)) {
		for (int i = 0; i < count; i++) {
			BuildingClass * ptr = DAT_008B41E0[i];
			res = stream->Write(&ptr, sizeof(ptr), NULL);
			if (FAILED(res)) {
				break;
			}
		}
	}
	}
	if (FAILED(res)) {
		return(false);
	}

#endif
	res = Save_Vector(stream, TerrainTypes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Terrains);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, FoggedObjectClass::FoggyObjects);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, AlphaShapes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Waves);
	if (FAILED(res)) {
		return(false);
	}
	if (!VeinholeMonsterClass::Save_All(stream)) {
		return(false);
	}
	if (!RadarEventClass::Save(stream)) {
		return(false);
	}
	res = Save_Vector(stream, CaptureManagerArray);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, DiskLasers);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Parasites);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Temporals);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, Airstrikes);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, SpawnManagers);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, SlaveManagers);
	if (FAILED(res)) {
		return(false);
	}

	if (FAILED(AircraftTracker.Save(stream))) {
		return(false);
	}
	if (FAILED(KamikazeInstance.Save(stream))) {
		return(false);
	}
	if (FAILED(BombListInstance.Save(stream))) {
		return(false);
	}

	res = Save_Vector(stream, Bombs);
	if (FAILED(res)) {
		return(false);
	}
	res = Save_Vector(stream, RadSites);
	if (FAILED(res)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH ||
		(Session.Type == GAME_IPX && (YR::Spawn::NetworkConfig() || YR::Spawn::LocalMultiplayer()))) {
		FUN_004068E0("Writing Session.Options\n");
#else
	if (Session.Type == GAME_SKIRMISH) {
		FUN_004068E0("Writing Skirmish Session.Options\n");
#endif
		if (!Session.Options.Save(stream)) {
			FUN_004068E0("\t***** FAILED!\n");
			return(false);
		}
	}

	if (FAILED(Voc_Static_Save(stream))) {
		return(false);
	}
	if (FAILED(Speech_Save(stream))) {
		return(false);
	}
	if (FAILED(Theme.Save(stream))) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!NativeSave::SaveTechnoOrder(stream, Technos)) return false;
#endif

	return(true);
}


void __fastcall Free_Interface_Art(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
NativeSave::RandomState NativeSave::CaptureRandom()
{
	return {Scen->RandomNumber, ::Seed};
}

void NativeSave::RestoreRandom(const RandomState &state)
{
	Scen->RandomNumber = state.generator;
	::Seed = state.seed;
}

void NativeSave::BeginScenarioLoad(int gameType)
{
#if defined(YR_X64_DX11)
	YR::Display::quickBar = {};
	YR::Display::Reset_Battlefield_Zoom();
#endif
	static_assert(GAME_NORMAL == NativeSave::Campaign && GAME_SKIRMISH == NativeSave::Skirmish);
	ScenarioActive = false;
	TacticalActive = false;
	Session.Pause();
	Session.Type = static_cast<GameType>(gameType);
	Progress.Initialize(100.0, 0, 0);
}

bool NativeSave::ValidateScenarioRoots()
{
	return ValidRoot(PlayerPtr, Houses, Presence::Required)
		&& ValidRoot(GasSystem, ParticleSystems, Presence::Optional)
		&& ObjectLinks::ValidateLoadedOwners();
}

void NativeSave::DiscardScenarioReferences()
{
	// Idempotent when the file loader has already left its swizzle scope.
	Swizzler.Discard();
	PlayerPtr = nullptr;
	GasSystem = nullptr;
	// Failed fixups leave null elements with nonzero counts. These lists
	// borrow their entries, so discard the slots without visiting objects.
	CurrentObject.Clear();
	LogicTags.Clear();
	MapTags.Clear();
	ShowTimers.Clear();
	DAT_008B41E0.Clear();
	Logic.Init();
	for (auto &layer : Map.Layer) layer.Init();
	YR::Common::Engine::WorldDisposal::ClearIndices();
}

void NativeSave::DiscardUnownedRecords()
{
	// Only disconnected records remain here. Each destructor unregisters
	// itself. Never walk these tables while live owners can still free them.
	auto discardOrphans = [](auto &records) {
		while (records.Count()) delete records[records.Count() - 1];
	};
	discardOrphans(Actions);
	discardOrphans(Events);
	discardOrphans(WaypointPaths);
	discardOrphans(SuperWeapons);
	discardOrphans(SlaveManagers);
}

void NativeSave::DiscardScenarioRestore(RestoreOwnership ownership)
{
	GameExtensions::Counters::DiscardQueueRestore();
	GameExtensions::UpgradeWork::DiscardBatches();
	// An extension may reject the restored world after FinishScenarioLoad
	// enabled the map. Do not run gameplay during either kind of rollback.
	ScenarioActive = false;
	TacticalActive = false;
	struct InactiveWorld {
		bool active = GameActive;
		InactiveWorld() { GameActive = false; }
		~InactiveWorld() { GameActive = active; }
	} inactive;
	DiscardScenarioReferences();
	DiscardWorldRecords(ownership, Clear_Scenario);
	UserInputLocked = false;
	ScenarioClass::WasGameSaved = false;
	::Frame = 0;
}

bool NativeSave::FinishScenarioLoad(const LineSnapshot& lines)
{
	// Post_Load_Game restores native indexes. Radar needs live module samples.
	Post_Load_Game();
	if (!GameExtensions::Counters::FinishQueueRestore()) return false;
	// Validate persisted rule references only after map bindings exist. The
	// save has no separate shield roster. One load-only pass covers limbo too.
	if (GameExtensions::Shield::HasCatalog()) {
		for (int i=0;i<Technos.Count();++i)
			if (auto* t=Technos[i];t && !GameExtensions::Shield::Restore(*t)) return false;
	}
	if (!GameExtensions::UpgradeWork::RestoreBatches()) return false;
	if (!GameExtensions::Lines::Restore(lines)) return false;
	if (!GameExtensions::Control::Validate()) return false;

	Map.Init_IO();
	Map.Activate(1);
	Map.Reposition_Sidebar();
	// TiberiumClass::Load restored both scheduled queues in their saved order.
	Map.Complete_Radar_Refresh();
	ScenarioActive = true;
	TacticalActive = true;
	Toggle_Display_Mode(true);
	Free_Interface_Art();
	return true;
}
#else
bool Get_All(IStream * stream, bool save_net);

// FUNCTION: GAMEMD 0x0067E440
bool Load_Game(const char * file_name)
{
	WCHAR name[64];

	FUN_004068E0("\nLOADING GAME [%s]\n", file_name);

	SaveVersionInfo info;
	if (!Get_Savefile_Info(file_name, &info)) {
		return(false);
	}

	Session.Type = (GameType)info.Get_Game_Type();
	Swizzler.Reset();

	IStoragePtr storage = NULL;
	MultiByteToWideChar(0, 0, file_name, -1, name, (sizeof(name) / sizeof(WCHAR)));

	if (FAILED(StgOpenStorage(name, 0, STGM_SHARE_DENY_WRITE, 0, 0, &storage))) {
		return(false);
	}

	IStreamPtr content;
	if (FAILED(storage->OpenStream(L"CONTENTS", 0, STGM_SHARE_EXCLUSIVE, 0, &content))) {
		return(false);
	}

	ILinkStreamPtr link;
	link.CreateInstance(CLSID_CompressStream, NULL, CLSCTX_INPROC | CLSCTX_LOCAL_SERVER);
	link->Link_Stream(content);
	IStreamPtr stream(link);

	Progress.Initialize(100.0, 0, 0);
	Get_All(stream, false);

	link->Unlink_Stream(NULL);
	Swizzler.Reset();

	Post_Load_Game();

	Map.Init_IO();
	Map.Activate(1);
	Map.Reposition_Sidebar();
	TiberiumClass::Init_Tiberium_Growth_System();
	TiberiumClass::Init_Tiberium_Spread_System();
	Map.Complete_Radar_Refresh();
	ScenarioActive = true;
	TacticalActive = true;
	Toggle_Display_Mode(true);
	Free_Interface_Art();
	FUN_004068E0("LOADING GAME [%s] - Complete\n\n", file_name);
	return(true);
}
#endif

// FUNCTION: GAMEMD 0x0067E730
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool NativeSave::ReadScenario(IStream *stream, std::optional<RandomState> &saved)
#else
bool Get_All(IStream * stream, bool save_net)
#endif
{
	int i;
	HRESULT res;

	Clear_Scenario();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Counters::BeginQueueRestore();
	NativeSave::Motion::Scope motion;
	if (FAILED(Scen->Load(stream))) return false;
	// Capture before legacy constructors consume any game randomness.
	// Keep this checkpoint until post-load initialization has also finished.
	saved = CaptureRandom();
	const int savedID = Scen->UniqueID;
#else
	Scen->Load(stream);
#endif
	UserInputLocked = Scen->IsInputLocked;

	if (!Prep_For_Side(Scen->PlayerSideIndex)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Display::Apply_Sidebar_Scale(Options.SidebarScale, VisibleRect.Width, VisibleRect.Height);
	const int sidebar_virtual_height = YR::Display::Sidebar_Virtual_Height(VisibleRect.Height);
#else
	const int sidebar_virtual_height = VisibleRect.Height;
#endif
	Rect temp = Get_Title_Screen_Area();

	Allocate_Surfaces(VisibleRect, Rect(0, 0, temp.Width, VisibleRect.Height), Rect(0, 0, temp.Width, VisibleRect.Height), Rect(0, 0, SidebarWidth, sidebar_virtual_height), false);

	Map.Set_View_Dimensions(temp);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Environment.Load(stream))) return false;
#else
	Environment.Load(stream);
#endif

	Init_Theater(Scen->Theater);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresUI::RebindTheaterPalettes();
	if (FAILED(Rule->Load(stream))) return false;
#else
	Rule->Load(stream);
#endif

	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Map.Load(stream))) return false;
#else
	Map.Load(stream);
#endif

	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}

	if (FAILED(Load_Misc_Values(stream))) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!NativeSave::PathGraph::Load(stream, Map)) return false;
	Search.Reset();
	if (FAILED(Logic.Load(stream))) return false;
#else
	Map.Reset_All_Subzones();
	Logic.Load(stream);
#endif

	if (TacticalMap != NULL) {
		delete TacticalMap;
		TacticalMap = NULL;
	}
	Tactical * old_tactical;
	if (FAILED(OleLoadFromStream(stream, IID_IUnknown, (LPVOID *)&old_tactical))) {
		return(false);
	}

	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(Load_Reference_Vector(stream, ShowTimers))) return false;
	if (FAILED(Load_Reference_Vector(stream, DAT_008B41E0))) return false;
#else
	{
		int count;
		SuperClass * ptr;
		ShowTimers.Clear();
		res = stream->Read(&count, sizeof(count), NULL);
		if (SUCCEEDED(res) && count > 0) {
			for (i = 0; i < count; i++) {
				res = stream->Read(&ptr, sizeof(ptr), NULL);
				if (FAILED(res)) {
					break;
				}
				ShowTimers.Add(ptr);
			}
			for (i = 0; i < count; i++) {
				Swizzle_Pointer(&ShowTimers[i]);
			}
		}
	}
	if (FAILED(res)) {
		return(false);
	}

	{
		int count;
		BuildingClass * ptr;
		DAT_008B41E0.Clear();
		res = stream->Read(&count, sizeof(count), NULL);
		if (SUCCEEDED(res) && count > 0) {
			for (i = 0; i < count; i++) {
				res = stream->Read(&ptr, sizeof(ptr), NULL);
				if (FAILED(res)) {
					break;
				}
				DAT_008B41E0.Add(ptr);
			}
			for (i = 0; i < count; i++) {
				Swizzle_Pointer(&DAT_008B41E0[i]);
			}
		}
	}
	if (FAILED(res)) {
		return(false);
	}
#endif
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	if (!VeinholeMonsterClass::Load_All(stream)) {
		return(false);
	}
	if (!RadarEventClass::Load(stream)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}

	AircraftTracker.Clear();
	if (FAILED(AircraftTracker.Load(stream))) {
		return(false);
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	KamikazeInstance.Clear();
#endif
	if (FAILED(KamikazeInstance.Load(stream))) {
		return(false);
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	BombListInstance.Clear();
#endif
	if (FAILED(BombListInstance.Load(stream))) {
		return(false);
	}

	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}
	res = Load_Vector(stream);
	if (FAILED(res)) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH ||
		(Session.Type == GAME_IPX && YR::Spawn::NetworkConfig())) {
		FUN_004068E0("Reading Session.Options\n");
#else
	if (Session.Type == GAME_SKIRMISH) {
		FUN_004068E0("Reading Skirmish Session.Options\n");
#endif
		if (!Session.Options.Load(stream)) {
			FUN_004068E0("\t***** FAILED!\n");
			return(false);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Direct launches never entered the lobby to bind the saved mode.
		if ((Session.Type == GAME_SKIRMISH || Session.Type == GAME_IPX) && YR::Spawn::Enabled()) {
			Session.MPGameMode = MultiplayerGameMode::Get(Session.Options.MPModeIndex);
			if (!Session.MPGameMode) return false;
		}
#endif
	}

	if (FAILED(Static_Sounds_Load(stream))) {
		return(false);
	}
	if (FAILED(Speech_Load(stream))) {
		return(false);
	}
	if (FAILED(Theme.Load(stream))) {
		return(false);
	}

	Map.Flag_To_Redraw(GS_REDRAW_ALL);

	if (Session.Type == GAME_NORMAL) {
		ScenarioClass::WasGameSaved = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!NativeSave::LoadTechnoOrder(stream, Technos, Feet) || !motion.Resolve()) return false;
	Scen->UniqueID = savedID;
#endif
	return(true);
}

namespace Powerups {
extern int Weights[19];
extern AnimType Anims[19];
extern double Arguments[19];
extern bool Naval[19];
}
extern int DAT_00B07784;

// FUNCTION: GAMEMD 0x0067F7E0
int Save_Misc_Values(IStream * stream)
{
	int i;
	int count;
	HRESULT res;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &GasSystem, sizeof(GasSystem));
#else
	res = stream->Write(&GasSystem, sizeof(GasSystem), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &PlayerPtr, sizeof(PlayerPtr));
#else
	res = stream->Write(&PlayerPtr, sizeof(PlayerPtr), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &::Frame, sizeof(::Frame));
#else
	res = stream->Write(&::Frame, sizeof(::Frame), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Save_Reference_Vector(stream, CurrentObject);
	if (FAILED(res)) return res;
#else
	count = CurrentObject.Count();
	res = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Write(&CurrentObject[i], sizeof(CurrentObject[i]), NULL);
		if (FAILED(res)) {
			return(res);
		}
	}

#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &Ground, sizeof(Ground));
#else
	res = stream->Write(&Ground, sizeof(Ground), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = IonStormClass::Save(stream);
	if (FAILED(res)) return res;
#else
	IonStormClass::Save(stream);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Save_Reference_Vector(stream, LogicTags);
	if (FAILED(res)) return res;
#else
	count = LogicTags.Count();
	res = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Write(&LogicTags[i], sizeof(LogicTags[i]), NULL);
		if (FAILED(res)) {
			return(res);
		}
	}

#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Save_Reference_Vector(stream, MapTags);
	if (FAILED(res)) return res;
#else
	count = MapTags.Count();
	res = stream->Write(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Write(&MapTags[i], sizeof(MapTags[i]), NULL);
		if (FAILED(res)) {
			return(res);
		}
	}

#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &Powerups::Weights, sizeof(Powerups::Weights));
#else
	res = stream->Write(&Powerups::Weights, sizeof(Powerups::Weights), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &Powerups::Anims, sizeof(Powerups::Anims));
#else
	res = stream->Write(&Powerups::Anims, sizeof(Powerups::Anims), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &Powerups::Arguments, sizeof(Powerups::Arguments));
#else
	res = stream->Write(&Powerups::Arguments, sizeof(Powerups::Arguments), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &Powerups::Naval, sizeof(Powerups::Naval));
#else
	res = stream->Write(&Powerups::Naval, sizeof(Powerups::Naval), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &MissionControl, sizeof(MissionControl));
#else
	res = stream->Write(&MissionControl, sizeof(MissionControl), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Write_Exact(stream, &DAT_00B07784, sizeof(DAT_00B07784));
#else
	res = stream->Write(&DAT_00B07784, sizeof(DAT_00B07784), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

	return(S_OK);
}

// FUNCTION: GAMEMD 0x0067F9C0
int Load_Misc_Values(IStream * stream)
{
	int i;
	int count;
	void * ptr;
	HRESULT res;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Reject invalid roots while the OLE objects are still owned by the
	// restore transaction, before publishing links or derived indexes.
	res = NativeSave::ReadSwizzledReference(stream, GasSystem, RTTI_PARTICLESYSTEM);
	if (FAILED(res)) return res;
	res = NativeSave::ReadSwizzledReference(stream, PlayerPtr, RTTI_HOUSE, NativeSave::Presence::Required);
	if (FAILED(res)) return res;
#else
	res = stream->Read(&GasSystem, sizeof(GasSystem), NULL);
	if (FAILED(res)) {
		return(res);
	}
	Swizzle_Pointer(&GasSystem);

	res = stream->Read(&PlayerPtr, sizeof(PlayerPtr), NULL);
	if (FAILED(res)) {
		return(res);
	}
	Swizzle_Pointer(&PlayerPtr);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &::Frame, sizeof(::Frame));
#else
	res = stream->Read(&::Frame, sizeof(::Frame), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Load_Reference_Vector(stream, CurrentObject);
	if (FAILED(res)) return res;
#else
	res = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Read(&ptr, sizeof(ptr), NULL);
		if (FAILED(res)) {
			return(res);
		}
		CurrentObject.Add(*(ObjectClass **)&ptr);
	}

	for (i = 0; i < CurrentObject.Count(); i++) {
		Swizzle_Pointer(&CurrentObject[i]);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &Ground, sizeof(Ground));
#else
	res = stream->Read(&Ground, sizeof(Ground), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = IonStormClass::Load(stream);
	if (FAILED(res)) return res;
#else
	IonStormClass::Load(stream);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Load_Reference_Vector(stream, LogicTags);
	if (FAILED(res)) return res;
#else
	res = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Read(&ptr, sizeof(ptr), NULL);
		if (FAILED(res)) {
			return(res);
		}
		LogicTags.Add(*(TagClass **)&ptr);
	}

	for (i = 0; i < LogicTags.Count(); i++) {
		Swizzle_Pointer(&LogicTags[i]);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Load_Reference_Vector(stream, MapTags);
	if (FAILED(res)) return res;
#else
	res = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(res)) {
		return(res);
	}

	for (i = 0; i < count; i++) {
		res = stream->Read(&ptr, sizeof(ptr), NULL);
		if (FAILED(res)) {
			return(res);
		}
		MapTags.Add(*(TagClass **)&ptr);
	}

	for (i = 0; i < MapTags.Count(); i++) {
		Swizzle_Pointer(&MapTags[i]);
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &Powerups::Weights, sizeof(Powerups::Weights));
#else
	res = stream->Read(&Powerups::Weights, sizeof(Powerups::Weights), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &Powerups::Anims, sizeof(Powerups::Anims));
#else
	res = stream->Read(&Powerups::Anims, sizeof(Powerups::Anims), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &Powerups::Arguments, sizeof(Powerups::Arguments));
#else
	res = stream->Read(&Powerups::Arguments, sizeof(Powerups::Arguments), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &Powerups::Naval, sizeof(Powerups::Naval));
#else
	res = stream->Read(&Powerups::Naval, sizeof(Powerups::Naval), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &MissionControl, sizeof(MissionControl));
#else
	res = stream->Read(&MissionControl, sizeof(MissionControl), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	res = Read_Exact(stream, &DAT_00B07784, sizeof(DAT_00B07784));
#else
	res = stream->Read(&DAT_00B07784, sizeof(DAT_00B07784), NULL);
#endif
	if (FAILED(res)) {
		return(res);
	}

	return(S_OK);
}

// FUNCTION: GAMEMD 0x0067FD20
bool Get_Savefile_Info(char const * name, SaveVersionInfo * info)
{
	IStoragePtr storage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!info) return false;
	std::wstring nativeName;
	if (FAILED(NativeSave::FilePath(name, nativeName))) return false;
	HRESULT result = StgOpenStorage(nativeName.c_str(), NULL, STGM_SHARE_DENY_WRITE | STGM_READ, NULL, 0, &storage);
#else
	WCHAR wname[64];

	MultiByteToWideChar(0, 0, name, -1, wname, sizeof(wname) / sizeof(WCHAR));

	HRESULT result = StgOpenStorage(wname, NULL, STGM_SHARE_EXCLUSIVE|STGM_READWRITE, NULL, 0, &storage);
#endif
	if (FAILED(result)) {
		return(false);
	}

	result = info->Load(storage);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the description visible while marking incompatible saves as old.
	if (SUCCEEDED(result) && info->MatchesNativeFormat()) {
		NativeSave::PolicyBlock policy;
		NativeSave::LineSnapshot lines;
		NativeSave::ModuleSnapshot modules;
        if (!modules.Read(storage) || !GameExtensions::Modules::Preflight(modules.bytes,
            NativeSave::IsOffline(info->Get_Game_Type()) || GameExtensions::Modules::NetworkState())) info->Set_Internal_Version(0);
        if (!lines.Read(storage) || (!lines.words.empty() && !GameExtensions::Lines::Supported())) info->Set_Internal_Version(0);
		if (!policy.Read(storage, NativeSave::PolicyVersion(),NativeSave::VariableVersion())) info->Set_Internal_Version(0);
	}
#endif
	if (FAILED(result)) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Filter the existing file list on its open handle. Explicit client loads
	// recover the mission from the selected file instead of filtering it.
	if (const auto* cfg = YR::Spawn::Current()) {
		int mission = 0;
		if (info->Get_Game_Type() == GAME_NORMAL &&
			!NativeSave::ClientSave::ReadNumber(storage, L"CustomMissionID", mission)) return false;
		if (mission != (Session.Type == GAME_NORMAL ? cfg->customMissionID : 0)) return false;
	}
#endif
	return(true);
}

// FUNCTION: GAMEMD 0x0067FDC0
void FUN_0067FDC0(void)
{
}

// TEMPLATE: GAMEMD 0x0067FDD0
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UIStorage@@$1?_GUID_0000000b_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x0067FDE0
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UILinkStream@@$1?_GUID_0d5cd78e_6470_11d2_9b74_00104b972fe8@@3U__s_GUID@@A@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x0067FDF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVFactoryClass@@@@@Z

// TEMPLATE: GAMEMD 0x0067FE70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVVoxelAnimTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x0067FEF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVVoxelAnimClass@@@@@Z

// TEMPLATE: GAMEMD 0x0067FF70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVWarheadTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x0067FFF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVWeaponTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680070
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVParticleTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006800F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVParticleClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680170
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVParticleSystemTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006801F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVParticleSystemClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680270
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVBulletTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006802F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVBulletClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680370
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVWaypointPathClass@@@@@Z

// TEMPLATE: GAMEMD 0x006803F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSmudgeTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680470
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVOverlayTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006804F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVLightSourceClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680570
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVBuildingLightClass@@@@@Z

// TEMPLATE: GAMEMD 0x006805F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSideClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680670
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVTiberiumClass@@@@@Z

// TEMPLATE: GAMEMD 0x006806F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVEMPulseClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680770
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSuperWeaponTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006807F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSuperClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680870
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVTerrainTypeClass@@@@@Z

// TEMPLATE: GAMEMD 0x006808F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVTerrainClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680970
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVFoggedObjectClass@@@@@Z

// TEMPLATE: GAMEMD 0x006809F0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVAlphaShapeClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680A70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVWaveClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680AF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVCaptureManagerClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680B70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVDiskLaserClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680BF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVParasiteClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680C70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVTemporalClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680CF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVAirstrikeClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680D70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSpawnManagerClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680DF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVSlaveManagerClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680E70
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVBombClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680EF0
// ?Save_Vector@@YIJPAUIStream@@ABV?$DynamicVectorClass@PAVRadSiteClass@@@@@Z

// TEMPLATE: GAMEMD 0x00680F70
// ?_QueryInterface@?$_com_ptr_t@V?$_com_IIID@UIStream@@$1?_GUID_0000000c_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEJABV?$_com_ptr_t@V?$_com_IIID@UILinkStream@@$1?_GUID_0d5cd78e_6470_11d2_9b74_00104b972fe8@@3U__s_GUID@@A@@@@@Z

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
unsigned int ExpectedGameVersion = SaveFormat::Layout;
#else
unsigned int ExpectedGameVersion = 178328;
#endif
