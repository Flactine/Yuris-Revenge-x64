// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "selected_display.h"
#include "selected_display_api.h"
#include "extension_ui.h"
#include "extension_host.h"
#include "game/common_house.h"
#include "game/ares_ui.h"
#include "ccini.h"
#include "_rules.h"
#include "rules.h"
#include "factory.h"
#include "scenario.h"
#include "side.h"
#include "globals.h"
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

extern CCINIClass RA2MDINI, UIMDINI;
namespace FPSCounter {
extern unsigned CurrentFrameRate, TotalFramesElapsed, TotalTimeElapsed;
}

namespace GameExtensions::SelectedDisplay {
namespace {
int32_t __cdecl Read(void*, uint32_t source, const char* section, const char* key, char* dest, uint32_t size)
{
    if (!dest || !size || size > INT_MAX) return 0;
    dest[0] = 0;
    auto* ini = source == YR_INI_PLAYER ? &RA2MDINI : source == YR_INI_UI ? &UIMDINI : RuleINI;
    if (!ini) return 0;
    // INIClass caches the address of the last caller-provided section.
    ini->Reset();
    int n = ini->Get_String(section, key, "", dest, int(size));
    ini->Reset();
    return n;
}

struct Art {
    const ShapeSet* image{};
    void Load(const char* name, int minFrames, int maxWidth, int maxHeight) {
        auto* shp = static_cast<const ShapeSet*>(AresUI::Shape(name));
        if (shp && shp->Get_Count() >= minFrames && shp->Get_Width() > 0 && shp->Get_Width() <= maxWidth &&
            shp->Get_Height() > 0 && shp->Get_Height() <= maxHeight) image = shp;
    }
    void Paint(Surface& dst, ConvertClass* palette, int frame, int x, int y) const {
        if (image && palette && unsigned(frame) < unsigned(image->Get_Count()))
            Draw_Shape(dst, *palette, image, frame, Point2D(x,y), dst.Get_Rect(), SHAPE_WIN_REL);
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

struct State {
    uint64_t generation{}, revision{}, configRevision{};
    int skin = -1, selection = -1, owner = -1;
    bool dirty = true;
    int hovered{}, pressed{}, button{}, offset{};
    Art bottom, toggle, main, protocol;
    std::unique_ptr<BSurface> panel, emblem;
    ConvertClass *palette{}, *protocolPalette{};
    PhobosSelectedOptions options{};
    PhobosSelectedView view{};
    PhobosSelectedLayout layout{};
    std::vector<Item> items;
    std::vector<Group> groups;
    std::unordered_map<std::string_view,int> byType;
    const TechnoTypeClass* singleType{};
    PhobosSelectedType single{};
    int mission = -2;
    const wchar_t* status{};
    wchar_t statusDefault[40]{};
    unsigned fps = UINT_MAX, elapsed = UINT_MAX;
    int seconds = -1;
    wchar_t fpsText[24]{}, averageText[32]{}, clock[32]{};
};
State ui;

const PhobosSelectedV1* API()
{
    static uint64_t revision{};
    static const PhobosSelectedV1* api{};
    if (revision != ServiceRevision()) {
        revision = ServiceRevision();
        api = static_cast<const PhobosSelectedV1*>(Service("Phobos.SelectedDisplay", 1, sizeof(PhobosSelectedV1)));
        if (api && (!api->configure || !api->type || !api->layout || !api->hit || !api->pick)) api = nullptr;
    }
    return api;
}

void Load(const PhobosSelectedV1& api, int skin, uint64_t generation)
{
    ui = {};
    ui.skin = skin;
    ui.generation = generation;
    ui.revision = ServiceRevision();
    ui.configRevision = GameModule().DisplayRevision();
    if (skin < 0 || skin >= Sides.Count() || !Sides[skin]) return;
    const YR_SidebarConfigV2 cfg{Sides[skin]->Name(), nullptr, Read, nullptr};
    auto& o = ui.options;
    api.configure(&cfg, &o);
    ui.bottom.Load(o.bottom, 3, 440, 21);
    if (!ui.bottom.image) return;
    ui.toggle.Load(o.toggle, 8, 10, 14);
    ui.main.Load(o.main, 1, 253, 79);
    ui.protocol.Load(o.protocol, 3, 80, 21);
    ui.palette = AresUI::Palette(o.palette, AnimDrawer);
    ui.protocolPalette = AresUI::Palette(o.protocolPalette, ui.palette);
    ui.panel = Picture(o.panel,253,440,100);
    ui.emblem = Picture(o.emblem,60,60,48);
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
    // A selection-change notification covers add/remove and type conversion.
    // Sort the selected subset once, never the global object registry.
    ui.items.clear();
    ui.groups.clear();
    ui.byType.clear();
    ui.selection = CurrentObject.Count();
    ui.owner = PlayerPtr->ID;
    ui.dirty = false;
    ui.singleType = nullptr;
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
        const auto* type = Shown(*At(item.index));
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

void Cameo(Surface& dst, TechnoClass& t, const TechnoTypeClass& type, int x, int y)
{
    const bool veteran = Friendly(t) && (t.Veterancy.Is_Veteran() || t.Veterancy.Is_Elite());
    const Rect box(x,y,60,48);
    if (auto* image = type.Icon.Image(veteran)) {
        dst.Blit_From(box, *image, image->Get_Rect(), false, true);
    } else {
        auto* art = static_cast<const ShapeSet*>(veteran && type.AltCameoData ? type.AltCameoData : type.CameoData);
        auto* drawer = AresUI::Palette(type.Icon.palette, CameoDrawer);
        if (art && drawer && art->Get_Count())
            Draw_Shape(dst, *drawer, art, 0, Point2D(0,0), box, SHAPE_WIN_REL);
        else {
            dst.Fill_Rect(box, Color(0x14243d));
            Text(dst, type.UIName, x+1,y+14,58);
        }
    }
}

void Value(Surface& dst, TechnoClass& t, const TechnoTypeClass& type, const PhobosSelectedLine& line, int y)
{
    int current = 0, maximum = 0;
    if (line.value == PH_VALUE_HP) {
        current = t.Strength;
        maximum = type.MaxStrength;
        // A disguise may have much less health than the underlying unit.
        if (const auto* real = t.Techno_Type_Class(); real && real != &type && real->MaxStrength > 0)
            current = int(int64_t(current)*maximum/real->MaxStrength);
    } else if (Friendly(t)) {
        switch (line.value) {
            case PH_VALUE_AMMO: current = t.Ammo; maximum = type.MaxAmmo; break;
            case PH_VALUE_PASSENGERS: current = t.Cargo.How_Many(); maximum = type.MaxPassengers; break;
            case PH_VALUE_STORAGE: current = int(t.Storage.Get_Total_Amount()); maximum = type.Capacity; break;
        }
    }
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
        dst.Blit_From(Rect(0,y,ui.panel->Get_Width(),100), *ui.panel,ui.panel->Get_Rect(),true,true);
    else ui.main.Paint(dst,ui.palette,0,0,y);
    if (ui.items.empty()) {
        if (ui.emblem) dst.Blit_From(Rect(6,y+5,60,48), *ui.emblem,ui.emblem->Get_Rect(),true,true);
        return;
    }
    auto* t = At(ui.items.front().index);
    auto* type = t ? Shown(*t) : nullptr;
    if (!type) return;
    if (ui.singleType != type) {
        ui.singleType = type;
        const YR_SidebarConfigV2 cfg{"", nullptr, Read, nullptr};
        api.type(&cfg,type->Name(),&ui.single);
    }
    Cameo(dst,*t,*type,6,y+5);
    Text(dst,type->UIName,70,y+5,106+ui.layout.extra);
    Value(dst,*t,*type,ui.single.upper,y+21);
    Value(dst,*t,*type,ui.single.below,y+38);
    if (Friendly(*t)) {
        const int w = 180 + ui.layout.extra;
        if (type->MaxAmmo > 0 && t->Ammo >= 0) {
            const int filled = int(int64_t(w) * (std::min)(t->Ammo, type->MaxAmmo) / type->MaxAmmo);
            if (filled) dst.Fill_Rect(Rect(10,y+73,filled,2),Color(0x7ac5f2));
        }
        Text(dst,Status(*t),10,y+58,w);
    }
}

void Multi(Surface& dst)
{
    const auto& l = ui.layout;
    for (int i = 0; i < l.visible; ++i) {
        const int n = l.first+i;
        const Group slot = l.grouped ? ui.groups[n] : Group{n,1};
        auto* t = At(ui.items[slot.first].index);
        const auto* type = t ? Shown(*t) : nullptr;
        if (!type) continue;
        const int x = i*60, y = l.bottom - 69;
        Cameo(dst,*t,*type,x,y);
        if (l.grouped) {
            wchar_t count[16];
            swprintf_s(count,L"%d",slot.count);
            Text(dst,count,x+21,y+1,38,0xffffff,TPF_RIGHT);
        } else if (const auto* real = t->Techno_Type_Class(); real && real->MaxStrength > 0 && t->Strength > 0) {
            int length = int(60LL*(std::min)(t->Strength,real->MaxStrength)/real->MaxStrength);
            if (length) dst.Fill_Rect(Rect(x,y+45,length,3),Color(length > 30 ? 0x44d470 : length > 15 ? 0xffdb54 : 0xed493c));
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
        dst.Blit_From(Rect(0,y,body,21),*ui.panel,Rect(0,79,body,21),true,true);
        if (l.multi) dst.Blit_From(Rect(body,y,36,21),*ui.panel,Rect(body-1,79,1,21),true,true);
        dst.Blit_From(Rect(l.footer-15,y,15,21),*ui.panel,Rect(body,79,15,21),true,true);
    } else if (!skin) ui.bottom.Paint(dst,ui.palette,ui.options.enabled ? 1+l.multi : 0,0,y);
    ui.toggle.Paint(dst,ui.palette,ui.options.enabled ? 1 : 0,l.toggleX,y+4);
    if (!ui.options.enabled) return;
    if (l.multi) {
        ui.toggle.Paint(dst,ui.palette,ui.options.expand ? 3 : 2,l.toggleX+12,y+4);
        ui.toggle.Paint(dst,ui.palette,l.first ? 4 : 5,l.toggleX+24,y+4);
        ui.toggle.Paint(dst,ui.palette,l.first < l.lastStart ? 6 : 7,l.toggleX+36,y+4);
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
    const bool grouped = ui.layout.grouped != 0;
    const int pick = grouped ? api.pick(ui.groups[n].count, unsigned(Frame), shift) : 0;
    // Unselect() erases from CurrentObject. Resolve indexes first, then
    // traverse a snapshot only during a click, never while rendering.
    std::vector<TechnoClass*> remove;
    remove.reserve(ui.items.size());
    int seen = 0;
    for (int i = 0; i < int(ui.items.size()); ++i) {
        const auto& item = ui.items[i];
        bool match = grouped ? item.group == n : i == n;
        if (match && pick >= 0) match = seen++ == pick;
        if (match != include) {
            if (auto* unit = At(item.index)) remove.push_back(unit);
        }
    }
    for (auto* unit : remove) unit->Unselect();
    ui.dirty = true;
}
} // namespace

void Draw()
{
    auto* dst = HudSurface();
    if (!dst || !Scen || !Rule || !PlayerPtr) return;
    auto* api = API();
    if (!api) return;
    const auto generation = YR::Common::Scenario().generation;
    const int skin = YardSkin(Scen->PlayerSideIndex);
    if (generation != ui.generation || ui.skin != skin || ui.revision != ServiceRevision() ||
        ui.configRevision != GameModule().DisplayRevision()) Load(*api,skin,generation);
    if (!ui.bottom.image || !ui.palette) return;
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
    else if (l.multi) Multi(*dst);
    Footer(*dst,skinAvailable,points,progress);
    PublishHud(0,top,l.width,l.height,6);
}

void Changed() { ui.dirty = true; }
void Reset() { ui = {}; }
void CancelInput() { ui.hovered = ui.pressed = ui.button = 0; }

bool Input(int x, int y, int action, bool shift, bool)
{
    if (ui.layout.width <= 0 || ui.revision != ServiceRevision()) return false;
    auto* api = API();
    if (!api) return false;
    const auto& l = ui.layout;
    const int hit = api->hit(&ui.view,&l,x,y);
    ui.hovered = hit;
    if (action == 2 || action == 4) {
        const bool captured = ui.button == action-1;
        const bool activate = captured && hit == ui.pressed;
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
    if (hit >= PH_CAMEO && !ui.dirty && ui.selection == CurrentObject.Count())
        Filter(*api,l.first+hit-PH_CAMEO,action == 1,shift);
    else if (action == 1) {
        switch (hit) {
            case PH_TOGGLE: ui.options.enabled ^= 1; ui.dirty = true; break;
            case PH_EXPAND: ui.options.expand ^= 1; ui.offset = 0; break;
            case PH_LEFT: if (ui.offset) --ui.offset; break;
            case PH_RIGHT: if (ui.offset < l.lastStart) ++ui.offset; break;
        }
    }
    return true;
}
} // namespace GameExtensions::SelectedDisplay
