// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "tooltip_ui.h"
#include "collection_ui.h"
#include "client_presentation.h"
#include "yrpp_b2_tip.inc"
#include <cmath>
#include "counter_runtime.h"
#include "stringtable.h"
#include "observer_sidebar.h"
#include "tooltip_api.h"
#include "companion_ui.h"
#include "client_binding.h"
#include "game/vector_font.h"
#include "_surface.h"
#include "_tactica.h"
#include "tactical.h"
#include "bsurface.h"
#include <cstdlib>
#include <vector>
#include "production_lines.h"
#include "core_delivery.h"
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
#include "_map.h"
#include "scenario.h"
#include "side.h"
#include "_rules.h"
#include "_xmouse.h"
#include "xmouse.h"
#include "goptions.h"
#include "rules.h"
#include "builtype.h"
#include "building.h"
#include "infantry.h"
#include "session.h"
#include "super.h"
#include "suprtype.h"
#include "dialog.h"
#include "dsurface.h"
#include "bitfont.h"
#include "color.hh"
#include <algorithm>
#include <string>
#include <string_view>
#include <unordered_map>
#undef LoadString

namespace FPSCounter { extern unsigned CurrentFrameRate; }
extern RGBClass DAT_00B0FA1C;

namespace GameExtensions::Tips {
namespace {
// Locking the native composite for tooltip blending materializes the queued
// world sprites before weather can shade them. Keep the tip in the final HUD
// at 1:1 too, without changing the battlefield layout or input coordinates.
bool TooltipOverlay(const Surface& dst)
{
    if (&dst == SidebarSurface) return false;
    if (SeparateHud()) return true;
    return &dst == CompositeSurface && VisibleSurface &&
        YR::Display::battleHud.MatchesNative(VisibleSurface->Get_Width(), VisibleSurface->Get_Height());
}

// A single retained tooltip, shared by the native and Phobos draw paths.
// Never retain a source surface, a borrowed string or a DLL callback.
struct Appearance {
    uint64_t service{};
    int radius{}, fadeIn{}, fadeOut{}, tick{}, absent{}, cameraX{}, cameraY{};
    bool drawn{}, sidebar{}, overlay{}, coverage{};
    Rect box{0,0,0,0};
    std::wstring text;
    std::vector<unsigned short> pixels;
    unsigned tint{}, border{}, opacity{}, inkRGB{};
    float blur{};
    const void* face{};

    bool Active() const {
        return (radius || fadeIn || fadeOut) && service == ServiceRevision();
    }
    void Configure(const YR_SidebarConfigV2& cfg) {
        if (const auto* plan=Client::current.Get(ServiceRevision(),YR_CLIENT_TIPS)) {
            service=ServiceRevision();
            radius=plan->radius;
            fadeIn=plan->fade_in;
            fadeOut=plan->fade_out;
            return;
        }
        const auto* hud = Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD",1);
        if (!hud || !hud->hidden || !cfg.read) return;
        service = ServiceRevision();
        auto option = [&](const char* key,int fallback,int limit) {
            char value[32]{};
            cfg.read(cfg.context,YR_INI_PLAYER,"Kaleidoscope",key,value,sizeof(value));
            char* end{};
            const long n = std::strtol(value,&end,10);
            return end == value || *end ? fallback : std::clamp(int(n),0,limit);
        };
        radius = option("ToolTip.CornerRadius",0,24);
        fadeIn = option("ToolTip.FadeIn",6,60);
        fadeOut = option("ToolTip.FadeOut",8,60);
    }

    bool Present(Surface& dst, unsigned alpha, const PhobosTooltipV1* api) {
        using namespace YR::Display;
        const int w = box.Width, h = box.Height;
        if (box.X < 0 || box.Y < 0 || w > dst.Get_Width()-box.X || h > dst.Get_Height()-box.Y) return false;
        const int r = std::min(radius,std::min(w,h)/2);
        const int pitch = coverage ? w*2 : w;
        if (overlay) {
            constexpr auto slot = BattleHud::TooltipSlot;
            // Native composite coordinates start at the battlefield, even
            // when a left-hand sidebar shifts its destination on screen.
            int x = box.X;
            if (&dst == CompositeSurface && !Options.IsSidebarOnRight && !Debug_Map)
                x += std::clamp(Sidebar_Screen_Width(),0,(std::max)(0,VisibleSurface->Get_Width()-dst.Get_Width()));
            Set_Battle_Hud(pixels.data(),pitch*2,{x,box.Y,x+w,box.Y+h},slot,opacity*alpha/1000);
            if (!(battleHud.mask & (1u<<slot))) return false;
            auto& layer = battleHud.layers[slot];
            layer.backdropRGB = tint;
            layer.opacity = alpha;
            layer.cornerRadius = r;
            layer.border565 = border;
            layer.glyphCoverage = coverage;
            layer.inkRGB = inkRGB;
            // The native backdrop filter only supports rectangular coverage.
            layer.backdropBlur = r || alpha != 1000 ? 0 : blur;
            return true;
        }
        if (dst.Bytes_Per_Pixel()!=2 || DSurface::Build_Hicolor_Pixel(0,255,0)!=0x07e0) return false;
        auto* canvas = static_cast<unsigned short*>(dst.Lock(box.Top_Left()));
        if (!canvas) return false;
        const int stride = dst.Stride()/2;
        if (stride < box.X+w) { dst.Unlock(); return false; }
        if (!r && alpha == 1000 && blur > 0 && api && api->blur_rgb565)
            api->blur_rgb565(canvas,w,h,stride,blur);
        const unsigned bg = DSurface::Build_Hicolor_Pixel((tint>>16)&255,(tint>>8)&255,tint&255);
        const unsigned inkAlpha = (255*alpha+500)/1000;
        const unsigned bgAlpha = (inkAlpha*opacity+50)/100;
        // Native surfaces need one clipped blend per pixel of this tooltip
        // only. The zoomed renderer does the same job in the HUD shader.
        for (int y=0; y<h; ++y) {
            auto* row = canvas + y*stride;
            const int dy = std::max(0,2*(r-std::min(y,h-1-y))-1);
            for (int x=0; x<w; ++x) {
                unsigned src = pixels[y*pitch+x];
                unsigned mask = coverage ? pixels[y*pitch+x+w] : 0xf81f;
                if (dy && (x<r || x>=w-r)) {
                    const int dx = 2*(r-std::min(x,w-1-x))-1;
                    const int d = dx*dx+dy*dy;
                    if (d>4*r*r) continue;
                    if (d>4*(r-1)*(r-1)) { src=border; mask=255; }
                }
                if (mask > 255 && src == 0xf81f) row[x] = YR::Text::Blend565(row[x],bg,bgAlpha);
                else {
                    const auto fg = YR::Text::Blend565(row[x],src,inkAlpha);
                    row[x] = mask >= 255 ? fg : YR::Text::Blend565(YR::Text::Blend565(row[x],bg,bgAlpha),fg,mask);
                }
            }
        }
        dst.Unlock();
        if (sidebar) Map.IsToBlitSidebar=true;
        else PublishHud(box.X,box.Y,w,h,BattleHud::TooltipSlot);
        return true;
    }

    bool Paint(Surface& dst, const Rect& area, const wchar_t* value, unsigned rgb, int opacityPercent,
        float blurSize, const PhobosTooltipV1* api) {
        const bool vector = YR::Text::Enabled();
        const bool useOverlay = TooltipOverlay(dst);
        if (!Active() && !useOverlay) return false;
        if (!value || !*value || !BitFont::Instance || !BitText::Instance) return false;
        const int w=area.Width, h=area.Height;
        if (w<=8 || h<=4 || w>dst.Get_Width() || h>dst.Get_Height()) return false;
        auto& font = *BitFont::Instance;
        const auto ink = unsigned(DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C));
        inkRGB = (unsigned(DAT_00B0FA1C.Get_Red())<<16) | (unsigned(DAT_00B0FA1C.Get_Green())<<8) |
            unsigned(DAT_00B0FA1C.Get_Blue());
        const bool same = text == value;
        if (!same || w!=box.Width || h!=box.Height || face!=font.InternalPTR || border!=ink || coverage!=vector) {
            text=value;
            border=ink;
            face=font.InternalPTR;
            coverage=vector;
            const int pitch=coverage ? w*2 : w;
            pixels.resize(size_t(pitch)*h);
            BSurface image(pitch,h,2,pixels.data());
            image.Fill(0xf81f);
            image.Draw_Rect(Rect(0,0,w,h),ink);
            if (coverage && ink==0xf81f) image.Draw_Rect(Rect(w,0,w,h),255);
            YR::Text::TooltipGlyphScope capture(coverage ? pixels.data() : nullptr);
            auto saved=font.Bounds;
            const auto clip=font.SetClipMode(true);
            const auto color=font.Color;
            const int origin=font.field_20;
            LTRBStruct bounds{1,1,w-2,h-2};
            font.SetBounds(&bounds);
            font.SetColor(ink);
            BitText::Instance->DrawText(&font,&image,text.c_str(),4,2,w-8,h-4,0,0,0);
            font.Set_Tab_Origin(origin);
            font.SetColor(color);
            font.SetBounds(&saved);
            font.SetClipMode(clip);
        }
        if (!same || absent) tick=0;
        if (!drawn && tick<fadeIn) ++tick;
        absent=0;
        tint=rgb;
        opacity=std::clamp(opacityPercent,0,100);
        blur=opacity<100 ? blurSize : 0;
        box=area;
        sidebar=&dst==SidebarSurface;
        overlay=useOverlay;
        if (TacticalMap) { cameraX=TacticalMap->TacPixelX; cameraY=TacticalMap->TacPixelY; }
        drawn=Present(dst,fadeIn ? 1000*tick/fadeIn : 1000,api);
        return drawn;
    }
} effect;

const PhobosTooltipV1* ServiceTable()
{
    // Older DLLs end at format. Keep the original configuration buffer and
    // only expose the optional callbacks if the registry also covers them.
    static uint64_t revision{};
    static PhobosTooltipV1 table{};
    auto& module = GameModule();
    if (revision != module.ServiceRevision()) {
        revision = module.ServiceRevision();
        table = {};
        const auto* api = static_cast<const PhobosTooltipV1*>(
            module.FindService("Phobos.Tooltips",1,PHOBOS_TOOLTIP_V1_BASE_SIZE));
        if (api && api->struct_size >= PHOBOS_TOOLTIP_V1_BASE_SIZE) {
            if (api->struct_size >= sizeof(table) && module.FindService("Phobos.Tooltips",1,sizeof(table)) == api)
                table = *api;
            else
                table = {PHOBOS_TOOLTIP_V1_BASE_SIZE,api->configure,api->keys,api->format};
        }
    }
    return table.configure && table.format && table.keys ? &table : nullptr;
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
    std::wstring grouped;

    // Never append to the cached Phobos output. A changed selection can
    // replace the suffix even if the hovered cameo and frame are unchanged.
    const wchar_t* WithDetails(const wchar_t* base, std::wstring_view details)
    {
        if (details.empty()) {
            if (!grouped.empty()) {
                grouped.clear();
                measured = false;
            }
            return base;
        }
        const std::wstring_view old(grouped), prefix(base);
        if (old.size() != prefix.size()+details.size() || !old.starts_with(prefix) || !old.ends_with(details)) {
            grouped.assign(prefix).append(details);
            measured = false;
        }
        return grouped.c_str();
    }
};
struct Local {
    uint64_t revision{}, service{};
    int side = -1;
    PhobosTipOptions options{};
    float blurSize{};
    Last last{};
    std::unordered_map<std::string,PhobosTipKeys> overrides;
    std::unordered_map<const AbstractTypeClass*,uint32_t> cargoHidden;
    uint64_t cargoEpoch{};
    bool cargo{};
} ui;

const PhobosCargoTipsV1* CargoRules() noexcept {
    const auto* raw=GameModule().FindService("Phobos.Tooltips",1,sizeof(PhobosCargoTipsV1));
    const auto* api=static_cast<const PhobosCargoTipsV1*>(raw);
    return api && api->base.struct_size>=sizeof(*api) && api->cargo ? api : nullptr;
}
uint32_t CargoFlags(const AbstractTypeClass* type) noexcept {
    if (ui.cargoHidden.empty()) return 0;
    const auto i=ui.cargoHidden.find(type);
    return i!=ui.cargoHidden.end() ? i->second : 0;
}

void Configure(const PhobosTooltipV1& api, int side)
{
    const auto cfg = ConfigView(nullptr,side >= 0 && side < Sides.Count() && Sides[side] ?
        Sides[side]->Name() : "");
    api.configure(&cfg,&ui.options);
    ui.blurSize = api.blur_size ? api.blur_size(&cfg) : 0;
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
            if (!selected && (!last.locked.empty() || Battle::Enabled(YR_B_TOOLTIP))) {
                using YR::Common::Production::Reason;
                const auto reason=YR::Common::Production::Build(*PlayerPtr,*type,false);
                v.locked = (reason==Reason::Restricted || reason==Reason::MissingPrerequisite) &&
                    GameExtensions::Client::Visual(YR_UI_LOCK_HINT,1,1,type->Fetch_Heap_ID(),
                        type->Fetch_RTTI(),reason==Reason::MissingPrerequisite);
            }
        } else if (sw && opt.enabled) {
            v.price = sw->Class->SW.Amount;
            v.ticks = sw->GetRechargeTime();
        }
        wchar_t next[4096];
        next[0] = 0;
        const auto* shots=static_cast<const PhobosShotsTipsV1*>(
            GameModule().FindService("Phobos.Tooltips",1,sizeof(PhobosShotsTipsV1)));
        if (sw && shots && shots->base.base.struct_size>=sizeof(*shots) && shots->format_shots) {
            const auto cfg=ConfigView(nullptr,"");
            const int total=sw->Class->SW.Shots;
            shots->format_shots(&cfg,&opt,&v,total-sw->ShotsFired,total,next,4096);
        } else api.format(&opt,&v,next,4096);
        next[4095] = 0;
        if (opt.enabled) Battle::Tip::Append(next,PlayerPtr,type ? type->Fetch_RTTI() : RTTI_SPECIAL,
            type ? type->Fetch_Heap_ID() : index,selected,v.locked!=0);
        if (wcscmp(last.text,next)) {
            wcsncpy_s(last.text,next,_TRUNCATE);
            last.measured = false;
        }
        last.frame = Frame;
        last.speed = speed;
        last.fps = fps;
    }
    return *last.text != 0;
}

bool Paint(const PhobosTooltipV1* api, Surface& target, Point2D mouse, bool production, bool special,
    const wchar_t* base, std::wstring_view details)
{
    using namespace YR::Display;
    auto& last = ui.last;
    static constexpr PhobosTipOptions native{.anchored=1,.opacity=100};
    const auto& o = api ? ui.options : native;
    const auto* text = last.WithDetails(base,details);
    auto* font = BitFont::Instance;
    if (!font || !BitText::Instance) return false;
    int left = Battlefield_Screen_Left();
    int right = (std::min)(target.Get_Width(),left + HudWidth());
    if (production && Floating_Radar()) right = buildGrid.columns ? buildGrid.left : floatingRadar.left;
    const TechnoTypeClass* hovered=nullptr;
    int start=0,end=0;
    if (production && Collections::Tip(hovered,start,end)) {
        if (Options.IsSidebarOnRight || Floating_Radar()) right=(std::min)(right,start-3);
        else left=(std::max)(left,end+3);
    }
    const int available = right - left - 4;
    const int bottom = (std::min)(target.Get_Height(),HudHeight()-32);
    if (available < 40 || bottom < 24) return false;
    const int limit = std::clamp(o.max_width > 0 ? o.max_width : available,40,available);
    if (!last.measured || last.limit != limit) {
        int w = 0, h = 0;
        font->GetTextDimension(text,&w,&h,limit-8);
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
        x = mouse.X;
        y = mouse.Y;
    } else {
        if (x+w > right) x = mouse.X-w-8;
        if (y+h > bottom) y = mouse.Y-h-8;
    }
    x = std::clamp(x,left,right-w);
    y = std::clamp(y,0,bottom-h);
    const Rect box(x,y,w,h);
    if (effect.Paint(target,box,text,o.rgb,o.opacity,api ? ui.blurSize : 0,api)) return true;
    const RGBClass bg((o.rgb>>16)&255,(o.rgb>>8)&255,o.rgb&255);
    const bool overlay = SeparateHud();
    if (overlay) target.Fill_Rect(box,0xf81f); // Tooltip shader tints only keyed pixels.
    else if (o.opacity >= 100) target.Fill_Rect(box,DSurface::Build_Hicolor_Pixel(bg));
    else if (o.opacity > 0) target.Fill_Rect_Trans(box,bg,o.opacity);
    // A separate HUD has no battlefield pixels. Never read back the scene.
    if (!overlay && o.opacity < 100 && ui.blurSize > 0 && api && api->blur_rgb565 &&
        target.Bytes_Per_Pixel() == 2 && DSurface::Build_Hicolor_Pixel(0,255,0) == 0x07e0) {
        const Rect region = Intersect(box,target.Get_Rect());
        if (region.Is_Valid()) {
            if (auto* pixels = static_cast<uint16_t*>(target.Lock(region.Top_Left()))) {
                const int stride = target.Stride();
                if (stride > 0 && !(stride & 1) && stride/2 >= region.X + region.Width)
                    api->blur_rgb565(pixels,region.Width,region.Height,stride/2,ui.blurSize);
                target.Unlock();
            }
        }
    }
    const auto ink = DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C);
    target.Draw_Rect(box,ink);
    auto saved = font->Bounds;
    const auto clip = font->SetClipMode(true);
    const auto color = font->Color;
    const int origin = font->field_20;
    LTRBStruct bounds{x+1,y+1,x+w-2,y+h-2};
    font->SetBounds(&bounds);
    font->SetColor(ink);
    BitText::Instance->DrawText(font,&target,text,x+4,y+2,w-8,h-4,0,0,0);
    font->Set_Tab_Origin(origin);
    font->SetColor(color);
    font->SetBounds(&saved);
    font->SetClipMode(clip);
    constexpr unsigned slot = BattleHud::TooltipSlot;
    PublishHud(x,y,w,h,slot);
    if (overlay && (battleHud.mask & (1u << slot))) {
        auto& layer = battleHud.layers[slot];
        layer.backdropOpacity = o.opacity;
        layer.backdropRGB = o.rgb;
        layer.backdropBlur = o.opacity < 100 ? ui.blurSize : 0;
    }
    return true;
}
}

bool Available() { return ServiceTable() != nullptr; }
bool DrawNative(Surface& dst,int x,int y,int w,int h,const wchar_t* text) {
    return effect.Paint(dst,Rect(x,y,w,h),text,0,100,0,nullptr);
}
void FinishFrame(bool showing) {
    // Suppress both a tooltip submitted earlier this frame and any retained
    // fade. Keep the configured style and the protocol's own footer intact.
    if (ProtocolPanelOpen()) {
        using namespace YR::Display;
        if (battleHud.mask & (1u<<BattleHud::TooltipSlot))
            Set_Battle_Hud(nullptr,0,{},BattleHud::TooltipSlot);
        effect.text.clear();
        effect.tick=effect.absent=0;
        effect.drawn=false;
        return;
    }
    if (effect.drawn || showing) { effect.drawn=false; return; }
    if (effect.text.empty()) return;
    auto* dst = effect.sidebar ? SidebarSurface : HudSurface();
    if (!effect.Active() || !dst || !TacticalMap || effect.overlay!=TooltipOverlay(*dst) ||
        effect.cameraX!=TacticalMap->TacPixelX || effect.cameraY!=TacticalMap->TacPixelY ||
        ++effect.absent>=effect.fadeOut ||
        !effect.Present(*dst,1000*(effect.fadeOut-effect.absent)/effect.fadeOut,nullptr)) {
        effect.text.clear();
        effect.tick=effect.absent=0;
    }
}
void Clear() {
    using namespace YR::Display;
    if (effect.overlay) Set_Battle_Hud(nullptr,0,{},BattleHud::TooltipSlot);
    effect = {};
    ui = {};
}
bool Begin(const YR_SidebarConfigV2& cfg)
{
    Clear();
    effect.Configure(cfg);
    const auto* api = ServiceTable();
    if (!api || !cfg.context) return false;
    api->configure(&cfg,&ui.options);
    if (const auto* rules=CargoRules()) {
        ui.cargo=rules->cargo(&cfg,nullptr)==PH_TIP_CARGO_ON;
        ui.cargoEpoch=GameModule().ServiceRevision();
    }
    return ui.cargo || (ui.options.enabled && ui.options.descriptions);
}
int TimerRate()
{
    // Read the same RealTimeTimers and Adaptive options used for tooltips.
    // Never feed local display speed back into simulation deadlines.
    if (!ui.options.realtime || !ServiceTable()) return 15;
    const int speed=Options.GameSpeed;
    if (!ui.options.adaptive && speed>0) return (std::max)(1,60/speed);
    return int(FPSCounter::CurrentFrameRate);
}
void Apply(const YR_SidebarConfigV2& cfg,const AbstractTypeClass& type)
{
    const auto* name=type.Name();
    if (ui.cargo) {
        if (const auto* rules=CargoRules()) {
            const auto flags=rules->cargo(&cfg,name);
            if (flags) ui.cargoHidden.insert_or_assign(&type,flags);
        }
    }
    if (!ui.options.enabled || !ui.options.descriptions) return;
    if (const auto* api = ServiceTable()) {
        PhobosTipKeys keys{};
        api->keys(&cfg,YR_INI_MAP,name,&keys);
        if (*keys.normal || *keys.unbuildable) ui.overrides.insert_or_assign(name,keys);
    }
}
const wchar_t* CargoText(const TechnoClass& host,const wchar_t* name,int* displayed) noexcept
{
    if (displayed) *displayed=0;
    if (!ui.cargo || !PlayerPtr || !host.House || !host.TClass || !name || !*name ||
        ui.cargoEpoch!=GameModule().ServiceRevision() || !host.IsActive || host.IsInLimbo ||
        (!Session.MultiplayerObserver && host.House!=PlayerPtr && !PlayerPtr->Is_Ally(host.House))) return name;
    const auto* site=host.Fetch_RTTI()==RTTI_BUILDING ? static_cast<const BuildingClass*>(&host) : nullptr;
    const int seats=site ? site->Occupants.Count() : 0;
    if ((!seats && !host.Cargo.How_Many()) || (CargoFlags(host.TClass)&PH_TIP_HIDE_TRANSPORT)) return name;

    // Same 256 UTF-16 units as the native ToolTipText. Even a one-letter
    // label takes five units per row. No allocation, object cache or world
    // scan. The sling is already attached to Cargo by the x64 carrier.
    static wchar_t buffer[256];
    const size_t prefix=wcsnlen(name,256);
    if (prefix>=255) return name;
    struct Row { const TechnoTypeClass* type; int count; };
    Row rows[52];
    unsigned char indices[128]{};
    unsigned used=0;
    const auto tally=[&](const TechnoClass* who) {
        const auto* type=who ? who->TClass : nullptr;
        if (!type || !type->UIName || !*type->UIName || (CargoFlags(type)&PH_TIP_HIDE_PASSENGER)) return;
        unsigned slot=unsigned(type->Fetch_ID())&127u;
        while (indices[slot]) {
            auto& row=rows[indices[slot]-1];
            if (row.type==type) { ++row.count; return; }
            slot=(slot+1)&127u;
        }
        if (used>=52) return;
        rows[used]={type,1};
        indices[slot]=static_cast<unsigned char>(++used);
    };
    for (int i=0;i<seats;++i) tally(site->Occupants[i]);
    const auto* rider=host.Cargo.Attached_Object();
    for (int left=host.Cargo.How_Many();left>0 && rider;--left) {
        tally(rider);
        rider=rider->Next && rider->Next->Is_Foot() ? static_cast<const FootClass*>(rider->Next) : nullptr;
    }
    if (!used) return name;
    std::wmemcpy(buffer,name,prefix);
    size_t end=prefix;
    for (unsigned i=0;i<used;++i) {
        const auto& row=rows[i];
        wchar_t suffix[24]{};
        const int digits=swprintf_s(suffix,L" \u00d7%d",row.count);
        const auto len=wcsnlen(row.type->UIName,256);
        if (digits<=0 || end+1+len+digits>=256) break;
        buffer[end++]=L'\n';
        std::wmemcpy(buffer+end,row.type->UIName,len);
        end+=len;
        std::wmemcpy(buffer+end,suffix,digits);
        end+=digits;
        if (displayed) *displayed+=row.count;
    }
    buffer[end]=0;
    return end>prefix ? buffer : name;
}
bool Draw(bool sidebar, int id)
{
    const TechnoTypeClass* variant=nullptr;
    int start=0,end=0;
    const bool collection=Collections::Tip(variant,start,end);
    if (collection && (!variant || sidebar)) return true;
    if (!sidebar && MouseCursor) {
        const auto p = MouseCursor->Get_Mouse_Point();
        if (ObserverCards::Hit(p.X,p.Y)) {
            if (auto* dst = HudSurface(); dst && UIInteractive()) {
                if (const auto* tip = ObserverCards::Tip(p.X,p.Y))
                    Paint(nullptr,*dst,p,false,false,L"",tip);
            }
            return true;
        }
    }
    const auto* api = ServiceTable();
    const bool production = collection || id >= 1000;
    if (!production && (sidebar || !api)) return false;
    if (!Scen || !Rule || !MouseCursor || !PlayerPtr) return false;
    if (api) {
        if (!UIInteractive()) return false;
        const int side = YardSkin(Scen->PlayerSideIndex);
        if (ui.side != side || ui.revision != GameModule().DisplayRevision() || ui.service != ServiceRevision())
            Configure(*api,side);
    }
    const bool phobos = api && (!production || ui.options.enabled);
    if (!production && !phobos && CurrentObject.Count()<2) return false;
    auto mouse = MouseCursor->Get_Mouse_Point();
    const TechnoTypeClass* type = nullptr;
    int special = -1;
    bool selected = false;
    std::wstring_view details;
    std::wstring costs;
    if (production) {
        if (collection) type=variant;
        else if (!Cameo(id-1000,type,special)) return false;
        if (sidebar && phobos) return true; // paint only once after the rest of the HUD
        if (type && CurrentObject.Count()>=2) details = Lines::GroupDetails(*PlayerPtr,*type);
        if (type) {
            const auto slots=Core::Slots(*PlayerPtr,*type);
            if (slots.limit) {
                // Keep the shared queue detail and the Phobos base untouched.
                static std::wstring combined;
                wchar_t row[80]{};
                swprintf_s(row,L"\n\u6838\u5fc3\u5efa\u9020\u540d\u989d\uff1a%d/%d%s",slots.used,slots.limit,
                    slots.full()?L"\uff08\u5df2\u8fbe\u4e0a\u9650\uff09":L"");
                combined.assign(details).append(row);
                details=combined;
            }
        }
        if (type && Counters::Active(YR_CT_QUOTE)) {
            YR_CounterQuoteV1 query{sizeof(query),&costs,[](void* raw,const char* id,const char* key,double price,double balance) {
                auto& out=*static_cast<std::wstring*>(raw);
                if (!id || !*id || out.size()>=1024 || !std::isfinite(price) || !std::isfinite(balance)) return;
                const auto* label=key && strchr(key,':') ? StringTable::LoadString(key,nullptr,__FILE__,__LINE__) : nullptr;
                wchar_t name[65]{},row[192]{};
                if (!label || !*label || !wcsncmp(label,L"MISSING:",8)) {
                    swprintf_s(name,L"%.60hs",id);
                    label=name;
                }
                swprintf_s(row,L"\n%.64ls  %.8g  (\u4f59\u989d %.8g)",label,price,balance);
                out.append(row);
            }};
            const auto flags=Counters::Run(YR_CT_QUOTE,PlayerPtr,type->Name(),nullptr,nullptr,0,nullptr,nullptr,
                -1,-1,nullptr,nullptr,nullptr,nullptr,nullptr,1.,&query);
            if (!costs.empty()) {
                if (flags&YR_CT_HANDLED) costs+=L"\n\u4e0d\u6263\u539f\u7248\u8d44\u91d1";
                costs.insert(0,details);
                details=costs;
            }
        }
        if (!phobos && details.empty() && !collection) return false;
        if (sidebar) return true;
    } else {
        type = SelectedDisplay::HoveredType(mouse.X,mouse.Y);
        selected = type != nullptr;
        if (!type) {
            int x = 0, y = 0;
            special = SWBar::HoveredSpecial(mouse.X,mouse.Y,&x,&y);
            if (special >= 0 && ui.options.anchored) mouse = Point2D(x,y);
        }
        if (!type && special < 0) return false;
    }
    auto* dst = HudSurface();
    if (!dst) return false;
    if (phobos && Compose(*api,type,special,selected))
        return Paint(api,*dst,mouse,production,special>=0,ui.last.text,details);
    if (collection) {
        wchar_t title[512]{};
        _snwprintf_s(title,_TRUNCATE,L"%ls\n$%d",type->UIName ? type->UIName : L"",int(type->Cost_Of(PlayerPtr)));
        return Paint(nullptr,*dst,mouse,true,false,title,details);
    }
    if (details.empty()) return false;
    // Keep the game's own name and price formatting. Its 256-character
    // sidebar buffer cannot hold a row for every selected producer.
    const auto* base = reinterpret_cast<const wchar_t*>(Map.Help_Text(id));
    return base && *base && Paint(nullptr,*dst,mouse,true,false,base,details);
}
}
