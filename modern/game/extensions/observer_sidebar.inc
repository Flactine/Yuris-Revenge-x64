// SPDX-License-Identifier: GPL-3.0-or-later
// Local spectator UI, included by extension_ui.cpp.
#include "observer_sidebar.h"
#include "client_binding.h"
#include "optional_policies.h"
#include "observer_sight.h"
#include "game/ecs/world_lifetime.h"
#include "yrpp_b_native.h"
#include <array>
#include "cell.h"
#include <charconv>
#include <cmath>
#include "scenario_display.h"
#include "site.h"
#include "building.h"
#include "game/observer_inventory.h"
#include "game/production_index.h"
#include "game/spawn.h"
#include "game/spawn_playback.h"
#include "game/common_draw.h"
#include "game/sidebar_modules.h"
#include "game/sidebar_scale.h"
#include "ccfile.h"
#include "side.h"
#include "builtype.h"
#include "session.h"
#include "houstype.h"
#include <string>

extern HouseClass* DAT_00AC1198;
namespace GameExtensions::ObserverCards {
namespace {
constexpr unsigned PanelSlot = YR::Display::BattleHud::ObserverSlot;
struct Product {
    const TechnoTypeClass* type{};
    std::string alias;
    std::wstring description;
    int group{-1};
    bool hidden{};
    Clock clock;
};
struct State {
    uint64_t revision{};
    bool enabled{}, tips{}, expanded{}, tracking{}, multiFix{};
    bool grey{};
    int spread{},lastSpread{};
    struct Fade { uint32_t mask{}; bool queued{}; };
    std::vector<Fade> fading;
    std::vector<int> pending;
    std::vector<std::pair<int,uint32_t>> front;
    std::vector<Sight> view[32];
    std::vector<SharedSight> shared;
    bool allies{};
    std::unordered_map<const TechnoTypeClass*,int> types;
    std::unordered_map<std::string,int> names;
    std::vector<Product> definitions;
    struct ClockArt {
        char file[128]{}, palette[128]{};
        bool attempted{};
        std::vector<unsigned char> bytes;
    };
    std::vector<ClockArt> clocks;
    int side{-1};
    Inventory inventory;
    int player{}, offset[2]{}, capacity{}, totals[2]{};
    int cells[2][MaxCards]{};
    int frame{-1}, owner{-1};
    uint64_t epoch{};
    std::vector<int> construction;
    Rect bounds{0,0,0,0};
    YR_ObserverTipTextV1 tooltip{};
    const YR_ScenarioObserverV1* format{};
    std::wstring costLabel, timeLabel, powerLabel;
} state;

bool Watching()
{
    return state.enabled && PlayerPtr && state.revision == ServiceRevision() &&
        (PlayerPtr == DAT_00AC1198 || (Session.Type == GAME_SKIRMISH && YR::Spawn::Replay::Spectating()) ||
         RosterObserver());
}

HouseClass* Current()
{
    if (!Watching() || unsigned(state.player) >= unsigned(Map.DiplomacyNumHouses) ||
        state.player >= 8) return nullptr;
    return Map.DiplomacyHouses[state.player];
}

bool ReadFlag(const YR_SidebarConfigV2& cfg,const char* section,const char* key,bool fallback)
{
    char value[32]{};
    if (!cfg.read(cfg.context,YR_INI_MAP,section,key,value,sizeof value) &&
        !cfg.read(cfg.context,YR_INI_RULES,section,key,value,sizeof value)) return fallback;
    switch (value[0]) {
        case 'y': case 'Y': case '1': case 't': case 'T': return true;
        case 'n': case 'N': case '0': case 'f': case 'F': return false;
        default: return fallback;
    }
}

std::string Fold(const char* key)
{
    std::string result(key);
    for (char& c : result) if (c >= 'a' && c <= 'z') c -= 'a'-'A';
    return result;
}

int Group(const TechnoTypeClass* type)
{
    auto p = state.types.find(type);
    if (p == state.types.end()) return -1;
    auto& entry = state.definitions[p->second];
    if (entry.hidden) return -1;
    if (entry.group < 0) {
        entry.group = p->second;
        if (!entry.alias.empty()) {
            auto alias = state.names.find(entry.alias);
            if (alias != state.names.end()) entry.group = alias->second;
        }
    }
    return entry.group;
}

void Start()
{
    if (state.tracking) return;
    state.tracking = true;
    // One rebuild on first expansion after startup/restore. Active counters
    // exclude unscored units, so they cannot recover the complete active set.
    for (int i=0; i<Technos.Count(); ++i) {
        const auto* object = Technos[i];
        // Match Tracking_Active_Add: unfinished foundations enter only
        // once their primary order has been paid.
        if (object && object->Fetch_RTTI()==RTTI_BUILDING &&
            Site::Order(static_cast<const BuildingClass&>(*object))) continue;
        if (object && object->House) Placed(*object->House,*object);
    }
}

void Update(HouseClass& owner)
{
    if (state.owner == owner.HeapID && state.frame == Frame) return;
    state.owner = owner.HeapID;
    state.frame = Frame;
    state.side = owner.Class ? int(owner.Class->Side) : -1;
    if (unsigned(state.side) < state.clocks.size()) {
        auto& art = state.clocks[state.side];
        if (*art.file && !art.attempted) {
            art.attempted = true;
            CCFileClass file(art.file);
            if (file.Is_Available() && file.Open(FileClass::READ)) {
                const int n = file.Size();
                if (n >= 32 && n <= 1024 * 1024) {
                    art.bytes.resize(n);
                    if (file.Read(art.bytes.data(),n) != n || !YR::Display::ValidSidebarArt(art.bytes) ||
                        art.bytes[2] != 60 || art.bytes[3] || art.bytes[4] != 48 || art.bytes[5]) art.bytes.clear();
                }
            }
        }
    }
    // A group may receive stages from multiple factories or core orders.
    // Retain only the icon index and highest stage, not the borrowed order.
    ++state.epoch;
    state.construction.clear();
    ProductionIndex::VisitProgress(owner, [](const TechnoTypeClass& type,int stage) {
        const int index = Group(&type);
        if (index < 0) return;
        auto& def = state.definitions[index];
        if (def.clock.Observe(state.epoch,stage) && def.type->Fetch_RTTI()==RTTI_BUILDINGTYPE &&
            !state.inventory.houses[state.owner].rows[1].Count(index))
            state.construction.push_back(index);
    });
}

void Card(Surface& dst,int x,int y,Inventory::Stack stack)
{
    const auto& type = *state.definitions[stack.type].type;
    const Rect box(x,y,60,48);
    YR::Common::LocalCanvas canvas(&dst,box);
    canvas.Fill(box,0x18e3);
    const auto fallback=GameExtensions::Battle::Cameo::Resolve(type.Icon.Image(false),
        static_cast<const ShapeSet*>(type.CameoData),PlayerPtr,type.Fetch_RTTI(),type.Fetch_Heap_ID());
    if (auto* picture = fallback.picture) {
        dst.Blit_From(box,*picture,picture->Get_Rect(),false,true);
    } else if (!canvas.Image(AresUI::Palette(type.Icon.palette,CameoDrawer),
        fallback.shape,fallback.frame,Point2D(0,0))) {
        canvas.Text(type.UIName,Point2D(1,14),0xffff,TextPrintType(0x42));
    }
    const int stage = state.definitions[stack.type].clock.Read(state.epoch);
    if (stage >= 0) {
        auto* clock = SWBar::Effect(true);
        auto* palette = SidebarDrawer;
        if (unsigned(state.side) < state.clocks.size()) {
            const auto& art = state.clocks[state.side];
            if (!art.bytes.empty()) clock = reinterpret_cast<const ShapeSet*>(art.bytes.data());
            if (*art.palette) palette = AresUI::Palette(art.palette,SidebarDrawer);
        }
        // Observer.cpp uses zero-based stages, clamped for short custom art.
        if (clock && clock->Get_Count() > 0)
            canvas.Image(palette,clock,(std::min)(stage,int(clock->Get_Count())-1),
                Point2D(0,0),ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_TRANSLUCENT50));
        else if (stage) canvas.Fill({x,y+45,stage*60/54,3},0x47e7);
    }
    wchar_t count[16];
    swprintf_s(count,L"%d",stack.count);
    canvas.Text(count,Point2D(58,2),0xffff,TextPrintType(0x242));
}
}

bool RosterObserver()
{
    if (!state.multiFix || !PlayerPtr || Session.Type == GAME_NORMAL ||
        state.revision != ServiceRevision()) return false;
    const auto* lobby = YR::Spawn::Current();
    return lobby && lobby->ViewingObserverSeat(PlayerPtr->HeapID);
}

// The spectator's local PlayerPtr stays put. Publish the actual sight
// audience before callbacks can paint or finish the previous raster.
static void SetAudience(int slot, uint32_t mask, bool changed = false) noexcept
{
    if (slot < 0) mask = 0;
    if (!changed && viewed == slot && participants == mask) return;
    viewed = slot;
    participants = mask;
    YR::ECS::RetireWorldViews();
}

Sight* Capture(const HouseClass* owner)
{
    if (!owner || !Watching() || unsigned(owner->HeapID)>=32u || !owner->Class ||
        owner->Class->IsMultiplayPassive) return nullptr;
    auto& cells=state.view[owner->HeapID];
    // One dense table per participant actually emitting sight events, only
    // in opted-in spectator sessions. Direct cell access in the shroud pass.
    if (cells.empty()) {
        try {
            cells.resize(MAP_CELL_TOTAL);
            if (state.allies && !sharedTiles) {
                state.shared.resize(MAP_CELL_TOTAL);
                sharedTiles=state.shared.data();
            }
        } catch (...) { trackSight=false; SetAudience(-1, 0); return nullptr; }
    }
    return cells.data();
}
void Changed(int index,uint32_t mask,bool removed)
{
    if (state.spread) {
        auto& cell=state.fading[index];
        if (removed) {
            if (!cell.queued) {
                state.pending.push_back(index);
                cell.queued=true;
            }
            cell.mask|=mask;
            return;
        }
        cell.mask&=~mask;
    }
    if (sharedTiles) sharedTiles[index].Change(mask,removed);
    if (viewed>=0 && (participants&mask)) Map.Radar_Cell(Cell(index%MAP_CELL_W,index/MAP_CELL_W));
}
static void Spread()
{
    if (!state.spread || !trackSight) return;
    if (Frame<state.lastSpread) state.lastSpread=Frame;
    if (int64_t(Frame)-state.lastSpread<state.spread) return;
    state.lastSpread=Frame;
    // Snapshot one eight-neighbour layer per interval. Only cells losing
    // their last source are queued, at most once regardless of owner count.
    state.front.clear();
    for (int i:state.pending) {
        const auto mask=state.fading[i].mask;
        if (!mask) continue;
        uint32_t surrounded=0;
        if (i%MAP_CELL_W && i%MAP_CELL_W!=MAP_CELL_W-1 && i>=MAP_CELL_W && i<MAP_CELL_TOTAL-MAP_CELL_W) {
            const auto* p=state.fading.data()+i;
            surrounded=p[-1].mask&p[1].mask&p[-MAP_CELL_W].mask&p[MAP_CELL_W].mask&
                p[-MAP_CELL_W-1].mask&p[-MAP_CELL_W+1].mask&p[MAP_CELL_W-1].mask&p[MAP_CELL_W+1].mask;
        }
        if (auto edge=Front(mask,surrounded)) state.front.emplace_back(i,edge);
    }
    for (auto [i,m]:state.front) {
        state.fading[i].mask&=~m;
        if (sharedTiles) sharedTiles[i].Change(m,true);
        if (viewed>=0 && (participants&m) && Map.Array[i]) {
            if (TacticalMap) Map.Array[i]->Register_As_Dirty();
            Map.Radar_Cell(Cell(i%MAP_CELL_W,i/MAP_CELL_W));
        }
    }
    std::erase_if(state.pending,[](int i) {
        auto& cell=state.fading[i];
        cell.queued=cell.mask!=0;
        return !cell.queued;
    });
}
// View edits are local to a single spectator choice. A full-map reset
// replaces a default shade and releases the optional local coverage plane.
static std::unique_ptr<Sight[]> localCoverage;
static int localOwner=-1,localDefault=-1;
static void ClearLocalView() noexcept {
    localCoverage.reset();
    localOwner=localDefault=-1;
}
int Shade(int x,int y)
{
    if (unsigned(viewed)>=32u || unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H) return 0;
    const int index=x+MAP_CELL_W*y;
    if (localOwner==viewed) {
        if (localCoverage && localCoverage[index].coverage) return localCoverage[index].Shade(state.grey);
        if (localDefault>=0) return localDefault;
    }
    const auto& cells=state.view[viewed];
    const int shade=sharedTiles ? sharedTiles[index].Shade(participants,state.grey) :
        state.spread && (state.fading[index].mask&(1u<<viewed)) ? 0 :
        cells.empty() ? 2 : cells[index].Shade(state.grey);
    if (!Battle::Enabled(YR_B_FOG)) return shade;
    return Battle::Scene(YR_B_FOG,0,index,-1,{x,y,0},{0,0,0,0,0,0,viewed,int(state.grey)},shade,0,2);
}
namespace {
struct SavedView {
    std::vector<Sight> tiles;
    std::vector<uint32_t> fading;
    uint32_t age{};
};
std::array<SavedView,32> staged;
static_assert(sizeof(Sight)==2);
}
long Save(IStream* stream,int owner) noexcept
{
    if (!stream) return E_POINTER;
    auto write=[&](const void* p,ULONG bytes) {
        ULONG written{};
        return stream->Write(p,bytes,&written)==S_OK && written==bytes;
    };
    const uint32_t count=trackSight && unsigned(owner)<32 ? uint32_t(state.view[owner].size()) : 0;
    if (!write(&count,sizeof count)) return STG_E_WRITEFAULT;
    if (!count) return S_OK;
    const auto& cells=state.view[owner];
    if (!write(cells.data(),count*sizeof(Sight))) return STG_E_WRITEFAULT;
    // Serialize only outstanding fades. Full coverage counts are required
    // to remove one of several overlapping sources after restoring.
    try {
        std::vector<uint32_t> queue;
        for (int index:state.pending)
            if (state.fading[index].mask&(1u<<owner)) queue.push_back(index);
        const uint32_t info[]={uint32_t(queue.size()),uint32_t(std::clamp<int64_t>(int64_t(Frame)-state.lastSpread,0,INT_MAX))};
        return write(info,sizeof info) && (queue.empty() || write(queue.data(),info[0]*sizeof(uint32_t))) ?
            S_OK : STG_E_WRITEFAULT;
    } catch (...) { return E_OUTOFMEMORY; }
}
long Load(IStream* stream,int owner) noexcept
{
    if (!stream) return E_POINTER;
    auto read=[&](void* p,ULONG bytes) {
        ULONG got{};
        return stream->Read(p,bytes,&got)==S_OK && got==bytes;
    };
    auto fail=[]() { staged={}; return STG_E_INVALIDHEADER; };
    uint32_t count{};
    if (!read(&count,sizeof count)) return fail();
    if (!count) { if (unsigned(owner)<32) staged[owner]={}; return S_OK; }
    if (count!=MAP_CELL_TOTAL || unsigned(owner)>=32) return fail();
    try {
        SavedView view;
        view.tiles.resize(count);
        uint32_t info[2]{};
        if (!read(view.tiles.data(),count*sizeof(Sight)) || !read(info,sizeof info) ||
            info[0]>count || info[1]>INT_MAX) return fail();
        view.age=info[1];
        view.fading.resize(info[0]);
        if (info[0] && !read(view.fading.data(),info[0]*sizeof(uint32_t))) return fail();
        for (auto i:view.fading) if (i>=count || view.tiles[i].coverage!=1) return fail();
        staged[owner]=std::move(view);
        return S_OK;
    } catch (...) { staged={}; return E_OUTOFMEMORY; }
}
bool Configure(const YR_SidebarConfigV2* config)
{
    ClearLocalView();
    auto restore=std::move(staged);
    staged={};
    Hide();
    trackSight=false;
    SetAudience(-1, 0);
    sharedTiles=nullptr;
    state = {};
    const auto* hud = Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD",1);
    const auto* plan=Client::current.Get(ServiceRevision(),YR_CLIENT_OBSERVER);
    if (!config || !config->read || (!plan && (!hud || !hud->hidden))) return false;
    state.revision = ServiceRevision();
    // The legacy sidebar still needs the correct spectator even with the
    // optional card panel disabled. Never redirect PlayerPtr or ownership.
    const auto* lobby = YR::Spawn::Current();
    state.multiFix = lobby && lobby->mode == YR::Spawn::Mode::Network &&
        (plan ? (plan->observer&YR_WATCH_MULTI_FIX)!=0 : ReadFlag(*config,"General","ObserverMultiFix.Enable",true));
    if (plan) {
        if (!(plan->observer&YR_WATCH_PANEL)) return false;
        state.tips=(plan->observer&YR_WATCH_TIPS)!=0;
    } else {
        if (!ReadFlag(*config,"General","ObserverEnhancement.Enable",false) ||
            !ReadFlag(*config,"General","ObserverUnitPanel.Enable",true)) return false;
        state.tips = ReadFlag(*config,"General","ObserverUnitPanel.ToolTip",true);
    }
    if (state.tips) {
        const auto* api = static_cast<const YR_ScenarioObserverV1*>(
            Service(YR_SCENARIO_DISPLAY_SERVICE,1,sizeof(YR_ScenarioObserverV1)));
        if (api && api->base.struct_size >= sizeof(*api) && api->base.configure && api->observer_tip) {
            // Watching validates the service revision before each use.
            state.format = api;
            auto label = [&](const char* key,const wchar_t* fallback) {
                char id[128]{};
                if (config->localize && config->read(config->context,YR_INI_UI,"ToolTips",key,id,sizeof id)>0) {
                    if (auto* text = config->localize(config->context,id); text && *text) return text;
                }
                return fallback;
            };
            state.costLabel = label("CostLabel",L"$");
            state.timeLabel = label("TimeLabel",L"\u231a");
            state.powerLabel = label("PowerLabel",L"\u26a1");
        }
    }
    // Capture only names while the map INI is borrowed. Read the SHP at
    // most once for each side actually selected by a spectator.
    state.clocks.resize(Sides.Count());
    for (int i=0; i<Sides.Count(); ++i) if (Sides[i]) {
        auto read = [&](const char* key, char (&out)[128]) {
            if (!config->read(config->context,YR_INI_MAP,Sides[i]->Name(),key,out,sizeof out))
                config->read(config->context,YR_INI_RULES,Sides[i]->Name(),key,out,sizeof out);
        };
        read("ObserverBuildingProgress.Image",state.clocks[i].file);
        read("ObserverBuildingProgress.Palette",state.clocks[i].palette);
    }
    state.enabled = true;
    char setting[32]{};
    trackSight=plan ? (plan->observer&YR_WATCH_SIGHT)!=0 : !config->read(config->context,YR_INI_PLAYER,"ObserverEnhancement","ObserverFog.Enable",setting,sizeof setting)
        || !(_stricmp(setting,"no")==0 || _stricmp(setting,"false")==0 || !strcmp(setting,"0"));
    state.grey=ReadFlag(*config,"General","FogOfWar",false);
    if (trackSight && state.grey &&
        (config->read(config->context,YR_INI_MAP,"General","FogSpreadRate",setting,sizeof setting) ||
         config->read(config->context,YR_INI_RULES,"General","FogSpreadRate",setting,sizeof setting))) {
        setting[sizeof setting-1]=0;
        double minutes{};
        const char* end=setting+std::strlen(setting);
        auto read=std::from_chars(setting,end,minutes);
        if (read.ptr==end && read.ec==std::errc{} && std::isfinite(minutes) && minutes>0) {
            state.fading.resize(MAP_CELL_TOTAL);
            state.lastSpread=Frame;
            state.spread=int(std::clamp(minutes*900.,1.,double(INT_MAX)));
        }
    }
    state.allies=ReadFlag(*config,"AudioVisual","AllyReveal",true);
    // Runs once after reference restoration. The stored per-house counters
    // are authoritative. Only rebuild a shared tile index if AllyReveal needs it.
    if (trackSight) for (unsigned h=0;h<restore.size();++h) {
        auto& saved=restore[h];
        if (saved.tiles.empty()) continue;
        auto& view=state.view[h];
        view=std::move(saved.tiles);
        const uint32_t bit=1u<<h;
        if (state.allies) {
            if (!sharedTiles) {
                state.shared.resize(MAP_CELL_TOTAL);
                sharedTiles=state.shared.data();
            }
            for (unsigned i=0;i<view.size();++i) {
                if (view[i].coverage) sharedTiles[i].explored|=bit;
                if (view[i].coverage>1) sharedTiles[i].live|=bit;
            }
        }
        if (!state.spread) continue;
        state.lastSpread=Frame-(std::min)(int(saved.age),state.spread);
        for (auto i:saved.fading) {
            auto& cell=state.fading[i];
            if (!cell.queued) state.pending.push_back(i);
            cell.queued=true;
            cell.mask|=bit;
            if (sharedTiles) sharedTiles[i].live|=bit;
        }
    }
    return true;
}

bool ReadGroupAlias(const YR_SidebarConfigV2& cfg,const char* section,char (&value)[128])
{
    // Get_String trims after copying. A narrow read could turn an overlong
    // name containing spaces and a suffix into a valid, unrelated group.
    constexpr auto key="ObserverPanel.GroupAs";
    char raw[INIClass::MAX_LINE_LENGTH];
    if (!cfg.read || (!cfg.read(cfg.context,YR_INI_MAP,section,key,raw,sizeof raw) &&
        !cfg.read(cfg.context,YR_INI_RULES,section,key,raw,sizeof raw))) return false;
    const auto length=strnlen(raw,sizeof value);
    if (!length || length==sizeof value) return false;
    std::memcpy(value,raw,length+1);
    return true;
}

void Type(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type)
{
    const int index = int(state.definitions.size());
    state.types.emplace(&type,index);
    state.names.emplace(Fold(type.Name()),index);
    auto& entry = state.definitions.emplace_back();
    entry.type = &type;
    entry.hidden = !type.IsSelectable || type.IsInsignificant;
    YR_ObserverGroupV1 group{};
    const bool grouped=!entry.hidden && state.revision==ServiceRevision() &&
        Client::Group(Policies::Tail<YR_ClientHudV1>("Kaleidoscope.HUD"),cfg,type.Name(),group);
    if (!entry.hidden) entry.hidden=grouped ? group.hidden!=0 : ReadFlag(cfg,type.Name(),"ObserverPanel.Hidden",false);
    char value[128]{};
    auto read = [&](const char* key) {
        return cfg.read(cfg.context,YR_INI_MAP,type.Name(),key,value,sizeof value) ||
            cfg.read(cfg.context,YR_INI_RULES,type.Name(),key,value,sizeof value);
    };
    if (!entry.hidden) {
        if (grouped) entry.alias=Fold(group.alias);
        else if (ReadGroupAlias(cfg,type.Name(),value)) entry.alias=Fold(value);
    }
    if (state.tips && cfg.localize && read("UIDescription")) {
        if (auto* text = cfg.localize(cfg.context,value)) entry.description = text;
    }
}

void Placed(const HouseClass& owner,const TechnoClass& object)
{
    if (!state.tracking || !Watching()) return;
    const int type = object.IsActive && !object.IsInLimbo && object.Strength > 0 ? Group(object.Techno_Type_Class()) : -1;
    state.inventory.Place(object.Fetch_ID(),owner.HeapID,type,type >= 0 &&
        state.definitions[type].type->Fetch_RTTI() == RTTI_BUILDINGTYPE);
}
void Removed(const TechnoClass& object)
{
    if (state.tracking) state.inventory.Remove(object.Fetch_ID());
}
void Hide()
{
    if (!state.bounds.Is_Valid()) return;
    YR::Display::Set_Battle_Hud(nullptr,0,{},PanelSlot);
    state.bounds = {0,0,0,0};
}
bool Hit(int x,int y)
{
    const auto& b = state.bounds;
    return b.Is_Valid() && x >= b.X && x < b.X+b.Width && y >= b.Y && y < b.Y+b.Height && Current();
}
struct PanelInput {
    Rect bounds{0,0,0,0};
    int player{},house{};
    bool expanded{};
};
static YR::Display::HudInputs<PanelInput> inputs;
static void RecordPanel(const HouseClass& owner)
{
    inputs.Begin()={state.bounds,state.player,int(owner.HeapID),state.expanded};
}
bool InputHit(int x,int y)
{
    const auto* p=inputs.Shown();
    return p && p->bounds.Is_Point_Within(Point2D(x,y));
}
static HouseClass* ResolvePanel(const PanelInput& panel)
{
    auto* owner=Current();
    return owner && int(owner->HeapID)==panel.house && panel.player==state.player &&
        panel.expanded==state.expanded ? owner : nullptr;
}
bool Wheel(int x,int y,bool up)
{
    const auto* p=inputs.Shown();
    if (!p || !p->bounds.Is_Point_Within(Point2D(x,y))) return false;
    if (p->expanded && y>=p->bounds.Y+Header && ResolvePanel(*p)) {
        const int row=(y-p->bounds.Y-Header)/RowHeight;
        if (unsigned(row)<2) state.offset[row]=std::clamp(state.offset[row]+(up?-1:1),0,
            (std::max)(0,state.totals[row]-state.capacity));
    }
    return true;
}
static void Center(const HouseClass* owner)
{
    if (!owner || !TacticalMap) return;
    const auto base = owner->Get_Base_Center();
    if (base == CELL_NONE || !Map.In_Radar(base)) return;
    TacticalMap->Set_Tactical_Position(base.As_Coord());
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
}
static uint32_t SightMask(const HouseClass& owner) noexcept
{
    return state.allies ? owner.Allied_House_Mask() : owner.Spy_Mask();
}

static void RefreshPerspective(int slot, bool replaceLocal = false)
{
    const auto* owner = unsigned(slot) < 32u && slot < Houses.Count() ? Houses[slot] : nullptr;
    if (!owner) slot = -1;
    const bool reset = localOwner >= 0 && (replaceLocal || localOwner != slot);
    if (reset) ClearLocalView();
    SetAudience(slot, owner ? SightMask(*owner) : 0, reset);
    if (Battle::Enabled(YR_B_REDRAW))
        Battle::Scene(YR_B_REDRAW,0,-1,-1,{},{0,0,0,0,0,0,viewed},1,1,1);
#if defined(YR_X64_DX11)
    // Several input events can precede one frame. Sample the final owner
    // inside the active render scope, never inside an extension callback.
    YR::Display::radarViewDirty = true;
    Map.Redraw_Radar(true);
#else
    if (MainWindow && Map.RadarSurface) Map.Complete_Radar_Refresh();
#endif
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
}
static int ReadView(int slot,int x,int y,YR_BViewStateV1* out) noexcept {
    if (!Battle::InView() || !Watching() || !out || out->struct_size<sizeof(*out) ||
        unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || slot< -1) return 0;
    if (slot<0) slot=viewed;
    if (slot>=32 || slot>=Houses.Count() || (slot>=0 && !Houses[slot])) return 0;
    *out={sizeof(*out),int(trackSight),int(state.grey),int(state.allies),viewed,Shade(x,y),
        int(localOwner>=0),Battle::HouseKey(slot<0 ? nullptr : Houses[slot])};
    return 1;
}
static int EditView(unsigned mode,YR_BHouseV1* owner,int x,int y,int radius) noexcept {
    if (!Battle::InView() || !Watching() || !owner) return 0;
    if (mode==YR_B_VIEW_GET) {
        *owner=Battle::HouseKey(unsigned(viewed)<unsigned(Houses.Count()) ? Houses[viewed] : nullptr);
        return 1;
    }
    if (mode==YR_B_VIEW_OWNER) {
        const int slot=owner->slot;
        if (slot!= -1) {
            if (unsigned(slot)>=32 || unsigned(slot)>=unsigned(Houses.Count()) || !Houses[slot] ||
                !Houses[slot]->Class || Houses[slot]->Class->IsMultiplayPassive || !trackSight) return 0;
            auto key=Battle::HouseKey(Houses[slot]);
            if (key.id!=owner->id || key.generation!=owner->generation) return 0;
        }
        RefreshPerspective(slot, true);
        return 1;
    }
    if (mode==YR_B_VIEW_REFRESH) { RefreshPerspective(viewed); return 1; }
    if (mode==YR_B_VIEW_RESET) {
        if (localOwner >= 0) {
            ClearLocalView();
            YR::ECS::RetireWorldViews();
        }
        return 1;
    }
    if (unsigned(viewed)>=32 || viewed!=owner->slot || unsigned(viewed)>=unsigned(Houses.Count())) return 0;
    const auto key=Battle::HouseKey(Houses[viewed]);
    if (!key.generation || key.generation!=owner->generation || key.id!=owner->id) return 0;
    if (mode==YR_B_VIEW_COVER || mode==YR_B_VIEW_REVEAL) {
        const int shade = mode == YR_B_VIEW_COVER ? 2 : 0;
        if (localOwner == viewed && localDefault == shade && !localCoverage) return 1;
        ClearLocalView();
        localOwner = viewed;
        localDefault = shade;
        YR::ECS::RetireWorldViews();
        return 1;
    }
    if ((mode!=YR_B_VIEW_ADD && mode!=YR_B_VIEW_REMOVE) ||
        unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || unsigned(radius)>40) return 0;
    if (!localCoverage) {
        if (mode==YR_B_VIEW_REMOVE) return 0;
        try { localCoverage=std::make_unique<Sight[]>(MAP_CELL_W*MAP_CELL_H); }
        catch (...) { return 0; }
    }
    localOwner=viewed;
    bool changed = false;
    // A newly requested disk needs a separate counter at each cell to
    // preserve overlaps. Only on explicit input, at most 81x81 candidates.
    for (int dy=-radius;dy<=radius;++dy) for (int dx=-radius;dx<=radius;++dx) {
        if (dx*dx+dy*dy>radius*radius || unsigned(x+dx)>=MAP_CELL_W || unsigned(y+dy)>=MAP_CELL_H) continue;
        changed |= localCoverage[x+dx+MAP_CELL_W*(y+dy)].Change(mode==YR_B_VIEW_REMOVE);
    }
    // Once per explicit edit that crossed a coverage boundary, never
    // per sampled tile or on regular movement of a sight provider.
    if (changed) YR::ECS::RetireWorldViews();
    return 1;
}
static bool ClickPlayer(int x,int y)
{
    if (!Watching() || !Map.IsSidebarActive || YR::Display::Floating_Radar() ||
        unsigned(Map.ActiveTabIndex)>=4u) return false;
    const auto& strip = Map.Column[Map.ActiveTabIndex];
    int u,v;
    YR::Display::Sidebar_Screen_To_Design(x,y,u,v);
    u -= strip.X;
    v -= strip.Y + SidebarClass::Cameos_Height(0);
    // Native player cards occupy 121x96 of each pair of cameo rows.
    // Derive the row from the live strip; no per-frame house pointer list.
    const int pitch = SidebarClass::Cameos_Height(2)-SidebarClass::Cameos_Height(0);
    if (unsigned(u)>=121u || v<0 || pitch<=0 || v%pitch>=96) return false;
    const int row = v/pitch;
    const int index = strip.TopIndex+row;
    if (row >= (Map.Max_Visible()+int(strip.IsScrolling))/2 || unsigned(index)>=8u ||
        index>=Map.DiplomacyNumHouses || !Map.DiplomacyHouses[index]) return false;
    Center(Map.DiplomacyHouses[index]);
    return true;
}
bool Mouse(int x,int y,bool left)
{
    const auto* p=inputs.Shown();
    if (!p || !p->bounds.Is_Point_Within(Point2D(x,y))) return left && ClickPlayer(x,y);
    if (y>=p->bounds.Y+Header) return true;
    auto* owner=ResolvePanel(*p);
    if (!owner) return true;
    if (!left) {
        if (trackSight && owner && unsigned(owner->HeapID)<32u) {
            RefreshPerspective(viewed == int(owner->HeapID) ? -1 : int(owner->HeapID));
        }
        return true;
    }
    const int local = x-p->bounds.X;
    if (!state.expanded || local < 24) {
        state.expanded = !state.expanded;
        if (state.expanded) Start();
        else if (viewed>=0) RefreshPerspective(-1);
    } else if (local < 48 || local >= p->bounds.Width-24) {
        const int count = (std::min)(8,Map.DiplomacyNumHouses);
        if (count<=0) return true;
        state.player = (state.player + (local < 48 ? count-1 : 1)) % count;
        if (viewed>=0) {
            auto* selected=Current();
            RefreshPerspective(selected ? int(selected->HeapID) : -1);
        }
        state.offset[0] = state.offset[1] = 0;
    } else Center(owner);
    Hide();
    return true;
}
const wchar_t* Tip(int x,int y)
{
    if (!state.tips || !state.expanded || !Hit(x,y)) return nullptr;
    const int row = y-state.bounds.Y-Header, col = (x-state.bounds.X)/Pitch;
    if (row < 0 || row >= 2*RowHeight || unsigned(col)>=unsigned(state.capacity) ||
        row%RowHeight >= 48 || (x-state.bounds.X)%Pitch >= 60) return nullptr;
    const int index = state.cells[row/RowHeight][col];
    if (index < 0) return nullptr;
    const auto& def = state.definitions[index];
    const auto* type = def.type;
    auto* owner = Current();
    int power = 0;
    if (type->Fetch_RTTI()==RTTI_BUILDINGTYPE) {
        const auto* b = static_cast<const BuildingTypeClass*>(type);
        power = b->Power-b->Drain;
    }
    const int frames = type->Build_Time_For(*owner);
    if (state.format) {
        // Temporary foundations have no live sample. Consult the existing
        // inventory index, never walk the owner's objects for a tooltip.
        const bool live = state.inventory.houses[owner->HeapID].rows[row/RowHeight].Count(index) > 0;
        const YR_ObserverTipV1 in{type->UIName,def.description.c_str(),state.costLabel.c_str(),
            state.timeLabel.c_str(),state.powerLabel.c_str(),type->Cost_Of(PlayerPtr),
            live && frames>0 ? frames/15 : -1,power};
        if (state.format->observer_tip(&in,&state.tooltip)) {
            state.tooltip.text[std::size(state.tooltip.text)-1] = 0;
            return state.tooltip.text;
        }
    }
    _snwprintf_s(state.tooltip.text,_TRUNCATE,L"%ls\n$%d   %ds   %+dW%ls%ls",type->UIName,
        type->Cost_Of(owner),frames/15,power,def.description.empty()?L"":L"\n",def.description.c_str());
    return state.tooltip.text;
}

bool Draw()
{
    Spread();
    auto* owner = Current();
    if (viewed >= 0) {
        // The public view command can follow someone other than the
        // inventory card. Alliance changes belong to the sight owner.
        const auto* watched = Watching() && viewed < Houses.Count() ? Houses[viewed] : nullptr;
        if (!watched) RefreshPerspective(-1);
        else if (participants != SightMask(*watched)) RefreshPerspective(viewed);
    }
    const auto panel = PanelLayout::Make(YR::Display::Battlefield_Screen_Left(),TacticalRect.Y,
        HudWidth(),YR::Display::Battlefield_Screen_Height(),state.expanded);
    if (!owner || !panel.capacity) { Hide(); return false; }
    if (LineCards::bounds.Is_Valid()) LineCards::Hide();
    state.capacity = panel.capacity;
    const int width = panel.width;
    state.bounds = Rect(panel.x,panel.y,width,panel.height);
    // The HUD borrows these pixels until the next publication. Like sidebar
    // balances, never lock the battlefield or mark map tiles dirty at 1:1.
    static unsigned short pixels[MaxCards*Pitch*(Header+2*RowHeight)];
    BSurface dst(width,panel.height,2,pixels);
    const auto local = dst.Get_Rect();
    YR::Common::LocalCanvas canvas(&dst,local);
    canvas.Fill(local,0x1124);
    canvas.Text(state.expanded ? L"-    <" : L"+  Observer",Point2D(5,3),0xffff,TextPrintType(0x42));
    if (state.expanded) {
        Start();
        Update(*owner);
        int title = 49;
        if (owner->Class && owner->Class->FlagFile[0] && width >= 210) {
            if (auto* picture = AresUI::CountryFlag(owner->Class->FlagFile)) {
                dst.Blit_From({title,2,36,18},*picture,picture->Get_Rect(),true,true);
                title += 40;
            }
        }
        canvas.Text(owner->UIName,Point2D(title,3),0xffff,TextPrintType(0x42));
        canvas.Text(L">",Point2D(width-17,3),0xffff,TextPrintType(0x42));
        const auto& house = state.inventory.houses[owner->HeapID];
        for (int row=0; row<2; ++row) {
            const auto& list = house.rows[row];
            const int active = int(list.items.size());
            const int count = row ? int(state.construction.size()) : 0;
            state.totals[row] = active+count;
            auto& start = state.offset[row];
            start = std::clamp(start,0,(std::max)(0,active+count-state.capacity));
            // At most two rows of eight actually visible cards per frame.
            for (int i=0; i<state.capacity; ++i) {
                const int pos = start+i;
                state.cells[row][i] = -1;
                if (pos >= active+count) continue;
                const auto card = pos < active ? list.items[pos] : Inventory::Stack{state.construction[pos-active],0};
                state.cells[row][i] = card.type;
                Card(dst,i*Pitch,Header+row*RowHeight,card);
            }
        }
    }
    RecordPanel(*owner);
    YR::Display::Set_Battle_Hud(pixels,dst.Stride(),
        {panel.x,panel.y,panel.x+width,panel.y+panel.height},PanelSlot);
    return true;
}
}

int32_t __cdecl GameExtensions::Battle::View(uint32_t mode,YR_BHouseV1* h,int32_t x,int32_t y,int32_t r) noexcept {
    return GameExtensions::ObserverCards::EditView(mode,h,x,y,r);
}

int32_t __cdecl GameExtensions::Battle::ViewState(int32_t slot,int32_t x,int32_t y,YR_BViewStateV1* out) noexcept {
    return GameExtensions::ObserverCards::ReadView(slot,x,y,out);
}
