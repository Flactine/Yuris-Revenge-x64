// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a_bridges.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/rule_views.h"
#include "game/yrpp_module_protocol.h"
#include "game/campaign_refs.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game_exit.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_sidebar.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/battle_orders.h"
#include "game/extensions/ordered_layers.h"
#include "game/extensions/construction_cover.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/service_lookup.h"
#include "game/recording_rules.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/control_session.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ui.h"
#include "game/spawn.h"
#include "loaddlg.h"
#include "game/debug_log.h"
#include "game/spawn_replay.h"
#include "game/spawn_playback.h"
#endif

extern int WestwoodOnline_GameID;
#include "audattr.h"
#include "geometry.h"
#include "scenario.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/building_index.h"
#include "game/battle_assets.h"
#include "game/production_index.h"
#include "game/ecs/technology_inputs.h"
#include "game/ecs/logic_signals.h"
#include "game/ecs/variable_clocks.h"
#include "game/frame_cost.h"
#include "game/load_probe.h"
#include "game/performance_options.h"
#include "game/extensions/scenario_display.h"
#include "game/frame_trace.h"
#include "game/autosave.h"
#include "game/engine_scenario.h"
#include "persistence/load_scenario.h"
void Clear_Anim_Attachments();
#endif
#include "_bench.h"
#include "_keyboar.h"
#include "object.h"
#include "_logic.h"
#include "_map.h"
#include "_palette.h"
#include "_rect.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "_timer.h"
#include "_tooltip.h"
#include "_wsproto.h"
#include "addon.h"
#include "aircraft.h"
#include "aitrig.h"
#include "anim.h"
#include "astar.h"
#include "bench.h"
#include "bomblist.h"
#include "building.h"
#include "builtype.h"
#include "campaign.h"
#include "ccrand.h"
#include "cctooltip.h"
#include "cd.h"
#include "cell.h"
#include "conquer.h"
#include "convert.h"
#include "crc.h"
#include "data.h"
#include "dbgprint.h"
#include "dsurface.h"
#include "egos.h"
#include "empulse.h"
#include "enviro.h"
#include "getcpu.h"
#include "globals.h"
#include "goptions.h"
#include "houstype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/start_roster.h"
#include <unordered_set>
#endif
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "init.h"
#include "inline.h"
#include "ipxmgr.h"
#include "ion.h"
#include "isotype.h"
#include "kamikaze.h"
#include "language\language.h"
#include "ldprgmgr.h"
#include "light.h"
#include "logic.h"
#include "mainopt.h"
#include "mapgen.h"
#include "mapsel.h"
#include "misc.h"
#include "mouse.h"
#include "movie.h"
#include "multiplayer.h"
#include "mpu.h"
#include "msgbox.h"
#include "netdlg.h"
#include "newmenu.h"
#include "overlay.h"
#include "overtype.h"
#include "partsys.h"
#include "preview.h"
#include "progress.h"
#include "psystype.h"
#include "queue.h"
#include "revent.h"
#include "rules.h"
#include "scheme.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#endif
#include "score.h"
#include "script.h"
#include "session.h"
#include "smudge.h"
#include "surface.h"
#include "swizzle.h"
#include "tactical.h"
#include "tag.h"
#include "tagtype.h"
#include "taskforc.h"
#include "teamtype.h"
#include "terrain.h"
#include "theme.h"
#include "tiberium.h"
#include "tracker.h"
#include "trigger.h"
#include "trigtype.h"
#include "tube.h"
#include "unit.h"
#include "unittype.h"
#include "vein.h"
#include "smudtype.h"
#include "terrtype.h"
#include "vox.h"
#include "wave.h"
#include "waypoint.h"
#include "wincomm.h"
#include "wonline.h"
#include "wspipx.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "wspudp.h"
#endif
#include "wsproto.h"
#include "bench.hh"
#include <stddef.h>
#include "stringtable.h"
#include "narrow.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/bank_index.h"
#include "ground.hh"
#ifdef YR_PATH_BENCHMARK
#include "game/bank_surface.h"
#endif

static void PrepareBankIndex()
{
	static_assert(MAP_CELL_W==MapLimits::Pitch && MAP_CELL_H==MapLimits::Pitch);
	YR::BankPath::banks.Clear();
	auto& table=YR::BankPath::rates<LAND_COUNT>;
	for (int i=0;i<LAND_COUNT;++i) {
		table.amphibious[i].Set(Ground[i].Cost[SPEED_AMPHIBIOUS],false);
		table.hover[i].Set(Ground[i].Cost[SPEED_HOVER],true);
	}
#ifdef YR_PATH_BENCHMARK
	YR::BankPath::Tiles::StartWorld();
#endif
}
#endif

extern int WestwoodOnline_Tournament;

// SYNTHETIC: GAMEMD 0x00683070 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006830A0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006830C0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006830E0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00683100 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00683120 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00683140 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00683180 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006831B0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006831E0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00683210 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00683220 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00683240 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00683260 SYMBOL
// _$E44

bool Read_Scenario(char const * fname);
void __fastcall Play_Movie(VQType movie, ThemeType theme, bool a, bool b, bool c);
void __fastcall Dropship_Screen(void);
void __fastcall Free_Interface_Art(void);
void __fastcall FUN_007781A0(void);
void __fastcall FUN_0078ABF0(bool a, wchar_t const * text);

#include "audattr.h"
extern AudioAttribs * AudioGroupAttribs1;
int DAT_0083D834 = 16384;
bool DAT_00B054CC;
int DAT_00B07784;
extern bool UserInputLocked;
void __fastcall FUN_00406F00(void);
void __fastcall Audio_Resume_All(void);

void __fastcall Pause_Ingame_Movie(bool pause);

// SYNTHETIC: GAMEMD 0x00683280 SYMBOL
// _$E280
// SYNTHETIC: GAMEMD 0x006832B0 SYMBOL
// _$E278
CDTimerClass<SystemTimerClass> ScenUnusedTimer;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <charconv>
#include <map>
#include <iterator>
#include <unordered_map>

void YR::ECS::LogicSignals::Bind(const DynamicVectorClass<TagTypeClass*>& definitions)
{
	// Only during fresh scenario setup. Earlier cell/object placement may
	// already have instantiated a tag. Find_Or_Make uses the first match,
	// including when the input contains several instances of the same type.
	std::unordered_map<TagTypeClass*, TagClass*> first;
	int scanned = 0;
	const auto acquire = [&](TagTypeClass* type) -> TagClass* {
		if (const auto it = first.find(type); it != first.end()) return it->second;
		while (scanned < Tags.Count()) {
			auto* const tag = Tags[scanned++];
			if (!tag || !tag->Class) continue;
			first.try_emplace(tag->Class, tag);
			if (tag->Class == type) return tag;
		}
		// The constructor appends to Tags. Index the new tail on the next
		// miss, without moving timer initialization ahead of its definition.
		return new TagClass(type);
	};
	for (int i = 0; i < definitions.Count(); ++i) {
		auto* const type = definitions[i];
		if (!type) continue;
		const auto roles = type->Attaches_To();
		if (!(roles & (ATTACH_MAP | ATTACH_GENERAL | ATTACH_HOUSE))) continue;
		auto* const tag = acquire(type);
		if (roles & ATTACH_MAP) MapTags.Add(tag);
		if (roles & ATTACH_GENERAL) LogicTags.Add(tag);
		if ((roles & ATTACH_HOUSE) && type->FirstTrigger) {
			if (auto* owner = CampaignRefs::Owner(*type->FirstTrigger)) owner->HouseTags.Add(tag);
		}
	}
}

namespace {
// Preserve the legacy inline prefix. Only scenarios with extended keys pay
// for a side table. Never copy allocator state into the native object image.
using ExtraPoints=std::map<int32_t,Cell>;
std::map<const ScenarioClass*,ExtraPoints> extraPoints;
constexpr uint32_t pointLimit=1048576;
bool ValidPoint(Cell c) {
	return c!=CELL_NONE && unsigned(c.X)<MAP_CELL_W && unsigned(c.Y)<MAP_CELL_H;
}
HRESULT SavePoints(const ScenarioClass* owner,IStream* stream) {
	const auto it=extraPoints.find(owner);
	const uint32_t count=it==extraPoints.end()?0u:uint32_t(it->second.size());
	HRESULT result=Write_Exact(stream,&count,sizeof(count));
	if (!count || FAILED(result)) return result;
	// Sparse keys are unbounded by the dense prefix. Write each defined
	// entry once, in ascending order independent of INI insertion order.
	for (const auto& [id,cell]:it->second) {
		const int32_t fields[]={id,cell.X,cell.Y};
		result=Write_Exact(stream,fields,sizeof(fields));
		if (FAILED(result)) break;
	}
	return result;
}
HRESULT LoadPoints(const ScenarioClass* owner,IStream* stream) try {
	uint32_t count{};
	if (FAILED(Read_Exact(stream,&count,sizeof(count))) || count>pointLimit) return STG_E_INVALIDHEADER;
	ExtraPoints loaded;
	int32_t previous=WAYPT_COUNT-1;
	for (uint32_t i=0;i<count;++i) {
		int32_t fields[3]{};
		if (FAILED(Read_Exact(stream,fields,sizeof(fields))) || fields[0]<=previous ||
			unsigned(fields[1])>=MAP_CELL_W || unsigned(fields[2])>=MAP_CELL_H) return STG_E_INVALIDHEADER;
		const Cell cell(fields[1],fields[2]);
		if (!ValidPoint(cell)) return STG_E_INVALIDHEADER;
		previous=fields[0];
		loaded.emplace_hint(loaded.end(),previous,cell);
	}
	if (count) extraPoints.insert_or_assign(owner,std::move(loaded));
	return S_OK;
} catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
}
ScenarioClass::~ScenarioClass() { extraPoints.erase(this); }
bool ScenarioClass::Pick_Waypoint(Cell& out) const {
    // Random sound actions only. The editable dense prefix can have holes
    // and no valid-count index. Read it once; avoid maintaining a second
    // random-access list on every edit, restore and map transformation.
    Cell valid[WAYPT_COUNT];
    int dense=0;
    for (const Cell& point:Waypoint)
        if (ValidPoint(point)) valid[dense++]=point;
    const auto owner=extraPoints.find(this);
    const int total=dense+(owner==extraPoints.end() ? 0 : int(owner->second.size()));
    if (!total) return false;
    const int index=Random_Pick(0,total-1);
    if (index<dense) out=valid[index];
    else {
        // Select by key order, not insertion order. Walk the shorter side
        // only on a sparse hit. No allocation or extra random draws.
        const auto& points=owner->second;
        const int left=index-dense, right=total-1-index;
        if (left<=right) {
            auto it=points.begin();
            std::advance(it,left);
            out=it->second;
        } else {
            auto it=points.rbegin();
            std::advance(it,right);
            out=it->second;
        }
    }
    return true;
}
void ScenarioClass::Shift_Waypoints(Cell offset) {
    // Map resize changes every defined coordinate. Apply the translation
    // once in place, before narrowing to the native Cell representation.
    if (!offset.X && !offset.Y) return;
    auto shift=[offset](Cell& point) {
        const int x=int(point.X)+offset.X, y=int(point.Y)+offset.Y;
        if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return false;
        point=Cell(x,y);
        return ValidPoint(point);
    };
    for (Cell& point:Waypoint)
        if (ValidPoint(point) && !shift(point)) point=CELL_NONE;
    auto owner=extraPoints.find(this);
    if (owner==extraPoints.end()) return;
    auto& points=owner->second;
    for (auto it=points.begin();it!=points.end();) {
        if (shift(it->second)) ++it;
        else it=points.erase(it);
    }
    if (points.empty()) extraPoints.erase(owner);
}
bool ScenarioClass::WaypointAt(int32_t id,Cell& out) const {
	if (id<0) return false;
	if (id<WAYPT_COUNT) {
		if (!ValidPoint(Waypoint[id])) return false;
		out=Waypoint[id];
		return true;
	}
	const auto owner=extraPoints.find(this);
	if (owner==extraPoints.end()) return false;
	const auto it=owner->second.find(id);
	if (it==owner->second.end()) return false;
	out=it->second;
	return true;
}
#endif

// FUNCTION: GAMEMD 0x006832C0
ScenarioClass::ScenarioClass(void)
{
	Reset();
	IsReadingScenario = false;
	IsRandom = false;
	Special.Init();

	Scenario = 1;
	Campaign = CAMPAIGN_NONE;
	NextScenarioName[0] = '\0';
	AltNextScenarioName[0] = '\0';

	int i;
	for (i = 0; i < ARRAY_SIZE(Waypoint); i++) {
		Waypoint[i] = CELL_NONE;
	}
	wcscpy(Description, L"");
	wcscpy(UINameLoaded, L"");
	strcpy(ScenarioName, "");
	strcpy(BriefingCSF, "");
	strcpy(UIName, "");
	wcscpy(BriefingText, L"");
	for (i = 0; i < ARRAY_SIZE(GlobalFlags); i++) {
		GlobalFlags[i].VariableName[0] = '\0';
		Set_Global_To(i, false);
	}
	for (i = 0; i < ARRAY_SIZE(LocalFlags); i++) {
		LocalFlags[i].VariableName[0] = '\0';
		Set_Local_To(i, false);
	}
	memset(Views, '\0', sizeof(Views));
}

// FUNCTION: GAMEMD 0x00683560
ScenarioClass::ScenarioClass(NoInitClass const & x) :
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RandomNumber(x),
#endif
	ElapsedTimer(x),
	MissionTimer(x),
	MissionTimerText(x),
	ShroudTimer(x),
	FogTimer(x),
	IceGrowthTimer(x),
	VeinGrowthTimer(x),
	AmbientChangeTimer(x),
	FadeTimer(x)
{
	if (MissionTimerText[0]) {
		MissionTimerTextCSF = StringTable::LoadString(MissionTimerText, NULL, "D:\\ra2mdpost\\Scenario.CPP", 344);
	} else {
		MissionTimerTextCSF = L"";
	}
}

// FUNCTION: GAMEMD 0x00683610
void ScenarioClass::Reset(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	extraPoints.erase(this);
#endif
	Home = WAYPT_HOME;
	AltHome = WAYPT_HOME;
	UniqueID = 1000 * 1000;
	Difficulty = DIFF_NORMAL;
	CDifficulty = DIFF_NORMAL;
	ElapsedTimer = 0;
	ElapsedTimer.Stop();
	PauseTimer = 0;
	PauseTimer.Stop();
	HoldCount = 0;
	IsGamePaused = false;
	MissionTimer = 0;
	MissionTimer.Stop();
	MissionTimerTextCSF = L"";
	MissionTimerText = "";
	ShroudTimer = 0;
	FogTimer = 0;
	IceGrowthTimer = 0;
	VeinGrowthTimer = 0;
	AmbientChangeTimer = 0;
	Theater = THEATER_NONE;
	IntroMovie = VQ_NONE;
	BriefMovie = VQ_NONE;
	WinMovie = VQ_NONE;
	LoseMovie = VQ_NONE;
	ActionMovie = VQ_NONE;
	PostScoreMovie = VQ_NONE;
	PreMapSelectMovie = VQ_NONE;
	TransitTheme = THEME_NONE;
	PlayerHouse = HOUSE_FIRST;
	CarryOverPercent = 0;
	CarryOverCap = 0;
	Percent = 0;
	BridgeCount = 0;
	IsFreeRadar = false;
	IsTrainCargo = false;
	IsTibGrowth = true;
	IsVeinGrowth = true;
	IsIceGrowth = true;
	IsBridgeChanged = false;
	IsGlobalChanged = false;
	IsAmbientLightChanged = false;
	IsEndOfGame = false;
	IsInheritTimer = false;
	IsSkipScore = false;
	IsOneTimeOnly = false;
	IsNoMapSel = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Type == GAME_NORMAL) NextScenarioName[0] = AltNextScenarioName[0] = '\0';
#endif
	IsTruckCrate = false;
	IsMoneyTiberium = false;
	IsIgnoreGlobalAITriggers = false;
	PlayerSideIndex = 0;
	IsMultiplayerOnly = false;
	IsCrateBeenPickedUp = false;
	FadeTimer = 0;
	StartingDropships = 0;
	AmbientLight = 100;
	CurrentAmbientLight = 100;
	DesiredAmbientLight = 100;
	NormalLighting.RedTint = 100;
	NormalLighting.GreenTint = 100;
	NormalLighting.BlueTint = 100;
	NormalLighting.GroundLight = 50;
	NormalLighting.LevelLight = 8;
	IonAmbientLight = 87;
	IonLighting.RedTint = 30;
	IonLighting.GreenTint = 40;
	IonLighting.BlueTint = 75;
	IonLighting.GroundLight = 0;
	IonLighting.LevelLight = 0;
	NukeAmbient = 200;
	NukeLighting.RedTint = 175;
	NukeLighting.GreenTint = 150;
	NukeLighting.BlueTint = 125;
	NukeLighting.GroundLight = 100;
	NukeLighting.LevelLight = 100;
	NukeAmbientChangeRate = 1;
	DominatorAmbient = 150;
	DominatorLighting.RedTint = 85;
	DominatorLighting.GreenTint = 20;
	DominatorLighting.BlueTint = 30;
	DominatorLighting.GroundLight = 0;
	DominatorLighting.LevelLight = 0;
	DominatorAmbientChangeRate = 1;
	InitTime = 10000;
	Stage = 0;
	IsInputLocked = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	IsTiberiumDeathToVisceroid = false;
#else
	IsTiberiumDeathToVisceroid = true;
#endif
	ParTimeEasy = 3600;
	ParTimeMedium = 3600;
	ParTimeDifficult = 3600;
	UnderParTitle[0] = '\0';
	UnderParMessage[0] = '\0';
	OverParTitle[0] = '\0';
	OverParMessage[0] = '\0';
	LSLoadMessage[0] = '\0';
	LSBrief[0] = '\0';
	LS640BriefLocX = 0;
	LS640BriefLocY = 0;
	LS800BriefLocX = 0;
	LS800BriefLocY = 0;
	LS640BkgdName[0] = '\0';
	LS800BkgdName[0] = '\0';
	LS800BkgdPal[0] = '\0';
	TeamsPresent = false;
	NumCoopHumanStartSpots = 4;

	AllowableUnits.Clear();
	AllowableUnitMaximums.Clear();
	AllowableUnitCounts.Clear();

	if (Session.Type == GAME_SKIRMISH) {
		wcscpy(Scen->Description, StringTable::LoadString("GUI:SkirmishGame", NULL, "D:\\ra2mdpost\\Scenario.CPP", 522));
	}
}

// FUNCTION: GAMEMD 0x00683AB0
bool Start_Scenario(char const * name, bool briefing, CampaignType campaign)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::Common::Engine::CanSwitch()) return false;
	YR::Common::Engine::Transition transition(YR::Common::Phase::Initializing);
#endif
	if ((name == NULL || strlen(name) == 0) && campaign != CAMPAIGN_NONE) {
		if (Debug_ForceScenario == true) {
			name = Debug_ScenarioName;
		} else {
			name = Campaigns[campaign]->ScenarioName;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::DebugLog::enabled) {
		NativeSave::WaitForAutoSave(false);
		FrameCost::Flush();
		YR::DebugLog::BeginMatch(Session.Type == GAME_NORMAL ? "campaign" :
			Session.Type == GAME_SKIRMISH ? "skirmish" : "multiplayer", name);
	}
#endif
	Scen->Campaign = campaign;

	DebugString("\n----- Starting scnenario: %s -----\n", name);
	DebugString("Player Count: %d\n", Session.Players.Count());

	strcpy(Scen->ScenarioName, name);
	strupr(Scen->ScenarioName);

	CD::Set_Required_Disk(DISK_ANY);

	if (Session.Type == GAME_NORMAL) {
		if (Scen->Campaign != CAMPAIGN_NONE) {
			CD::Set_Required_Disk((DiskID)Campaigns[Scen->Campaign]->CDNumber);
		}
	} else {
		if (Session.Options.ScenarioIndex != -1) {
			MultiMission * multi = Session.Scenarios[Session.Options.ScenarioIndex];
			if (multi->Is_On_CD((DiskID)CD::Get_Current_Disk(60)) == false) {
				CD::Set_Required_Disk(multi->On_Which_CD());
			}
		}
	}

	Session.Suspended++;

	if (!CD::Force_Available()) {
		if (Session.Type == GAME_INTERNET) {
			FUN_0078ABF0(false, L"");
		}
		return(false);
	}
	Session.Suspended--;

	Hide_Mouse();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresUI::Name missionTheme{};
	// Only missions have a pre-load movie or a mission loading theme.
	// Avoid parsing the entire client skirmish/network map twice.
	if (!YR::Spawn::Enabled() || Session.Type == GAME_NORMAL)
#endif
	{
		CCINIClass ini;
		CCFileClass file(name);
		if (ini.Load(file, true, false)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Session.Type == GAME_NORMAL)
				ini.Get_String("Basic", "LoadingTheme", "", missionTheme, sizeof missionTheme);
#endif
			VQType movie = ini.Get_VQType("Basic", "Intro", VQ_NONE);
			if (movie == VQ_NONE) {
				movie = ini.Get_VQType("Basic", "Brief", movie);
			}
			if (movie != VQ_NONE
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !YR::Spawn::Replay::navigation.restarting
#endif
			) {
				Theme.Stop(false);
				Play_Movie(movie, THEME_NONE, true, true, true);
			}
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Only cancel before the map transition. Once a network session is
	// loading, its peers need the ordinary synchronized departure.
	if (briefing && Session.Type == GAME_NORMAL && GameExit::Quick_Exit_Requested()) {
		Show_Mouse();
		return false;
	}
#endif

	DebugString("Reading scenario: %s\n", name);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const char* loadingSong = missionTheme;
	const char* sideSong = nullptr;
	const int viewNode = YR::Spawn::Replay::ViewNode(Session.Players.Count());
	if (Session.Type != GAME_NORMAL && Session.Players.Count() && Session.Players[viewNode]) {
		int country = Session.Players[viewNode]->Get_Country();
		if (country >= 0 && country < HouseTypes.Count() && HouseTypes[country]) {
			loadingSong = AresUI::ForCountry(country).loading;
			sideSong = AresUI::ForSide(HouseTypes[country]->Side).loading;
		}
	}
	Theme.Play_Song(AresUI::LoadingTheme(Theme, loadingSong, sideSong));
#else
	Theme.Play_Song(Theme.From_Name("LOADING"));
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool began = transition.Begin(Session.Type);
#if defined(YR_X64_DX11)
	// The loading manager takes its canvas and overlay positions from the
	// current video mode. Select it before Compute_Rects / Draw, not after
	// loading has already reduced the PCX to the shell's 800x600 surface.
	const int previousWidth = VisibleRect.Width, previousHeight = VisibleRect.Height;
	const bool switchedForLoading = began && !Debug_Map &&
		(previousWidth != Options.ScreenWidth || previousHeight != Options.ScreenHeight) &&
		Change_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
#endif
	if (!began || !Read_Scenario(name)) {
#else
	if (!Read_Scenario(name)) {
#endif
#if defined(YR_X64_DX11)
		if (switchedForLoading) Change_Display_Mode(previousWidth, previousHeight);
#endif
		Show_Mouse();
		if (Session.Type == GAME_INTERNET) {
			FUN_0078ABF0(false, L"");
		}
		return(false);
	}

	char buffer[25];

	if (Scen->BriefMovie != VQ_NONE) {
		wsprintf(buffer, "%s.VQA", Movies[Scen->BriefMovie]);
	}

	if (Scen->StartingDropships > 0) {
		Dropship_Screen();
	}

	if (briefing
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !YR::Spawn::Replay::navigation.restarting
#endif
	) {
		Play_Movie(Scen->ActionMovie, THEME_NONE, true, true, true);
	}

	if (VisibleRect.Width != Options.ScreenWidth || VisibleRect.Height != Options.ScreenHeight) {
		DebugString("Toggle display mode to %d x %d\n", Options.ScreenWidth, Options.ScreenHeight);
		Change_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
	}

	Free_Interface_Art();
	Options.Set();

	HiddenSurface->Fill(0);
	Update_Visible_Surface(true, HiddenSurface);

	Scen->ElapsedTimer.Start();

	if (Scen->TransitTheme != THEME_NONE) {
		Theme.Queue_Song(Scen->TransitTheme);
	} else {
		Theme.Stop(true);
	}

	FUN_007781A0();

	ScenarioActive = true;
	TacticalActive = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	transition.Commit();
	if (Scen->BriefingText[0] && !Session.Play && !YR::Spawn::Replay::Playing() &&
		GameExtensions::Battle::Campaign(Scen,2,0,YR::Spawn::Replay::navigation.restarting)) {
        extern CCINIClass UIMDINI;
        int briefingTheme=GameExtensions::Battle::BriefingMusic();
        if (briefingTheme<0) briefingTheme=GameExtensions::RuleViews::BriefingTheme(Scen->PlayerSideIndex);
        if (briefingTheme>=0) {Theme.Stop(true);Theme.Queue_Song(ThemeType(briefingTheme));}
        char label[128]{},status[128]{};
        UIMDINI.Get_String("UISettings","ShowBriefingResumeButtonLabel","GUI:Resume",label,sizeof(label));
        UIMDINI.Get_String("UISettings","ShowBriefingResumeButtonStatusLabel","STT:BriefingButtonReturn",status,sizeof(status));
        WWMessageBox().Process(Scen->BriefingText,
            StringTable::LoadString(label,nullptr,"Scenario.cpp",__LINE__),nullptr,nullptr,false,status);
        if (briefingTheme>=0) {
            Theme.Stop(true);
            if (Scen->TransitTheme!=THEME_NONE) Theme.Queue_Song(Scen->TransitTheme);
        }
	}
#endif

	if (Session.Type == GAME_INTERNET) {
		FUN_0078ABF0(false, L"");
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00683EB0
void Pause_Scenario(void)
{
	FUN_00406F00();
	DAT_0083D834 = AudioLevelGetVal(&AudioGroupAttribs1->VolumeLevel);
	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, 0x4000);

	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		DebugString("Paused ElapsedTimer = %ld\n", Scen->ElapsedTimer.Value());
		Scen->ElapsedTimer.Stop();
	}

	Pause_Ingame_Movie(true);

	if (ToolTips != NULL) {
		ToolTips->Activate(false);
	}

	Map.Abort_Drag_Select();
	Map.Override_Mouse_Shape(MOUSE_NORMAL, false);
	Hide_Mouse();
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
	Map.Render();
	Show_Mouse();
}

// FUNCTION: GAMEMD 0x00683FB0
void Resume_Scenario(void)
{
	Map.Revert_Mouse_Shape();

	Scen->ElapsedTimer.Start();
	DebugString("Resume ElapsedTimer = %ld\n", Scen->ElapsedTimer.Value());

	if (ToolTips != NULL) {
		ToolTips->Activate(Options.ToolTips);
	}

	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, DAT_0083D834);
	DAT_0083D834 = 0x4000;
	Pause_Ingame_Movie(false);
	Audio_Resume_All();
}

// FUNCTION: GAMEMD 0x00684060
void __fastcall Hold_Scenario(int seconds)
{
	if (seconds) {
		Scen->PauseTimer = seconds * 60;
		if (Scen->IsGamePaused) {
			return;
		}
		Scen->IsGamePaused = true;
	}

	if (Scen->HoldCount == 0) {
		FUN_00406F00();

		if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
			Scen->ElapsedTimer.Stop();
		}

		DAT_00B054CC = Scen->IsInputLocked;
		if (!DAT_00B054CC) {
			Lock_Scenario_Input();
		}
	}
	Scen->HoldCount++;
}

// FUNCTION: GAMEMD 0x00684180
void Release_Scenario(void)
{
	if (Scen->HoldCount == 0) {
		return;
	}
	Scen->HoldCount--;
	if (Scen->HoldCount != 0) {
		return;
	}

	if (!DAT_00B054CC) {
		Unlock_Scenario_Input();
	}

	Scen->ElapsedTimer.Start();
	Audio_Resume_All();
}

// FUNCTION: GAMEMD 0x00684240
void Lock_Scenario_Input(void)
{
	Map.Abort_Drag_Select();

	if (!Get_Mouse_State()) {
		Hide_Mouse();
	}

	Scen->IsInputLocked = true;
	UserInputLocked = true;
	Keyboard->Clear();
	DAT_00B07784 = 0;
}

// FUNCTION: GAMEMD 0x00684290
void Unlock_Scenario_Input(void)
{
	if (Scen->IsInputLocked == true) {
		while (Get_Mouse_State()) {
			Show_Mouse();
		}
	}

	Scen->IsInputLocked = false;
	UserInputLocked = false;
	Keyboard->Clear();
	DAT_00B07784 = 0;
}

// FUNCTION: GAMEMD 0x006842F0
void Toggle_Display_Mode(bool ingame)
{
	if (ingame) {
		if (VisibleRect.Width != Options.ScreenWidth || VisibleRect.Height != Options.ScreenHeight) {
			DebugString("Toggle display mode to %d x %d\n", Options.ScreenWidth, Options.ScreenHeight);
			Change_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
		}
	} else {
#if defined(YR_X64_DX11)
		if (VisibleRect.Width != Options.ShellWidth || VisibleRect.Height != Options.ShellHeight) {
#else
		if (VisibleRect.Width != Options.ShellWidth && VisibleRect.Height != Options.ShellHeight) {
#endif
			DebugString("Toggle display mode back to shell res\n");
			Change_Display_Mode(Options.ShellWidth, Options.ShellHeight);
		}
	}
}

// FUNCTION: GAMEMD 0x00684370
bool Wait_For_Players_To_Load(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Spawn::LocalMultiplayer()) return true;
#endif
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		return(true);
	}

	CDTimerClass<SystemTimerClass> wait_timeout;
	CDTimerClass<SystemTimerClass> timer = TIMER_SECOND * 5;

	wait_timeout = 60 * TIMER_SECOND;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const auto* config = YR::Spawn::NetworkConfig()) {
		wait_timeout = config->connTimeout;
	}
#endif
	double last_progress = Progress.Get_Current_Progress();

	for (;;) {
		Keyboard->Check();
		Call_Back();

		if (Session.Type == GAME_MODEM && SerialPort) {
			int modemstatus = SerialPort->Get_Modem_Status();
			if ((modemstatus & WinModemClass::CD_SET) == 0) {
				DebugString("Carrier Detect is false. Aborting load wait\n");
				return(false);
			}
		}

		if (wait_timeout <= 0) {
			int loader = 1;
			for (int i = 1; i < Session.Players.Count(); i++) {
				if (Progress.Get_Current_Progress(loader) < 0.999) {
					DebugString("Player %s failed to make it into the game. Dropping %s\n", Narrow_Text(Session.Players[i]->Name), Narrow_Text(Session.Players[i]->Name));
					int id = Session.Players[i]->Player.ID;
					Destroy_Connection(id, 1);
					if (Session.Am_I_Master(Houses[id])) {
						Session.MasterPlayerID = -1;
						memset(Session.MasterPlayerName, 0, sizeof(Session.MasterPlayerName));
					}
					i--;
				}
				loader++;
			}
			return(false);
		}

		double current_progress = Progress.Get_Current_Progress();
		if (current_progress >= 0.9995) {
			Session.Update_Progress(100 + (Scen->IsRandom ? 100 : 0));
			break;
		}

		if (current_progress != last_progress) {
			wait_timeout = 120 * TIMER_SECOND;
			last_progress = current_progress;
		}

		if (timer <= 0) {
			timer = TIMER_SECOND;
			Session.Update_Progress(100 + (Scen->IsRandom ? 100 : 0));
		}
	}
	return(true);
}


void __fastcall Reset_Radar_Event_Cells(void);
void __fastcall FUN_00734210(void);


void __fastcall Set_Frame_Rate_Limit(int value);
void __fastcall FUN_0055AF50(int value);

void __fastcall Set_Palette(PaletteClass const & palette, int rate, void (* callback)(void));
bool Wait_For_Players_To_Load(void);
namespace Game { namespace Network { extern int Tournament;  } }
#include "ownertalk.h"
ConvertClass * __fastcall FUN_0072B380(void);
void __fastcall Multiplayer_Last_Minute_Fixups(bool official);

// FUNCTION: GAMEMD 0x00684620
bool Read_Scenario(char const * fname)
{
	bool read_ok = true;
	char name[_MAX_PATH];

	strcpy(name, fname);

	Frame = 0;

	Scen->IsReadingScenario = true;
	ScenarioInit++;

	char * ext = name + strlen(name) - 4;

	if (stricmp(ext, ".SED") == 0) {
		Scen->IsRandom = true;
		DebugString("Scen->IsRandom = true\n");
	} else {
		Scen->IsRandom = false;
		DebugString("Scen->IsRandom = false\n");
	}

	LoadProgressMgr * manager = NULL;

	if (!Debug_Map) {
		int players = 1;

		if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
			players = Session.Players.Count();
		}

		Progress.Initialize(100.0, players, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.Type == GAME_NORMAL) {
			// Read before the first progress callback. The normal mission read happens later.
			CCFileClass missionFile(YR::Spawn::MissionFile("MISSIONMD.INI"));
			CCINIClass mission;
			if (missionFile.Is_Available() && mission.Load(missionFile, false))
				mission.Get_String(YR::Spawn::MissionSection(fname), "LoadScreenText.Color", "", Progress.MissionColor, sizeof Progress.MissionColor);
		}
#endif

		wchar_t const * prog_msg = NULL;
		wchar_t prog_msg_buffer[129];

		if (Session.Type == GAME_INTERNET && WestwoodOnline_Tournament) {
			swprintf(prog_msg_buffer, StringTable::LoadString("TXT_GAME_ID", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x4af), WestwoodOnline_GameID);
			prog_msg = prog_msg_buffer;
		}

		manager = LoadProgressMgr::Create();
		manager->Compute_Rects();
		Progress.Set_Callback(manager);

		int side = 0;
		if (Session.Type == GAME_NORMAL) {
			if (Scen->Campaign != CAMPAIGN_NONE) {
				side = Campaigns[Scen->Campaign]->CDNumber;
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int house = Session.Players[YR::Spawn::Replay::ViewNode(Session.Players.Count())]->Player.House;
#else
			int house = Session.Players[0]->Player.House;
#endif
			if (house == -3) {
				house = 0;
			}
			side = HouseTypes[house]->Side;
		}
		Scen->PlayerSideIndex = side;
		Progress.Set_Side(side);

		LoadProgressMgr::Create()->Load_Mixes();

		if (Session.Type == GAME_NORMAL) {
			Progress.Set_Graphic_Data("SPLDBR.SHP", NULL, FUN_0072B380());
		} else {
			Progress.Set_Graphic_Data("PROGBARM.SHP", NULL, 0);
		}

		bool single = (Session.Type == GAME_NORMAL);
		Progress.Set_Layout(manager->Text_Origin(), prog_msg, !single, !single);
		Progress.Set_Field78(manager->Get_Row_Width());

		if (PacketTransport != NULL && Session.Type == GAME_INTERNET && Session.Players.Count() > 1) {
			DebugString("Setting addresses for UDP broadcast\n");
			PacketTransport->Clear_Broadcast_Addresses();

			char address[32] = {"xxx.xxx.xxx.xxx"};
			unsigned char net[4];
			unsigned char node[6];

			for (int p = 1; p < Session.Players.Count(); p++) {
				Session.Players[p]->Address.Get_Address(net, node);
				sprintf(address, "%d.%d.%d.%d", node[0], node[1], node[2], node[3]);
				DebugString("Adding broadcast address %s\n", address);
				PacketTransport->Set_Broadcast_Address(address, Session.PlayerPorts[p]);
			}
		}
	}

	if (Scen->IsRandom) {
		read_ok = RandomMapGen.SeedData.Load(name);

		if (read_ok) {
			RandomMapGen.Generate_Random_Map(false, NULL);
			Multiplayer_Last_Minute_Fixups(true);
		}
		strcpy(Scen->ScenarioName, name);
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (YR::Spawn::Replay::Playing()) YR::Spawn::Replay::RestoreInitialState();
		else YR::Spawn::Replay::Snapshot();
#endif
		read_ok = Read_Scenario_INI(name, true);
	}

	if (!Rule->Shroud) {
		Map.Reveal_The_Map(NULL);
	}

	if (!read_ok) {
		DebugString("Error - Unable to read scenario: %s\n", name);
		Set_Palette(GamePalette, 7, Call_Back);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!YR::Spawn::Enabled())
#endif
			WWMessageBox().Process(StringTable::LoadString("TXT_UNABLE_READ_SCENARIO", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x50d), StringTable::LoadString("TXT_OK", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x50d), NULL, NULL, false);

		ScenarioInit--;
		Scen->IsReadingScenario = false;
		if (manager != NULL) {
			Progress.Set_Callback(NULL);
			LoadProgressMgr::Destroy();
		}
		return(false);
	}

	Session.Messages.Init(
		TacticalRect.X + 3, TacticalRect.Y,
		6,
		98,
		7 * 2,
		-1, -1,
		0,
		20,
		98,
		TacticalRect.Width - 6);

	Fill_In_Data();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Finish local media I/O while the loading screen is still active and
	// before telling the other players that this client is ready.
	YR::BattleAssets::Prepare();
#endif
	if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
		Session.Update_Progress(99);
		if (Session.Type == GAME_INTERNET && Session.ViaPacketRouter) {
			OwnerTalk.Wait_For_Router_Shutdown(15000, true);
		}
	}

	Session.Update_Progress(100 + (Scen->IsRandom ? 100 : 0));

	Session.SawGameCompletion = false;
	Session.OutOfSync = false;

	bool all_loaded = Wait_For_Players_To_Load();

	if (Session.Type == GAME_INTERNET) {
		Session.Init_Fixed_Alliances();
	}

	ScenarioInit--;

	if (!Debug_Map) {
		if (all_loaded) {
			Call_Back();
			double progress = Progress.Get_Current_Progress();

			while (progress < 1.0) {
				for (int i = 0; i < Session.Players.Count(); i++) {
					Progress.Set_Progress_Percent(i, 100.0);
				}
				progress = Progress.Get_Current_Progress();
			}
		}
	}

	Scen->IsReadingScenario = false;

	Progress.End();

	if (manager != NULL) {
		Progress.Set_Callback(NULL);
		manager->FUN_00554370();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!all_loaded && Session.Type == GAME_IPX && YR::Spawn::Enabled())
		return YR::Spawn::Fail(L"Not all multiplayer clients completed map loading.");
	if (Session.Type == GAME_IPX && YR::Spawn::NetworkConfig() && !YR::Spawn::ConfirmTechnoRules()) return false;
#endif

	for (int house = Houses.Count() - 1; house >= 0; house--) {
		Houses[house]->FUN_0050D610();
	}

	return(true);
}

// FUNCTION: GAMEMD 0x00684C30
void Fill_In_Data(void)
{
	ScenarioInit++;
	int index;
	for (index = 0; index < Buildings.Count(); index++) {
		Buildings[index]->Update_Buildables();
	}

	Map.Flag_To_Redraw(GS_REDRAW_ALL);

	if (!Debug_Map) {
		Map.Activate(1);

		if (Session.Type == GAME_NORMAL) {
			bool flag = Environment.Globals[0];
			Cell view = Scen->Waypoint[flag ? Scen->AltHome : Scen->Home];

			Scen->Views[0] = Scen->Views[1] = Scen->Views[2] = Scen->Views[3] = view;
			Coord coord = Coord(view);
			coord.Z = Map.Get_Height_GL(coord);
			Map.Set_Tactical_Position(coord);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::LogicSignals::Bind(TagTypes);
#else
	for (index = 0; index < TagTypes.Count(); index++) {
		TagTypeClass * tp = TagTypes[index];

		if (tp->Attaches_To() & 4) {
			MapTags.Add(Find_Or_Make(tp));
		}

		if (tp->Attaches_To() & 0x10) {
			LogicTags.Add(Find_Or_Make(tp));
		}

		if (tp->Attaches_To() & 8) {
			TagClass * tt = Find_Or_Make(tp);
			HouseClass * house = HouseClass::FindByCountryIndex(tt->Class->FirstTrigger->House->House);
			if (house != NULL) {
				house->HouseTags.Add(tt);
			}
		}
	}
#endif

	ScenarioInit--;

	for (index = 0; index < TagTypes.Count(); index++) {
		TagTypeClass * tp = TagTypes[index];
		if (tp->Is_Allow_Win()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto *owner = CampaignRefs::Owner(*tp->FirstTrigger)) owner->Blockage++;
#else
			HouseClass * owner = HouseClass::FindByCountryIndex(tp->FirstTrigger->House->HeapID);
			owner->Blockage++;
#endif
		}
	}

	if (Scen->IsMoneyTiberium) {
		for (int house = 0; house < Houses.Count(); house++) {
			HouseClass * hptr = Houses[house];

			if (hptr != NULL) {
				int money = hptr->Available_Money();
				TiberiumClass const * tib = Tiberiums[0];

				while (money > tib->CreditValue && hptr->Available_Storage() > 0) {
					hptr->Give_Tiberium(1.0f, 0);
					money -= tib->CreditValue;
				}
			}
		}
	}

	Map.Reveal_Technos(true, false);
	WaveClass::Init_Statics();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PrepareBankIndex();
#endif
	Map.Reset_Iterator();
	CellClass * cellptr = Map.Iterate();

	while (cellptr) {
		cellptr->Recalc_Attributes();
		cellptr = Map.Iterate();
	}

#ifdef YR_PATH_BENCHMARK
	YR::BankPath::Tiles::prepared=YR::BankPath::Tiles::refreshes;
#endif
	Map.Compute_Zone_Connections();
	Map.Zone_Reset();
	Map.Reset_All_Subzones();
	Map.Set_WasUnderBridge_Flags();

	if (GasSystem == NULL) {
		GasSystem = new ParticleSystemClass(ParticleSystemTypes[ParticleSystemTypeClass::From_Name("GasCloudSys")], Coord(Cell(10, 10)));
	}

	if (Rule->OreTwinkle != NULL) {
		Map.Reset_Iterator();
		CellClass * cell = Map.Iterate();
		while (cell != NULL) {
			if (cell->Tiberium_Value() != 0) {
				int chance = Rule->OreTwinkleChance - 1;
				if (Scen->RandomNumber(0, chance) == 0) {
					new AnimClass(Rule->OreTwinkle, cell->Center_Coord());
				}
			}
			cell = Map.Iterate();
		}
	}

	Set_Frame_Rate_Limit(Rule->DetailMinFrameRateNormal);
	FUN_0055AF50(Rule->DetailBufferZoneWidth);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void NativeSave::RebuildScenarioIndexes(void (*bindRules)())
{
	YR::ECS::VariableClocks::Invalidate();
	Map.Rebuild_Cell_Signals();
	if (Rule) AresRequirements::RestoreInputs(*Rule);
	// FinalizeRules retimes the restored production lanes. BeginRules
	// clears type bindings and station membership, so wait until the
	// callback has finished before publishing per-building state.
	ProductionIndex::Rebuild();
	if (bindRules) bindRules();
	BuildingIndex::Rebuild();

	// Older saves could retain a stale or duplicate reference in the origin
	// bin after flying through CELL_NONE. Only touch that bin, after swizzling.
	const int originIndex = AircraftTracker.GetVectorIndex(CELL_NONE);
	auto& origin = AircraftTracker.TrackerVectors[originIndex];
	std::unordered_set<TechnoClass*> seen;
	int kept = 0;
	for (int i = 0; i < origin.Count(); ++i) {
		auto* aircraft = origin[i];
		if (!aircraft) continue;
		const Cell recorded = aircraft->GetLastFlightMapCoords();
		if (recorded == CELL_NONE || AircraftTracker.GetVectorIndex(recorded) != originIndex) continue;
		if (seen.insert(aircraft).second) origin[kept++] = aircraft;
	}
	origin.Set_Active(kept);
}

static void RestoreScenarioRules()
{
	// Native saves restore cell values without calling Recalc_Attributes.
	// Rebuild derived data once, after all references have been restored.
	PrepareBankIndex();
	for (int i=0;i<Map.Array.Length() && i<MAP_CELL_TOTAL;++i) {
		const auto* tile=Map.Array[i];
		if (!tile) continue;
		YR::BankPath::banks.Set(i%MAP_CELL_W,i/MAP_CELL_W,tile->Land_Type()==LAND_WATER);
#ifdef YR_PATH_BENCHMARK
		YR::BankPath::Tiles::world.Update(i%MAP_CELL_W,i/MAP_CELL_W,YR::BankPath::Tiles::Sample(*tile));
		++YR::BankPath::Tiles::prepared;
#endif
	}
	GameExtensions::ResetDisplay();
	GameExtensions::RestoreScenarioDisplay(Scen->ScenarioName);
}
#endif

// FUNCTION: GAMEMD 0x00685120
void Post_Load_Game(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeSave::RebuildScenarioIndexes(RestoreScenarioRules);
	// The radar grid also depends on the restored simulation provider.
	GameExtensions::Units::RebuildActorIndexes();
#endif
	BuildingTypeClass::Post_Load_Game();
	TiberiumClass::Post_Load_Game();
	VeinholeMonsterClass::Init(Scen->Theater);
	TerrainTypeClass::Init(Scen->Theater);
	SmudgeTypeClass::Init(Scen->Theater);
	Map.Post_Load_Radar_Fixup();

	TechnoClass::ActionLineTimer.Stop();
	TechnoClass::ActionLineTimer.Start();

	Search.Update_Map_Dimensions(Map.PlayRect);

	IonStormClass::Apply_Secondary_Effect();
	AnimClass::Post_Load_Game();
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
	InvalidateRect(MainWindow, NULL, FALSE);
	FUN_00734210();
	((TechnoClass *)NULL)->ClearSidebarTabObject();
	Reset_Radar_Event_Cells();
}

void __fastcall Sound_Clear_Static(void);
void __fastcall Planning_Reset_State(void);
void __fastcall Init_Campaigns(void);

// FUNCTION: GAMEMD 0x006851F0
void Clear_Scenario(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::Common::Engine::CanClear()) return;
	YR::Common::Engine::ClearingScope clearing;
	GameExtensions::LayerOrder::Clear();
	YR::BankPath::banks.Clear();
#ifdef YR_PATH_BENCHMARK
	YR::BankPath::Tiles::EndWorld();
#endif
	GameExtensions::ClearScenarioDisplay();
	GameExtensions::ResetDisplay();
	NativeSave::WaitForAutoSave(false);
	GameTrace::Flush();
	FrameCost::Flush();
#endif
	int index;

	Scen->UniqueID = 1000 * 1000;
	Scen->RandomNumber.unknown_00 = true;
	DAT_0083D834 = 0x4000;
	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, 0x4000);
	Sound_Clear_Static();

	PlayerPtr = NULL;

	Scen->Reset();

	IonStormClass::Ion_Storm_End();

	for (index = AbstractTypes.Count() - 1; index >= 0; index--) {
		AbstractTypeClass * abstype = AbstractTypes[index];
		if (abstype->What_Am_I() == RTTI_ISOTILETYPE) {
			AbstractTypes.Delete_Index(index);
		}
	}
	Delete_All_Objects();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Clear_Anim_Attachments();
#endif
	for (index = 0; index < IsometricTileTypes.Count(); index++) {
		AbstractTypes.Add(IsometricTileTypes[index]);
	}

	Map.Free_Cells();

	Map.ZoneConnections.Clear();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Modules::bridges.Reset();
#endif

	TagClass::Init();

	for (index = 0; index < ARRAY_SIZE(Scen->GlobalFlags); index++) {
		Scen->Set_Global_To(index, false);
	}

	delete TacticalMap;
	TacticalMap = new Tactical;
	TacticalMap->Reset_Dirty_Rectangles();

	LightSourceClass::Recalc = false;
	while (Objects.Count()) {
		if (Objects[0]->Fetch_RTTI() == RTTI_BULLET) {
			Objects[0]->Release();
		} else {
			delete Objects[0];
		}
	}

	LightSourceClass::Recalc = true;

	while (TagTypes.Count()) {
		delete TagTypes[0];
	}

	MapTags.Clear();
	LogicTags.Clear();

	Scen->ParTimeEasy = 3600;
	Scen->ParTimeMedium = Scen->ParTimeEasy;
	Scen->ParTimeDifficult = Scen->ParTimeEasy;
	Scen->UnderParTitle[0] = '\0';
	Scen->UnderParMessage[0] = '\0';
	Scen->OverParTitle[0] = '\0';
	Scen->OverParMessage[0] = '\0';

	LightSourceClass::Reset();
	IonStormClass::Init();
	EMPulseClass::Reset();
	VeinholeMonsterClass::Reset();
	TiberiumClass::Deinit_Tiberium_Spread_System();
	TiberiumClass::Deinit_Tiberium_Growth_System();
	BombListInstance.Clear();
	KamikazeInstance.Clear();
	AircraftTracker.Clear();
	Planning_Reset_State();

	Map.PlayRect = Rect(0, 0, 0, 0);
	DebugString("Map.Init_Clear()\n");
	Map.Init_Clear();
	DebugString("Logic.Init()\n");
	Logic.Init();

	DebugString("CurrentObjects.Clear()\n");
	CurrentObject.Clear();

	DebugString("Scen->Clear_All_Waypoints()\n");
	Scen->Clear_All_Waypoints();

	DebugString("Init_Campaigns()\n");
	Init_Campaigns();

	if (GasSystem) {
		GasSystem->Clear_System();
		delete GasSystem;
		GasSystem = NULL;
	}

	Scen->RandomNumber.unknown_00 = false;
	FUN_00734210();
	((TechnoClass *)NULL)->ClearSidebarTabObject();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RadarEventClass::Clear();
#endif
	Reset_Radar_Event_Cells();
	Scen->UniqueID = 1000 * 1000;
}

void __fastcall Load_Interface_Art(void);
void __fastcall Stop_Ingame_Movie(void);
void __fastcall Audio_Stop_Events(void);
void __fastcall Speech_Stop(bool a);
void __fastcall FUN_00752CA0(void);
void __fastcall Audio_Level_Fade_To_Zero(AudioLevel * p);
void __fastcall AudioLevelWaitFade(AudioLevel * p);
void __fastcall Darken_Surface(Surface * surface, bool flag);
bool Net2Init_Network(void);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
namespace CopyProtection { bool CheckProtectedData(void); }
#endif
void Disconnect_Gracefully(void);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class MPScoreScreen { public: MPScoreScreen(void); void Present(bool won); };
#else
class MPScoreScreen { public: MPScoreScreen(void); void Present(void); };
#endif
class STLScoreScreen { public: STLScoreScreen(void); void Present(void); };

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// RECORD.BIN describes one scenario. Chaining a campaign mission or a retry
// into the same stream would leave the next map without a verified header.
static void Stop_Scenario_Recording()
{
	if (!YR::Recording::Capturing()) return;
	if (Session.Record) {
		Session.RecordFile.Close();
		Session.Record = false;
	}
	YR::Recording::Reset();
}
#endif

// FUNCTION: GAMEMD 0x00685670
void Do_Win(void)
{
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		if (!Session.Play) {
			Wait_For_End_Of_Queue();
			Disconnect_Gracefully();
		}
	}

	ScenarioActive = false;
	TacticalActive = false;

	Scen->ElapsedTimer.Stop();
	Stop_Ingame_Movie();

	MouseCursor->Erase_Mouse(HiddenSurface);
	MouseCursor->Release_Mouse();
	Map.Set_Default_Mouse(MOUSE_NORMAL, false);
	MouseCursor->Hide_Mouse();

	Audio_Level_Fade_To_Zero(&AudioGroupAttribs1->VolumeLevel);
	AudioLevelWaitFade(&AudioGroupAttribs1->VolumeLevel);

	int timeout = TickCount + 300;

	while (Is_Speaking() && timeout > TickCount) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) break;
#endif
		Call_Back();
	}

	Speech_Stop(true);
	FUN_00752CA0();
	Audio_Stop_Events();
	Sound_Clear_Static();
	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, 0x4000);
	Toggle_Display_Mode(false);

	if (Session.Type != GAME_NORMAL) {
		bool finished = false;

		if (!Session.Play) {
			Session.GamesPlayed++;

			if (Session.Type == GAME_INTERNET) {
				FUN_0078ABF0(true, StringTable::LoadString("TXT_AWAY_SCORESCREEN", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x7e8));
			}

			if (Session.MPGameMode != NULL) {
				if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode->vt_entry_08()) {
					Darken_Surface(NULL, true);
				} else {
					Session.GameName[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					MPScoreScreen().Present(true);
#else
					MPScoreScreen().Present();
#endif
				}
			} else {
				Session.GameName[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				MPScoreScreen().Present(true);
#else
				MPScoreScreen().Present();
#endif
			}

			if (Session.MPGameMode != NULL) {
				finished = Session.MPGameMode->vt_entry_A8();
			}

			Session.CurGame++;
			if (Session.CurGame >= 4) {
				Session.CurGame = 3;
			}
		}

		if (!finished) {
			Session.GameName[0] = 0;
			if (Session.MPGameMode != NULL) {
				Session.MPGameMode->vt_entry_A4(true);
			}
			GameActive = false;
			FUN_0078ABF0(false, L"");
			return;
		}

		Session.MPGameMode->vt_entry_AC();
		FUN_0078ABF0(false, L"");
	}

	Play_Movie(Scen->WinMovie, THEME_NONE, true, true, true);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// No second header is available for the next mission. Return to the
	// main loop, which closes the playback file and restores the cursor.
	if (Session.Play || GameExit::Quick_Exit_Requested()) {
		GameActive = false;
		return;
	}
#endif
	if (!Session.Play) {
		Keyboard->Clear();

		if (!Scen->IsSkipScore) {
			STLScoreScreen().Present();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) {
			GameActive = false;
			return;
		}
#endif

		if (Scen->PostScoreMovie != VQ_NONE) {
			Play_Movie(Scen->PostScoreMovie, THEME_NONE, true, true, true);
		}
		if (Scen->PreMapSelectMovie != VQ_NONE) {
			Play_Movie(Scen->PreMapSelectMovie, THEME_NONE, true, true, true);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* launch = YR::Spawn::Current();
		if (launch ? !launch->CanAdvanceMission(*Scen) : Scen->IsOneTimeOnly) {
#else
		if (!CopyProtection::CheckProtectedData() || Scen->IsOneTimeOnly) {
#endif
			GameActive = false;
			MouseCursor->Show_Mouse();
			return;
		}

		if (Scen->IsEndOfGame) {
			if (Scen->Campaign != CAMPAIGN_NONE) {
				Play_Movie(Campaigns[Scen->Campaign]->FinalMovie, THEME_NONE, true, true, true);
			}
			Show_Who_Was_Responsible();
			GameActive = false;
			MouseCursor->Show_Mouse();
			return;
		}

		bool skip = false;
		if (Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) {
			if (Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
				skip = true;
			}
		}

		if (!skip) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int choice=GameExtensions::Battle::Campaign(Scen,3,
				Scen->IsNoMapSel ? (Scen->GlobalFlags[1].Value ? 2 : 1) : 0);
			if (launch) {
				if (!YR::Spawn::SelectNextMission(*Scen, choice)) {
					YR::DebugLog::Write("campaign: no valid next mission for %s", Scen->ScenarioName);
					GameActive = false;
					MouseCursor->Show_Mouse();
					return;
				}
				YR::Spawn::Replay::Finish();
				YR::Spawn::BeginNextMission(*Scen);
			} else if (choice) {
				if (choice==2) {
#else
			if (Scen->IsNoMapSel) {
				if (Scen->GlobalFlags[1].Value) {
#endif
					Map_Select_Advance(Scen, Scen->AltNextScenarioName);
				} else {
					Map_Select_Advance(Scen, Scen->NextScenarioName);
				}
			} else {
				MouseCursor->Show_Mouse();
				Map_Selection(Scen);
				MouseCursor->Hide_Mouse();
			}
		}

		Keyboard->Clear();
	}

	MouseCursor->Show_Mouse();

	Environment.Store();

	Scen->Scenario++;

	int saved_ai_players;
	int saved_difficulties[8];
	int saved_countries[8];
	int saved_colors[8];
	NodeNameType * saved_slots[8];

	if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
		if (Session.Type == GAME_IPX) {
			PacketTransport->Close_Socket();
			if (PacketTransport != NULL) {
				delete PacketTransport;
			}
			PacketTransport = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			PacketTransport = new UDPInterfaceClass;
#else
			PacketTransport = new IPXInterfaceClass;
#endif
		}

		PacketTransport->Init();

		saved_ai_players = Session.Options.AIPlayers;
		memcpy(saved_slots, Session.Slots, sizeof(saved_slots));
		memcpy(saved_colors, Session.Options.AISlots.Colors, sizeof(saved_colors));
		memcpy(saved_countries, Session.Options.AISlots.Countries, sizeof(saved_countries));
		memcpy(saved_difficulties, Session.Options.AISlots.Difficulties, sizeof(saved_difficulties));

		if (!Net2Init_Network()) {
			if (PacketTransport != NULL) {
				delete PacketTransport;
				PacketTransport = NULL;
			}
			GameActive = false;
			return;
		}

		Session.Options.AIPlayers = saved_ai_players;
		for (int i = 0; i < 8; i++) {
			Session.Options.AISlots.Difficulties[i] = saved_difficulties[i];
			Session.Options.AISlots.Countries[i] = saved_countries[i];
			Session.Options.AISlots.Colors[i] = saved_colors[i];
			Session.Slots[i] = saved_slots[i];
		}
		Keyboard->Clear();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameActive = true;
#else
	GameActive = CopyProtection::CheckProtectedData();
	if (!GameActive) {
		MouseCursor->Show_Mouse();
		return;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Stop_Scenario_Recording();
	// Loading resets Scen and writes ScenarioName. Keep the input independent
	// of that buffer for the entire load.
	char nextMission[sizeof Scen->ScenarioName];
	strcpy_s(nextMission, Scen->ScenarioName);
	while (!Start_Scenario(nextMission, true, Scen->Campaign)) {
#else
	while (!Start_Scenario(Scen->ScenarioName, true, Scen->Campaign)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) {
			GameActive = false;
			return;
		}
		if (YR::Spawn::Enabled()) {
			YR::DebugLog::Write("campaign: failed to start %s", nextMission);
			GameActive = false;
			YR::Spawn::Fail(L"Unable to load the next campaign mission.");
			return;
		}
#endif
	}

	if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
		Session.Create_Connections();

		if (Session.Type == GAME_IPX) {
			Ipx.Set_Timing((Ipx.Global_Response_Time() + 2 < 15 ? 15 : Ipx.Global_Response_Time() + 2), -1, 600, true);
			Ipx.Set_External_Timing((Ipx.Global_Response_Time() + 2 < 60 ? 60 : Ipx.Global_Response_Time() + 2), -1, 600);
		} else if (Session.Type == GAME_INTERNET && Session.PrecalcDesiredFrameRate == 0) {
			Ipx.Set_Timing((Ipx.Global_Response_Time() + 2 < 60 ? 60 : Ipx.Global_Response_Time() + 2), -1, 600, true);
		}
	}

	Environment.Restore();

	if (ToolTips != NULL) {
		ToolTips->Activate(Options.ToolTips);
	}

	Map.Render();
	Set_Palette(GamePalette, 7, Call_Back);
}

// FUNCTION: GAMEMD 0x00685DC0
void Do_Lose(void)
{
	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		if (!Session.Play) {
			Wait_For_End_Of_Queue();
			Disconnect_Gracefully();
		}
	}

	ScenarioActive = false;
	TacticalActive = false;

	Scen->ElapsedTimer.Stop();
	Stop_Ingame_Movie();

	MouseCursor->Erase_Mouse(HiddenSurface);
	MouseCursor->Release_Mouse();
	Map.Set_Default_Mouse(MOUSE_NORMAL, false);
	MouseCursor->Hide_Mouse();
	Toggle_Display_Mode(false);

	Audio_Level_Fade_To_Zero(&AudioGroupAttribs1->VolumeLevel);
	AudioLevelWaitFade(&AudioGroupAttribs1->VolumeLevel);

	int timeout = TickCount + 300;

	while (Is_Speaking() && timeout > TickCount) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) break;
#endif
		Call_Back();
	}

	Speech_Stop(true);
	FUN_00752CA0();
	Audio_Stop_Events();
	Sound_Clear_Static();
	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, 0x4000);

	bool finished = false;

	if (Session.Type != GAME_NORMAL) {
		if (!Session.Play) {
			Session.GamesPlayed++;

			if (Session.Type == GAME_INTERNET) {
				FUN_0078ABF0(true, StringTable::LoadString("TXT_AWAY_SCORESCREEN", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x9bc));
			}

			if (Session.MPGameMode != NULL) {
				if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode->vt_entry_08()) {
					Darken_Surface(NULL, true);
				} else {
					Session.GameName[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					MPScoreScreen().Present(false);
#else
					MPScoreScreen().Present();
#endif
				}
			} else {
				Session.GameName[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				MPScoreScreen().Present(false);
#else
				MPScoreScreen().Present();
#endif
			}

			if (Session.MPGameMode != NULL) {
				finished = Session.MPGameMode->vt_entry_A8();
			}

			Session.CurGame++;
			if (Session.CurGame >= 4) {
				Session.CurGame = 3;
			}
		}

		if (!finished) {
			Session.GameName[0] = 0;
			if (Session.MPGameMode != NULL) {
				Session.MPGameMode->vt_entry_A4(false);
			}
			GameActive = false;
			FUN_0078ABF0(false, L"");
			return;
		}

		Session.MPGameMode->vt_entry_AC();
		FUN_0078ABF0(false, L"");
	}

	Play_Movie(Scen->LoseMovie, THEME_NONE, true, true, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExit::Quick_Exit_Requested()) {
		GameActive = false;
		return;
	}
#endif
	Darken_Surface(NULL, true);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool retry = finished;
	// A failed deep load may have cleared the old world. Never retain Scen pointers.
	char retryName[_MAX_PATH] = {};
	const auto retryCampaign = Scen->Campaign;
	strcpy_s(retryName, Scen->ScenarioName);
	if (Session.Type == GAME_NORMAL && !Session.Play && !YR::Spawn::Replay::Playing()) {
		const bool canLoad = !YR::Spawn::SaveLoadDisabled();
		while (!GameExit::Quick_Exit_Requested()) {
			const int choice = WWMessageBox().Process(
				StringTable::LoadString("TXT_TO_REPLAY", nullptr, __FILE__, __LINE__),
				StringTable::LoadString("TXT_YES", nullptr, __FILE__, __LINE__),
				StringTable::LoadString("TXT_NO", nullptr, __FILE__, __LINE__),
				canLoad ? StringTable::LoadString("GUI:LOADGAME", nullptr, __FILE__, __LINE__) : nullptr, false);
			if (choice != 2 || !canLoad) {
				retry = choice == 0;
				break;
			}
			if (!LoadOptionsClass().Load()) continue;
			Stop_Scenario_Recording();
			Environment.Restore();
			if (ToolTips) ToolTips->Activate(Options.ToolTips);
			Map.Render();
			return;
		}
	}
	if (retry) {
#else
	if ((Session.Type == GAME_NORMAL && !Session.Play && WWMessageBox().Process(StringTable::LoadString("TXT_TO_REPLAY", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x9ff), StringTable::LoadString("TXT_YES", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x9ff), StringTable::LoadString("TXT_NO", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0x9ff), NULL, false) == 0) || finished) {
#endif
		if (Session.Type == GAME_INTERNET) {
			FUN_0078ABF0(true, StringTable::LoadString("TXT_AWAY_LOADING", NULL, "D:\\ra2mdpost\\Scenario.CPP", 0xa06));
		}

		int saved_ai_players;
		int saved_difficulties[8];
		int saved_countries[8];
		int saved_colors[8];
		NodeNameType * saved_slots[8];

		if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
			if (Session.Type == GAME_IPX) {
				PacketTransport->Close_Socket();
				if (PacketTransport != NULL) {
					delete PacketTransport;
				}
				PacketTransport = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				PacketTransport = new UDPInterfaceClass;
#else
				PacketTransport = new IPXInterfaceClass;
#endif
			}

			PacketTransport->Init();

			saved_ai_players = Session.Options.AIPlayers;
			memcpy(saved_slots, Session.Slots, sizeof(saved_slots));
			memcpy(saved_colors, Session.Options.AISlots.Colors, sizeof(saved_colors));
			memcpy(saved_countries, Session.Options.AISlots.Countries, sizeof(saved_countries));
			memcpy(saved_difficulties, Session.Options.AISlots.Difficulties, sizeof(saved_difficulties));

			if (!Net2Init_Network()) {
				if (PacketTransport != NULL) {
					delete PacketTransport;
					PacketTransport = NULL;
				}
				GameActive = false;
				if (Session.Type == GAME_INTERNET) {
					FUN_0078ABF0(false, L"");
				}
				return;
			}

			Session.Options.AIPlayers = saved_ai_players;
			for (int i = 0; i < 8; i++) {
				Session.Options.AISlots.Difficulties[i] = saved_difficulties[i];
				Session.Options.AISlots.Countries[i] = saved_countries[i];
				Session.Options.AISlots.Colors[i] = saved_colors[i];
				Session.Slots[i] = saved_slots[i];
			}
			Keyboard->Clear();
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Stop_Scenario_Recording();
		Start_Scenario(retryName, false, retryCampaign);
#else
		Start_Scenario(Scen->ScenarioName, false, Scen->Campaign);
#endif

		if ((Session.Type == GAME_IPX || Session.Type == GAME_INTERNET) && Session.MPGameMode != NULL && Session.MPGameMode->vt_entry_08()) {
			Session.Create_Connections();

			if (Session.Type == GAME_IPX) {
				Ipx.Set_Timing(Ipx.Global_Response_Time() + 2 < 15 ? 15 : Ipx.Global_Response_Time() + 2, -1, 600, true);
				Ipx.Set_External_Timing(Ipx.Global_Response_Time() + 2 < 60 ? 60 : Ipx.Global_Response_Time() + 2, -1, 600);
			} else if (Session.Type == GAME_INTERNET && Session.PrecalcDesiredFrameRate == 0) {
				Ipx.Set_Timing(Ipx.Global_Response_Time() + 2 < 60 ? 60 : Ipx.Global_Response_Time() + 2, -1, 600, true);
			}
		}

		Environment.Restore();

		if (ToolTips != NULL) {
			ToolTips->Activate(Options.ToolTips);
		}

		Map.Render();

		if (Session.Type == GAME_INTERNET) {
			FUN_0078ABF0(false, L"");
		}
	} else {
		GameActive = false;
	}
}

// FUNCTION: GAMEMD 0x006863E0
void Do_Restart(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Session.Play) {
		GameActive = false;
		return;
	}
	Stop_Scenario_Recording();
#endif
	Load_Interface_Art();
	Toggle_Display_Mode(false);
	ScenarioActive = false;
	TacticalActive = false;

	if (ToolTips != NULL) {
		ToolTips->Activate(false);
	}

	Scen->ElapsedTimer.Stop();
	Stop_Ingame_Movie();

	CDTimerClass<SystemTimerClass> timer;
	timer = 60;
	Theme.Stop(true);

	Audio_Stop_Events();
	Sound_Clear_Static();
	Speech_Stop(true);
	FUN_00752CA0();
	Map.Set_Default_Mouse(MOUSE_NORMAL, false);
	Keyboard->Clear();

	Start_Scenario(Scen->ScenarioName, false, Scen->Campaign);
	Environment.Restore();

	while (timer > 0) {
		Call_Back();
	}
	Keyboard->Clear();

	if (ToolTips != NULL) {
		ToolTips->Activate(Options.ToolTips);
	}
	Map.Render();
}

// FUNCTION: GAMEMD 0x00686570
void Do_Abort(void)
{
	ScenarioActive = false;
	TacticalActive = false;

	Scen->ElapsedTimer.Stop();
	Scen->Scenario = 1;

	Stop_Ingame_Movie();
	Keyboard->Clear();

	MouseCursor->Erase_Mouse(HiddenSurface);
	MouseCursor->Release_Mouse();
	Map.Set_Default_Mouse(MOUSE_NORMAL, false);
	Theme.Stop(true);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!GameExit::Quick_Exit_Requested())
#endif
	{
		Audio_Level_Fade_To_Zero(&AudioGroupAttribs1->VolumeLevel);
		VoxClass::Play("EVA_BattleControlTerminated", 2, -1);
		AudioLevelWaitFade(&AudioGroupAttribs1->VolumeLevel);

		int timeout = TickCount + 300;
		while (Is_Speaking() && timeout > TickCount) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExit::Quick_Exit_Requested()) break;
#endif
			Call_Back();
		}
	}

	Speech_Stop(true);
	FUN_00752CA0();
	Audio_Stop_Events();
	Sound_Clear_Static();
	AudioLevelSet(&AudioGroupAttribs1->VolumeLevel, 0x4000);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!GameExit::Quick_Exit_Requested())
#endif
		Toggle_Display_Mode(false);
	GameActive = false;
}

// FUNCTION: GAMEMD 0x00686700
void ScenarioClass::Set_Scenario_Name(char const * name)
{
	if (name != NULL) {
		strncpy(ScenarioName, name, sizeof(ScenarioName));
		ScenarioName[ARRAY_SIZE(ScenarioName) - 1] = '\0';
	}
}

// FUNCTION: GAMEMD 0x00686730
bool Read_Scenario_INI(char const * fname, bool)
{
	if (CD::Force_Available() == false) {
		return(false);
	}

	Frame = 0;

	CCINIClass ini;
	CCFileClass file(fname);

	DebugString("Read_Scenario_INI - Filename is %s\n", fname);

	int result = ini.Load(file, true);

	if (result == 0) {
		DebugString("Scenario ini load failed!\n");
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Resolve shared mission rules once before both preview and play.
	// Network and skirmish maps must not depend on additional local files.
	if (Session.Type == GAME_NORMAL) ini.Load_Includes(fname, true);
	if (const auto* cfg = YR::Spawn::Current(); cfg && cfg->HasRoster() &&
			ini.Get_Bool("Basic", "RandomMap", false)) {
		if (!RandomMapGen.SeedData.Read_Client_Seed(ini, cfg->seed))
			return YR::Spawn::Fail(L"Invalid [RandomMap] NumPlayers or Theater.");
		if (const auto* error = YR::Spawn::StartError(*cfg, RandomMapGen.SeedData.NumPlayers))
			return YR::Spawn::Fail(error);
		Scen->IsRandom = true;
		Scen->Set_Scenario_Name(fname);
		if (!RandomMapGen.Generate_Random_Map(false, nullptr, &ini))
			return YR::Spawn::Fail(L"Unable to generate the client random map.");
		if (!YR::Spawn::ValidateStarts()) return false;
		Session.MPGameMode->StartingPositionsToHouseBaseCells(true);
		Multiplayer_Last_Minute_Fixups(true);
		return true;
	}
	if (YR::Spawn::Enabled() && !ini.Is_Present("Map", "Size")) return false;
#endif
	strcpy(Scen->ScenarioName, fname);

	bool ok = Read_Scenario_INI(ini);
	return(ok);
}

void Create_Units(bool official);

static void Remove_AI_Players(void)
{
	for (int i = 0; i < Houses.Count(); i++) {
		int aicount = 0;
		HouseClass * housep = Houses[i];
		if (housep->IsHuman == false && !housep->Class->IsMultiplayPassive) {
			aicount++;
			if (aicount > Session.Options.AIPlayers) {
				housep->Clobber_All();
			}
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static const YR::Spawn::Config* SpawnRoster()
{
	const auto* spawn = YR::Spawn::Current();
	return spawn && spawn->HasRoster() ? spawn : nullptr;
}

extern HouseClass* DAT_00AC1198;

static wchar_t const* SpawnAIName(int difficulty)
{
	// CnCNet names opponents by their lobby setting, before CompEasyBonus
	// or a separate HandicapDifficulty override changes their actual bonuses.
	char const* label = nullptr;
	switch (difficulty) {
		case DIFF_EASY:   label = "GUI:AIHard"; break;
		case DIFF_NORMAL: label = "GUI:AINormal"; break;
		case DIFF_HARD:   label = "GUI:AIEasy"; break;
	}
	if (label) {
		auto const* text = StringTable::LoadString(label, nullptr, __FILE__, __LINE__);
		if (text && *text && wcsncmp(text, L"MISSING:", 8)) return text;
	}
	return StringTable::LoadString("TXT_COMPUTER", nullptr, __FILE__, __LINE__);
}
#endif

// FUNCTION: GAMEMD 0x00686890
void Multiplayer_Last_Minute_Fixups(bool official)
{
	if ((Session.Options.AIPlayers + Session.Players.Count() < Rule->MaxPlayers) && !Debug_Map) {
		Remove_AI_Players();
	}
	Call_Back();

	if (!Debug_Map) {
		int save_init = ScenarioInit;
		ScenarioInit = 0;
		if (Session.MPGameMode != NULL) {
			Session.MPGameMode->StartingPositionsToHouseBaseCells2(official);
			Session.MPGameMode->Create_Starting_Objects();
		} else {
			Create_Units(official);
		}
		ScenarioInit = save_init;
	}
	Session.Update_Progress(93);
	Call_Back();

	if (Session.Options.Goodies) {
		int count = MAX(Rule->CrateMinimum, Session.NumPlayers);
		count = MIN(count, Rule->CrateMaximum);
		for (int index = 0; index < count; index++) {
			Map.Place_Random_Crate();
		}
	}
	Call_Back();

	Map.Compute_Start_Pos();

	HouseClass * special_hptr = HouseClass::FindByCountryIndex(HouseTypeClass::From_Name("Special"));

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* spawn = SpawnRoster();
#endif
	for (int i = 0; i < Houses.Count(); i++) {
		Houses[i]->Base.House = Houses[i];

		if (!Houses[i]->IsHuman && !Houses[i]->Class->IsMultiplayPassive) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Houses[i]->PickEnemyTimer = Houses[i]->AI_Rule_Value(Rule->AIHateDelays);
#else
			Houses[i]->PickEnemyTimer = Rule->AIHateDelays[Houses[i]->Difficulty];
#endif

			int available_money = Houses[i]->Available_Money();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Houses[i]->Refund_Money((int)((Houses[i]->AI_Rule_Value(Rule->MultiplayerAICreditMultipliers) / 100.0) * available_money));
#else
			Houses[i]->Refund_Money((int)((Rule->MultiplayerAICreditMultipliers[Houses[i]->Difficulty] / 100.0) * available_money));
#endif
		}

		if (Houses[i]->Class->IsMultiplayPassive) {
			Houses[i]->Class->IsWallOwner = false;
		} else {
			Houses[i]->Class->IsWallOwner = true;
		}

		if (Houses[i] != special_hptr
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& (!spawn || spawn->specialHouseIsAlly)
#endif
		) {
			Houses[i]->Make_Ally(special_hptr, false);
			special_hptr->Make_Ally(Houses[i], false);
		}
	}

	if (Session.MPGameMode != NULL) {
		Session.MPGameMode->AllyTeams();
		Session.MPGameMode->vt_entry_8C();
	}
	Scen->FUN_0068C050();
	memset(Session.PlayerChatEnabled, true, sizeof(Session.PlayerChatEnabled));
}

#include "beacon.h"
extern wchar_t DAT_00887734[];
extern char DAT_00889F64[];
bool __fastcall Prep_For_Side(int side);
void __fastcall FUN_005EE9D0(bool official);
void Clear_Radar_Events(void);
extern BeaconManagerClass BeaconManager;
extern CCINIClass UIMDINI;

int FUN_0068BFE0(void);

// FUNCTION: GAMEMD 0x00686B20
bool Read_Scenario_INI(CCINIClass & ini, bool is_mapgen)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Reject before either multiplayer preview or the full loader allocates cells.
	const Rect dimensions = ini.Get_Rect("Map", "Size", Rect(1, 1, 50, 50));
	if (!MapLimits::Valid(dimensions.Width, dimensions.Height)) {
		DebugString("Rejected [Map] Size=%d x %d (maximum width + height is 800)\n",
			dimensions.Width, dimensions.Height);
		return false;
	}
#endif
	char buffer[32];
	char savename[36];
	bool preview = (Session.Type == GAME_NORMAL);

	ScenarioInit++;

	DebugString("Clearing old scenario\n");

again:
	if (!preview) {
		Clear_Scenario();
	}

	if (Session.Type == GAME_NORMAL) {
		Scen->Difficulty = (DiffType)Options.Difficulty;
		Scen->CDifficulty = (DiffType)(DIFF_COUNT - 1 - Options.Difficulty);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (const auto* spawn = YR::Spawn::Current(); spawn && spawn->mode == YR::Spawn::Mode::Mission)
			Scen->CDifficulty = static_cast<DiffType>(spawn->computerDifficulty);
#endif
		Scen->Special.IsFogOfWar = false;
		Special.IsFogOfWar = false;
	} else {
		Scen->Difficulty = (DiffType)Session.Options.AIDifficulty;
		Scen->CDifficulty = (DiffType)(DIFF_COUNT - 1 - Scen->Difficulty);
		Scen->Special.IsFogOfWar = Session.Options.FogOfWar;
		Special.IsFogOfWar = Session.Options.FogOfWar;
	}

	char const * const BASIC = "Basic";
	Scen->InitTime = ini.Get_Int(BASIC, "InitTime", 10000);
	bool official = ini.Get_Bool(BASIC, "Official", false);

	CCINIClass mini;
	CCFileClass cfile;

	if (Session.Type == GAME_NORMAL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The client can supply the complete mission as spawnmap.ini.
		const auto* ext = strrchr(Scen->ScenarioName, '.');
		if (!preview && !(YR::Spawn::Enabled() && ext && !_stricmp(ext, ".ini"))) {
			char sidecar[_MAX_FNAME + 4]{};
			_splitpath_s(Scen->ScenarioName, nullptr, 0, nullptr, 0, sidecar, _MAX_FNAME, nullptr, 0);
			strcat_s(sidecar, ".INI");
			cfile.Set_Name(sidecar);
#else
		if (!preview) {
			_splitpath(Scen->ScenarioName, NULL, NULL, buffer, NULL);
			strcat(buffer, ".INI");
			cfile.Set_Name(buffer);
#endif

			if (cfile.Is_Available()) {
				mini.Load(cfile, false);
				Rule->Addition(mini);
			}
			cfile.Close();
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const char* missionKey = YR::Spawn::MissionSection(Scen->ScenarioName);
		cfile.Set_Name(YR::Spawn::MissionFile("MISSIONMD.INI"));
#else
		const char* missionKey = Scen->ScenarioName;
		cfile.Set_Name("MISSIONMD.INI");
#endif
		if (cfile.Is_Available()) {
			mini.Load(cfile, false);

			Scen->Description[0] = L'\0';
			if (mini.Is_Present(missionKey, "Name")) {
				mini.Get_UnicodeString(missionKey, "Name", DAT_00887734, Scen->Description, ARRAY_SIZE(Scen->Description));
			}

			Scen->BriefingText[0] = L'\0';
			if (mini.Is_Present(missionKey, "Briefing")) {
				mini.Get_String(missionKey, "Briefing", DAT_00889F64, Scen->BriefingCSF, sizeof(Scen->BriefingCSF));
				if (strlen(Scen->BriefingCSF) != 0) {
					wcsncpy(Scen->BriefingText, StringTable::LoadString(Scen->BriefingCSF, NULL, "D:\\ra2mdpost\\Scenario.CPP", 0xc5f), ARRAY_SIZE(Scen->BriefingText));
					Scen->BriefingText[ARRAY_SIZE(Scen->BriefingText) - 1] = L'\0';
				}
			}

			Scen->UIName[0] = '\0';
			if (mini.Is_Present(missionKey, "UIName")) {
				mini.Get_String(missionKey, "UIName", DAT_00889F64, Scen->UIName, sizeof(Scen->UIName));
				if (strlen(Scen->UIName) != 0) {
					wcsncpy(Scen->Description, StringTable::LoadString(Scen->UIName, NULL, "D:\\ra2mdpost\\Scenario.CPP", 0xc6b), ARRAY_SIZE(Scen->Description));
					Scen->Description[ARRAY_SIZE(Scen->Description) - 1] = L'\0';

					sprintf(savename, "%sSav", Scen->UIName);
					wcsncpy(Scen->UINameLoaded, StringTable::LoadString(savename, NULL, "D:\\ra2mdpost\\Scenario.CPP", 0xc6f), ARRAY_SIZE(Scen->UINameLoaded));
					if (wcsncmp(Scen->UINameLoaded, L"MISSING:", 8) == 0) {
						wcsncpy(Scen->UINameLoaded, Scen->Description, ARRAY_SIZE(Scen->UINameLoaded));
					}
					Scen->UINameLoaded[ARRAY_SIZE(Scen->UINameLoaded) - 1] = L'\0';
				}
			}

			Scen->LSLoadMessage[0] = '\0';
			if (mini.Is_Present(missionKey, "LSLoadMessage")) {
				mini.Get_String(missionKey, "LSLoadMessage", DAT_00889F64, Scen->LSLoadMessage, sizeof(Scen->LSLoadMessage));
			}

			Scen->LSBrief[0] = '\0';
			if (mini.Is_Present(missionKey, "LSLoadBriefing")) {
				mini.Get_String(missionKey, "LSLoadBriefing", DAT_00889F64, Scen->LSBrief, sizeof(Scen->LSBrief));
			}

			if (mini.Is_Present(missionKey, "LS640BriefLocX")) {
				Scen->LS640BriefLocX = mini.Get_Int(missionKey, "LS640BriefLocX", Scen->LS640BriefLocX);
			}
			if (mini.Is_Present(missionKey, "LS640BriefLocY")) {
				Scen->LS640BriefLocY = mini.Get_Int(missionKey, "LS640BriefLocY", Scen->LS640BriefLocY);
			}
			if (mini.Is_Present(missionKey, "LS800BriefLocX")) {
				Scen->LS800BriefLocX = mini.Get_Int(missionKey, "LS800BriefLocX", Scen->LS800BriefLocX);
			}
			if (mini.Is_Present(missionKey, "LS800BriefLocY")) {
				Scen->LS800BriefLocY = mini.Get_Int(missionKey, "LS800BriefLocY", Scen->LS800BriefLocY);
			}

			Scen->LS640BkgdName[0] = '\0';
			if (mini.Is_Present(missionKey, "LS640BkgdName")) {
				mini.Get_String(missionKey, "LS640BkgdName", DAT_00889F64, Scen->LS640BkgdName, sizeof(Scen->LS640BkgdName));
			}

			Scen->LS800BkgdName[0] = '\0';
			if (mini.Is_Present(missionKey, "LS800BkgdName")) {
				mini.Get_String(missionKey, "LS800BkgdName", DAT_00889F64, Scen->LS800BkgdName, sizeof(Scen->LS800BkgdName));
			}

			Scen->LS800BkgdPal[0] = '\0';
			if (mini.Is_Present(missionKey, "LS800BkgdPal")) {
				mini.Get_String(missionKey, "LS800BkgdPal", DAT_00889F64, Scen->LS800BkgdPal, sizeof(Scen->LS800BkgdPal));
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Battle::LoadSettings(*Scen,mini,missionKey);
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (const auto* spawn = YR::Spawn::Current(); spawn && !Scen->Description[0])
			wcsncpy_s(Scen->Description, spawn->mapName, _TRUNCATE);
#endif
	}

	int i;
	for (i = 0; i < ARRAY_SIZE(Scen->HouseIndices); i++) {
		Scen->HouseIndices[i] = -1;
	}

	if (Session.Type != GAME_NORMAL) {
		Scen->Read_Waypoints(ini);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool generateStarts = is_mapgen && SpawnRoster();
		if (!generateStarts && !YR::Spawn::ValidateStarts()) {
			--ScenarioInit;
			return false;
		}
#endif
		if (Scen->IsRandom) {
			for (i = 0; i < ARRAY_SIZE(Scen->HouseHomeCells); i++) {
				Cell cell = Scen->HouseHomeCells[i];
				Scen->Waypoint[i] = cell;
			}
		}

		Rule->Do_HouseTypes(*RuleINI);
		Rule->General(*RuleINI);
		for (i = 0; i < HouseTypes.Count(); i++) {
			HouseTypes[i]->Read_INI(*RuleINI);
		}

		Assign_Houses();

		Rect size = ini.Get_Rect("Map", "Size", Rect(1, 1, 50, 50));
		Map.Set_Map_Dimensions(size, true, 0, true);
		if (!Scen->IsRandom) {
			Scen->ReadStartPoints(ini);
		}
		size = ini.Get_Rect("Map", "LocalSize", Map.LocalRect);
		Map.Set_Local_Dimensions(size);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!generateStarts) {
#endif
		Session.MPGameMode->StartingPositionsToHouseBaseCells(official);
		if (Session.WOLWelcomeChoice == 2) {
			FUN_005EE9D0(official);
		} else {
			Session.MPGameMode->StartingPositionsToHouseBaseCells2(official);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
#endif
	}

#if defined(YR_X64_DX11)
	LoadProgressMgr::Create()->Draw(&ini);
#else
	LoadProgressMgr::Create()->Draw();
#endif
	Session.Update_Progress(3);

	if (preview) {
		preview = false;
		goto again;
	}

	Swizzler.Reset();

	if (TacticalMap != NULL) {
		delete TacticalMap;
	}
	TacticalMap = new Tactical;
	TacticalMap->Set_View_Dimensions(TacticalRect);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using FrameCost::Local::LoadProbe;
	LoadProbe loading([&] {
		const auto* display = GameExtensions::Lookup<YR_ScenarioDisplayV1>(YR_SCENARIO_DISPLAY_SERVICE,1);
		if (!display || !display->configure) return false;
		const GameExtensions::ConfigView view(&ini,"");
		return FrameCost::Local::Read(&view).enabled;
	}());
#endif
	Scen->Theater = ini.Get_TheaterType("Map", "Theater", THEATER_TEMPERATE);
	Init_Theater(Scen->Theater);
	Session.Update_Progress(30);

	Rule->Read_AdvancedCommandBar(UIMDINI, Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH);
	Session.Update_Progress(31);

	Rule->Initialize(*RuleINI);
	Session.Update_Progress(35);
	Call_Back();

	Scen->Read_Global_INI(*RuleINI);
	Call_Back();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CampaignRefs::Scope campaignRefs(ini, Session.Type == GAME_NORMAL);
#endif
	Rule->Addition(ini);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Apply the final layered rules to missions too. A launcher can opt
	// into fog even when the base rules do not request it.
	const bool fogEnabled = Rule->FogOfWar || (YR::Spawn::Current() && YR::Spawn::Current()->fogOfWar);
	Scen->Special.IsFogOfWar = Special.IsFogOfWar = Session.Options.FogOfWar = fogEnabled;
#endif
	Session.Update_Progress(45);

	ScenarioCRC = 0;

	int side = FUN_0068BFE0();

	if (Session.Type == GAME_NORMAL) {
		HouseClass::Read_All(ini);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		campaignRefs.Bind();
		if (YR::Spawn::Enabled() && !Houses.Count()) {
			--ScenarioInit;
			return false;
		}
#endif
		ini.Get_String(BASIC, "Player", "Americans", buffer, sizeof(buffer));
		int index = HouseClass::FindIndexByName(buffer);
		if (index != -1 && index <= Houses.Count()) {
			side = Houses[index]->Class->Side;
		} else {
			side = 0;
		}
		Scen->PlayerSideIndex = side;
		if (!Prep_For_Side(side)) {
			ScenarioInit--;
			return(false);
		}
	} else {
		Scen->PlayerSideIndex = side;
		if (!Prep_For_Side(side)) {
			ScenarioInit--;
			return(false);
		}
	}

	Session.Update_Progress(50);

	if (!Scen->Read_INI(ini)) {
		ScenarioInit--;
		return(false);
	}

	Session.Update_Progress(58);

	if (Session.Type == GAME_NORMAL) {
		char player[32];
		ini.Get_String(BASIC, "Player", "Americans", player, sizeof(player));
		int index = HouseClass::FindIndexByName(player);
		if (index != -1 && index <= Houses.Count()) {
			side = Houses[index]->Class->Side;
		} else {
			side = 0;
		}
		if (!Prep_For_Side(side)) {
			ScenarioInit--;
			return(false);
		}
		Scen->PlayerSideIndex = side;
	} else {
		Scen->PlayerSideIndex = side;
		if (Session.MPGameMode != NULL) {
			Session.MPGameMode->UnfixAlliances();
		}
	}

	if (Session.Type != GAME_NORMAL && !Session.Options.BridgeDestruction) {
		Special.IsDestroyBridges = false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((YR::Spawn::Enabled() && Session.Type == GAME_SKIRMISH) ||
		(Session.Type == GAME_IPX && SpawnRoster()))
		Special.IsAllianceFixed = !Session.Options.AlliesAllowed;
#endif
	Special.Apply_To_Game();

	Call_Back();

	TeamTypeClass::Read_All(AIINI, SCOPE_GLOBAL);
	TeamTypeClass::Read_All(ini, SCOPE_LOCAL);

	ScriptTypeClass::Read_All(AIINI, SCOPE_GLOBAL);
	ScriptTypeClass::Read_All(ini, SCOPE_LOCAL);

	TaskForceClass::Read_All(AIINI, SCOPE_GLOBAL);
	TaskForceClass::Read_All(ini, SCOPE_LOCAL);

	TriggerTypeClass::Read_All(ini);
	TagTypeClass::Read_All(ini);

	AITriggerTypeClass::Read_All(AIINI, SCOPE_GLOBAL);
	AITriggerTypeClass::Read_All(ini, SCOPE_LOCAL);

	TeamTypeClass::Process_All_Task_Forces();

	Session.Update_Progress(60);

	Map.Read_INI(ini);
	Call_Back();

	TubeClass::Read_INI(ini);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LoadProbe::Scope tileFixup{LoadProbe::TileFixup};
#endif
	BuildingTypeClass::Post_Read_Tile_Fixup();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	tileFixup.Stop();
#endif

	Map.Flag_To_Redraw(GS_REDRAW_ALL);

	Session.Update_Progress(70);

	Call_Back();

	OverlayClass::Read_INI(ini);
	Call_Back();

	Map.Reset_Iterator();
	CellClass * cptr = Map.Iterate();
	while (cptr) {
		cptr->Recalc_Attributes();
		cptr = Map.Iterate();
	}

	OverlayClass::Post_Read_Vein_Fixups();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!preview) GameExtensions::RuleViews::PrepareTerrain(ini);
#endif
	TerrainClass::Read_INI(ini);
	Call_Back();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	LoadProbe::Scope growth{LoadProbe::Resources};
#endif
	VeinholeMonsterClass::Init_Vein_Growth_System(true);
	TiberiumClass::Init_Tiberium_Growth_System();
	TiberiumClass::Init_Tiberium_Spread_System();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	growth.Stop();
#endif
	Session.Update_Progress(72);

	Map.Compute_Radar_Image();

	UnitClass::Read_INI(ini);
	Call_Back();
	Session.Update_Progress(74);

	AircraftClass::Read_INI(ini);
	Call_Back();

	InfantryClass::Read_INI(ini);
	Call_Back();
	Session.Update_Progress(76);

	LightSourceClass::Recalc = false;

	BuildingClass::Read_INI(ini);
	Call_Back();
	Session.Update_Progress(78);

	LightSourceClass::Recalc = true;

	Call_Back();

	SmudgeClass::Read_INI(ini);
	Call_Back();

	if (Session.Type == GAME_SKIRMISH) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Just4Fun && !YR::Spawn::Replay::PlayingNetwork()) {
#else
		if (Just4Fun) {
#endif
			cfile.Close();
			cfile.Set_Name("TMCJ4F.INI");

			if (cfile.Is_Available() == true) {
				mini.Load(cfile, false);
				Rule->Addition(mini);
			}
		}
	}

	Session.Update_Progress(82);
	Call_Back();

	Map.TotalValue = Map.Overpass();

	Session.Update_Progress(86);
	Call_Back();

	BeaconManager.LoadArt();

	Session.Update_Progress(90);
	Call_Back();

	if (Session.Type != GAME_NORMAL && !is_mapgen) {
		Multiplayer_Last_Minute_Fixups(ini.Get_Bool(BASIC, "Official", false));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else {
		Scen->FUN_0068C050();
#endif
	}

	Call_Back();

	Swizzler.Reset();

	Session.Update_Progress(96);
	Call_Back();

	Process_Deferred_Deletion();

	if (Session.Type != GAME_NORMAL) {
		Scen->Special = Special;
	}

	ScenarioInit--;

	int save_init = ScenarioInit;
	ScenarioInit = 0;
	BuildingClass::Init_All_Laser_Fences();
	ScenarioInit = save_init;

	Session.Update_Progress(98);
	Call_Back();

	Map.Clear_Background_Stack();

	if (Scen->Special.IsFogOfWar) {
		Map.Init_Fog_System();
	}

	Clear_Radar_Events();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Map.Complete_Radar_Refresh();
	if (!preview) {
		if (GameExtensions::Modules::NetworkState() && GameExtensions::Battle::PrepareDefaultProjectile()<0)
			return YR::Spawn::Fail(L"Failed to register the default module projectile.");
		GameExtensions::ConfigureScenarioDisplay(&ini);
		GameExtensions::SeedScenarioObservations();
		if (YR::Spawn::Replay::Playing() &&
			GameExtensions::ModuleProtocol::playback != GameExtensions::ModuleProtocol::Loaded())
			return YR::Spawn::Fail(L"Replay simulation module settings do not match the loaded rules.");
		loading.Publish();
		if (Session.Play && !YR::Recording::FinishPlayback(GameExtensions::TechnoRules())) return false;
	}
#else
	Map.Complete_Radar_Refresh();
#endif

	return(true);
}



// FUNCTION: GAMEMD 0x00687CE0
void Write_Scenario_INI(char const * fname, bool mplayer)
{
	CCINIClass ini;

	if (Debug_Map) {
		if (CCFileClass(fname).Is_Available()) {
			CCFileClass cfile(fname);
			ini.Load(cfile, true);
		}
	}

	Scen->Write_INI(ini, mplayer);

	if (mplayer) {
		if (RandomMapGen.MapPreview != NULL && RandomMapGen.MapPreview->Get_Preview_Surface() != NULL) {
			RandomMapGen.MapPreview->Write_INI(ini);
		} else {
			MapPreviewClass map_preview;
			map_preview.Create_Preview();
			map_preview.Write_INI(ini);
		}
	} else {
		HouseClass::Write_All(ini);
	}
	Map.Write_INI(ini);
	TerrainClass::Write_INI(ini);
	UnitClass::Write_INI(ini);
	InfantryClass::Write_INI(ini);
	AircraftClass::Write_INI(ini);
	BuildingClass::Write_All(ini);
	OverlayClass::Write_INI(ini);
	SmudgeClass::Write_INI(ini);
	TubeClass::Write_INI(ini);

	if (!mplayer || Debug_Map) {
		ScriptTypeClass::Write_All(ini, SCOPE_LOCAL);
		TaskForceClass::Write_All(ini, SCOPE_LOCAL);
		TeamTypeClass::Write_All(ini, SCOPE_LOCAL);
		AITriggerTypeClass::Write_All(ini, SCOPE_LOCAL);
	}

	TriggerTypeClass::Write_All(ini);
	TagTypeClass::Write_All(ini);

	RawFileClass rawfile(fname);
	ini.Save(rawfile, true);
}

HouseClass * DAT_00AC1198;

// FUNCTION: GAMEMD 0x00687F10
void Assign_Houses(void)
{
	int i;
	int count = Session.Players.Count();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* spawn = SpawnRoster();
	const int viewIndex = spawn ? spawn->ViewIndex() : 0;
#endif

	for (i = 0; i < count; i++) {
		if (Session.Players[i]->Player.House == -3) {
			Session.Players[i]->Set_Country(0);
		}
	}

	bool assigned[MAX_PLAYERS];
	for (i = 0; i < MAX_PLAYERS; i++) {
		assigned[i] = false;
	}
	DAT_00AC1198 = NULL;

	for (i = 0; i < count; i++) {
		int index = -1;
		int lowest_color = -1;
		for (int j = 0; j < count; j++) {
			if (!assigned[j] && (lowest_color == -1 || Session.Players[j]->Player.Color < lowest_color)) {
				lowest_color = Session.Players[j]->Player.Color;
				index = j;
			}
		}
		assigned[index] = true;

		NodeNameType * player = Session.Players[index];

		HouseClass * housep = new HouseClass(HouseTypes[player->Player.House]);

		if (Session.Type == GAME_INTERNET) {
			Wstring name = Wstring_Narrow(player->Name);
			housep->IniName = TStringID<HOUSE_NAME_MAX>(name.get());
		} else {
			housep->IniName = TStringID<HOUSE_NAME_MAX>("<human player>");
		}
		wcsncpy(housep->UIName, player->Name, 21);
		housep->UIName[20] = 0;
		housep->IsHuman = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		housep->Init_Data(player->Player.Color, (HousesType)player->Player.House,
			spawn ? spawn->slots[i].startingCredits : Session.Options.Credits);
#else
		housep->Init_Data(player->Player.Color, (HousesType)player->Player.House, Session.Options.Credits);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A real seat may use the same number as the local observer sentinel.
		const bool watching = player->Slot.SpectatorFlag == -1;
		housep->Scheme = Session.Color_Index_To_Scheme(watching ? -2 : player->Player.Color);
#else
		housep->Scheme = Session.Color_Index_To_Scheme(player->Player.Color);
#endif
		housep->FUN_0050B840();
		housep->Update_Laser_Color();
		housep->StartingPoint = player->Get_Start();
		housep->StartingAllies = player->Slot.Team;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (spawn) {
			// i is the color-ordered MultiN position. index is local-first.
			const unsigned allies = spawn->slots[i].allies;
			housep->Add_Starting_Allies(allies);
			if (allies) Scen->TeamsPresent = true;
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (index == viewIndex) {
#else
		if (index == 0) {
#endif
			PlayerPtr = housep;
			PlayerPtr->IsPlayerControl = true;
		}
		if (player->Slot.SpectatorFlag == -1
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Legacy local UI compares this pointer with PlayerPtr. Remote
			// observers are identified by their stable MultiN index instead.
			&& (!spawn || !DAT_00AC1198 || index == viewIndex)
#endif
		) {
			DAT_00AC1198 = housep;
		}

		housep->Control.TechLevel = BuildLevel;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int handicap = spawn ? spawn->slots[i].handicapDifficulty : -1;
		housep->Assign_Handicap(handicap < 0 ? DIFF_NORMAL : static_cast<DiffType>(handicap));
#else
		housep->Assign_Handicap(DIFF_NORMAL);
#endif

		player->Player.ID = housep->HeapID;
	}

	int ai_count = 0;
	int ai_players = Session.Options.AIPlayers;
	for (int slot = 0; slot < 8; slot++) {
		if (ai_count < ai_players && Session.Options.AISlots.Countries[slot] != -1 && Session.Options.AISlots.Countries[slot] != -3) {
			int country = Session.Options.AISlots.Countries[slot];
			int color = Session.Options.AISlots.Colors[slot];
			ai_count++;

			HouseClass * housep = new HouseClass(HouseTypes[country]);

			housep->Control.TechLevel = BuildLevel;
			housep->IsHuman = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			housep->Init_Data(color, (HousesType)country,
				spawn ? spawn->slots[count + ai_count - 1].startingCredits : Session.Options.Credits);
#else
			housep->Init_Data(color, (HousesType)country, Session.Options.Credits);
#endif
			housep->Scheme = Session.Color_Index_To_Scheme(color);
			housep->FUN_0050B840();
			housep->Update_Laser_Color();
			housep->StartingPoint = Session.Options.AISlots.Starts[slot];
			housep->StartingAllies = Session.Options.AISlots.Allies[slot];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (spawn) {
				const unsigned allies = spawn->slots[count + ai_count - 1].allies;
				housep->Add_Starting_Allies(allies);
				if (allies) Scen->TeamsPresent = true;
			}
#endif
			if (housep->StartingAllies != -1) {
				Scen->TeamsPresent = true;
			}
			housep->IniName = TStringID<HOUSE_NAME_MAX>("Computer");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* ai = spawn ? &spawn->slots[count + ai_count - 1] : nullptr;
			wcsncpy_s(housep->UIName, SpawnAIName(ai && spawn->aiNamesByDifficulty ? ai->difficulty : -1), _TRUNCATE);
#else
			wcscpy(housep->UIName, StringTable::LoadString("TXT_COMPUTER", NULL, "D:\\ra2mdpost\\Scenario.CPP", 4032));
#endif

			if (Session.Type != GAME_NORMAL) {
				housep->IQ = Rule->MaxIQ;
			}

			int difficulty = Session.Options.AISlots.Difficulties[slot];
			if (Session.Players.Count() > 1 && Rule->IsCompEasyBonus && difficulty > 0) {
				difficulty--;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ai && ai->handicapDifficulty >= 0) difficulty = ai->handicapDifficulty;
#endif
			housep->Assign_Handicap((DiffType)difficulty);
		}
	}

	HouseClass * neutral_house = new HouseClass(HouseTypes[HouseTypeClass::From_Name("Neutral")]);
	neutral_house->Scheme = Fetch_Scheme_Index_By_Name("LightGrey", 53);
	neutral_house->FUN_0050B840();

	HouseClass * special_house = new HouseClass(HouseTypes[HouseTypeClass::From_Name("Special")]);
	special_house->Scheme = Fetch_Scheme_Index_By_Name("LightGrey", 53);
	special_house->FUN_0050B840();
}

// FUNCTION: GAMEMD 0x00688380
DynamicVectorClass<Cell> Build_Start_Waypoint_List(char official)
{
	DynamicVectorClass<Cell> waypts;

	int num_waypts = 0;
	for (int i = 0; i < 8; i++) {
		if (Scen->Is_Valid_Waypoint(i)) {
			num_waypts++;
		} else {
			break;
		}
	}

	int spectators = 0;
	for (int s = 0; s < Session.Players.Count(); s++) {
		if (Session.Players[s]->Slot.SpectatorFlag == -1) {
			spectators++;
		}
	}

	int look_for = MAX(num_waypts, Session.Players.Count() - spectators + Session.Options.AIPlayers);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SpawnRoster())
		look_for = num_waypts; // Explicit starts may be shared.
#endif

	for (int waycount = 0; waycount < look_for; waycount++) {
		if (Scen->Is_Valid_Waypoint(waycount)) {
			waypts.Add(Scen->Get_Waypoint_Cell(waycount));
			DebugString("Multiplayer start waypoint found at cell %d,%d\n", Scen->Get_Waypoint_Cell(waycount).X, Scen->Get_Waypoint_Cell(waycount).Y);
		}
	}

	int deficiency = look_for - waypts.Count();
	if (deficiency > 0) {
		DebugString("Multiplayer start waypoint deficiency - looking for more start positions\n");

		while (waypts.Count() < look_for) {
			Cell trycell = Cell(Map.MapRect.X + Random_Pick(10, Map.MapRect.Width - 10), Map.MapRect.Y + 10 + Random_Pick(0, Map.MapRect.Height - 10));

			trycell = Map.Nearby_Location(trycell, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(8, 8));
			if (trycell != CELL_NONE) {
				waypts.Add(trycell);
				DebugString("Random multiplayer start waypoint added at cell %d,%d\n", trycell.X, trycell.Y);
			}
		}
	}

	return(waypts);
}



#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void StartRoster::Collect(HouseClass const &owner)
{
	Vehicles.clear();
	Infantry.clear();
	auto add = [&](TechnoTypeClass const *type) {
		if (!type || type->Raw_Cost() <= 0) return;
		(type->Fetch_RTTI() == RTTI_UNITTYPE ? Vehicles : Infantry).push_back(type);
	};
	auto &country = *owner.Class;
	if (country.HasStartingUnits) {
		for (int i = 0; i < country.StartingUnits.Count(); ++i) add(country.StartingUnits[i]);
		return;
	}
	if (static_cast<unsigned>(country.House) >= 32) return;
	const unsigned mask = 1u << country.House;
	auto allowed = [&](TechnoTypeClass const *type) {
		return type->IsAllowedToStartInMultiplayer && type->Level <= owner.Control.TechLevel && (type->Ownable & mask);
	};
	for (int i = 0; i < UnitTypes.Count(); ++i) {
		auto *type = UnitTypes[i];
		if (allowed(type) && !Rule->BaseUnit.Is_In_List(type)) add(type);
	}
	for (int i = 0; i < InfantryTypes.Count(); ++i)
		if (allowed(InfantryTypes[i])) add(InfantryTypes[i]);
}

int StartRoster::Average(std::vector<StartRoster> const &rosters, int fixed)
{
	if (fixed >= 0) return fixed;
	std::unordered_set<TechnoTypeClass const *> seen;
	long long sum = 0;
	for (const auto &roster : rosters) {
		for (auto *list : {&roster.Vehicles, &roster.Infantry})
			for (auto *type : *list) if (seen.insert(type).second) sum += type->Raw_Cost();
	}
	return seen.empty() ? 0 : static_cast<int>(sum / seen.size());
}

TechnoTypeClass const *StartRoster::Pick(long long spent, long long budget) const
{
	const auto &pool = Infantry.empty() || (!Vehicles.empty() && spent < budget / 3 * 2 + (budget % 3) * 2 / 3)
		? Vehicles : Infantry;
	return pool.empty() ? nullptr : pool[Scen->RandomNumber(0, static_cast<int>(pool.size()) - 1)];
}

TechnoTypeClass const *StartRoster::Base(HouseClass const &owner)
{
	const auto *cfg = YR::Spawn::Current();
	const bool withYard = cfg ? cfg->startWithConstructionYard.value_or(owner.Class->StartWithConstructionYard)
	                          : owner.Class->StartWithConstructionYard;
	if (withYard) return owner.FirstBuildableFromArray(Rule->BuildConst);
	return owner.Get_First_Ownable(Rule->BaseUnit);
}

TechnoClass *StartRoster::SpawnBase(HouseClass &owner, Coord const &waypoint)
{
	auto const *type = Base(owner);
	if (!type) {
		YR::DebugLog::Write("start: no eligible base for country=%s side=%d BuildConst=%d",
			owner.Class->Name(), int(owner.Class->Side), int(Rule->BuildConst.Count()));
		return nullptr;
	}
	auto *obj = static_cast<TechnoClass *>(type->Create_One_Of(&owner));
	if (!obj) return nullptr;
	Coord place = waypoint;
	auto *yard = obj->RTTI == RTTI_BUILDING ? static_cast<BuildingClass *>(obj) : nullptr;
	if (yard) {
		// Start points denote the center, building coordinates the foundation origin.
		auto cell = waypoint.As_Cell();
		cell.X -= (yard->Class->Width() - 1) / 2;
		cell.Y -= (yard->Class->Height(false) - 1) / 2;
		if (Map.In_Local_Radar(cell)) place = Map[cell].Center_Coord();
		yard->Set_Mission(MISSION_GUARD);
	}
	if (!obj->Unlimbo(place, DIR_N) && !Scan_Place_Object(obj, place.As_Cell(), 1)) {
		YR::DebugLog::Write("start: failed to place country=%s base=%s", owner.Class->Name(), type->Name());
		delete obj;
		return nullptr;
	}
	if (yard) {
		// Let normal placement validate the whole footprint before initializing
		// an already built yard. Skip only the MCV unpacking animation.
		yard->QueueMission(MISSION_CONSTRUCTION, true);
		++ScenarioInit;
		yard->Enter_Idle_Mode(false, true);
		--ScenarioInit;
		yard->Commence();
		yard->IsReadyToCommence = true;
		const Cell center = yard->PositionCoord.As_Cell();
		owner.Set_Base_Spawn_Cell(center);
		if (!owner.Is_Human_Player()) {
			owner.Begin_Construction();
			if (owner.Base.Nodes.Count()) owner.Base.Nodes[0].CellID = center;
			owner.Base.PlacementCenter = center;
			owner.IsStarted = owner.IsAITriggersOn = owner.IsBaseBuilding = true;
		}
	}
	YR::DebugLog::Write("start: house=%d country=%s base=%s cell=%d,%d aiPlan=%d",
		int(owner.HeapID), owner.Class->Name(), type->Name(), int(obj->PositionCell.X),
		int(obj->PositionCell.Y), int(owner.Base.Nodes.Count()));
	return obj;
}
#endif
// FUNCTION: GAMEMD 0x006886B0
void Create_Units(bool official)
{
	Cell centroid;
	DynamicVectorClass<TechnoClass *> deployed_list;
	int unit_count = Session.Options.UnitCount;

	if (Session.Options.Bases) {
		unit_count--;
	}

	DebugString("Creating %d units - Random seed is %08x\n", unit_count, Scen->RandomNumber);
	DebugString("UniqueID is %08x\n", Scen->UniqueID);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	std::vector<StartRoster> rosters(Houses.Count());
	if (unit_count > 0) {
		for (int i = 0; i < Houses.Count(); ++i) {
			if (!Houses[i]->Class->IsMultiplayPassive) rosters[i].Collect(*Houses[i]);
		}
	}
	const int average_cost = StartRoster::Average(rosters, Rule->StartingUnitCost);
	if (Rule->StartingUnitCost < 0) DebugString("StartInMultiplayer average unit cost: %d\\n", average_cost);
	const long long max_value = static_cast<long long>(unit_count) * average_cost;
#else
	int total_cost = 0;
	int total_objs = 0;
	for (int u = 0; u < UnitTypes.Count(); u++) {
		UnitTypeClass * utype = UnitTypes[u];
		if (utype->IsAllowedToStartInMultiplayer) {
			if (!Rule->BaseUnit.Is_In_List(utype)) {
				total_cost += utype->Raw_Cost();
				total_objs++;
			}
		}
	}

	for (int inf = 0; inf < InfantryTypes.Count(); inf++) {
		InfantryTypeClass * itype = InfantryTypes[inf];
		if (itype->IsAllowedToStartInMultiplayer) {
			total_cost += itype->Raw_Cost();
			total_objs++;
		}
	}

	int average_cost = total_cost / total_objs;
	int max_value = unit_count * average_cost;
#endif

	DynamicVectorClass<Cell> waypts = Build_Start_Waypoint_List(official);
	bool taken[16];
	for (int index = 0; index < ARRAY_SIZE(taken); index++) {
		taken[index] = false;
	}

	int numtaken = 0;
	for (int house = 0; house < Houses.Count(); house++) {
		HouseClass * hptr = Houses[house];

		if (hptr->Class->IsMultiplayPassive) continue;

		DebugString("Generating units for house %d (%s)\n", house, (char const *)hptr->Class->IniName);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Candidate lists were collected once for the match budget.
#else
		DynamicVectorClass<UnitTypeClass *> units;
		DynamicVectorClass<InfantryTypeClass *> infantry;
		unsigned int mask = 1 << hptr->Class->HeapID;

		for (int unit = 0; unit < UnitTypes.Count(); unit++) {
			UnitTypeClass * utype = UnitTypes[unit];
			if (utype->IsAllowedToStartInMultiplayer) {
				if (utype->Level <= hptr->Control.TechLevel && (utype->Ownable & mask)) {
					if (!Rule->BaseUnit.Is_In_List(utype)) {
						units.Add(utype);
					}
				}
			}
		}

		for (int inf = 0; inf < InfantryTypes.Count(); inf++) {
			InfantryTypeClass * itype = InfantryTypes[inf];
			if (itype->IsAllowedToStartInMultiplayer) {
				if (itype->Level <= hptr->Control.TechLevel && (itype->Ownable & mask)) {
					infantry.Add(itype);
				}
			}
		}
#endif

		if (numtaken == 0) {
			int pick = Scen->RandomNumber(0, waypts.Count() - 1);
			centroid = waypts[pick];
			taken[pick] = true;
			numtaken++;
		} else {
			int score[26];
			memset(score, '\0', sizeof(score));

			for (int index = 0; index < waypts.Count(); index++) {
				if (!taken[index]) {
					for (int trypoint = 0; trypoint < waypts.Count(); trypoint++) {
						if (taken[trypoint]) {
							score[index] += Distance(waypts[index], waypts[trypoint]);
						}
					}
				}
			}

			int best = 0;
			int bestvalue = 0;
			for (int searchindex = 0; searchindex < waypts.Count(); searchindex++) {
				if (score[searchindex] > bestvalue || bestvalue == 0) {
					bestvalue = score[searchindex];
					best = searchindex;
				}
			}

			centroid = waypts[best];
			taken[best] = true;
			numtaken++;
		}

		hptr->Set_Base_Spawn_Cell(centroid);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Session.Options.Bases) {
			auto *obj = StartRoster::SpawnBase(*hptr, Coord(centroid));
#else
		if (Session.Options.Bases) {
			TechnoClass * obj = new UnitClass(hptr->Get_First_Ownable(Rule->BaseUnit), hptr);
			if (!obj->Unlimbo(Coord(centroid), DIR_N)) {
				if (!Scan_Place_Object(obj, centroid, 1)) {
					delete obj;
					obj = NULL;
				}
			}
#endif
			if (obj != NULL) {
				hptr->FlagHome = CELL_NONE;
				hptr->FlagLocation = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Scen->Special.IsCaptureTheFlag && obj->RTTI == RTTI_UNIT) {
					hptr->Flag_Attach(static_cast<UnitClass *>(obj), true);
#else
				if (Scen->Special.IsCaptureTheFlag) {
					hptr->Flag_Attach((UnitClass *)obj, true);
#endif
				}
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		long long deployed_value = 0;
		deployed_list.Clear();
		while (deployed_value < max_value) {
			auto *tech = rosters[house].Pick(deployed_value, max_value);
#else
		int deployed_value = 0;
		deployed_list.Clear();

		while (deployed_value < max_value) {
			TechnoTypeClass const * tech = NULL;

			if (deployed_value < (max_value * 2) / 3 && units.Count() > 0) {
				tech = units[Scen->RandomNumber(0, units.Count() - 1)];
			} else if (infantry.Count() > 0) {
				tech = infantry[Scen->RandomNumber(0, infantry.Count() - 1)];
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!tech) break;
			ObjectClass *obj = tech->Create_One_Of(hptr);
			if (!obj) break;
#else
			ObjectClass * obj = tech->Create_One_Of(hptr);
#endif
			TechnoClass * tobj = Dynamic_Cast<TechnoClass *>(obj);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Scan_Place_Object(obj, centroid, 4)) {
				delete obj;
				break;
#else
			if (!Scan_Place_Object(obj, centroid, 4)) {
				delete obj;
#endif
			} else {
				DebugString("House %s deployed object %s\n", (char const *)hptr->Class->IniName, (char const *)tech->IniName);

				deployed_value += tech->Raw_Cost();
				deployed_list.Add(tobj);

				if (Scen->Special.IsInitialVeteran) {
					tobj->Veterancy.Set_Elite(true);
				}

				if (!hptr->Is_Human_Player()) {
					tobj->Set_Mission(MISSION_GUARD_AREA);
				} else {
					tobj->Set_Mission(MISSION_GUARD);
				}
			}
		}

		deployed_list.Clear();
	}
	DebugString("Finished unit generation. Random number is %d\n", Scen->RandomNumber(0, 65535));
}

static Cell const Clip_Scatter(Cell const & cell, int maxdist)
{
	int x = cell.X;
	int y = cell.Y;

	int xmin = Map.MapRect.X;
	int xmax = xmin + Map.MapRect.Width - 1;
	int ymin = Map.MapRect.Y;
	int ymax = ymin + Map.MapRect.Height - 1;

	int xdist = Random_Pick(0, maxdist);
	if (Percent_Chance(50)) {
		x += xdist;
		if (x > xmax) {
			x = xmax;
		}
	} else {
		x -= xdist;
		if (x < xmin) {
			x = xmin;
		}
	}

	int ydist = Random_Pick(0, maxdist);
	if (Percent_Chance(50)) {
		y += ydist;
		if (y > ymax) {
			y = ymax;
		}
	} else {
		y -= ydist;
		if (y < ymin) {
			y = ymin;
		}
	}

	Cell result;
	result.X = x;
	result.Y = y;
	return(result);
}

static Cell const Clip_Move(Cell const & cell, FacingType facing, int dist)
{
	int x = cell.X;
	int y = cell.Y;

	int xmin = Map.MapRect.X;
	int xmax = xmin + Map.MapRect.Width - 1;
	int ymin = Map.MapRect.Y;
	int ymax = ymin + Map.MapRect.Height - 1;

	switch (facing) {
		case FACING_N:
			y -= dist;
			break;

		case FACING_NE:
			x += dist;
			y -= dist;
			break;

		case FACING_E:
			x += dist;
			break;

		case FACING_SE:
			x += dist;
			y += dist;
			break;

		case FACING_S:
			y += dist;
			break;

		case FACING_SW:
			x -= dist;
			y += dist;
			break;

		case FACING_W:
			x -= dist;
			break;

		case FACING_NW:
			x -= dist;
			y -= dist;
			break;
	}

	if (x > xmax) {
		x = xmax;
	}
	if (x < xmin) {
		x = xmin;
	}

	if (y > ymax) {
		y = ymax;
	}
	if (y < ymin) {
		y = ymin;
	}

	return(Cell(x, y));
}

// FUNCTION: GAMEMD 0x00688ED0
int Scan_Place_Object(ObjectClass * obj, Cell const & cell, int start)
{
	int dist;
	FacingType rot;
	FacingType fcounter;
	int tryval;
	Cell newcell;
	TechnoClass * techno;
	int skipit;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Scenario initialization can bypass the normal movement test in Unlimbo.
	// Keep the existing candidate order and allow infantry to share a cell.
	const auto *mobile = obj->RTTI == RTTI_BUILDING ? nullptr : obj->Techno_Type_Class();
	const auto canPlace = [&](Cell const &candidate) {
		return !mobile || (unsigned(mobile->Speed) < SPEED_COUNT &&
			Map[candidate].Is_Clear_To_Move(mobile->Speed, obj->RTTI == RTTI_INFANTRY, false, -1, mobile->MZone));
	};
#endif

	if (Map.In_Local_Radar(cell)) {
		techno = Map[cell].Cell_Techno();
		if (!techno || (techno->RTTI == RTTI_INFANTRY &&
			obj->RTTI == RTTI_INFANTRY)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (canPlace(cell) && obj->Unlimbo(Coord(cell, Map.Get_Height_GL(Coord(cell))))) {
#else
			if (obj->Unlimbo(Coord(cell, Map.Get_Height_GL(Coord(cell))))) {
#endif
				return(true);
			}
		}
	}

	for (dist = start; dist < 32; dist++) {
		rot = Random_Pick(FACING_N, FACING_NW);

		for (tryval = 0; tryval < 2; tryval++) {
			for (fcounter = FACING_N; fcounter <= FACING_NW; fcounter++) {

				skipit = false;

				newcell = Clip_Move(cell, rot, dist);

				if (tryval > 0) {
					newcell = Clip_Scatter(newcell, 1);
				}

				if (newcell == cell) {
					skipit = true;
				}

				if (Map.In_Local_Radar(newcell) && !skipit) {
					techno = Map[newcell].Cell_Techno();
					if (techno == NULL || (techno->RTTI == RTTI_INFANTRY &&
						obj->RTTI == RTTI_INFANTRY)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (canPlace(newcell) && obj->Unlimbo(Coord(newcell, Map.Get_Height_GL(Coord(newcell))))) {
#else
						if (obj->Unlimbo(Coord(newcell, Map.Get_Height_GL(Coord(newcell))))) {
#endif
							return(true);
						}
					}
				}

				rot++;
				if (rot > FACING_NW) {
					rot = FACING_N;
				}
			}
		}
	}

	return(false);
}


// FUNCTION: GAMEMD 0x00689310
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT ScenarioClass::Save(IStream * stream) const
#else
void ScenarioClass::Save(IStream * stream) const
#endif
{
	DebugString("Scenario Save: ElapsedTimer = %ld\n", ElapsedTimer);
	bool was_stopped = !ElapsedTimer.Is_Active();
	if (!was_stopped) {
		ElapsedTimer.Stop();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = Write_Exact(stream, this, sizeof(*this));
	if (SUCCEEDED(result)) result = AllowableUnits.Save(stream);
	if (SUCCEEDED(result)) result = AllowableUnitMaximums.Save(stream);
	if (SUCCEEDED(result)) result = AllowableUnitCounts.Save(stream);
	if (SUCCEEDED(result)) result = Write_Exact(stream, &::Seed, sizeof(::Seed));
	if (SUCCEEDED(result)) result = GameExtensions::Environment::Save(stream);
	if (SUCCEEDED(result)) result = GameExtensions::Control::SaveRecords(stream);
	if (SUCCEEDED(result)) result = SavePoints(this,stream);
#else
	stream->Write(this, sizeof(*this), NULL);

	AllowableUnits.Save(stream);
	AllowableUnitMaximums.Save(stream);
	AllowableUnitCounts.Save(stream);
#endif

	if (!was_stopped) {
		ElapsedTimer.Start();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return result;
#endif
}

// FUNCTION: GAMEMD 0x00689470
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HRESULT ScenarioClass::Load(IStream * stream)
#else
void ScenarioClass::Load(IStream * stream)
#endif
{
	ElapsedTimer.Stop();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	extraPoints.erase(this);
	AllowableUnits.Clear();
	AllowableUnitMaximums.Clear();
	AllowableUnitCounts.Clear();
	// The image contains the random table, but its seed follows the lists.
	// A rejected record must not leave a new table paired with the old seed.
	const auto previousRandom = RandomNumber;
	HRESULT result = Read_Object_Image(stream, this, sizeof(*this));
	if (FAILED(result)) return result;
	new (this) ScenarioClass(NoInitClass());
	result = RandomNumber.Valid_State() ? AllowableUnits.Load(stream) : STG_E_INVALIDHEADER;
	if (SUCCEEDED(result)) result = AllowableUnitMaximums.Load(stream);
	if (SUCCEEDED(result)) result = AllowableUnitCounts.Load(stream);
	int matchSeed;
	if (SUCCEEDED(result)) result = Read_Exact(stream, &matchSeed, sizeof(matchSeed));
	if (SUCCEEDED(result)) result = GameExtensions::Environment::Load(stream);
	if (SUCCEEDED(result)) result = GameExtensions::Control::LoadRecords(stream);
	if (SUCCEEDED(result)) result = LoadPoints(this,stream);
	if (FAILED(result)) {
		RandomNumber = previousRandom;
		return result;
	}
	::Seed = matchSeed;
#else
	stream->Read(this, sizeof(*this), NULL);

	new (this) ScenarioClass(NoInitClass());

	AllowableUnits.Load(stream);
	AllowableUnitMaximums.Load(stream);
	AllowableUnitCounts.Load(stream);
#endif

	for (int i = 0; i < AllowableUnits.Count(); i++) {
		Swizzle_Pointer(&AllowableUnits[i]);
	}

	if (MissionTimerText[0]) {
		MissionTimerTextCSF = StringTable::LoadString(MissionTimerText, NULL, "D:\\ra2mdpost\\Scenario.CPP", 6608);
	} else {
		MissionTimerTextCSF = L"";
	}

	ElapsedTimer.Start();
	DebugString("Scenario Load: ElapsedTimer = %ld\n", ElapsedTimer);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return S_OK;
#endif
}

// FUNCTION: GAMEMD 0x00689670
bool ScenarioClass::Set_Global_To(int global, bool value)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool oldFlag;
	if (this == Scen && GameExtensions::MapRules::SetFlag(true,global,value,oldFlag)) return oldFlag;
#endif
	if ((unsigned)global < ARRAY_SIZE(Scen->GlobalFlags)) {
		bool previous = GlobalFlags[global].Value;
		if (previous != value) {
			GlobalFlags[global].Value = value;
			IsGlobalChanged = true;
			TagClass::All_Timer_Global_Reset(global);
		}
		return(previous);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006896C0
bool ScenarioClass::Set_Global_To(char const * variable_name, bool value)
{
	int index = Global_From_Name(variable_name);
	if (index != -1) {
		return(Set_Global_To(index, value));
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00689760
bool ScenarioClass::Fetch_Global_Value(int global, bool & value)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int number;
	if (this == Scen && GameExtensions::MapRules::Get(true,global,number)) {
		value = number != 0;
		return true;
	}
	value = false;
#endif
	if (global >= 0 && global < ARRAY_SIZE(GlobalFlags)) {
		value = GlobalFlags[global].Value;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00689790
bool ScenarioClass::Fetch_Global_Value(char const * variable_name, bool & value)
{
	int index = Global_From_Name(variable_name);
	if (index != -1) {
		return(Fetch_Global_Value(index, value));
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00689820
int ScenarioClass::Global_From_Name(char const * variable_name)
{
	for (int i = 0; i < ARRAY_SIZE(GlobalFlags); i++) {
		if (!strcmp(variable_name, GlobalFlags[i].VariableName)) {
			return(i);
		}
	}
	return(-1);
}

// FUNCTION: GAMEMD 0x00689880
bool ScenarioClass::Read_Global_INI(CCINIClass const & ini)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::MapRules::ReadFlags(*this,ini,true);
	return true;
#else
	char const * const SECTION = "VariableNames";
	int length = MIN(ini.Entry_Count(SECTION), ARRAY_SIZE(GlobalFlags));
	for (int i = 0; i < length; i++) {
		char const * entry = ini.Get_Entry(SECTION, i);
		int index = atoi(entry);

		ini.Get_String(SECTION, entry, NULL, GlobalFlags[index].VariableName, sizeof(GlobalFlags[index].VariableName));
	}
	return(true);
#endif
}

// FUNCTION: GAMEMD 0x00689910
bool ScenarioClass::Set_Local_To(int index, bool value)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool oldFlag;
	if (this == Scen && GameExtensions::MapRules::SetFlag(false,index,value,oldFlag)) return oldFlag;
#endif
	if ((unsigned)index < ARRAY_SIZE(Scen->LocalFlags)) {
		bool previous = LocalFlags[index].Value;
		if (previous != value) {
			LocalFlags[index].Value = value;
			IsGlobalChanged = true;
			TagClass::All_Timer_Local_Reset(index);
		}
		return(previous);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00689960
bool ScenarioClass::Set_Local_To(char const * variable_name, bool value)
{
	int index = Local_From_Name(variable_name);
	if (index != -1) {
		return(Set_Local_To(index, value));
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00689A00
bool ScenarioClass::Fetch_Local_Value(int index, bool & value)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int number;
	if (this == Scen && GameExtensions::MapRules::Get(false,index,number)) {
		value = number != 0;
		return true;
	}
	value = false;
#endif
	if (index >= 0 && index < ARRAY_SIZE(LocalFlags)) {
		value = LocalFlags[index].Value;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00689A30
bool ScenarioClass::Fetch_Local_Value(char const * variable_name, bool & value)
{
	int index = Local_From_Name(variable_name);
	if (index != -1) {
		return(Fetch_Local_Value(index, value));
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00689AC0
int ScenarioClass::Local_From_Name(char const * variable_name)
{
	for (int i = 0; i < ARRAY_SIZE(LocalFlags); i++) {
		if (strcmp(variable_name, LocalFlags[i].VariableName) == 0) {
			return(i);
		}
	}
	return(-1);
}

// FUNCTION: GAMEMD 0x00689B20
bool ScenarioClass::Read_Local_INI(CCINIClass const & ini)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::MapRules::ReadFlags(*this,ini,false);
	return true;
#else
	char buffer[128];
	int index;

	for (index = 0; index < ARRAY_SIZE(LocalFlags); index++) {
		LocalFlags[index].VariableName[0] = '\0';
	}

	char const * const SECTION = "VariableNames";
	int length = MIN(ini.Entry_Count(SECTION), ARRAY_SIZE(LocalFlags));
	for (index = 0; index < length; index++) {
		char const * entry = ini.Get_Entry(SECTION, index);
		int index = atoi(entry);

		ini.Get_String(SECTION, entry, NULL, buffer, sizeof(buffer));
		char * token = strtok(buffer, ",");
		strcpy(LocalFlags[index].VariableName, token);

		token = strtok(NULL, ",");
		if (token != NULL) {
			LocalFlags[index].Value = (atoi(token) == 0) ? false : true;
		}
	}

	return(true);
#endif
}

// FUNCTION: GAMEMD 0x00689C60
bool ScenarioClass::Write_Local_INI(CCINIClass & ini) const
{
	static char const * const SECTION = "VariableNames";
	char index_buffer[10];
	char buffer[128];

	ini.Clear(SECTION);
	int length = ARRAY_SIZE(LocalFlags);
	for (int index = 0; index < length; index++) {
		if (LocalFlags[index].VariableName[0] != '\0') {
			wsprintf(index_buffer, "%d", index);
			wsprintf(buffer, "%s,%d", LocalFlags[index].VariableName, LocalFlags[index].Value ? 1 : 0);
			ini.Put_String(SECTION, index_buffer, buffer);
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00689CF0
int ScenarioClass::Used_Local_Count(void)
{
	int count = 0;
	for (int i = 0; i < ARRAY_SIZE(LocalFlags); i++) {
		if (LocalFlags[i].VariableName[0] != '\0') {
			count++;
		}
	}
	return(count);
}

// FUNCTION: GAMEMD 0x00689D10
int ScenarioClass::First_Unused_Local(void) const
{
	for (int index = 0; index < ARRAY_SIZE(LocalFlags); index++) {
		if (LocalFlags[index].VariableName[0] == '\0') {
			return(index);
		}
	}
	return(-1);
}

// FUNCTION: GAMEMD 0x00689D30
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool ScenarioClass::ReadStartPoints(CCINIClass const & ini, bool loadingScenario)
#else
bool ScenarioClass::ReadStartPoints(CCINIClass const & ini)
#endif
{
	char const * const SECTION = "Header";
	char buffer[12];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Campaign maps use [Waypoints]. [Header] belongs to the multiplayer
	// preview, which may also be opened before the session type is set.
	if (loadingScenario && Session.Type == GAME_NORMAL) return true;
	if (!loadingScenario) {
		NumCoopHumanStartSpots = 4;
#endif
		StartX = -1;
		StartY = -1;
		Width = -1;
		Height = -1;
		NumberStartingPoints = -1;
		int j;
		for (j = 0; j < ARRAY_SIZE(StartingPoints); j++) {
			StartingPoints[j] = Point2D(0, 0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	}
#endif

	StartX = ini.Get_Int(SECTION, "StartX", StartX);
	StartY = ini.Get_Int(SECTION, "StartY", StartY);
	Width = ini.Get_Int(SECTION, "Width", Width);
	Height = ini.Get_Int(SECTION, "Height", Height);
	NumberStartingPoints = ini.Get_Int(SECTION, "NumberStartingPoints", NumberStartingPoints);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (NumberStartingPoints > static_cast<int>(ARRAY_SIZE(StartingPoints))) NumberStartingPoints = 0;
#endif
	NumCoopHumanStartSpots = ini.Get_Int(SECTION, "NumCoopHumanStartSpots", NumCoopHumanStartSpots);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (NumCoopHumanStartSpots < 1 || NumCoopHumanStartSpots > static_cast<int>(ARRAY_SIZE(StartingPoints)))
		NumCoopHumanStartSpots = 4;
#endif
	for (int i = 0; i < NumberStartingPoints; i++) {
		sprintf(buffer, "Waypoint%d", i + 1);
		StartingPoints[i] = ini.Get_Point(SECTION, buffer, StartingPoints[i]);
	}
	return(true);
}

extern char DAT_00889F64[];

// FUNCTION: GAMEMD 0x00689E90
bool ScenarioClass::Read_INI(CCINIClass & ini)
{
	char const * const BASIC = "Basic";

	int i;

	ini.Reset();
	Special.Read_INI(ini);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ReadStartPoints(ini, true);
#else
	char const * const HEADER = "Header";
	StartX = ini.Get_Int(HEADER, "StartX", StartX);
	StartY = ini.Get_Int(HEADER, "StartY", StartY);
	Width = ini.Get_Int(HEADER, "Width", Width);
	Height = ini.Get_Int(HEADER, "Height", Height);
	NumberStartingPoints = ini.Get_Int(HEADER, "NumberStartingPoints", NumberStartingPoints);
	NumCoopHumanStartSpots = ini.Get_Int(HEADER, "NumCoopHumanStartSpots", NumCoopHumanStartSpots);
	char name[12];
	for (i = 0; i < NumberStartingPoints; i++) {
		sprintf(name, "Waypoint%d", i + 1);
		StartingPoints[i] = ini.Get_Point(HEADER, name, StartingPoints[i]);
	}
#endif

	ini.Get_String(BASIC, "NextScenario", NextScenarioName, NextScenarioName, sizeof(NextScenarioName));
	ini.Get_String(BASIC, "AltNextScenario", AltNextScenarioName, AltNextScenarioName, sizeof(AltNextScenarioName));
	IntroMovie = ini.Get_VQType(BASIC, "Intro", IntroMovie);
	BriefMovie = ini.Get_VQType(BASIC, "Brief", BriefMovie);
	WinMovie = ini.Get_VQType(BASIC, "Win", WinMovie);
	LoseMovie = ini.Get_VQType(BASIC, "Lose", LoseMovie);
	ActionMovie = ini.Get_VQType(BASIC, "Action", ActionMovie);
	PostScoreMovie = ini.Get_VQType(BASIC, "PostScore", PostScoreMovie);
	PreMapSelectMovie = ini.Get_VQType(BASIC, "PreMapSelect", PreMapSelectMovie);

	IsMultiplayerOnly = ini.Get_Bool(BASIC, "MultiplayerOnly", IsMultiplayerOnly);
	IsInheritTimer = ini.Get_Bool(BASIC, "TimerInherit", IsInheritTimer);
	IsEndOfGame = ini.Get_Bool(BASIC, "EndOfGame", IsEndOfGame);
	TransitTheme = ini.Get_ThemeType(BASIC, "Theme", TransitTheme);
	NewINIFormat = ini.Get_Int(BASIC, "NewINIFormat", 0);
	CarryOverPercent = ini.Get_Float(BASIC, "CarryOverMoney", CarryOverPercent);
	CarryOverPercent = MIN(CarryOverPercent, 1.0);
	CarryOverCap = ini.Get_Int(BASIC, "CarryOverCap", CarryOverCap);
	IsSkipScore = ini.Get_Bool(BASIC, "SkipScore", IsSkipScore);
	IsOneTimeOnly = ini.Get_Bool(BASIC, "OneTimeOnly", IsOneTimeOnly);
	IsNoMapSel = ini.Get_Bool(BASIC, "SkipMapSelect", IsNoMapSel);
	IsTruckCrate = ini.Get_Bool(BASIC, "TruckCrate", IsTruckCrate);
	IsTrainCargo = ini.Get_Bool(BASIC, "TrainCrate", IsTrainCargo);
	IsMoneyTiberium = ini.Get_Bool(BASIC, "FillSilos", IsMoneyTiberium);
	IsIgnoreGlobalAITriggers = ini.Get_Bool(BASIC, "IgnoreGlobalAITriggers", IsIgnoreGlobalAITriggers);
	Percent = ini.Get_Int(BASIC, "Percent", Percent);
	StartingDropships = ini.Get_Int(BASIC, "StartingDropships", StartingDropships);
	AllowableUnits = ini.Get_TechnoType_List(BASIC, "AllowableUnits", AllowableUnits);
	AllowableUnitMaximums = ini.Get_IntList(BASIC, "AllowableUnitMaximums", AllowableUnitMaximums);
	IsTibGrowth = ini.Get_Bool(BASIC, "TiberiumGrowthEnabled", IsTibGrowth);
	IsVeinGrowth = ini.Get_Bool(BASIC, "VeinGrowthEnabled", IsVeinGrowth);
	IsIceGrowth = ini.Get_Bool(BASIC, "IceGrowthEnabled", IsIceGrowth);
	IsTiberiumDeathToVisceroid = ini.Get_Bool(BASIC, "TiberiumDeathToVisceroid", IsTiberiumDeathToVisceroid);
	IsFreeRadar = ini.Get_Bool(BASIC, "FreeRadar", IsFreeRadar);
	Home = ini.Get_Int(BASIC, "HomeCell", Home);
	AltHome = ini.Get_Int(BASIC, "AltHomeCell", AltHome);

	ini.Get_Bool(BASIC, "CivEvac", false);

	for (i = 0; i < AllowableUnits.Count() - AllowableUnitMaximums.Count(); i++) {
		AllowableUnitMaximums.Add(-1);
	}

	for (i = 0; i < AllowableUnitMaximums.Count(); i++) {
		AllowableUnitCounts.Add(0);
	}

	Read_Local_INI(ini);
	Call_Back();

	char const * const RANKING = "Ranking";
	ParTimeEasy = ini.ReadTime(RANKING, "ParTimeEasy", ParTimeEasy);
	ParTimeMedium = ini.ReadTime(RANKING, "ParTimeMedium", ParTimeMedium);
	ParTimeDifficult = ini.ReadTime(RANKING, "ParTimeHard", ParTimeDifficult);
	ini.Get_String(RANKING, "UnderParTitle", "GUI:NoUnderParTitle", UnderParTitle, sizeof(UnderParTitle));
	ini.Get_String(RANKING, "UnderParMessage", "GUI:NoUnderParMessage", UnderParMessage, sizeof(UnderParMessage));
	ini.Get_String(RANKING, "OverParTitle", "GUI:NoOverParTitle", OverParTitle, sizeof(OverParTitle));
	ini.Get_String(RANKING, "OverParMessage", "GUI:NoOverParMessage", OverParMessage, sizeof(OverParMessage));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::Campaign(this,1,0);
#endif

	char const * const LIGHTING = "Lighting";
	AmbientLight = (int)(100.0 * ini.Get_Float(LIGHTING, "Ambient", AmbientLight / 100.0) + 0.01);
	CurrentAmbientLight = AmbientLight;
	DesiredAmbientLight = AmbientLight;
	NormalLighting.RedTint = (int)(100.0 * ini.Get_Float(LIGHTING, "Red", NormalLighting.RedTint / 100.0) + 0.01);
	NormalLighting.GreenTint = (int)(100.0 * ini.Get_Float(LIGHTING, "Green", NormalLighting.GreenTint / 100.0) + 0.01);
	NormalLighting.BlueTint = (int)(100.0 * ini.Get_Float(LIGHTING, "Blue", NormalLighting.BlueTint / 100.0) + 0.01);
	NormalLighting.GroundLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "Ground", NormalLighting.GroundLight / 1000.0f) + 0.01);
	NormalLighting.LevelLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "Level", NormalLighting.LevelLight / 1000.0f) + 0.01);
	IonAmbientLight = (int)(100.0 * ini.Get_Float(LIGHTING, "IonAmbient", IonAmbientLight / 100.0) + 0.01);
	IonLighting.RedTint = (int)(100.0 * ini.Get_Float(LIGHTING, "IonRed", IonLighting.RedTint / 100.0) + 0.01);
	IonLighting.GreenTint = (int)(100.0 * ini.Get_Float(LIGHTING, "IonGreen", IonLighting.GreenTint / 100.0) + 0.01);
	IonLighting.BlueTint = (int)(100.0 * ini.Get_Float(LIGHTING, "IonBlue", IonLighting.BlueTint / 100.0) + 0.01);
	IonLighting.GroundLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "IonGround", IonLighting.GroundLight / 1000.0f) + 0.01);
	IonLighting.LevelLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "IonLevel", IonLighting.LevelLight / 1000.0f) + 0.01);
	NukeAmbientChangeRate = (int)ini.Get_Float(LIGHTING, "NukeAmbientChangeRate", NukeAmbientChangeRate);
	DominatorAmbient = (int)(100.0 * ini.Get_Float(LIGHTING, "DominatorAmbient", DominatorAmbient / 100.0) + 0.01);
	DominatorLighting.RedTint = (int)(100.0 * ini.Get_Float(LIGHTING, "DominatorRed", DominatorLighting.RedTint / 100.0) + 0.01);
	DominatorLighting.GreenTint = (int)(100.0 * ini.Get_Float(LIGHTING, "DominatorGreen", DominatorLighting.GreenTint / 100.0) + 0.01);
	DominatorLighting.BlueTint = (int)(100.0 * ini.Get_Float(LIGHTING, "DominatorBlue", DominatorLighting.BlueTint / 100.0) + 0.01);
	DominatorLighting.GroundLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "DominatorGround", DominatorLighting.GroundLight / 1000.0f) + 0.01);
	DominatorLighting.LevelLight = (int)(1000.0 * ini.Get_Float(LIGHTING, "DominatorLevel", DominatorLighting.LevelLight / 1000.0f) + 0.01);
	DominatorAmbientChangeRate = (int)(1000.0 * ini.Get_Float(LIGHTING, "DominatorAmbientChangeRate", DominatorAmbientChangeRate / 1000.0f) + 0.01);

	Session.Update_Progress(55);
	Call_Back();

	if (Session.Type == GAME_NORMAL) {
		char player[20];
		ini.Get_String(BASIC, "Player", DAT_00889F64, player, sizeof(player));
		int index = HouseClass::FindIndexByName(player);
		if (index == -1) {
			index = 0;
		}
		PlayerPtr = Houses[index];
		PlayerHouse = PlayerPtr->Class->House;
	} else {
		Assign_Houses();
	}

	PlayerPtr->IsHuman = true;
	PlayerPtr->IsPlayerControl = true;
	PlayerPtr->CurrentDropship = 0;

	Session.Update_Progress(58);
	Call_Back();

	if (Debug_Map) {
		IsometricTileTypeClass::Init_Drawers();
	}

	Session.Update_Progress(60);
	Call_Back();

	return(true);
}

static inline Point2D Header_Point(CellClass & cell)
{
	int px;
	int py;
	TacticalMap->Lepton_To_Map_Pixel(cell.Center_Coord().X, cell.Center_Coord().Y, px, py);
	return Point2D(px / 60, py / 30);
}

// FUNCTION: GAMEMD 0x0068AD70
bool ScenarioClass::Write_INI(CCINIClass & ini, bool mplayer) const
{
	static char const * const BASIC = "Basic";
	ini.Clear(BASIC);

	ini.Clear(BASIC, "CivEvac");

	if (strlen(Scen->BriefingCSF)) {
		ini.Put_String(BASIC, "Briefing", Scen->BriefingCSF);
	}
	if (strlen(Scen->UIName)) {
		ini.Put_String(BASIC, "UIName", Scen->UIName);
	}

	Map.Reset_Iterator();
	int minx, miny, maxx, maxy;
	minx = miny = 10000;
	maxy = maxx = 0;
	CellClass * cell = Map.Iterate();
	while (cell != NULL) {
		if (Map.In_Local_Radar(cell->CellID, false)) {
			Point2D p = Header_Point(*cell);
			int x = p.X;
			int y = p.Y;
			if (x < minx) minx = x;
			if (x > maxx) maxx = x;
			if (y < miny) miny = y;
			if (y > maxy) maxy = y;
		}
		cell = Map.Iterate();
	}

	char const * const HEADER = "Header";
	ini.Put_Int(HEADER, "StartX", minx);
	ini.Put_Int(HEADER, "StartY", miny);
	ini.Put_Int(HEADER, "Width", maxx - minx);
	ini.Put_Int(HEADER, "Height", maxy - miny);

	int count = 0;
	for (int w = 0; w < 8; w++) {
		if (Scen->Is_Valid_Waypoint(w)) {
			count++;
		}
	}
	ini.Put_Int(HEADER, "NumberStartingPoints", count);
	ini.Put_Int(HEADER, "NumCoopHumanStartSpots", NumCoopHumanStartSpots);

	char name[12];
	for (int i = 0; i < 8; i++) {
		sprintf(name, "Waypoint%d", i + 1);
		if (i < count) {
			Cell wcell = Scen->Waypoint[i];
			ini.Put_Point(HEADER, name, Header_Point(Map[wcell]));
		} else {
			ini.Put_Point(HEADER, name, Point2D(0, 0));
		}
	}

	Special.Write_INI(ini);

	ini.Put_String(BASIC, "NextScenario", NextScenarioName);
	ini.Put_String(BASIC, "AltNextScenario", AltNextScenarioName);
	ini.Put_UnicodeString(BASIC, "Name", Description);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ini.Put_Int(BASIC, "NewINIFormat", NewINIFormat>=5 ? NewINIFormat : 4);
#else
	ini.Put_Int(BASIC, "NewINIFormat", 4);
#endif
	ini.Put_Int(BASIC, "CarryOverCap", CarryOverCap / 100);
	ini.Put_Bool(BASIC, "EndOfGame", IsEndOfGame);
	ini.Put_Bool(BASIC, "SkipScore", IsSkipScore);
	ini.Put_Bool(BASIC, "OneTimeOnly", IsOneTimeOnly);
	ini.Put_Bool(BASIC, "SkipMapSelect", IsNoMapSel);
	ini.Put_Bool(BASIC, "Official", true);
	ini.Put_Bool(BASIC, "IgnoreGlobalAITriggers", IsIgnoreGlobalAITriggers);
	ini.Put_Bool(BASIC, "TruckCrate", IsTruckCrate);
	ini.Put_Bool(BASIC, "TrainCrate", IsTrainCargo);
	ini.Put_Int(BASIC, "Percent", Percent);
	ini.Put_TechnoType_List(BASIC, "AllowableUnits", AllowableUnits);
	ini.Put_IntList(BASIC, "AllowableUnitMaximums", AllowableUnitMaximums);
	ini.Put_ThemeType(BASIC, "Theme", TransitTheme);

	if (!mplayer) {
		char player[32];
		strcpy(player, PlayerPtr->IniName);
		ini.Put_String(BASIC, "Player", player);
		ini.Put_VQType(BASIC, "Intro", IntroMovie);
		ini.Put_VQType(BASIC, "Brief", BriefMovie);
		ini.Put_VQType(BASIC, "Win", WinMovie);
		ini.Put_VQType(BASIC, "Lose", LoseMovie);
		ini.Put_VQType(BASIC, "Action", ActionMovie);
		ini.Put_VQType(BASIC, "PostScore", PostScoreMovie);
		ini.Put_VQType(BASIC, "PreMapSelect", PreMapSelectMovie);
		ini.Put_Float(BASIC, "CarryOverMoney", CarryOverPercent);
		ini.Put_Bool(BASIC, "TimerInherit", IsInheritTimer);
		ini.Put_Bool(BASIC, "FillSilos", IsMoneyTiberium);
		ini.Put_Int(BASIC, "StartingDropships", StartingDropships);
		ini.Put_Int(BASIC, "HomeCell", Home);
		ini.Put_Int(BASIC, "AltHomeCell", AltHome);
	}

	ini.Put_Int(BASIC, "MultiplayerOnly", IsMultiplayerOnly);
	ini.Put_Bool(BASIC, "TiberiumGrowthEnabled", IsTibGrowth);
	ini.Put_Bool(BASIC, "VeinGrowthEnabled", IsVeinGrowth);
	ini.Put_Bool(BASIC, "IceGrowthEnabled", IsIceGrowth);
	ini.Put_Bool(BASIC, "TiberiumDeathToVisceroid", IsTiberiumDeathToVisceroid);
	ini.Put_Bool(BASIC, "FreeRadar", IsFreeRadar);

	ini.Put_Int(BASIC, "InitTime", InitTime);

	Write_Local_INI(ini);

	char const * const RANKING = "Ranking";
	ini.WriteTime(RANKING, "ParTimeEasy", ParTimeEasy);
	ini.WriteTime(RANKING, "ParTimeMedium", ParTimeMedium);
	ini.WriteTime(RANKING, "ParTimeHard", ParTimeDifficult);
	ini.Put_String(RANKING, "UnderParTitle", UnderParTitle);
	ini.Put_String(RANKING, "UnderParMessage", UnderParMessage);
	ini.Put_String(RANKING, "OverParTitle", OverParTitle);
	ini.Put_String(RANKING, "OverParMessage", OverParMessage);

	char const * const LIGHTING = "Lighting";
	ini.Clear(LIGHTING);
	ini.Put_Float(LIGHTING, "Ambient", ((double)AmbientLight) / 100.0);
	ini.Put_Float(LIGHTING, "Red", ((double)NormalLighting.RedTint) / 100.0);
	ini.Put_Float(LIGHTING, "Green", ((double)NormalLighting.GreenTint) / 100.0);
	ini.Put_Float(LIGHTING, "Blue", ((double)NormalLighting.BlueTint) / 100.0);
	ini.Put_Float(LIGHTING, "Ground", ((double)NormalLighting.GroundLight) / 1000.0);
	ini.Put_Float(LIGHTING, "Level", ((double)NormalLighting.LevelLight) / 1000.0);
	ini.Put_Float(LIGHTING, "IonAmbient", ((double)IonAmbientLight) / 100.0);
	ini.Put_Float(LIGHTING, "IonRed", ((double)IonLighting.RedTint) / 100.0);
	ini.Put_Float(LIGHTING, "IonGreen", ((double)IonLighting.GreenTint) / 100.0);
	ini.Put_Float(LIGHTING, "IonBlue", ((double)IonLighting.BlueTint) / 100.0);
	ini.Put_Float(LIGHTING, "IonGround", ((double)IonLighting.GroundLight) / 1000.0);
	ini.Put_Float(LIGHTING, "IonLevel", ((double)IonLighting.LevelLight) / 1000.0);
	ini.Put_Float(LIGHTING, "DominatorAmbient", ((double)DominatorAmbient) / 100.0);
	ini.Put_Float(LIGHTING, "DominatorRed", ((double)DominatorLighting.RedTint) / 100.0);
	ini.Put_Float(LIGHTING, "DominatorGreen", ((double)DominatorLighting.GreenTint) / 100.0);
	ini.Put_Float(LIGHTING, "DominatorBlue", ((double)DominatorLighting.BlueTint) / 100.0);
	ini.Put_Float(LIGHTING, "DominatorGround", ((double)DominatorLighting.GroundLight) / 1000.0);
	ini.Put_Float(LIGHTING, "DominatorLevel", ((double)DominatorLighting.LevelLight) / 1000.0);
	ini.Put_Float(LIGHTING, "DominatorAmbientChangeRate", ((double)DominatorAmbientChangeRate) / 1000.0);
	return(true);
}

// FUNCTION: GAMEMD 0x0068B8A0
int Adjust_To_CPU_Timing(int time)
{
	static const double P_SIX_TWEAK = .8;
	static const double TIME_SCALE = 200;

	int cpu_type;
	bool mmx;

	int speed = 0;

	Get_CPU_Type(cpu_type, mmx, NULL, 0);

	if (cpu_type > PROC_PENTIUM_PRO) {
		time = (int)(time * P_SIX_TWEAK);
	}

	double hiscale = ((__int64)2 << 31);

	unsigned int lo;
	unsigned int hi;
	lo = Get_CPU_Rate(hi);

	if (lo != 0 || hi != 0) {
		speed = (int)(((double)lo + ((double)hi * hiscale)) / (double)1000000);
	}

	time = (int)(time * TIME_SCALE / speed);
	return(time);
}

// FUNCTION: GAMEMD 0x0068B940
void ScenarioClass::Compute_CRC(CRCEngine & crc) const
{
	crc(UIName);
	crc(IntroMovie);
	crc(BriefMovie);
	crc(WinMovie);
	crc(LoseMovie);
	crc(ActionMovie);
	crc(PostScoreMovie);
	crc(PreMapSelectMovie);
	crc(PlayerHouse);
	crc(Percent);
	crc(TransitTheme);
	crc(CarryOverPercent);
	crc(IsMultiplayerOnly);
	crc(IsInheritTimer);
	crc(CarryOverCap / 100);
	crc(BridgeCount);
	crc(IsEndOfGame);
	crc(Campaign);
	crc(IsSkipScore);
	crc(IsOneTimeOnly);
	crc(IsNoMapSel);
	crc(IsMoneyTiberium);
	crc(IsIgnoreGlobalAITriggers);
	crc(IsTruckCrate);
	crc(Percent);
	crc(StartingDropships);
	crc((int)MissionTimer);
	crc((int)ShroudTimer);
	crc((int)FogTimer);
	crc((int)IceGrowthTimer);
	crc((int)VeinGrowthTimer);
	crc((int)ElapsedTimer);
	crc(Difficulty);
	crc(CDifficulty);
	crc(Theater);
	crc(NormalLighting.GroundLight);
	crc(NormalLighting.LevelLight);
	crc(IsFreeRadar);
	crc(IonAmbientLight);
	crc(IonLighting.RedTint);
	crc(IonLighting.GreenTint);
	crc(IonLighting.BlueTint);
	crc(IonLighting.GroundLight);
	crc(IonLighting.LevelLight);
	crc(AmbientLight);
	crc(CurrentAmbientLight);
	crc(DesiredAmbientLight);
}

// FUNCTION: GAMEMD 0x0068BCB0
int ScenarioClass::Get_Unique_ID(void)
{
	UniqueID++;

	return(UniqueID);
}

// FUNCTION: GAMEMD 0x0068BCC0
Cell ScenarioClass::Get_Waypoint_Cell(WAYPOINT waypoint) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Cell result=CELL_NONE;
	WaypointAt(waypoint,result);
	return result;
#else
	return(Waypoint[waypoint]);
#endif
}

// FUNCTION: GAMEMD 0x0068BCE0
AbstractClass * ScenarioClass::Get_Waypoint_Target(WAYPOINT waypoint) const
{
	return(Get_Waypoint_CellClass(waypoint));
}

// FUNCTION: GAMEMD 0x0068BD00
Coord ScenarioClass::Get_Waypoint_Coord(WAYPOINT waypoint) const
{
	CellClass const * cell = Get_Waypoint_CellClass(waypoint);
	if (!cell) return COORD_NONE;
	Coord coord = cell->Center_Coord();

	if (cell->IsUnderBridge || cell->WasUnderBridge) {
		coord.Z += BRIDGE_LEPTON_HEIGHT;
	}
	return(coord);
}

// FUNCTION: GAMEMD 0x0068BD60
void ScenarioClass::Clear_All_Waypoints(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	extraPoints.erase(this);
#endif
	for (int index = 0; index < ARRAY_SIZE(Waypoint); index++) {
		Waypoint[index] = CELL_NONE;
	}
}

// FUNCTION: GAMEMD 0x0068BD80
bool ScenarioClass::Is_Valid_Waypoint(WAYPOINT waypoint) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Cell found;
	return WaypointAt(waypoint,found);
#else
	if (waypoint < ARRAY_SIZE(Waypoint) &&
		waypoint >= 0 &&
		Waypoint[waypoint] != CELL_NONE) {

		return(true);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x0068BDC0
void ScenarioClass::Read_Waypoints(CCINIClass const & ini)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	extraPoints.erase(this);
	// One pass over this section on map load. Probing numeric ids up to
	// INT32_MAX would be impractical for a sparse mission waypoint list.
	auto* section=ini.Find_Section("Waypoints");
	if (section) for (auto* item=section->EntryList.First();item && item->Is_Valid();item=item->Next()) {
		const char* key=item->Entry;
		if (!key) continue;
		const char* end=key+std::strlen(key);
		int32_t id{};
		const auto parsed=std::from_chars(key,end,id);
		if (parsed.ec!=std::errc{} || parsed.ptr!=end || id<WAYPT_COUNT) continue;
		const int value=ini.Get_Int("Waypoints",key,0);
		if (value<=0 || value%1000>=MAP_CELL_W || value/1000>=MAP_CELL_H) continue;
		const Cell cell(value%1000,value/1000);
		Set_Waypoint(id,cell);
		if (Is_Valid_Waypoint(id)) Map[cell].IsWaypoint=1;
	}
#endif
	char buf[20];

	for (int i = 0; i < WAYPT_COUNT; i++) {
		wsprintf(buf, "%d", i);
		int val = ini.Get_Int("Waypoints", buf, 0);
		if (val == 0) {
			Waypoint[i] = CELL_NONE;
		} else {
			Waypoint[i] = Cell(val % 1000, val / 1000);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (val < 0 || val % 1000 >= MAP_CELL_W || val / 1000 >= MAP_CELL_H)
			Waypoint[i] = CELL_NONE;
#endif
		if (Is_Valid_Waypoint(i)) {
			Map[Waypoint[i]].IsWaypoint = 1;
		}
	}
}

// FUNCTION: GAMEMD 0x0068BE90
void ScenarioClass::Write_Waypoints(CCINIClass & ini) const
{
	static char const * const WAYNAME = "Waypoints";
	char entry[32];

	ini.Clear(WAYNAME);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const auto it=extraPoints.find(this);it!=extraPoints.end()) {
		for (const auto& [id,cell]:it->second) {
			wsprintf(entry,"%d",id);
			ini.Put_Int(WAYNAME,entry,cell.Y*1000+cell.X);
		}
	}
#endif
	for (int i = 0; i < WAYPT_COUNT; i++) {
		if (Waypoint[i] != CELL_NONE) {
			wsprintf(entry, "%d", i);
			ini.Put_Int(WAYNAME, entry, Waypoint[i].Y * 1000 + Waypoint[i].X);
		}
	}
}

// FUNCTION: GAMEMD 0x0068BF30
void ScenarioClass::Clear_Waypoint(WAYPOINT waypoint)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (waypoint<0) return;
	if (waypoint>=WAYPT_COUNT) {
		const auto it=extraPoints.find(this);
		if (it!=extraPoints.end()) it->second.erase(waypoint);
		return;
	}
#endif
	Waypoint[waypoint] = CELL_NONE;
}

// FUNCTION: GAMEMD 0x0068BF50
void ScenarioClass::Set_Waypoint(WAYPOINT waypoint, Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (waypoint<0) return;
	if (!ValidPoint(cell)) { Clear_Waypoint(waypoint); return; }
	if (waypoint>=WAYPT_COUNT) {
		auto& points=extraPoints[this];
		if (points.size()<pointLimit || points.contains(waypoint)) points.insert_or_assign(waypoint,cell);
		return;
	}
#endif
	Waypoint[waypoint] = cell;
}

// FUNCTION: GAMEMD 0x0068BF70
CellClass * ScenarioClass::Get_Waypoint_CellClass(WAYPOINT waypoint) const
{
	#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Cell cell;
	return WaypointAt(waypoint,cell)?&Map[cell]:nullptr;
#else
	return(&Map[Waypoint[waypoint]]);
#endif
}

// FUNCTION: GAMEMD 0x0068BF90
char const * ScenarioClass::First_Unused_Waypoint_Name(void) const
{
	for (int index = 0; index < ARRAY_SIZE(Waypoint); index++) {
		if (!Is_Valid_Waypoint(index)) {
			return(Waypoint_To_Name(index));
		}
	}
	return("");
}

// FUNCTION: GAMEMD 0x0068BFE0
int FUN_0068BFE0(void)
{
	int result = 0;

	if (!Session.Type) {
		if (Scen->Campaign != CAMPAIGN_NONE) {
			result = Campaigns[Scen->Campaign]->CDNumber;
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int country = Session.Players[YR::Spawn::Replay::ViewNode(Session.Players.Count())]->Slot.Country;
#else
		int country = Session.Players[0]->Slot.Country;
#endif
		if (country == -3) {
			country = 0;
		}
		result = HouseTypes[country]->Side;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0068C030
int ScenarioClass::FUN_0068C030(int index) const
{
	if (index >= 0 && index < 16) {
		return(HouseIndices[index]);
	}
	return(-1);
}

extern DynamicVectorClass<BuildingClass *> DAT_008B41E0;

// FUNCTION: GAMEMD 0x0068C050
void ScenarioClass::FUN_0068C050(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Preplaced labs must see the complete set of starting prerequisites.
	for (int lab = 0; lab < DAT_008B41E0.Count(); ++lab) {
		BuildingClass * building = DAT_008B41E0[lab];
		if (building && building->IsActive && !building->IsInLimbo)
			AresRequirements::PickBoon(*building, false);
	}
#else
	TechnoTypeClass const * type = NULL;
	if (DAT_008B41E0.Count() > 0 && Rule->SecretSum > 0 && Rule->SecretSum >= DAT_008B41E0.Count()) {
		DynamicVectorClass<int> choices;
		for (int index = 0; index < Rule->SecretSum; index++) {
			choices.Add(index);
		}

		for (int lab = 0; lab < DAT_008B41E0.Count(); lab++) {
			int pick = Scen->RandomNumber(0, choices.Count() - 1);
			choices.Delete_Index(pick);

			if (pick + 1 > Rule->SecretInfantry.Count()) {
				pick -= Rule->SecretInfantry.Count();
				if (pick + 1 > Rule->SecretUnits.Count()) {
					pick -= Rule->SecretUnits.Count();
					if (pick + 1 <= Rule->SecretBuildings.Count()) {
						type = Rule->SecretBuildings[pick];
					}
				} else {
					type = Rule->SecretUnits[pick];
				}
			} else {
				type = Rule->SecretInfantry[pick];
			}
			if (type != NULL) {
				DAT_008B41E0[lab]->SecretProduction = const_cast<TechnoTypeClass *>(type);
			}
		}
	}
#endif
}

// TEMPLATE: GAMEMD 0x0068C200
// ??0?$DynamicVectorClass@PAVTechnoTypeClass@@@@QAE@IPBQAVTechnoTypeClass@@@Z
// TEMPLATE: GAMEMD 0x0068C260
// ?Add@?$DynamicVectorClass@PAVTechnoTypeClass@@@@QAE_NABQAVTechnoTypeClass@@@Z

// TEMPLATE: GAMEMD 0x0068C2B0
// ??4?$VectorClass@VCell@@@@QAEAAV0@ABV0@@Z

bool ScenarioClass::WasGameSaved;
