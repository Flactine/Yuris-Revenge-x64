// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "selected_display.h"
#include "unit_spawn.h"
#include "tooltip_hit.h"
#include "game/hud_input.h"
#include "rule_views.h"
#include "yrpp_b2_details.inc"
#include "techno_ref.h"
#include "infantry.h"
#include "yrpp_a_actions_api.h"
#include "yrpp_a_guard.h"
#include <cmath>
#include "selected_display_api.h"
#include "shield_visuals.h"
#include "attach_runtime.h"
#include "foot.h"
#include "extension_ui.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/client_presentation.h"
#include "extension_host.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "line_job.h"
#include "core_delivery.h"
#include "production_lines.h"
#include "game/common_house.h"
#include "game/ares_ui.h"
#include "game/extensions/cameo_fallback.h"
#include "ccini.h"
#include "_rules.h"
#include "rules.h"
#include "factory.h"
#include "capmgr.h"
#include "spawnmgr.h"
#include "temporal.h"
#include "tiberium.h"
#include "super.h"
#include "voc.h"
#include "scenario.h"
#include "side.h"
#include "globals.h"
#include "map.h"
#include "_map.h"
#include "session.h"
#include "dialog.h"
#include "dsurface.h"
#include "bsurface.h"
#include "draw.h"
#include "shapeset.h"
#include "_convert.h"
#include "stringtable.h"
#include "color.hh"
#include <algorithm>
#include <memory>
#include <vector>
#include <unordered_map>
#include <string_view>
#include <cwchar>

void __fastcall Unselect_All(void);

namespace FPSCounter {
extern unsigned CurrentFrameRate, TotalFramesElapsed, TotalTimeElapsed;
}

namespace GameExtensions::SelectedDisplay {
namespace {
struct Art {
    const ShapeSet* image{};
    void Load(const char* name, int minFrames, int maxWidth, int maxHeight) {
        auto* shp = static_cast<const ShapeSet*>(AresUI::Shape(name));
        if (shp && shp->Get_Count() >= minFrames && shp->Get_Width() > 0 && shp->Get_Width() <= maxWidth &&
            shp->Get_Height() > 0 && shp->Get_Height() <= maxHeight) image = shp;
    }
    void Paint(Surface& dst, ConvertClass* palette, int frame, int x, int y, int edge = -1,
        const Art* previous = nullptr, ConvertClass* oldPalette = nullptr) const {
        if (!image || !palette || unsigned(frame) >= unsigned(image->Get_Count())) return;
        Rect clip = dst.Get_Rect();
        if (edge >= 0 && previous && previous->image && oldPalette && frame < previous->image->Get_Count() &&
            previous->image->Get_Width() == image->Get_Width() && previous->image->Get_Height() == image->Get_Height()) {
            if (edge < y + image->Get_Height() && edge < clip.Height) {
                // SHAPE_WIN_REL coordinates are relative to the clipped window.
                const Rect lower(0,edge,clip.Width,clip.Height-edge);
                Draw_Shape(dst,*oldPalette,previous->image,frame,Point2D(x,y-edge),lower,SHAPE_WIN_REL);
            }
            if (edge <= y) return;
            clip.Height = (std::min)(edge,clip.Height);
        }
        Draw_Shape(dst,*palette,image,frame,Point2D(x,y),clip,SHAPE_WIN_REL);
    }
};

struct Item {
    int index, typeId, id, group;
};
struct Group { int first, count; };

// PCX uses magenta as the transparent key, whereas the native blitter skips
// zero. Preserve near-black artwork and leave the shared Ares image untouched.
std::unique_ptr<BSurface> Picture(const char* name, int minWidth, int maxWidth, int height)
{
    auto* source = AresUI::Picture(name);
    if (!source || source->Bytes_Per_Pixel() != 2 || source->Get_Height() != height) return {};
    const int width = source->Get_Width();
    if (width < minWidth || width > maxWidth) return {};
    auto owned = std::make_unique<BSurface>(width,height,2);
    auto* in = static_cast<const unsigned short*>(source->Lock());
    if (!in) return {};
    auto* out = static_cast<unsigned short*>(owned->Lock());
    if (!out) { source->Unlock(); return {}; }
    const auto key = DSurface::Build_Hicolor_Pixel(255,0,255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x)
            out[x] = in[x] == key ? 0 : in[x] ? in[x] : 1;
        out += owned->Stride()/2;
        in += source->Stride()/2;
    }
    owned->Unlock();
    source->Unlock();
    return owned;
}

struct TypeView {
    PhobosSelectedDetails config{};
    Surface* icon{};
};

// Same case-insensitive comparison as native type-select. Hash just the
// borrowed group label during regrouping, without allocating a folded string.
struct GroupHash {
    size_t operator()(std::string_view label) const noexcept {
        size_t h = 0;
        for (unsigned char ch : label)
            h = 131*h + (ch >= 'a' && ch <= 'z' ? ch-32 : ch);
        return h;
    }
};
struct GroupEqual {
    bool operator()(std::string_view a, std::string_view b) const noexcept {
        return a.size() == b.size() && !_stricmp(a.data(),b.data());
    }
};

struct SkinArt {
    Art bottom, toggle, main, buff;
    std::unique_ptr<BSurface> panel, emblem;
    ConvertClass* palette{};
};
struct State : SkinArt {
    Tips::SelectedTip tip;
    bool painted{};
    uint64_t generation{}, revision{}, configRevision{};
    int skin = -1, selection = -1, owner = -1;
    bool dirty = true;
    int hovered{}, pressed{}, button{}, offset{};
    SkinArt previous;
    int previousSkin = -1, edge = -1;
    Art protocol;
    ConvertClass* protocolPalette{};
    PhobosSelectedOptions options{};
    PhobosSelectedView view{};
    PhobosSelectedLayout layout{};
    std::vector<Item> items;
    std::vector<Group> groups;
    std::unordered_map<std::string_view,int,GroupHash,GroupEqual> byType;
    std::unordered_map<const TechnoTypeClass*,TypeView> types;
    int mission = -2;
    const wchar_t* status{};
    wchar_t statusDefault[40]{};
    unsigned fps = UINT_MAX, elapsed = UINT_MAX;
    int seconds = -1;
    wchar_t fpsText[24]{}, averageText[32]{}, clock[32]{};
};
State ui;
// Only numeric presentation inputs survive the draw. Selection notifications
// invalidate the meaning of indexes without copying or rescanning the list.
struct InputView {
    PhobosSelectedView view{};
    PhobosSelectedLayout layout{};
    PhobosSelectedOptions options{};
    uint64_t generation{}, services{}, config{}, selection{};
    int owner=-1, skin=-1, offset{};
};
YR::Display::HudInputs<InputView> inputs;
uint64_t selectionRevision=1;
InputView pressedView;

bool SameInput(const InputView& a,const InputView& b) noexcept {
    return a.generation==b.generation && a.services==b.services && a.config==b.config &&
        a.selection==b.selection && a.owner==b.owner && a.skin==b.skin && a.offset==b.offset &&
        !std::memcmp(&a.view,&b.view,sizeof(a.view)) &&
        !std::memcmp(&a.layout,&b.layout,sizeof(a.layout)) &&
        !std::memcmp(&a.options,&b.options,sizeof(a.options));
}
InputView CurrentInput() noexcept {
    return {ui.view,ui.layout,ui.options,ui.generation,ui.revision,ui.configRevision,
        selectionRevision,PlayerPtr ? PlayerPtr->ID : -1,ui.skin,ui.offset};
}
bool AcceptInput(const InputView& shown) noexcept {
    return PlayerPtr && shown.generation==YR::Common::Scenario().generation &&
        shown.services==ServiceRevision() && shown.config==GameModule().DisplayRevision() &&
        shown.owner==PlayerPtr->ID && shown.view.observer==int(Session.MultiplayerObserver!=0) &&
        (!shown.options.enabled || ui.selection==CurrentObject.Count()) && SameInput(shown,CurrentInput());
}

bool hasDetails{};
const PhobosSelectedV1* API()
{
    static uint64_t revision{};
    static const PhobosSelectedV1* api{};
    if (revision != ServiceRevision()) {
        revision = ServiceRevision();
        api = static_cast<const PhobosSelectedV1*>(Service("Phobos.SelectedDisplay", 1, sizeof(PhobosSelectedV1)));
        hasDetails = api && api->details;
        if (!api) api = static_cast<const PhobosSelectedV1*>(Service("Phobos.SelectedDisplay", 1,
            offsetof(PhobosSelectedV1,details)));
        if (api && (!api->configure || !api->type || !api->layout || !api->hit || !api->pick)) api = nullptr;
    }
    return api;
}

const TypeView& Details(const PhobosSelectedV1& api, const TechnoTypeClass& type)
{
    // Resolve INI and optional artwork once per visible type. Reset alongside
    // the Ares image cache, scenario, skin, config and plugin generations.
    auto [it,fresh] = ui.types.try_emplace(&type);
    auto& view = it->second;
    if (fresh) {
        const auto cfg = ConfigView(nullptr,"");
        auto& config = view.config;
        if (hasDetails) api.details(&cfg,type.Name(),type.Graphic_Name(),&config);
        else {
            api.type(&cfg,type.Name(),&config.fields);
            config.cameoValue = PH_VALUE_AMMO;
        }
        if (auto* icon = AresUI::Picture(config.selectedPCX);
            icon && icon->Get_Width() == 60 && icon->Get_Height() == 48) view.icon = icon;
    }
    return view;
}

void Load(const PhobosSelectedV1& api, int skin, uint64_t generation)
{
    const bool reset = generation != ui.generation || ui.revision != ServiceRevision() ||
        ui.configRevision != GameModule().DisplayRevision();
    if (reset) ui = {};
    ui.previousSkin = ui.skin;
    ui.previous = std::move(static_cast<SkinArt&>(ui));
    static_cast<SkinArt&>(ui) = {};
    ui.skin = skin;
    ui.generation = generation;
    ui.revision = ServiceRevision();
    ui.configRevision = GameModule().DisplayRevision();
    const int home = Scen->PlayerSideIndex;
    if (home < 0 || home >= Sides.Count() || !Sides[home]) return;
    auto cfg = ConfigView(nullptr,Sides[home]->Name());
    PhobosSelectedOptions base{}, target{};
    api.configure(&cfg,&base);
    if (skin != home && skin >= 0 && skin < Sides.Count() && Sides[skin]) {
        cfg.side = Sides[skin]->Name();
        api.configure(&cfg,&target);
    } else target = base;
    if (reset || ui.previousSkin < 0) ui.options = base;
    ui.bottom.Load(target.bottom,3,440,21);
    if (!ui.bottom.image) ui.bottom.Load(base.bottom,3,440,21);
    if (!ui.bottom.image) return;
    ui.toggle.Load(target.toggle,8,10,14);
    if (!ui.toggle.image) ui.toggle.Load(base.toggle,8,10,14);
    ui.main.Load(target.main,1,253,79);
    if (!ui.main.image) ui.main.Load(base.main,1,253,79);
    ui.protocol.Load(base.protocol,3,80,21);
    const auto buff=[&](const char* side) {
        char file[128]{};
        for (const auto layer:{YR_INI_RULES,YR_INI_MAP}) {
            char token[128]{};
            const auto n=cfg.read(cfg.context,layer,side,"SelectedInfo.Buff",token,sizeof(token));
            if (n>0 && n<int(sizeof(token))-1 && !token[n] && !std::memchr(token,0,n)) strcpy_s(file,token);
        }
        if (*file && !std::strchr(file,'.') && std::strlen(file)<sizeof(file)-5) strcat_s(file,".shp");
        ui.buff.Load(file,15,32,32);
    };
    if (skin>=0 && skin<Sides.Count() && Sides[skin]) buff(Sides[skin]->Name());
    if (!ui.buff.image) buff(Sides[home]->Name());
    ui.palette = AresUI::Palette(target.palette,AresUI::Palette(base.palette,AnimDrawer));
    ui.protocolPalette = AresUI::Palette(base.protocolPalette,ui.palette);
    ui.panel = Picture(target.panel,253,440,100);
    if (!ui.panel && skin != home) ui.panel = Picture(base.panel,253,440,100);
    ui.emblem = Picture(target.emblem,60,60,48);
    if (!ui.emblem && skin != home) ui.emblem = Picture(base.emblem,60,60,48);
}

TechnoClass* At(int i)
{
    if (i < 0 || i >= CurrentObject.Count()) return nullptr;
    auto* object = CurrentObject[i];
    return object && object->Is_Techno() && object->IsSelected && object->IsActive && !object->IsInLimbo
        ? static_cast<TechnoClass*>(object) : nullptr;
}

bool Friendly(TechnoClass& t)
{
    return Session.MultiplayerObserver || (t.House && (t.House == PlayerPtr || t.House->Is_Ally(PlayerPtr)));
}

const TechnoTypeClass* Shown(TechnoClass& t)
{
    if (!t.House || !PlayerPtr) return nullptr;
    if (!Friendly(t) && t.IsDisguisedAs(PlayerPtr)) {
        auto* mask = t.Disguise;
        if (!mask) return nullptr;
        switch (mask->Fetch_RTTI()) {
            case RTTI_UNITTYPE: case RTTI_BUILDINGTYPE: case RTTI_INFANTRYTYPE: case RTTI_AIRCRAFTTYPE:
                return static_cast<const TechnoTypeClass*>(mask);
            default: return nullptr;
        }
    }
    return t.Techno_Type_Class();
}

void Rebuild()
{
    ++selectionRevision;
    // A selection-change notification covers add/remove and type conversion.
    // Sort the selected subset once, never the global object registry.
    ui.items.clear();
    ui.groups.clear();
    ui.byType.clear();
    ui.selection = CurrentObject.Count();
    ui.owner = PlayerPtr->ID;
    ui.dirty = false;
    ui.mission = -2;
    for (int index = 0; index < ui.selection; ++index) {
        auto* t = At(index);
        auto* type = t ? Shown(*t) : nullptr;
        if (type) ui.items.push_back({index, type->ID, t->ID, 0});
    }
    std::sort(ui.items.begin(), ui.items.end(), [](const Item& a, const Item& b) {
        return a.typeId == b.typeId ? a.id < b.id : a.typeId < b.typeId;
    });
    if (ui.items.size() < 2) return;
    for (int i = 0; i < int(ui.items.size()); ++i) {
        auto& item = ui.items[i];
        auto* unit = At(item.index);
        const auto* type = unit ? Shown(*unit) : nullptr;
        if (!type) {
            ui.items.clear();
            ui.groups.clear();
            ui.byType.clear();
            ui.dirty = true;
            return;
        }
        auto [slot, fresh] = ui.byType.try_emplace(type->Selection_Group(), int(ui.groups.size()));
        if (fresh) ui.groups.push_back({i, 0});
        item.group = slot->second;
        ++ui.groups[item.group].count;
    }
    ui.byType.clear();
}

int Color(int rgb)
{
    return DSurface::Build_Hicolor_Pixel((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}

void Text(Surface& dst, const wchar_t* value, int x, int y, int w, int color = 0xffffff, int align = TPF_CENTER)
{
    if (!value || !*value || w < 1) return;
    const Rect area(x,y,w,17);
    const Point2D pt(align == TPF_CENTER ? w/2 : align == TPF_RIGHT ? w-1 : 0,0);
    Simple_Text_Print_Wide(value, &dst, &area, &pt, Color(color), TBLACK,
        TextPrintType(align | TPF_8POINT | TPF_FULLSHADOW), 1);
}

bool Cameo(Surface& dst, TechnoClass& t, const TechnoTypeClass& type, const TypeView& details, int x, int y, bool rejectMissing=false)
{
    const bool veteran = Friendly(t) && (t.Veterancy.Is_Veteran() || t.Veterancy.Is_Elite());
    const Rect box(x,y,60,48);
    const auto icon=GameExtensions::Battle::Cameo::Resolve(details.icon ? details.icon : type.Icon.Image(veteran),
        static_cast<const ShapeSet*>(veteran && type.AltCameoData ? type.AltCameoData : type.CameoData),
        PlayerPtr,type.Fetch_RTTI(),type.Fetch_Heap_ID(),true);
    if (auto* image = icon.picture) {
        dst.Blit_From(box, *image, image->Get_Rect(), false, true);
    } else {
        auto* art = icon.shape;
        auto* drawer = AresUI::Palette(type.Icon.palette, CameoDrawer);
        if (art && drawer && art->Get_Count())
            Draw_Shape(dst, *drawer, art, icon.frame, Point2D(0,0), box, SHAPE_WIN_REL);
        else {
            if (rejectMissing) return false;
            dst.Fill_Rect(box, Color(0x14243d));
            Text(dst, type.UIName, x+1,y+14,58);
        }
    }
    return true;
}

struct Gauge {
    int current = -1, maximum = 0;
    int Width(int pixels) const {
        return current < 0 || maximum <= 0 ? pixels :
            int((int64_t((std::min)(current,maximum))*pixels + maximum/2) / maximum);
    }
};

Gauge Timer(const CDTimerClass<FrameTimerClass>& timer, int fallback = 0)
{
    const int left = timer.Value();
    if (left <= 0) return {0,fallback};
    const int elapsed = timer.Is_Active() ? timer.BasicTimerClass<FrameTimerClass>::Value() : 0;
    return {left,elapsed > 0 && elapsed <= INT_MAX-left ? left+elapsed : left};
}

FactoryClass* Production(BuildingClass& b, int index)
{
    if (!b.House || !b.Class) return nullptr;
    if (auto* local = LineJob::Progress(b,index)) return local;
    if (Lines::Independent(b)) return nullptr;
    if (b.Class->ToBuild == RTTI_NONE) return nullptr;
    if (!b.House->Is_Human_Player()) return index == 2 ? nullptr : b.Factory;
    if (!b.IsLeader) return nullptr;
    if (index != 2) {
        auto* primary = b.House->Fetch_Factory(b.Class->ToBuild,b.Class->Naval,0);
        if (index == 1 || (primary && primary->Get_Object())) return primary;
    }
    return b.Class->ToBuild == RTTI_BUILDINGTYPE ? b.House->Primary_ForDefenses : nullptr;
}

Gauge Measure(TechnoClass& t, const TechnoTypeClass& type, int kind, int index)
{
    if (kind == PH_VALUE_HP) {
        // Preserve the visible percentage without disclosing the real unit.
        int hp = t.Strength;
        if (const auto* real = t.Techno_Type_Class(); real && real != &type && real->MaxStrength > 0)
            hp = int(int64_t(hp)*type.MaxStrength/real->MaxStrength);
        return {hp,type.MaxStrength};
    }
    if (kind == PH_VALUE_EXPERIENCE) {
        Gauge result;
        if (Experience(t,result.current,result.maximum)) return result;
        return {};
    }
    if (!Friendly(t)) return {};
    auto* b = t.Fetch_RTTI() == RTTI_BUILDING ? static_cast<BuildingClass*>(&t) : nullptr;
    switch (kind) {
        case PH_VALUE_AMMO: return {t.Ammo,type.MaxAmmo};
        case PH_VALUE_PASSENGERS: return {b ? b->Passenger_Cargo().How_Many() :
            GameExtensions::Units::CabinLoad(t,false),type.MaxPassengers};
        case PH_VALUE_STORAGE:
            // Native storage has four slots. The unindexed total reads those four only.
            return {int(index > 0 && index <= 4 && index <= Tiberiums.Count()
                ? t.Storage.Get_Amount(index-1) : t.Storage.Get_Total_Amount()),type.Capacity};
        case PH_VALUE_MIND_CONTROL:
            if (t.CaptureManager) return {t.CaptureManager->GetControlledCount(),t.CaptureManager->MaxControlNodes};
            break;
        case PH_VALUE_SPAWNS:
        case PH_VALUE_SPAWN_TIMER:
            if (SpawnManagerClass* manager = t.SpawnManager; manager && type.Spawns && type.SpawnsNumber > 0) {
                // Only when a visible gauge requests it. Native counts and the
                // earliest dead slot have no aggregate and depend on transient
                // launch states. A global maintained index would touch every
                // carrier even when there is no panel. Indexed timers are O(1).
                if (kind == PH_VALUE_SPAWNS) {
                    const int count = index == 1 ? manager->CountDockedSpawns() :
                        index == 2 ? manager->CountLaunchingSpawns() : manager->CountAliveSpawns();
                    return {count,type.SpawnsNumber};
                }
                const auto& nodes = manager->SpawnedNodes;
                if (index > 0 && index <= nodes.Count() && nodes[index-1])
                    return {nodes[index-1]->SpawnTimer.Value(),manager->RegenRate};
                int first = -1;
                for (int i = 0; i < nodes.Count(); ++i) {
                    auto* node = nodes[i];
                    if (!node || node->Status != SPAWN_DEAD) continue;
                    int time = node->SpawnTimer.Value();
                    if (first < 0 || time < first) first = time;
                }
                return {first,manager->RegenRate};
            }
            break;
        case PH_VALUE_OCCUPANTS:
            if (b && b->Class && b->Class->CanBeOccupied) return {b->GetOccupantCount(),b->Class->MaxNumberOccupants};
            break;
        case PH_VALUE_GATTLING_STAGE:
            if (type.IsGattling) return {t.GattlingValue ? t.CurrentGattlingStage+1 : 0,type.WeaponStages};
            break;
        case PH_VALUE_GATTLING_TIMER: {
            const int n = t.CurrentGattlingStage;
            if (type.IsGattling && n >= 0 && n < type.WeaponStages && n < 6) {
                const auto* values = t.Veterancy.Is_Elite() ? type.EliteStage : type.WeaponStage;
                const int prev = n ? values[n-1] : 0;
                return {t.GattlingValue-prev,values[n]-prev};
            }
            break;
        }
        case PH_VALUE_ROF: return Timer(t.Arm);
        case PH_VALUE_RELOAD:
            if (type.MaxAmmo > 0) {
                auto value = Timer(t.ReloadTimer,t.Ammo || type.EmptyReload <= 0 ? type.Reload : type.EmptyReload);
                if (t.Ammo >= type.MaxAmmo) value.current = 0;
                return value;
            }
            break;
        case PH_VALUE_CASH:
            if (b && b->Class && b->Class->ProduceCashAmount > 0)
                return Timer(b->CashProductionTimer,b->Class->ProduceCashDelay);
            break;
        case PH_VALUE_FACTORY:
            {
                auto* factory = b ? Production(*b,index) : LineJob::Progress(t,index);
                // Keep the manufacturing and deployment phases on the original
                // yard, even if the primary factory changed during transit.
                int step=-1;
                if (factory && factory->Get_Object() && !Core::Fabricating(*factory) && !Core::Delivery(*factory))
                    step=factory->Completion();
                if (b && index<=2) {
                    int first=-1,second=-1;
                    Core::ProducerProgress(*b,Lines::Independent(*b),first,second);
                    step=(std::max)(step,index==2 ? second : (index==1 || first>=0 ? first : second));
                }
                if (step>=0) return {step,FactoryClass::STEP_COUNT};
            }
            break;
        case PH_VALUE_SUPER:
            if (b && b->Class && b->House && index <= 2) {
                const int slot = index == 2 || (!index && b->Class->SuperWeapon == SUPER_NONE)
                    ? b->Class->SuperWeapon2 : b->Class->SuperWeapon;
                if (unsigned(slot) < unsigned(b->House->SuperWeapon.Count())) {
                    auto* sw = b->House->SuperWeapon[slot];
                    if (sw && sw->Class && sw->Is_Present()) return Timer(sw->Control,sw->GetRechargeTime());
                }
            }
            break;
        case PH_VALUE_IRON:
            if (t.IsIronCurtained()) return Timer(t.IronCurtainTimer);
            break;
        case PH_VALUE_TEMPORAL:
            if (t.TemporalTargetingMe && type.MaxStrength > 0 && type.MaxStrength <= INT_MAX/10)
                return {t.TemporalTargetingMe->WarpRemaining,type.MaxStrength*10};
            break;
    }
    return {};
}

void Value(Surface& dst, const PhobosSelectedLine& line, Gauge gauge, int y)
{
    auto [current,maximum] = gauge;
    if (maximum <= 0 || current < 0) {
        Text(dst,L"-- / --",70,y,106+ui.layout.extra,line.color ? int(line.color) : 0x62f588);
        return;
    }
    const double ratio = double(current)/maximum;
    const int color = line.color ? int(line.color) : ratio > Rule->ConditionYellow ? 0x62f588 :
        ratio > Rule->ConditionRed ? 0xffde62 : 0xff6b59;
    if (line.divisor > 1) {
        current = (std::max)(current / line.divisor, current ? 1 : 0);
        maximum = (std::max)(maximum / line.divisor, 1);
    }
    wchar_t buf[40];
    swprintf_s(buf,L"%d / %d", current, maximum);
    Text(dst,buf,70,y,106+ui.layout.extra,color);
}

int StatusIndex(TechnoClass& t)
{
    // The CSF status list diverges from MissionType after ParadropApproach.
    if (t.Deactivated || t.IsUnderEMP()) return 30;
    const auto m = t.Get_Mission();
    if (LineJob::Progress(t,0)) return 29;
    if (t.Fetch_RTTI() == RTTI_BUILDING && t.House) {
        auto& b = static_cast<BuildingClass&>(t);
        auto producing = [](FactoryClass* f) { return f && f->Get_Object(); };
        if (!b.House->Is_Human_Player()) {
            if (producing(b.Factory)) return 29;
        } else if (b.IsLeader && b.Class && b.Class->ToBuild != RTTI_NONE) {
            if (producing(b.House->Fetch_Factory(b.Class->ToBuild,b.Class->Naval,0)) ||
                (b.Class->ToBuild == RTTI_BUILDINGTYPE && producing(b.House->Primary_ForDefenses))) return 29;
        }
    } else if (t.Is_Foot()) {
        if (t.LocomotorSource) return 31;
        if (t.MegaMissionIsAttackMove()) return 27;
        if (m == MISSION_GUARD_AREA && t.ArchiveTarget && t.ArchiveTarget->Is_Foot()) return 32;
    }
    switch (m) {
        case MISSION_ATTACK_MOVE: return 27;
        case MISSION_PARADROP_OVERFLY: case MISSION_SPYPLANE_APPROACH: case MISSION_SPYPLANE_OVERFLY:
            return 2;
        case MISSION_NONE: return 34;
        default: return m < MISSION_FIRST || m >= MISSION_COUNT ? 33 : int(m);
    }
}

const wchar_t* Status(TechnoClass& t)
{
    static const char* const keys[] = {
        "Sleep","Attack","Move","QueueMove","Retreat","Guard","Sticky","Enter","Capture","Eaten",
        "Harvest","AreaGuard","Return","Stop","Ambush","Hunt","Unload","Sabotage","Construction",
        "Selling","Repair","Rescue","Missile","Harmless","Open","Patrol","Paradrop","AttackMove",
        "Wait","Produce","Deactive","Locomotor","FollowGuard","Unknown","None"
    };
    const int m = StatusIndex(t);
    if (ui.mission != m) {
        ui.mission = m;
        char name[48];
        sprintf_s(name, "Status:%s", keys[m]);
        const auto* label = StringTable::LoadString(name, nullptr, __FILE__, __LINE__);
        if (label && *label && wcsncmp(label, L"MISSING:", 8)) ui.status = label;
        else {
            swprintf_s(ui.statusDefault,L"%hs",keys[m]);
            ui.status = ui.statusDefault;
        }
    }
    return ui.status;
}

void Single(Surface& dst, const PhobosSelectedV1& api, int y, bool skin)
{
    if (skin)
        Yard::Blit(dst,*ui.panel,ui.previous.panel.get(),ui.edge,0,y,ui.panel->Get_Width(),100);
    else ui.main.Paint(dst,ui.palette,0,0,y,ui.edge,&ui.previous.main,ui.previous.palette);
    if (ui.items.empty()) {
        if (ui.emblem) Yard::Blit(dst,*ui.emblem,ui.previous.emblem.get(),ui.edge,6,y+5,60,48);
        return;
    }
    auto* t = At(ui.items.front().index);
    auto* type = t ? Shown(*t) : nullptr;
    if (!type) return;
    const auto& details = Details(api,*type);
    const auto& d = details.config;
    Cameo(dst,*t,*type,details,6,y+5);
    if (ui.buff.image && Friendly(*t) && t->House && Rule) {
        double multiplier{};int base=15;
        if (t->Is_Foot()) {
            const auto& foot=*static_cast<const FootClass*>(t);
            multiplier=foot.SpeedBias*t->Effects.Speed*PhobosSpeed(*t)*t->House->Speed_Multiplier(t->TClass)*
                (t->Has_Ability(ABILITY_FASTER) ? Rule->VeteranSpeed:1.);
            base=10;
        } else {
            const double rof=t->Effects.ROF*PhobosROF(*t)*t->House->ROFBias*
                (t->Has_Ability(ABILITY_ROF) ? Rule->VeteranROF:1.);
            multiplier=rof!=0. ? 1./rof:0.;
        }
        const int frame=base+(multiplier>1.+1.e-10 ? (multiplier>2. ? 4:3):
            multiplier<1.-1.e-10 ? (multiplier<.5 ? 2:1):0);
        if (std::isfinite(multiplier) && frame<ui.buff.image->Get_Count())
            ui.buff.Paint(dst,ui.palette,frame,179+ui.layout.extra,y+39,ui.edge,&ui.previous.buff,ui.previous.palette);
    }
    Text(dst,type->UIName,70,y+5,106+ui.layout.extra);
    const auto upper = Measure(*t,*type,d.fields.upper.value,d.upperIndex);
    const auto below = d.fields.below.value == d.fields.upper.value && d.belowIndex == d.upperIndex
        ? upper : Measure(*t,*type,d.fields.below.value,d.belowIndex);
    Value(dst,d.fields.upper,upper,y+21);
    Value(dst,d.fields.below,below,y+38);
    if (Friendly(*t)) {
        const int w = 180 + ui.layout.extra;
        const auto gauge = d.cameoValue == d.fields.upper.value && d.cameoIndex == d.upperIndex ? upper :
            d.cameoValue == d.fields.below.value && d.cameoIndex == d.belowIndex ? below :
            Measure(*t,*type,d.cameoValue,d.cameoIndex);
        if (const int filled = gauge.Width(w)) dst.Fill_Rect(Rect(10,y+73,filled,2),Color(0x7ac5f2));
        Text(dst,Status(*t),10,y+58,w);
    }
}

void Multi(Surface& dst,const PhobosSelectedV1& api)
{
    const auto& l = ui.layout;
    int colors[]={0x62f588,0xffde62,0xff6b59};
    bool shieldTop=false;
    if (!l.grouped && Client::Visuals()) {
        colors[0]=Client::Visual(YR_UI_BAR_RGB,colors[0],0xffffff,0);
        colors[1]=Client::Visual(YR_UI_BAR_RGB,colors[1],0xffffff,1);
        colors[2]=Client::Visual(YR_UI_BAR_RGB,colors[2],0xffffff,2);
        shieldTop=Client::Visual(YR_UI_SHIELD_TOP,0,1)!=0;
    }
    for (int i = 0; i < l.visible; ++i) {
        const int n = l.first+i;
        const Group slot = l.grouped ? ui.groups[n] : Group{n,1};
        auto* t = At(ui.items[slot.first].index);
        const auto* type = t ? Shown(*t) : nullptr;
        if (!type) continue;
        const int x = i*60, y = l.bottom - 69;
        const auto& details = Details(api,*type);
        Cameo(dst,*t,*type,details,x,y);
        if (l.grouped && slot.count > 1) {
            wchar_t count[16];
            swprintf_s(count,L"%d",slot.count);
            Text(dst,count,x+21,y+1,38,0xffffff,TPF_RIGHT);
        } else if (!l.grouped) {
            const Gauge hp = Measure(*t,*type,PH_VALUE_HP,0);
            if (hp.maximum <= 0 || hp.current < 0) continue;
            const double ratio = double(hp.current)/hp.maximum;
            const int color = colors[ratio > Rule->ConditionYellow ? 0 : ratio > Rule->ConditionRed ? 1 : 2];
            dst.Fill_Rect(Rect(x+4,y+2,52,8),0);
            if (const int width = hp.Width(50)) dst.Fill_Rect(Rect(x+5,y+3,width,3),Color(color));
            const auto curtain=[&] {
                if (Friendly(*t) && t->IsIronCurtained()) {
                    if (const int width = Timer(t->IronCurtainTimer).Width(50))
                        dst.Fill_Rect(Rect(x+5,y+3,width,3),Color(0xcf4343));
                }
            };
            if (shieldTop) curtain();
            if (Shield::enabled && Friendly(*t)) {
                Shield::Sample shield{};
                if (Shield::DrawSample(*t,shield)) {
                    const int width=Gauge{shield.points,shield.maximum}.Width(50);
                    if (width) dst.Fill_Rect(Rect(x+5,y+3,width,3),Color(0x9999ff));
                }
            }
            if (!shieldTop) curtain();
            const auto& c = details.config;
            const auto gauge = c.cameoValue == PH_VALUE_HP ? hp : Measure(*t,*type,c.cameoValue,c.cameoIndex);
            if (const int width = gauge.Width(50)) dst.Fill_Rect(Rect(x+5,y+7,width,2),Color(0xffffff));
        }
        if (ui.hovered == PH_CAMEO+i) dst.Draw_Rect(Rect(x,y,60,48),Color(0xfef7b0));
    }
}

void Footer(Surface& dst, bool skin, int points, int progress)
{
    const auto& l = ui.layout;
    const int y = l.bottom - 21;
    if (skin && !l.panel) {
        // Stretch only the last trim column and keep the 15px cap intact.
        const int body = ui.panel->Get_Width()-15;
        Yard::Blit(dst,*ui.panel,ui.previous.panel.get(),ui.edge,0,y,body,21,0,79,body);
        if (l.multi) Yard::Blit(dst,*ui.panel,ui.previous.panel.get(),ui.edge,body,y,36,21,body-1,79,1);
        Yard::Blit(dst,*ui.panel,ui.previous.panel.get(),ui.edge,l.footer-15,y,15,21,body,79,15);
    } else if (!skin) ui.bottom.Paint(dst,ui.palette,ui.options.enabled ? 1+l.multi : 0,0,y,ui.edge,&ui.previous.bottom,ui.previous.palette);
    ui.toggle.Paint(dst,ui.palette,ui.options.enabled ? 1 : 0,l.toggleX,y+4,ui.edge,&ui.previous.toggle,ui.previous.palette);
    if (!ui.options.enabled) return;
    if (l.multi) {
        ui.toggle.Paint(dst,ui.palette,ui.options.expand ? 3 : 2,l.toggleX+12,y+4,ui.edge,&ui.previous.toggle,ui.previous.palette);
        ui.toggle.Paint(dst,ui.palette,l.first ? 4 : 5,l.toggleX+24,y+4,ui.edge,&ui.previous.toggle,ui.previous.palette);
        ui.toggle.Paint(dst,ui.palette,l.first < l.lastStart ? 6 : 7,l.toggleX+36,y+4,ui.edge,&ui.previous.toggle,ui.previous.palette);
    }
    if (ui.fps != FPSCounter::CurrentFrameRate || ui.elapsed != FPSCounter::TotalTimeElapsed) {
        ui.fps = FPSCounter::CurrentFrameRate;
        ui.elapsed = FPSCounter::TotalTimeElapsed;
        swprintf_s(ui.fpsText,L"FPS: %u",ui.fps);
        swprintf_s(ui.averageText,L"AVG: %.2f",ui.elapsed ? double(FPSCounter::TotalFramesElapsed)/ui.elapsed : 0.);
    }
    const int seconds = ui.options.ingameTimer ? Frame/15 : int(Scen->ElapsedTimer()/60);
    if (ui.seconds != seconds) {
        ui.seconds = seconds;
        if (seconds >= 3600) swprintf_s(ui.clock,L"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
        else swprintf_s(ui.clock,L"%02d:%02d",seconds/60,seconds%60);
    }
    const int w = 229+l.extra;
    const int a = skin ? w*28/100 : 81;
    const int b = skin ? w*67/100 : 165;
    Text(dst,ui.fpsText,4,y+3,a-4,ui.fps < 15 ? 0xff7151 : ui.fps < 30 ? 0xffdf67 : 0x71f88a);
    Text(dst,ui.averageText,a,y+3,b-a);
    Text(dst,ui.clock,b,y+3,w-b);
    if (l.protocolX < 0) return;
    const int px = l.protocolX, py = l.protocolY;
    const int pw = ui.view.protocolWidth, ph = ui.view.protocolHeight;
    const int button = ui.pressed == PH_PROTOCOL ? 1 : ui.hovered == PH_PROTOCOL && ui.protocol.image->Get_Count() > 3 ? 3 : 0;
    ui.protocol.Paint(dst,ui.protocolPalette,button,px,py);
    if (progress >= 0) {
        dst.Fill_Rect(Rect(px+3,py+ph-3,pw-6,1),Color(0x18181c));
        const int width = (pw-6)*(std::min)(progress,1000)/1000;
        if (width > 0) dst.Fill_Rect(Rect(px+3,py+ph-3,width,1),Color(0xe2c069));
    }
    if (points >= 0) {
        wchar_t label[8];
        if (points > 999) wcscpy_s(label,L"999+");
        else swprintf_s(label,L"%d",points);
        Text(dst,label,px+11,py+1,pw-13,0xf8e3ab,TPF_RIGHT);
    }
}

void Filter(const PhobosSelectedV1& api, int n, bool include, bool shift)
{
    const auto source=CurrentInput();
    const bool grouped = ui.layout.grouped != 0;
    if (unsigned(n) >= (grouped ? ui.groups.size() : ui.items.size())) return;
    if (!grouped && !include) {
        if (auto* unit = At(ui.items[n].index)) unit->Unselect();
        return;
    }
    const int pick = grouped ? api.pick(ui.groups[n].count, unsigned(Frame), shift) : 0;
    if (!AcceptInput(source)) return;
    // Unselect() erases from CurrentObject. Resolve indexes first, then
    // traverse a snapshot only during a click, never while rendering.
    std::vector<YR_TechnoRefV1> remove;
    remove.reserve(ui.items.size());
    int seen = 0;
    for (int i = 0; i < int(ui.items.size()); ++i) {
        const auto& item = ui.items[i];
        bool match = grouped ? item.group == n : i == n;
        if (match && pick >= 0) match = seen++ == pick;
        if (match != include) {
            if (auto* unit = At(item.index)) remove.push_back(TechnoRefs::Make(*unit));
        }
    }
    for (const auto& ref : remove) {
        const TechnoClass* unit{};
        if (TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,unit)==YR_TECHNO_OK && unit && unit->IsSelected)
            const_cast<TechnoClass*>(unit)->Unselect();
    }
    ui.dirty = true;
}
} // namespace

#include "unique_column.inc"

namespace {
namespace PendingUnique {
using namespace UniqueColumn;
struct Item { unsigned long long order; Ref ref; };
std::vector<Item> pending;
bool failed{};
void Reset() noexcept {
    std::vector<Item>().swap(pending);
    failed=false;
}
void Publish() noexcept {
    // FinishRestore is in link order. Sort only locally owned candidates
    // by the restored Techno order. No live objects or borrowed pointers.
    if (!failed && Start(30)) {
        try {
            std::sort(pending.begin(),pending.end(),[](const Item& a,const Item& b) {
                return a.order<b.order;
            });
            for (const auto& item:pending) Update(item.ref);
        } catch (...) { Clear(); }
    }
    Reset();
}
}
void UniqueSession(const YR::Common::ScenarioNotice& n) noexcept
{
    using Event=YR::Common::ScenarioEvent;
    if (n.event==Event::Clearing || n.event==Event::RestoreFailed) {
        PendingUnique::Reset();
        UniqueColumn::Clear();
    } else if (n.event==Event::Restored) PendingUnique::Publish();
    else if (n.event==Event::Ready) {
        PendingUnique::Reset();
        if (UniqueColumn::Start(30)) {
            // Once at initial ready only: initial scenario objects precede the local index.
            // Restore uses the resolved link candidates above, and ordinary frames never scan.
            for (int i=0;i<Technos.Count();++i) if (Technos[i])
                UniqueColumn::Update(TechnoRefs::Make(*Technos[i]));
        }
    }
}
bool UniqueSubscribe() noexcept {
    static bool attached=false;
    if (!attached) attached=YR::Common::ObserveScenario(30,UniqueSession);
    return attached;
}
}

// Called only from the resolved branch of FinishRestore. Do not publish
// Created or call Reference in Loading. Validate the registration again
// through the normal Update/ResolveRef path after Restored.
void UniqueRestoring(const TechnoClass& object,unsigned long long order) noexcept {
    namespace N=YR::Common;
    const auto state=N::Scenario();
    if (state.phase!=N::Phase::Loading || !state.generation || !order ||
        PendingUnique::failed || !object.House || !object.House->Is_Player_Control() ||
        !UniqueColumn::cards.types.contains(object.Techno_Type_Class())) return;
    const int id=object.Fetch_ID();
    const auto* node=id>0 ? TargetTracker.Find_Index(id) : nullptr;
    if (!node || node->Data!=&object || !node->Registration) return;
    const auto ref=TechnoRefs::Make(N::TechnoRef{state.generation,id,object.Fetch_RTTI(),node->Registration});
    if (!ref.registration || !UniqueSubscribe()) return;
    try { PendingUnique::pending.push_back({order,ref}); }
    catch (...) { PendingUnique::Reset(); PendingUnique::failed=true; }
}

void UniqueConverted(const TechnoClass& object) noexcept {
    if (!UniqueColumn::Live()) return;
    try { UniqueColumn::Update(TechnoRefs::Make(object)); }
    catch (...) { UniqueColumn::Clear(); }
}

void UniqueClear() { UniqueColumn::Clear(); }
void UniqueBind(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type)
{
    // Register a host callback, never a DLL address. Local bank only.
    UniqueColumn::Bind(cfg,type);
    if (!UniqueColumn::cards.types.empty() && !UniqueSubscribe()) UniqueColumn::Clear();
}
void UniqueDraw(unsigned slot)
{
    UniqueColumn::cards.count=0;
    if (!UniqueColumn::cards.generation || !Scen || Scen->IsInputLocked) return;
    if (auto* screen=HudSurface()) {
        const Rect area=UniqueColumn::Render(*screen,HudWidth(),HudHeight(),SeparateHud());
        if (area.Is_Valid()) PublishHud(area.X,area.Y,area.Width,area.Height,slot);
    }
}

bool Experience(TechnoClass& unit,int& current,int& maximum)
{
    if (!Rule || !unit.House || !PlayerPtr || !unit.IsActive || unit.IsInLimbo ||
        unit.DestructionSettled || !Friendly(unit)) return false;
    const auto* type=unit.Techno_Type_Class();
    const double progress=unit.Veterancy.Experience;
    if (!type || !std::isfinite(progress)) return false;
    const auto* api=Lookup<YR_ExperienceDisplayV1>(YR_EXPERIENCE_DISPLAY_SERVICE,1);
    if (api && api->points && RulesActive() && !ReadOnlyScope::Active() &&
        std::isfinite(Rule->VeteranCap) && Rule->VeteranCap>0 && std::isfinite(Rule->VeteranRatio)) {
        ReadOnlyScope guard;
        int32_t value=-1,limit=0;
        if (api->points(type->Name(),type->Cost_Of(unit.House),Rule->VeteranRatio,progress,
                        (std::min)(2.,Rule->VeteranCap),&value,&limit)==1 &&
            limit>0 && value>=0 && value<=limit) {
            current=value;
            maximum=limit;
            return true;
        }
    }
    const double cost=Rule->VeteranRatio*type->Cost;
    const double earned=progress*cost;
    if (!(cost>0 && cost<=INT_MAX/2 && earned>=0 && earned<=INT_MAX)) return false;
    current=int(earned);
    maximum=int(2*cost);
    return true;
}

const TechnoTypeClass* HoveredType(int x, int y)
{
    if (!Scen || Scen->IsInputLocked || !PlayerPtr || ui.dirty || !ui.options.enabled ||
        ui.owner != PlayerPtr->ID || ui.selection != CurrentObject.Count() ||
        ui.configRevision != GameModule().DisplayRevision() || ui.revision != ServiceRevision()) return nullptr;
    const auto& l = ui.layout;
    const auto* api = API();
    if (!api || !l.width || ui.items.empty()) return nullptr;
    int slot = 0;
    if (l.multi) {
        const int hit = api->hit(&ui.view,&l,x,y);
        if (hit < PH_CAMEO || hit >= PH_CAMEO+l.visible) return nullptr;
        slot = l.first + hit - PH_CAMEO;
        if (l.grouped) {
            if (unsigned(slot) >= ui.groups.size()) return nullptr;
            slot = ui.groups[slot].first;
        }
    } else if (!l.panel || x < 6 || x >= 66 || y < l.bottom-95 || y >= l.bottom-47) return nullptr;
    if (unsigned(slot) >= ui.items.size()) return nullptr;
    const auto& item = ui.items[slot];
    auto* unit = At(item.index);
    return unit && unit->ID == item.id ? Shown(*unit) : nullptr;
}

void Draw()
{
    ui.painted = false;
    auto* dst = HudSurface();
    if (!dst || !Scen || Scen->IsInputLocked || !Rule || !PlayerPtr) {
        ui.layout = {};
        CancelInput();
        return;
    }
    auto* api = API();
    if (!api) return;
    const auto generation = YR::Common::Scenario().generation;
    const int skin = YardSkin(Scen->PlayerSideIndex);
    const int from = Yard::Source(skin);
    const bool reset = generation != ui.generation || ui.revision != ServiceRevision() ||
        ui.configRevision != GameModule().DisplayRevision();
    // An opening map trigger may have fired before the first visible HUD.
    if (from >= 0 && (reset || (ui.skin != from && (ui.skin != skin || ui.previousSkin != from))))
        Load(*api,from,generation);
    if (reset || ui.skin != skin) Load(*api,skin,generation);
    if (!ui.bottom.image || !ui.palette) return;
    ui.edge = Yard::Boundary(ui.previousSkin,ui.skin);
    if (ui.options.enabled && ui.view.observer != int(Session.MultiplayerObserver != 0)) ui.dirty = true;
    if (ui.options.enabled && (ui.dirty || ui.selection != CurrentObject.Count() || ui.owner != PlayerPtr->ID)) Rebuild();
    auto& v = ui.view;
    v = {HudWidth(),HudHeight(),int(ui.items.size()),int(ui.groups.size()),ui.offset,
        int(Session.MultiplayerObserver != 0),ui.panel ? ui.panel->Get_Width() : 0,
        int(ui.main.image != nullptr),int(ui.emblem != nullptr),int(ui.toggle.image != nullptr)};
    int points = -1, progress = -1;
    if (ui.options.enabled && ui.protocol.image && !v.observer && ProtocolStatus(&points,&progress)) {
        v.protocolWidth = ui.protocol.image->Get_Width();
        v.protocolHeight = ui.protocol.image->Get_Height();
    }
    auto& l = ui.layout;
    api->layout(&ui.options,&v,&l);
    if (l.width <= 0 || l.height <= 0) return;
    ui.offset = l.first;
    const bool skinAvailable = ui.options.enabled && ui.panel && ui.panel->Get_Width() == l.extra+253;
    const int top = l.bottom-l.height;
    if (SeparateHud()) dst->Fill_Rect(Rect(0,top,l.width,l.height),0xf81f);
    if (l.panel) Single(*dst,*api,top,skinAvailable);
    else if (l.multi) Multi(*dst,*api);
    Footer(*dst,skinAvailable,points,progress);
    PublishHud(0,top,l.width,l.height,6);
    inputs.Begin() = CurrentInput();
    ui.painted = true;
}

bool BlocksBattleTip(int x,int y) noexcept
{
    if (!Scen || Scen->IsInputLocked || !PlayerPtr) return false;
    if (UniqueColumn::Covers(x,y)) return true;
    return ui.painted && ui.tip.Covers(x,y,ui.view,ui.layout) && ui.revision == ServiceRevision() &&
        ui.configRevision == GameModule().DisplayRevision();
}

void Changed() { ++selectionRevision; ui.dirty = true; }
void Reset() { ++selectionRevision; inputs.Reset(); ui = {}; }
void CancelInput() { ui.hovered = ui.pressed = ui.button = 0; ui.tip.pixel.owned = false; }

bool Input(int x, int y, int action, bool shift, bool)
{
    if (Scen && !Scen->IsInputLocked && PlayerPtr) {
        const auto intent=UniqueColumn::Hit(x,y);
        if (intent.occupied) {
            if (action==1 && intent.target.registration) {
                if (intent.center) Map.Center_Map();
                else if (UniqueColumn::Owned(intent.target)) {
                    if (!shift) Unselect_All();
                    // Unselect_All can enter callbacks and retire or replace
                    // the target. Resolve its registration again afterwards.
                    if (const auto* owned=UniqueColumn::Owned(intent.target))
                        const_cast<TechnoClass*>(owned)->Select();
                }
            }
            return true;
        }
    }
    const auto* visible = inputs.Shown();
    if (!Scen || Scen->IsInputLocked || !PlayerPtr || !visible || visible->layout.width<=0) return false;
    const InputView shown=*visible;
    // No old DLL pointer is retained. A replaced provider cannot interpret
    // its predecessor's layout; keep only the old panel's occupied envelope.
    if (shown.services!=ServiceRevision()) {
        CancelInput();
        return x>=0 && x<shown.layout.width && y>=shown.layout.bottom-shown.layout.height && y<shown.layout.bottom;
    }
    auto* api = API();
    if (!api) return false;
    const auto& l = shown.layout;
    // A synchronous provider can pump a resize or a menu switch. Bind
    // the result to the arguments before crossing the extension boundary.
    const Tips::SelectedTip tip(x,y,shown.view,l);
    const auto revision = shown.services;
    const int hit = api->hit(&tip.view,&tip.layout,x,y);
    const auto* after=inputs.Shown();
    if (revision != ServiceRevision() || !after || !SameInput(shown,*after) ||
        !tip.pixel.Covers(x,y)) {
        CancelInput();
        return true;
    }
    // Hit the displayed shape even when its meaning has since changed.
    // Old buttons consume input, but transparent pixels still reach battle.
    if (!AcceptInput(shown)) {
        CancelInput();
        return hit!=PH_OUTSIDE;
    }
    if (hit == PH_OUTSIDE) ui.tip.pixel.owned = false;
    else ui.tip = tip;
    ui.hovered = hit;
    if (action == 2 || action == 4) {
        const bool captured = ui.button == action-1;
        const bool activate = captured && hit == ui.pressed && SameInput(pressedView,shown);
        const bool left = action == 2;
        if (captured) ui.button = ui.pressed = 0;
        if (activate && hit == PH_PROTOCOL && left) OpenProtocol();
        return captured || hit != PH_OUTSIDE;
    }
    if (!hit) return false;
    if (action == 5 || action == 6) {
        if (l.multi) ui.offset = std::clamp(ui.offset + (action == 5 ? -1 : 1),0,l.lastStart);
        return true;
    }
    if (action != 1 && action != 3) return true;
    ui.button = action;
    ui.pressed = hit;
    pressedView = shown;
    bool sound = false;
    if (hit >= PH_CAMEO && !ui.dirty && ui.selection == CurrentObject.Count() &&
        ui.view.selected == int(ui.items.size()) && ui.owner == PlayerPtr->ID) {
        Filter(*api,l.first+hit-PH_CAMEO,action == 1,shift);
        sound = true;
    } else if (action == 1) {
        const int previous = ui.offset;
        switch (hit) {
            case PH_TOGGLE: ui.options.enabled ^= 1; ui.dirty = true; break;
            case PH_EXPAND: ui.options.expand ^= 1; ui.offset = 0; break;
            case PH_LEFT: if (ui.offset) --ui.offset; break;
            case PH_RIGHT: if (ui.offset < l.lastStart) ++ui.offset; break;
        }
        sound = previous != ui.offset || hit == PH_TOGGLE || hit == PH_EXPAND;
    }
    if (sound && Rule) VocClass::PlayGlobal(Rule->GUIMainButtonSound,1.0f,0x2000);
    return true;
}
} // namespace GameExtensions::SelectedDisplay

#include "selection_visuals.inc"

// These readers share the selected panel's validation, gauges and artwork.
// The engine API predates const-qualified presentation queries. Only call
// the read-only branches and never expose the underlying object to a DLL.
namespace GameExtensions::Battle::Marker {
int32_t __cdecl ReadMetric(int32_t kind,int32_t index,int32_t* current,int32_t* maximum) noexcept {
    auto* scope=details;
    if (!scope || !current || !maximum || current==maximum || !ValidMetric(kind,index) ||
        !scope->Take(LocalProvider(),false)) return 0;
    try {
        auto& t=const_cast<TechnoClass&>(scope->actor);
        // The marker already exposes this visible actor's ordinary health.
        // Index 1 requests its apparent health without exposing a type pointer.
        if (kind==PH_VALUE_HP && index==1 && t.TClass && t.TClass->MaxStrength>0) {
            int cap=t.TClass->MaxStrength;
            if (PlayerPtr && t.House && t.Disguised && t.Disguise && !t.House->Is_Ally(PlayerPtr)) {
                const auto rtti=t.Disguise->Fetch_RTTI();
                if (rtti==RTTI_UNITTYPE || rtti==RTTI_INFANTRYTYPE || rtti==RTTI_AIRCRAFTTYPE || rtti==RTTI_BUILDINGTYPE)
                    cap=static_cast<const TechnoTypeClass*>(t.Disguise)->MaxStrength;
            }
            if (cap<=0) return 0;
            *current=int((int64_t(t.Strength)*cap)/t.TClass->MaxStrength);
            *maximum=cap;
            return 1;
        }
        if (!PlayerPtr || !t.House) return 0;
        if (kind==YR_B_MARKER_SHIELD) {
            // Marker::Paint has already excluded fog, shroud and hidden
            // actors. A digital label may opt into visible enemy shields,
            // but an apparent disguise must not reveal the real shield.
            if (!scope->measuredShield) {
                if (!Shield::enabled || (!SelectedDisplay::Friendly(t) &&
                        (t.IsDisguisedAs(PlayerPtr) || !t.IsClearlyVisibleTo(PlayerPtr)))) return 0;
                Shield::Sample shield{};
                if (!Shield::DrawSample(t,shield)) return 0;
                scope->shieldHP=shield.points;
                scope->shieldStrength=shield.maximum;
                scope->shieldOffset=shield.offset;
                scope->measuredShield=true;
            }
            *current=index ? scope->shieldOffset : scope->shieldHP;
            *maximum=index ? 1 : scope->shieldStrength;
            return 1;
        }
        if (!SelectedDisplay::Friendly(t)) return 0;
        const auto* type=t.Techno_Type_Class();
        if (!type) return 0;
        if (kind==PH_VALUE_SPAWN_TIMER && index>0 &&
            (!t.SpawnManager || index>t.SpawnManager->SpawnedNodes.Count() ||
             !t.SpawnManager->SpawnedNodes[index-1])) return 0;
        const auto result=SelectedDisplay::Measure(t,*type,kind,index);
        if (result.current<0 || result.maximum<=0) return 0;
        *current=result.current;
        *maximum=result.maximum;
        return 1;
    } catch (...) { return 0; }
}

int32_t __cdecl Portrait(const YR_TechnoRefV1* ref,int32_t seat,int32_t x,int32_t y) noexcept {
    auto* scope=details;
    if (!scope || !ref || seat< -1 || !ContainsPortrait(x,y,scope->width,scope->height) ||
        !scope->Take(LocalProvider(),true)) return 0;
    try {
        auto& host=const_cast<TechnoClass&>(scope->actor);
        if (!PlayerPtr || !host.House || !SelectedDisplay::Friendly(host)) return 0;
        const TechnoClass* member{};
        const auto status=TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,member);
        if (!member || !member->House) return 0;
        if (seat>=0) {
            if (status!=YR_TECHNO_LIMBO || host.Fetch_RTTI()!=RTTI_BUILDING) return 0;
            auto& b=static_cast<BuildingClass&>(host);
            if (seat>=b.Occupants.Count() || b.Occupants[seat]!=member) return 0;
        } else if (&host==member) {
            if (status!=YR_TECHNO_OK) return 0;
        } else if (status!=YR_TECHNO_LIMBO || member->Transporter!=&host) return 0;
        auto& t=const_cast<TechnoClass&>(*member);
        const auto* type=t.Techno_Type_Class();
        if (!type || !SelectedDisplay::Friendly(t)) return 0;
        return SelectedDisplay::Cameo(scope->surface,t,*type,{},scope->left+x,scope->top+y,true) ? 1 : 0;
    } catch (...) { return 0; }
}
} // namespace GameExtensions::Battle::Marker
