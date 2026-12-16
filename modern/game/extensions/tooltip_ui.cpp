// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "tooltip_ui.h"
#include "tooltip_api.h"
#include "extension_ui.h"
#include "service_lookup.h"
#include "sw_sidebar.h"
#include "selected_display.h"
#include "game/common_house.h"
#include "game/common_production.h"
#include "game/battlefield_camera.h"
#include "game/sidebar_scale.h"
#include "display/battle_presentation.h"
#include "globals.h"
#include "scenario.h"
#include "side.h"
#include "_rules.h"
#include "_xmouse.h"
#include "xmouse.h"
#include "goptions.h"
#include "rules.h"
#include "builtype.h"
#include "super.h"
#include "suprtype.h"
#include "dialog.h"
#include "dsurface.h"
#include "bitfont.h"
#include "color.hh"
#include <algorithm>
#include <string>
#include <unordered_map>

namespace FPSCounter { extern unsigned CurrentFrameRate; }
extern RGBClass DAT_00B0FA1C;

namespace GameExtensions::Tips {
namespace {
const PhobosTooltipV1* ServiceTable()
{
    auto* table = Lookup<PhobosTooltipV1>("Phobos.Tooltips",1);
    return table && table->configure && table->format && table->keys ? table : nullptr;
}

// One hovered item, no pointers into the INI, string table or object heap.
// Keep map-specific keys only, collected in the scenario's type configuration pass.
struct Last {
    std::string name;
    PhobosTipKeys keys{};
    std::wstring description, locked;
    int player = -1, frame = -1, speed{}, fps{}, limit{}, width{}, height{};
    bool special{}, selected{}, measured{};
    wchar_t text[4096]{};
};
struct Local {
    uint64_t revision{}, service{};
    int side = -1;
    PhobosTipOptions options{};
    Last last{};
    std::unordered_map<std::string,PhobosTipKeys> overrides;
} ui;

void Configure(const PhobosTooltipV1& api, int side)
{
    const auto cfg = ConfigView(nullptr,side >= 0 && side < Sides.Count() && Sides[side] ?
        Sides[side]->Name() : "");
    api.configure(&cfg,&ui.options);
    ui.side = side;
    ui.service = ServiceRevision();
    ui.revision = GameModule().DisplayRevision();
    ui.last = {};
}

void Describe(const PhobosTooltipV1& api, const char* name)
{
    auto& last = ui.last;
    last.name = name;
    if (!ui.options.enabled || !ui.options.descriptions) return;
    const auto cfg = ConfigView(nullptr,"");
    api.keys(&cfg,YR_INI_RULES,name,&last.keys);
    if (auto it = ui.overrides.find(last.name); it != ui.overrides.end()) {
        if (*it->second.normal) strcpy_s(last.keys.normal,it->second.normal);
        if (*it->second.unbuildable) strcpy_s(last.keys.unbuildable,it->second.unbuildable);
    }
    const auto localize = [&](const char* key, std::wstring& buffer) {
        if (*key && _stricmp(key,"<none>") && _stricmp(key,"none")) {
            if (auto* text = cfg.localize(cfg.context,key)) buffer.assign(text);
        }
    };
    localize(last.keys.normal,last.description);
    localize(last.keys.unbuildable,last.locked);
}

bool Compose(const PhobosTooltipV1& api, const TechnoTypeClass* type, int index, bool selected)
{
    SuperClass* sw = nullptr;
    if (!type) {
        if (unsigned(index) >= unsigned(PlayerPtr->SuperWeapon.Count())) return false;
        sw = PlayerPtr->SuperWeapon[index];
        if (!sw || !sw->Class || !sw->Is_Present()) return false;
    }
    const char* name = type ? type->Name() : sw->Class->Name();
    if (!name || !*name) return false;
    auto& last = ui.last;
    const bool fresh = last.name != name || last.player != PlayerPtr->ID ||
        last.special != (sw != nullptr) || last.selected != selected;
    if (fresh) {
        last = {};
        last.player = PlayerPtr->ID;
        last.special = sw != nullptr;
        last.selected = selected;
        Describe(api,name);
    }
    const auto& opt = ui.options;
    const int speed = opt.realtime ? Options.GameSpeed : 0;
    const int fps = opt.realtime && (opt.adaptive || !speed) ? int(FPSCounter::CurrentFrameRate) : 0;
    if (fresh || last.frame != Frame || last.speed != speed || last.fps != fps) {
        PhobosTipValues v{};
        v.name = type ? type->UIName : sw->Class->UIName;
        v.special = sw != nullptr;
        v.speed = speed;
        v.fps = fps;
        v.description = last.description.c_str();
        v.disabled = last.locked.c_str();
        if (type && opt.enabled) {
            v.price = type->Cost_Of(PlayerPtr);
            v.ticks = type->Build_Time_For(*PlayerPtr);
            if (type->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
                auto* b = static_cast<const BuildingTypeClass*>(type);
                v.power = b->Power - b->Drain;
            }
            if (!selected && !last.locked.empty())
                v.locked = YR::Common::Production::Build(*PlayerPtr,*type,false) == YR::Common::Production::Reason::Restricted;
        } else if (sw && opt.enabled) {
            v.price = sw->Class->SW.Amount;
            v.ticks = sw->GetRechargeTime();
        }
        wchar_t next[4096]{};
        api.format(&opt,&v,next,4096);
        next[4095] = 0;
        if (wcscmp(last.text,next)) {
            wcscpy_s(last.text,next);
            last.measured = false;
        }
        last.frame = Frame;
        last.speed = speed;
        last.fps = fps;
    }
    return *last.text != 0;
}

bool Paint(Surface& target, Point2D mouse, bool production, bool special)
{
    using namespace YR::Display;
    auto& last = ui.last;
    auto& o = ui.options;
    auto* font = BitFont::Instance;
    if (!font || !BitText::Instance) return false;
    const int left = Battlefield_Screen_Left();
    int right = (std::min)(target.Get_Width(),left + HudWidth());
    if (production && Floating_Radar()) right = buildGrid.columns ? buildGrid.left : floatingRadar.left;
    const int available = right - left - 4;
    const int bottom = (std::min)(target.Get_Height(),HudHeight()-32);
    if (available < 40 || bottom < 24) return false;
    const int limit = std::clamp(o.max_width > 0 ? o.max_width : available,40,available);
    if (!last.measured || last.limit != limit) {
        int w = 0, h = 0;
        font->GetTextDimension(last.text,&w,&h,limit-8);
        if (w <= 0 || h <= 0) return false;
        last.limit = limit;
        last.width = (std::min)(limit,w+8);
        last.height = h+4;
        last.measured = true;
    }
    const int w = last.width, h = (std::min)(last.height,bottom);
    int x = mouse.X+14, y = mouse.Y+18;
    if (production && o.anchored) {
        x = Options.IsSidebarOnRight || Floating_Radar() ? right-w-2 : left+2;
        y = mouse.Y-40;
    } else if (special && o.anchored) {
        x = mouse.X+60;
        y = mouse.Y-18;
    } else {
        if (x+w > right) x = mouse.X-w-8;
        if (y+h > bottom) y = mouse.Y-h-8;
    }
    x = std::clamp(x,left,right-w);
    y = std::clamp(y,0,bottom-h);
    const Rect box(x,y,w,h);
    const RGBClass bg((o.rgb>>16)&255,(o.rgb>>8)&255,o.rgb&255);
    const bool overlay = SeparateHud();
    const bool black = overlay && !o.rgb;
    if (black) target.Fill_Rect(box,0xf81f);
    else if (overlay || o.opacity >= 100) target.Fill_Rect(box,DSurface::Build_Hicolor_Pixel(bg));
    else if (o.opacity > 0) target.Fill_Rect_Trans(box,bg,o.opacity);
    const auto ink = DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C);
    target.Draw_Rect(box,ink);
    auto saved = font->Bounds;
    const auto clip = font->SetClipMode(true);
    const auto color = font->Color;
    const int origin = font->field_20;
    LTRBStruct bounds{x+1,y+1,x+w-2,y+h-2};
    font->SetBounds(&bounds);
    font->SetColor(ink);
    BitText::Instance->DrawText(font,&target,last.text,x+4,y+2,w-8,h-4,0,0,0);
    font->Set_Tab_Origin(origin);
    font->SetColor(color);
    font->SetBounds(&saved);
    font->SetClipMode(clip);
    constexpr unsigned slot = 10;
    PublishHud(x,y,w,h,slot);
    if (black) battleHud.layers[slot].backdropOpacity = o.opacity;
    return true;
}
}

bool Available() { return ServiceTable() != nullptr; }
void Clear() { ui = {}; }
bool Begin(const YR_SidebarConfigV2& cfg)
{
    Clear();
    const auto* api = ServiceTable();
    if (!api || !cfg.context) return false;
    PhobosTipOptions options{};
    api->configure(&cfg,&options);
    return options.enabled && options.descriptions;
}
void Apply(const YR_SidebarConfigV2& cfg, const char* name)
{
    if (const auto* api = ServiceTable()) {
        PhobosTipKeys keys{};
        api->keys(&cfg,YR_INI_MAP,name,&keys);
        if (*keys.normal || *keys.unbuildable) ui.overrides.insert_or_assign(name,keys);
    }
}
bool Draw(bool sidebar, int id)
{
    const auto* api = ServiceTable();
    if (!api || !UIInteractive() || !Scen || !Rule || !MouseCursor) return false;
    const bool production = id >= 1000;
    if (sidebar && !production) return false;
    const int side = YardSkin(Scen->PlayerSideIndex);
    if (ui.side != side || ui.revision != GameModule().DisplayRevision() || ui.service != ServiceRevision())
        Configure(*api,side);
    const auto mouse = MouseCursor->Get_Mouse_Point();
    const TechnoTypeClass* type = nullptr;
    int special = -1;
    bool selected = false;
    if (production) {
        if (!ui.options.enabled || !Cameo(id-1000,type,special)) return false;
        if (sidebar) return true; // paint only once after the rest of the HUD
    } else {
        type = SelectedDisplay::HoveredType(mouse.X,mouse.Y);
        selected = type != nullptr;
        if (!type) special = SWBar::HoveredSpecial(mouse.X,mouse.Y);
        if (!type && special < 0) return false;
    }
    auto* dst = HudSurface();
    return dst && Compose(*api,type,special,selected) && Paint(*dst,mouse,production,special>=0);
}
}
