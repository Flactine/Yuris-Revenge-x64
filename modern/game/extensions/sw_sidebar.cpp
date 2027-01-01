// SPDX-License-Identifier: GPL-3.0-or-later
// HUD adapter for the optional Phobos.SWSidebar service.
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/client_assets.h"
#endif
#include "geometry.h"
#include "sw_sidebar.h"
#include "game/hud_input.h"
#include "tooltip_hit.h"
#include "sw_sidebar_api.h"
#include "extension_ui.h"
#include "game/ui_tutorial.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/client_presentation.h"
#include "extension_host.h"
#include "game/common_draw.h"
#include "game/ares_ui.h"
#include "game/extensions/cameo_fallback.h"
#include "game/ares_sw.h"
#include "_convert.h"
#include "_command.h"
#include "command.h"
#include "index.h"
#include "bitfont.h"
#include "game/ares_csf.h"
#include "ccfile.h"
#include "rules.h"
#include "voc.h"
#include <string>
#include "_map.h"
#include "_rules.h"
#include "ccini.h"
#include "house.h"
#include "houstype.h"
#include "scenario.h"
#include "side.h"
#include "globals.h"
#include "super.h"
#include "suprtype.h"
#include "map.h"
#include "dsurface.h"
#include "bsurface.h"
#include "xmouse.h"
#include "_xmouse.h"
#include "color.hh"
#include <algorithm>
#include <memory>
#include <vector>

extern RGBClass DAT_00B0FA1C;
extern CCINIClass RA2MDINI, UIMDINI;
int __fastcall Key_To_Hotkey(unsigned short key);
namespace UI { void __fastcall GetKeyboardKeyString(unsigned short key, wchar_t* buffer); }

namespace GameExtensions::SWBar {
namespace {
int32_t __cdecl Read(void* ui, uint32_t source, const char* section, const char* key, char* out, uint32_t size)
{
    if (!out || !size || size > INT_MAX) return 0;
    out[0] = 0;
    auto* ini = source == YR_INI_UI ? (ui ? static_cast<CCINIClass*>(ui) : &UIMDINI) : source == YR_INI_PLAYER ? &RA2MDINI :
        source == YR_INI_RULES ? RuleINI : nullptr;
    if (!ini || !section || !key) return 0;
    // INIClass caches section names by caller address, including borrowed strings.
    ini->Reset();
    const int length = ini->Get_String(section, key, "", out, int(size));
    ini->Reset();
    return length;
}

using Image = std::unique_ptr<BSurface>;
struct Art { Image top, center, bottom, on, off; };
int Height(const Image& img) { return img ? img->Get_Height() : 0; }
int Width(const Image& img) { return img ? img->Get_Width() : 0; }

// Convert the PCX magenta key once per skin change. Never modify or keep
// borrowed Ares surfaces, which may be discarded during side initialization.
Image Load(const char* name, const char* fallback)
{
    auto piece = [](const char* file) {
        auto* art = file && *file ? AresUI::Picture(file) : nullptr;
        // These are individual caps, tiles and toggle buttons, not backgrounds.
        return art && art->Bytes_Per_Pixel() == 2 && art->Get_Width() > 0 && art->Get_Width() <= 256 &&
            art->Get_Height() > 0 && art->Get_Height() <= 128 ? art : nullptr;
    };
    auto* image = piece(name);
    if (!image) image = piece(fallback);
    if (!image) return {};
    const int w = image->Get_Width(), h = image->Get_Height();
    auto converted = std::make_unique<BSurface>(w, h, 2);
    auto* in = static_cast<const unsigned short*>(image->Lock());
    if (!in) return {};
    auto* out = static_cast<unsigned short*>(converted->Lock());
    if (!out) { image->Unlock(); return {}; }
    const auto magenta = DSurface::Build_Hicolor_Pixel(255, 0, 255);
    for (int row = 0; row < h; ++row) {
        for (int x = 0; x < w; ++x)
            out[x] = in[x] == magenta ? 0 : in[x] ? in[x] : 1;
        out += converted->Stride() / 2;
        in += image->Stride() / 2;
    }
    converted->Unlock();
    image->Unlock();
    return converted;
}

void Paint(Surface& target, const Image& image, const Image& old, int edge, int x, int y)
{
    if (image) Yard::Blit(target,*image,old.get(),edge,x,y,Width(image),Height(image));
}

struct Column {
    int first, count;
    Rect area;
};
struct Local {
    Tips::TipPixel tip;
    uint64_t revision{}, generation{}, configRevision{};
    const PhobosSWBarV1* api{};
    const HouseClass* owner{};
    const HouseTypeClass* country{};
    int side = -1, skin = -1, width{}, height{}, lastCount = -1;
    bool dirty = true, expanded = true, pressed{};
    uint64_t pressedLayout{};
    PhobosSWOptionsV1 options{};
    Art art, previous;
    int previousSkin = -1;
    std::vector<PhobosSWItemV1> slots;
    std::vector<Column> columns;
    std::vector<unsigned char> routed;
    int fireColumn{};
    // Slot identities are checked again after layout, scroll or owner changes.
    std::unique_ptr<YR::Display::SidebarPulse[]> flashes;
    unsigned pass{}, now{};
    uint64_t flashRevision{};
    Rect panel{0,0,0,0}, toggle{0,0,0,0};
} state;
// Survives a skin/provider reset until the native strip has reconciled.
bool routingChanged{};
// Keep the last painted footprint when routing or input invalidates its slots.
// Until Draw replaces it, old pixels must consume clicks without activating a
// newly prepared (and still invisible) slot. No duplicate slot traversal.
struct PaintedInput {
    Rect panel{0,0,0,0}, toggle{0,0,0,0};
    bool expanded{};
    uint64_t layout{};
    bool Covers(int x, int y) const {
        const Point2D point(x,y);
        return toggle.Is_Point_Within(point) || (expanded && panel.Is_Point_Within(point));
    }
};
YR::Display::HudInputs<PaintedInput> paintedInputs;
uint64_t layoutRevision = 1;

bool InputLayoutReady()
{
    const auto* painted = paintedInputs.Shown();
    return painted && painted->layout == layoutRevision && !state.dirty && Scen && PlayerPtr &&
        !PlayerPtr->IsDefeated && !Scen->IsInputLocked && state.owner == PlayerPtr &&
        state.country == PlayerPtr->Class && state.side == Scen->PlayerSideIndex &&
        state.generation == YR::Common::Scenario().generation &&
        state.revision == ServiceRevision() && state.configRevision == GameModule().DisplayRevision() &&
        state.width == HudWidth() && state.height == HudHeight() &&
        state.lastCount == PlayerPtr->SuperWeapon.Count();
}

const char* SideName(int index)
{
    return unsigned(index) < unsigned(Sides.Count()) && Sides[index] ? Sides[index]->Name() : "";
}

void Skin(int skin)
{
    ++layoutRevision;
    auto& s = state;
    PhobosSWArtV1 home{}, requested{};
    YR_SidebarConfigV2 cfg{SideName(s.side), nullptr, Read, nullptr};
    s.api->skin(&cfg, &home);
    if (skin == s.side) requested = home;
    else {
        cfg.side = SideName(skin);
        s.api->skin(&cfg, &requested);
    }
    s.previous = std::move(s.art);
    s.previousSkin = s.skin;
    s.art = {Load(requested.top,home.top), Load(requested.center,home.center),
        Load(requested.bottom,home.bottom), Load(requested.on,home.on), Load(requested.off,home.off)};
    if ((!s.art.on || !s.art.off) && !s.options.toggle_key) s.expanded = true;
    s.skin = skin;
}

void Position()
{
    ++layoutRevision;
    auto& s = state;
    const auto& o = s.options;
    const auto& art = s.art;
    s.columns.clear();
    s.toggle.Set(0, 0, 0, 0);
    s.panel.Set(0, 0, 0, 0);
    if (s.slots.empty()) return;
    const int pitch = 60 + o.interval;
    const int inset = (o.height - 48) / 2;
    const int cw = (std::max)({pitch, Width(art.center), Width(art.top), Width(art.bottom)});
    int top = s.height, bottom = 0;
    for (int i = 0; i < int(s.slots.size()); ++i) {
        const auto& item = s.slots[i];
        const int x = item.x - o.offset, y = item.y - inset;
        if (!item.row) s.columns.push_back({i, 0, Rect(x, y - Height(art.top), pitch, 0)});
        auto& column = s.columns.back();
        ++column.count;
        column.area.Height = column.count * o.height + Height(art.top) + Height(art.bottom);
        top = (std::min)(top, column.area.Y);
        bottom = (std::max)({bottom, column.area.Y + column.area.Height, y + Height(art.center)});
    }
    const auto& last = s.columns.back().area;
    top = (std::max)(0, top);
    bottom = (std::min)(s.height, bottom);
    s.panel.Set(0, top, (std::min)(last.X + cw, s.width), bottom - top);
    if (art.on && art.off) {
        const int w = (std::max)(Width(art.on), Width(art.off));
        const int h = (std::max)(Height(art.on), Height(art.off));
        const int x = s.expanded ? last.X + last.Width : 0;
        if (x + w <= s.width)
            s.toggle.Set(x, last.Y + (last.Height - h) / 2, w, h);
    }
}

SuperClass* Current(int id)
{
    if (!PlayerPtr || unsigned(id) >= unsigned(PlayerPtr->SuperWeapon.Count())) return nullptr;
    auto* sw = PlayerPtr->SuperWeapon[id];
    return sw && sw->Class && sw->House == PlayerPtr && sw->Is_Present() && AresSW::Visible(*sw) ? sw : nullptr;
}

void Rebuild()
{
    ++layoutRevision;
    auto& s = state;
    s.dirty = false;
    s.pressed = false;
    s.lastCount = PlayerPtr->SuperWeapon.Count();
    routingChanged |= !s.slots.empty();
    s.slots.clear();
    s.columns.clear();
    s.toggle.Set(0,0,0,0);
    s.panel.Set(0,0,0,0);
    const YR_SidebarConfigV2 cfg{SideName(s.side), nullptr, Read, nullptr};
    // Enumerate the current player's SW slots only on grant/loss, a viewer
    // switch, a resize or configuration change. Never enumerate Technos.
    for (int index = 0; index < s.lastCount; ++index) {
        auto* sw = Current(index);
        if (!sw) continue;
        auto* type = sw->Class;
        int priority = 0;
        if (!s.api->eligible(&cfg, &s.options, s.country->Name(), type->Name(), &priority)) continue;
        s.slots.push_back({index, priority, type->RechargeTime, type->UIName});
    }
    const int count = s.api->layout(&s.options, s.width, s.height, s.slots.data(), int(s.slots.size()));
    if (unsigned(count) > s.slots.size()) s.slots.clear();
    else s.slots.resize(count);
    // Only claim items that actually fit. Keep the native backing entries
    // for overflow and service loss. Folding the bar does not change ownership.
    routingChanged |= !s.slots.empty();
    s.routed.assign(s.lastCount, 0);
    for (auto& item : s.slots) {
        item.name = nullptr;
        if (unsigned(item.index) < s.routed.size()) s.routed[item.index] = 1;
    }
}

bool Prepare(bool routingOnly = false)
{
    if (!Scen || !PlayerPtr || !PlayerPtr->Class || PlayerPtr->IsDefeated || Scen->IsInputLocked)
        return false;
    auto& s = state;
    const auto revision = ServiceRevision(), generation = YR::Common::Scenario().generation;
    const int side = Scen->PlayerSideIndex;
    if (s.revision != revision || s.generation != generation || s.configRevision != GameModule().DisplayRevision() || s.owner != PlayerPtr ||
        s.country != PlayerPtr->Class || s.side != side) {
        ++layoutRevision;
        routingChanged |= !s.slots.empty();
        s = {};
        s.revision = revision;
        s.configRevision = GameModule().DisplayRevision();
        s.generation = generation;
        s.owner = PlayerPtr;
        s.country = PlayerPtr->Class;
        s.side = side;
        s.api = static_cast<const PhobosSWBarV1*>(Service("Phobos.SWSidebar", 1, sizeof(PhobosSWBarV1)));
        if (s.api && s.api->configure && s.api->skin && s.api->eligible && s.api->layout) {
            const YR_SidebarConfigV2 cfg{SideName(side), nullptr, Read, nullptr};
            s.api->configure(&cfg, &s.options);
        }
    }
    if (!s.options.enabled) return false;
    const int width = HudWidth(), height = HudHeight();
    if (width <= 0 || height <= 0) return false;
    const bool update = s.dirty || s.width != width || s.height != height ||
        s.lastCount != PlayerPtr->SuperWeapon.Count();
    if (update) {
        s.width = width;
        s.height = height;
        Rebuild();
    }
    if (s.slots.empty()) return false;
    if (routingOnly) return true;
    const int skin = YardSkin(side);
    const int from = Yard::Source(skin);
    if (from >= 0 && s.skin != from && (s.skin != skin || s.previousSkin != from)) Skin(from);
    const bool refresh = s.skin != skin || s.columns.empty();
    if (s.skin != skin) Skin(skin);
    if (update || refresh) {
        Position();
        const int count=int(s.columns.size());
        s.fireColumn=Client::Visual(YR_UI_FIRE_COLUMN,0,count-1,count);
    }
    return true;
}

constexpr int None = -1, Toggle = -2, FrameOnly = -3;
int Find(int x, int y, int* anchorX = nullptr, int* anchorY = nullptr)
{
    const auto& s = state;
    const Point2D p(x, y);
    if (s.toggle.Is_Point_Within(p)) return Toggle;
    if (!s.expanded || !s.panel.Is_Point_Within(p)) return None;
    const int col = x / (60 + s.options.interval);
    if (unsigned(col) >= s.columns.size()) return None;
    const auto& c = s.columns[col];
    if (!c.area.Is_Point_Within(p)) return None;
    const int row = (y - c.area.Y - Height(s.art.top)) / s.options.height;
    if (unsigned(row) >= unsigned(c.count)) return FrameOnly;
    const auto& slot = s.slots[c.first + row];
    if (!Rect(slot.x, slot.y, 60, 48).Is_Point_Within(p)) return FrameOnly;
    if (anchorX) *anchorX = c.area.X+c.area.Width+2;
    if (anchorY) *anchorY = slot.y+3;
    return slot.index;
}

const wchar_t* FireLabel(int row);

void Button(Surface& surface, const PhobosSWItemV1& item, int color, int hover,
    const YR::Display::SidebarFlash* effects, int slot)
{
    auto* sw = Current(item.index);
    if (!sw) return;
    const auto* type = sw->Class;
    const Point2D at(item.x, item.y);
    const Rect box(item.x, item.y, 60, 48);
    if (YR::Tutorial::Wants(YR::Tutorial::Kind::SuperWeapon) && YR::Tutorial::Equal(YR::Tutorial::observed.wanted->key,type->Name()))
        YR::Tutorial::Mark(YR::Tutorial::Kind::SuperWeapon,{item.x,item.y,60,48});
    YR::Common::LocalCanvas canvas(&surface, Rect(0, 0, item.x + 60, item.y + 48));
    const auto icon=GameExtensions::Battle::Cameo::Resolve(type->Icon.Image(false),type->CameoData,
        PlayerPtr,type->Fetch_RTTI(),type->Fetch_Heap_ID());
    if (auto* image = icon.picture)
        surface.Blit_From(box, *image, image->Get_Rect(), false, true);
    else if (auto* cameo = icon.shape)
        canvas.Image(AresUI::Palette(type->Icon.palette, CameoDrawer), cameo, icon.frame, at, SHAPE_WIN_REL);
    else {
        canvas.Fill(box, DSurface::Build_Hicolor_Pixel(28, 30, 42));
        canvas.Text(type->UIName, Point2D(item.x + 30, item.y + 18), color, TextPrintType(0x142));
    }
    if (sw->Is_Ready() && !sw->CanFire())
        canvas.Image(SidebarDrawer, Effect(false), 0, at, ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_DARKEN));
    const bool ready = !sw->Is_Suspended() &&
        (type->UseChargeDrain ? sw->ChargeDrainState == SuperClass::READY : sw->Is_Ready());
    const auto* key = ready && state.options.fire_keys && item.column == state.fireColumn ? FireLabel(item.row) : nullptr;
    if (auto* text = key ? key : sw->NameReadiness())
        canvas.Text(text, Point2D(item.x + 30, item.y + 1), color,
            TextPrintType(TPF_8POINT | TPF_FULLSHADOW | TPF_CENTER | 0x400));
    if (sw->ShouldDrawProgress())
        canvas.Image(SidebarDrawer, Effect(true), sw->Anim_Stage() + 1, at,
            ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_TRANSLUCENT50));
    if (effects && state.flashes && effects->ValidSlot(slot)) {
        auto& pulse = state.flashes[slot];
        const auto factor = pulse.Sample(*effects,state.now,state.pass,unsigned(item.index),sw->Is_Ready(),false,true);
        // The native HUD publishes actual icon coordinates. A configured
        // calibration rectangle must never recolor an unrelated map region.
        auto area = box;
        if (effects->calibrated) {
            int x, y;
            if (effects->Anchor(slot,state.width,state.height,x,y))
                area = Intersect(box,Rect(x,y,effects->width,effects->height));
            else area = {0,0,0,0};
        }
        if (area.Is_Valid()) {
            if (effects->supers && factor > 1.0) Yard::Brighten(surface,area,factor);
            if (effects->debug) {
                surface.Draw_Rect(area,0xffff);
                if (area.Width > 2 && area.Height > 2)
                    surface.Draw_Rect(Rect(area.X+1,area.Y+1,area.Width-2,area.Height-2),0xffff);
            }
        }
    }
    if (hover == item.index) surface.Draw_Rect(box, color);
}

void Switch()
{
    state.expanded = !state.expanded;
    Position();
    if (Rule) VocClass::PlayGlobal(Rule->GUIMainButtonSound, 1.0f, 0x2000);
}

class Command final : public CommandClass {
    int row;
    char name[40]{};
    std::wstring label, description;
    std::wstring Format(const wchar_t* text) const {
        std::wstring result(text);
        const auto pos = result.find(L"%d");
        if (pos != std::wstring::npos) result.replace(pos, 2, std::to_wstring(row + 1));
        return result;
    }
public:
    int Row() const { return row; }
    explicit Command(int index) : row(index) {
        if (row < 0) {
            strcpy_s(name, "Toggle Super Weapon Sidebar");
            label = AresCSF::CommandText("TXT_TOGGLE_SW_SIDEBAR", L"Toggle Super Weapon Sidebar", L"\u5207\u6362\u8d85\u6b66\u4fa7\u8fb9\u680f");
            description = AresCSF::CommandText("TXT_TOGGLE_SW_SIDEBAR_DESC", L"Toggle the Super Weapon Sidebar.", L"\u663e\u793a\u6216\u9690\u85cf\u8d85\u6b66\u4fa7\u8fb9\u680f");
        } else {
            sprintf_s(name, "FireTacticalSW%d", row + 1);
            label = Format(AresCSF::CommandText("TXT_FIRE_TACTICAL_SW_XX", L"Fire Super Weapon %d", L"\u53d1\u5c04\u8d85\u7ea7\u6b66\u5668 %d"));
            description = Format(AresCSF::CommandText("TXT_FIRE_TACTICAL_SW_XX_DESC",
                L"Fire the Super Weapon in slot %d of the hotkey column.", L"\u53d1\u5c04\u8d85\u6b66\u4fa7\u8fb9\u680f\u70ed\u952e\u5217\u7b2c %d \u9879"));
        }
    }
    const char* Get_Unique_Name() const override { return name; }
    const wchar_t* Get_Category() const override {
        return AresCSF::CommandText("TXT_INTERFACE", L"Interface", L"\u754c\u9762");
    }
    const wchar_t* Get_Display_Name() const override { return label.c_str(); }
    const wchar_t* Get_Description() const override { return description.c_str(); }
    void Execute(int) const override {
        if (!UIInteractive() || !Prepare()) return;
        if (row < 0) { Switch(); return; }
        if (!state.expanded || unsigned(state.fireColumn)>=state.columns.size()) return;
        const auto& column=state.columns[state.fireColumn];
        if (row>=column.count) return;
        const int id = state.slots[column.first+row].index;
        if (Current(id)) Activate(id);
    }
};

// Bindings belong to commands rather than individual matches or SW instances.
// Validate shared-key membership lazily with the input dispatcher's modifier precedence.
struct Shortcuts {
    struct Entry {
        int key{};
        uint64_t revision{};
        wchar_t label[128]{}; // native formatter: four 31-byte key names plus three separators
    } rows[10];
    uint64_t revision = 1;
    bool enabled{};
} shortcuts;

const wchar_t* FireLabel(int row)
{
    if (unsigned(row) >= std::size(shortcuts.rows)) return nullptr;
    auto& binding = shortcuts.rows[row];
    const int key = binding.key;
    if (!key) return nullptr;
    if (binding.revision != shortcuts.revision) {
        binding.revision = shortcuts.revision;
        binding.label[0] = 0;
        const int plain = key & 0xff;
        if (unsigned(key) > 0x7ff || !MapVirtualKeyW(plain, MAPVK_VK_TO_VSC)) return nullptr;
        bool matches=false;
        HotkeyCommands.Resolve(key,plain).Each([&](const CommandClass* owner) {
            const auto* cmd=dynamic_cast<const Command*>(owner);
            matches|=cmd && cmd->Row()==row;
        });
        if (!matches) return nullptr;
        UI::GetKeyboardKeyString(Key_To_Hotkey(static_cast<unsigned short>(key)), binding.label);
        // Do not wrap long localized key names over the rest of the cameo.
        if (BitFont::Instance && BitFont::Instance->String_Pixel_Width(binding.label, 0) > 58)
            binding.label[0] = 0;
    }
    return *binding.label ? binding.label : nullptr;
}
} // namespace

void ClearHotkeys()
{
    const bool enabled = shortcuts.enabled;
    shortcuts = {};
    shortcuts.enabled = enabled;
}

void BindingChanged(const CommandClass* command, int key)
{
    if (!shortcuts.enabled) return;
    ++shortcuts.revision;
    if (const auto* cmd = dynamic_cast<const Command*>(command); cmd && cmd->Row() >= 0)
        shortcuts.rows[cmd->Row()].key = key;
}

// Register before Init_Hotkeys so KEYBOARDMD.INI and in-game rebinding are native.
// The per-side UIMDINI is not initialized yet at this point.
void RegisterCommands()
{
    shortcuts = {};
    auto* api = static_cast<const PhobosSWBarV1*>(Service("Phobos.SWSidebar", 1, sizeof(PhobosSWBarV1)));
    if (!api || !api->configure) return;
    CCINIClass ui;
    CCFileClass file(YR::Spawn::Assets().ui);
    if (ui.Load(file, false, false)) ui.Load_Includes(YR::Spawn::Assets().ui);
    const YR_SidebarConfigV2 cfg{"", &ui, Read, nullptr};
    PhobosSWOptionsV1 options{};
    api->configure(&cfg, &options);
    if (options.toggle_key) AllCommands.Add(new Command(-1));
    shortcuts.enabled = options.fire_keys != 0;
    if (options.fire_keys)
        for (int i = 0; i < 10; ++i) AllCommands.Add(new Command(i));
}

void Changed() { state.dirty = true; ++layoutRevision; }
void Reset() { routingChanged |= !state.slots.empty(); state = {}; ++layoutRevision; paintedInputs.Reset(); }

bool SyncRouting()
{
    Prepare(true);
    const bool changed = routingChanged;
    routingChanged = false;
    return changed;
}

bool Routed(int index)
{
    return state.owner == PlayerPtr && unsigned(index) < state.routed.size() && state.routed[index];
}

void Draw()
{
    state.tip.owned = false;
    auto* target = HudSurface();
    if (state.flashes) ++state.pass;
    if (!target) return;
    // A completed draw with no bar replaces the old footprint with absence.
    // The host's HUD presentation handoff protects this replacement too.
    if (!Prepare()) return;
    const auto& s = state;
    const auto& art = s.art;
    const int edge = Yard::Boundary(s.previousSkin,s.skin);
    const int color = DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C);
    const auto mouse = MouseCursor ? MouseCursor->Get_Mouse_Point() : Point2D(-1, -1);
    const int hover = Find(mouse.X, mouse.Y);
    state.tip.Record(mouse.X, mouse.Y, hover != None);
    if (s.expanded) {
        const auto& r = s.panel;
        if (SeparateHud()) target->Fill_Rect(r, 0xf81f);
        for (const auto& col : s.columns) {
            Paint(*target, art.top, s.previous.top, edge, col.area.X, col.area.Y);
            Paint(*target, art.bottom, s.previous.bottom, edge, col.area.X, col.area.Y + col.area.Height - Height(art.bottom));
        }
        auto* effects = Yard::Effects();
        if (effects && (effects->supers || effects->debug)) {
            if (!state.flashes || state.flashRevision != Yard::SettingsRevision()) {
                state.flashes = std::make_unique<YR::Display::SidebarPulse[]>(YR::Display::SidebarFlash::MaxSupers);
                state.flashRevision = Yard::SettingsRevision();
            }
            state.now = GetTickCount();
        } else effects = nullptr;
        int slot = 0;
        for (const auto& item : s.slots) {
            Paint(*target, art.center, s.previous.center, edge, item.x - s.options.offset, item.y - (s.options.height - 48) / 2);
            Button(*target, item, color, hover, effects, slot++);
        }
        PublishHud(r.X, r.Y, r.Width, r.Height, 8);
    }
    const auto& t = s.toggle;
    if (t.Is_Valid()) {
        if (SeparateHud()) target->Fill_Rect(t, 0xf81f);
        Paint(*target, s.expanded ? art.on : art.off, s.expanded ? s.previous.on : s.previous.off, edge, t.X, t.Y);
        if (hover == Toggle) target->Draw_Rect(t, color);
        PublishHud(t.X, t.Y, t.Width, t.Height, 9);
    }
    paintedInputs.Begin() = {s.panel,s.toggle,s.expanded,layoutRevision};
}

bool BlocksBattleTip(int x,int y) noexcept
{
    return state.tip.Covers(x,y) && state.owner == PlayerPtr && state.revision == ServiceRevision() &&
        state.configRevision == GameModule().DisplayRevision() && state.width == HudWidth() && state.height == HudHeight();
}

void CancelInput() { state.pressed = false; state.tip.owned = false; }
int HoveredSpecial(int x, int y, int* anchorX, int* anchorY)
{
    if (!InputLayoutReady() || !state.expanded || state.slots.empty() || state.revision != ServiceRevision() ||
        state.owner != PlayerPtr || !PlayerPtr || PlayerPtr->IsDefeated || !Scen || Scen->IsInputLocked ||
        state.configRevision != GameModule().DisplayRevision() || !state.options.enabled || !UIInteractive()) return -1;
    const int id = Find(x, y, anchorX, anchorY);
    return id >= 0 && Current(id) ? id : -1;
}

bool Hit(int x, int y) {
    const auto* painted = paintedInputs.Shown();
    return painted && painted->Covers(x,y);
}

bool Mouse(int x, int y, int button, bool down)
{
    auto& s = state;
    const bool covered = Hit(x,y);
    if (!InputLayoutReady()) {
        const bool wasPressed = s.pressed;
        s.pressed = false;
        return covered || wasPressed;
    }
    const int id = Find(x, y);
    if (button == 1 && !down) {
        const bool wasPressed = s.pressed;
        s.pressed = false;
        if (wasPressed && id == Toggle && s.pressedLayout == layoutRevision) Switch();
        return wasPressed || covered;
    }
    if (down && button == 1) {
        s.pressed = id == Toggle;
        s.pressedLayout = layoutRevision;
    }
    if (id == None) return covered;
    if (down && button == 2) Map.IsTargettingMode = SUPER_NONE;
    if (down && button == 1 && id >= 0 && Current(id)) Activate(id);
    return true;
}
} // namespace GameExtensions::SWBar
