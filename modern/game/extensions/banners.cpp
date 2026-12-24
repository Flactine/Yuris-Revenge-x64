// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "banners.h"
#include "banner_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_map.h"
#include "drop_crate.h"
#include "extension_ui.h"
#include "service_lookup.h"
#include "map_rules.h"
#include "game/ares_ui.h"
#include "game/battlefield_camera.h"
#include "persistence/policy_block.h"
#include "ccini.h"
#include "globals.h"
#include "scenario.h"
#include "rules.h"
#include "_rules.h"
#include "taction.h"
#include "stringtable.h"
#include "dsurface.h"
#include "bsurface.h"
#include "display/battle_presentation.h"
#include "draw.h"
#include "shapeset.h"
#include "_convert.h"
#include "bitfont.h"
#include "color.hh"
#include <algorithm>
#include <charconv>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <string_view>

extern RGBClass DAT_00B0FA1C;

namespace GameExtensions::Banners {
namespace {
using Type = NativeSave::BannerType;
using Record = NativeSave::BannerRecord;
const PhobosBannerV1* Api()
{
    const auto* p = Lookup<PhobosBannerV1>(PH_BANNER_SERVICE,1);
    return p && p->semantics == 1 && p->format_kind && p->compose && p->tick && p->anchor ? p : nullptr;
}

struct Art {
    std::unique_ptr<Surface> pcx;
    const ShapeSet* shp{};
    ConvertClass* palette{};
    std::wstring label;
    int users{};
    bool loaded{};
    void Load(const Type& t) {
        if (loaded) return;
        loaded = true;
        if (*t.pcx) pcx.reset(AresUI::LoadPagePicture(t.pcx));
        if (pcx) return;
        if (*t.shp) {
            auto* image = static_cast<const ShapeSet*>(AresUI::Shape(t.shp));
            if (image && image->Get_Count() && image->Get_Width() && image->Get_Height()) {
                palette = AresUI::Palette(t.palette,NormalDrawer);
                if (palette) { shp=image; return; }
            }
        }
        if (*t.csf && t.format != 1) {
            auto* value = StringTable::LoadString(t.csf,nullptr,__FILE__,__LINE__);
            if (value && wcsncmp(value,L"MISSING:",8)) label = value;
        }
    }
};

struct Item {
    Record data;
    PH_BannerClockV1 clock;
    const int32_t* watched{};
    uint32_t seen{};
    std::wstring text;
    int last{}, width{}, height{}, measuredAt{};
    int frame{-1};
    Rect box{0,0,0,0};
    bool dirty{true};
    void Bind(const Record& r) {
        data = r;
        clock = {r.duration,r.delay,r.frame};
        watched = MapRules::TimerVariable(r.global != 0,r.variable);
        seen = MapRules::Insertions(r.global != 0);
        dirty = true;
        measuredAt = 0;
    }
    Record Save() const {
        auto r = data;
        r.duration = clock.duration;
        r.delay = clock.delay;
        r.frame = clock.frame;
        return r;
    }
    const wchar_t* Text(const Type& t, const Art& a, const PhobosBannerV1& api) {
        if (!watched && t.format && seen!=MapRules::Insertions(data.global!=0)) {
            seen=MapRules::Insertions(data.global!=0);
            watched=MapRules::TimerVariable(data.global!=0,data.variable);
            if (watched) dirty=true;
        }
        const int value = watched ? *watched : 0;
        if (dirty || (t.format && last != value)) {
            dirty = false;
            last = value;
            measuredAt = 0;
            text.resize(a.label.size()+12);
            if (!api.compose(t.format,a.label.c_str(),watched != nullptr,value,text.data(),uint32_t(text.size())))
                text.clear();
            else text.resize(wcslen(text.data()));
        }
        return text.c_str();
    }
};

struct Scene {
    std::vector<Type> types;
    std::vector<Art> art;
    std::map<std::string,int,std::less<>> names;
    std::unique_ptr<BSurface> cache;
    Rect region{0,0,0,0};
    bool repaint{true};
    std::list<Item> order;
    std::map<int,std::list<Item>::iterator> ids;
    void Insert(const Record& r) {
        ++art[r.type].users;
        auto it = order.emplace(order.end());
        it->Bind(r);
        ids.emplace(r.id,it);
    }
    void Release(int i) {
        if (--art[i].users==0) art[i]=Art{};
    }
};
Scene scene;

void Upper(char* p)
{
    for (; *p; ++p) if (*p >= 'a' && *p <= 'z') *p -= 'a'-'A';
}

int Color(const char* text)
{
    const char* end = text+strlen(text);
    int result = 0;
    for (int i=0; i<3; ++i) {
        while (text!=end && (*text==' ' || *text=='\t')) ++text;
        unsigned n{};
        auto parsed = std::from_chars(text,end,n);
        if (parsed.ec != std::errc{} || n>255) return -1;
        result = (result<<8)|n;
        text = parsed.ptr;
        while (text!=end && (*text==' ' || *text=='\t')) ++text;
        if (i!=2 && (text==end || *text++!=',')) return -1;
    }
    return text==end ? result : -1;
}

// INIClass caches section pointers by address. Keep the INI-owned text
// (including its original case) instead of reusing a temporary name buffer.
void ReadType(const CCINIClass& ini, const char* section, Type& t)
{
    auto read = [&](const char* key, char (&dst)[128]) {
        if (!ini.Is_Present(section,key)) return;
        char value[129]{};
        ini.Get_String(section,key,"",value,sizeof(value));
        if (strlen(value)<sizeof(dst)) strcpy_s(dst,value);
    };
    read("PCX",t.pcx);
    read("SHP",t.shp);
    read("SHP.Palette",t.palette);
    read("CSF",t.csf);
    t.background = ini.Get_Bool(section,"CSF.Background",t.background!=0);
    t.refresh = ini.Get_Bool(section,"SHP.RefreshAfterDelay",t.refresh!=0);
    t.clamp = ini.Get_Bool(section,"ClampToScreen",t.clamp!=0);
    t.duration = ini.Get_Int(section,"Duration",t.duration);
    t.delay = ini.Get_Int(section,"Delay",t.delay);
    char buf[128]{};
    if (ini.Get_String(section,"CSF.Color","",buf,sizeof(buf))) {
        const int rgb = Color(buf);
        if (rgb>=0) t.rgb=rgb;
    }
    if (ini.Get_String(section,"CSF.VariableFormat","",buf,sizeof(buf))) {
        const int kind = Api()->format_kind(buf);
        if (unsigned(kind)<=3) t.format=kind;
    }
    auto axis = [&](const char* key,const char* nearName,const char* farName,int32_t& align) {
        if (!ini.Get_String(section,key,"",buf,sizeof(buf))) return;
        if (!_stricmp(buf,nearName)) align=0;
        else if (!_stricmp(buf,farName)) align=2;
        else if (!_stricmp(buf,"center") || !_stricmp(buf,"centre")) align=1;
    };
    axis("Horizontal","left","right",t.horizontal);
    axis("Vertical","top","bottom",t.vertical);
}

bool BindStyle(CCINIClass* map,const char* section,Type& t)
{
    const auto* p=B2::MapPlan(true);
    if (!p || !p->style) return false;
    ConfigView view(map,nullptr);
    YR_BannerStyleV1 v{};
    v.struct_size=sizeof(v);
    if (p->style(&view,section,&v)!=1 || !B2::ValidStyle(v)) return false;
    strcpy_s(t.pcx,v.pcx);
    strcpy_s(t.shp,v.shp);
    strcpy_s(t.palette,v.palette);
    strcpy_s(t.csf,v.csf);
    t.duration=v.duration;
    t.delay=v.delay;
    t.format=v.format;
    t.rgb=v.rgb;
    t.background=v.background;
    t.refresh=v.refresh;
    t.clamp=v.clamp;
    t.horizontal=v.horizontal;
    t.vertical=v.vertical;
    return true;
}

void ReadList(const CCINIClass* ini, CCINIClass* map)
{
    const auto* list = ini ? ini->Find_Section("BannerTypes") : nullptr;
    if (!list) return;
    for (auto* e=list->EntryList.First(); e && e->Is_Valid(); e=e->Next()) {
        if (!e->Value || !*e->Value || strlen(e->Value)>=32) continue;
        Type t;
        strcpy_s(t.name,e->Value);
        Upper(t.name);
        if (!scene.names.emplace(t.name,int(scene.types.size())).second) continue;
        if (!BindStyle(map,e->Value,t)) {
            if (RuleINI) ReadType(*RuleINI,e->Value,t);
            if (map) ReadType(*map,e->Value,t);
        }
        scene.types.push_back(t);
    }
}
}

bool Available() { return Api() && DropCrate::Available(); }
constexpr unsigned Slot = 7;
void Clear()
{
    YR::Display::Set_Battle_Hud(nullptr,0,{},Slot);
    scene = Scene{};
}
void Configure(CCINIClass* map, NativeSave::PolicyBlock* snapshot)
{
    Clear();
    if (snapshot) {
        scene.types = std::move(snapshot->bannerTypes);
        for (int i=0; i<int(scene.types.size()); ++i) scene.names.emplace(scene.types[i].name,i);

    } else {
        if (RuleINI) RuleINI->Reset();
        if (map) map->Reset();
        ReadList(RuleINI,map);
        ReadList(map,map);
        if (RuleINI) RuleINI->Reset();
        if (map) map->Reset();
    }
    scene.art.resize(scene.types.size());
    if (snapshot) for (const auto& r : snapshot->banners) scene.Insert(r);
}
void Measure(NativeSave::PolicyHeader& h)
{
    h.bannerTypes = uint32_t(scene.types.size());
    h.banners = uint32_t(scene.order.size());
}
void Capture(NativeSave::PolicyBlock& dest)
{
    dest.bannerTypes = scene.types;
    dest.banners.clear();
    dest.banners.reserve(scene.order.size());
    for (const auto& b : scene.order) dest.banners.push_back(b.Save());
    Measure(dest.header);
}

void Execute(const TActionClass& action)
{
    if (!MapRules::Active() || !Available()) return;
    if (action.Action!=800 && action.Action!=801 && action.Action!=802) return;
    bool restart=false;
    const int op=B2::Banner(B2::MapPlan(),action.Action,restart);
    if (op==YR_B2_BANNER_SKIP) return;
    if (op==YR_B2_BANNER_DELETE) {
        const auto it=scene.ids.find(action.Data.Value);
        if (it!=scene.ids.end()) {
            scene.repaint = true;
            scene.Release(it->second->data.type);
            scene.order.erase(it->second);
            scene.ids.erase(it);
            if (scene.order.empty()) {
                YR::Display::Set_Battle_Hud(nullptr,0,{},Slot);
                scene.cache.reset();
            }
        }
        return;
    }
    if (!*action.Text || action.Text[31]) return;
    char name[32];
    strcpy_s(name,action.Text);
    Upper(name);
    auto found = scene.names.find(name);
    if (found==scene.names.end()) return;
    const auto& a = action.TriggerRect;
    const auto& type = scene.types[found->second];
    scene.repaint = true;
    Record r{found->second,a.X,a.Y,a.Width,a.Height,op==YR_B2_BANNER_GLOBAL,type.duration,type.delay,0};
    auto existing = scene.ids.find(r.id);
    if (existing==scene.ids.end()) {
        if (MapRules::CanAddBanner()) scene.Insert(r);
    }
    else {
        // Mix replaces the content in place without restarting its clock.
        auto& item = *existing->second;
        if (item.data.type!=r.type) {
            scene.Release(item.data.type);
            ++scene.art[r.type].users;
        }
        if (!restart) {
            r.duration = item.clock.duration;
            r.delay = item.clock.delay;
            r.frame = item.clock.frame;
        }
        item.Bind(r);
    }
}

namespace {
Rect Prepare(Item& item,const Type& t,Art& art,const PhobosBannerV1& api,const Rect& view)
{
    const Rect empty(0,0,0,0);
    if (item.clock.duration==0 && item.clock.delay<0) return empty;
    art.Load(t);
    const int frame=api.tick(&item.clock,t.duration,t.delay,t.refresh,art.shp ? art.shp->Get_Count() : 0);
    if (frame != item.frame) scene.repaint=true;
    item.frame=frame;
    if (frame<0) return empty;
    int w,h;
    if (art.pcx) {
        w=art.pcx->Get_Width(); h=art.pcx->Get_Height();
    } else if (art.shp) {
        w=art.shp->Get_Width(); h=art.shp->Get_Height();
    } else {
        const auto* text=item.Text(t,art,api);
        if (!*text || !BitFont::Instance || !BitText::Instance || view.Width<=4) return empty;
        if (item.measuredAt!=view.Width) {
            if (!BitFont::Instance->GetTextDimension(text,&w,&h,view.Width-4) || w<=0 || h<=0) return empty;
            item.width=(std::min)(w+4,view.Width);
            item.height=h+4;
            item.measuredAt=view.Width;
            scene.repaint=true;
        }
        w=item.width; h=item.height;
    }
    const int x=api.anchor(item.data.x,view.Width,w,t.horizontal,t.clamp);
    const int y=api.anchor(item.data.y,view.Height,h,t.vertical,t.clamp);
    if (x<=-w || y<=-h || x>=view.Width || y>=view.Height) return empty;
    return Rect(view.X+x,view.Y+y,w,h);
}

void PaintItem(Surface& dst,const Item& item,const Rect& area,int ox,int oy)
{
    const auto& t=scene.types[item.data.type];
    const auto& art=scene.art[item.data.type];
    const Rect box(item.box.X-ox,item.box.Y-oy,item.box.Width,item.box.Height);
    const Rect clip=Intersect(area,box);
    if (!clip.Is_Valid()) return;
    if (art.pcx) {
        const Rect src(clip.X-box.X,clip.Y-box.Y,clip.Width,clip.Height);
        dst.Blit_From(clip,*art.pcx,src,false,true);
    } else if (art.shp) {
        Draw_Shape(dst,*art.palette,art.shp,item.frame,Point2D(box.X-clip.X,box.Y-clip.Y),clip,SHAPE_WIN_REL);
    } else {
        if (t.background) dst.Fill_Rect(clip,0);
        auto* font=BitFont::Instance;
        auto bounds=font->Bounds;
        const auto clipped=font->SetClipMode(true);
        const int origin=font->field_20;
        const auto color=font->Color;
        LTRBStruct limit{clip.X,clip.Y,clip.X+clip.Width-1,clip.Y+clip.Height-1};
        font->SetBounds(&limit);
        font->SetColor(t.rgb<0 ? DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C) :
            DSurface::Build_Hicolor_Pixel(t.rgb>>16,(t.rgb>>8)&255,t.rgb&255));
        BitText::Instance->DrawText(font,&dst,item.text.c_str(),box.X+2,box.Y+2,box.Width-4,box.Height-4,0,0,0);
        font->Set_Tab_Origin(origin);
        font->SetColor(color);
        font->SetBounds(&bounds);
        font->SetClipMode(clipped);
    }
}
}

Rect Render(Surface& target,const Rect& view,bool overlay)
{
    const auto* api=Api();
    Rect bounds(0,0,0,0);
    if (!api || !MapRules::Active() || !view.Is_Valid()) return bounds;
    for (auto& item : scene.order) {
        const int i=item.data.type;
        auto box=Prepare(item,scene.types[i],scene.art[i],*api,view);
        if (item.box!=box) scene.repaint=true;
        item.box=box;
        if (!box.Is_Valid()) continue;
        const Rect clipped=Intersect(view,box);
        bounds=bounds.Is_Valid() ? Union(bounds,clipped) : clipped;
    }
    if (!bounds.Is_Valid()) {
        if (overlay) YR::Display::battleHud.mask &= ~(1u<<Slot);
        return bounds;
    }
    if (!overlay) {
        for (const auto& item : scene.order)
            if (item.box.Is_Valid()) PaintItem(target,item,view,0,0);
        scene.repaint=true;
        return bounds;
    }
    // Unlike the shared HUD plane, our RGB565 buffer survives the next frame.
    // Republish a static texture by mask, without re-uploading the pixels.
    using namespace YR::Display;
    auto& cache=scene.cache;
    if (!scene.repaint && cache && scene.region==bounds && battleHud.layers[Slot].data) {
        battleHud.mask |= 1u<<Slot;
        return bounds;
    }
    if (!cache || cache->Get_Width()<bounds.Width || cache->Get_Height()<bounds.Height) {
        Set_Battle_Hud(nullptr,0,{},Slot);
        cache=std::make_unique<BSurface>(bounds.Width,bounds.Height,2);
    }
    scene.region=bounds;
    const Rect panel(0,0,bounds.Width,bounds.Height);
    cache->Fill_Rect(panel,0xf81f);
    for (const auto& item : scene.order)
        if (item.box.Is_Valid()) PaintItem(*cache,item,panel,bounds.X,bounds.Y);
    auto* pixels=static_cast<const unsigned short*>(cache->Lock());
    Set_Battle_Hud(pixels,cache->Stride(),{bounds.X,bounds.Y,bounds.X+bounds.Width,bounds.Y+bounds.Height},Slot);
    cache->Unlock();
    scene.repaint=false;
    return bounds;
}

void Draw()
{
    if (scene.order.empty() || !GameActive || !ScenarioActive || !TacticalActive || Debug_Map) return;
    auto* dst=HudSurface();
    if (!dst) return;
    const bool overlay=SeparateHud();
    const Rect view=Intersect(dst->Get_Rect(),Rect(YR::Display::Battlefield_Screen_Left(),0,HudWidth(),HudHeight()));
    auto r=Render(*dst,view,overlay);
    if (!overlay && r.Is_Valid()) PublishHud(r.X,r.Y,r.Width,r.Height,Slot);
}
}
