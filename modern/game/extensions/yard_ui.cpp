// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "../../windows_file.h"
#include "geometry.h"
#include "yard_ui.h"
#include "client_presentation.h"
#include "loose_assets.h"
#include "service_lookup.h"
#include "companion_ui.h"
#include "client_binding.h"
#include "optional_policies.h"
#include "game/common_house.h"
#include "scenario.h"
#include "session.h"
#include "side.h"
#include "builtype.h"
#include "dsurface.h"
#include "sidebar.h"
#include "ccfile.h"
#include "mixfile.h"
#include "game/ares_ui.h"
#include "game/sidebar_modules.h"
#include "game/sidebar_scale.h"
#include "game/battlefield_camera.h"
#include "globals.h"
#include "ccini.h"
#include "_rules.h"
#include "_map.h"
#include "map.h"
#include "game/extensions/extension_ui.h"
#include "presentation_policy.h"
#include "_surface.h"
#include "_palette.h"
#include "palette.h"
#include "_convert.h"
#include "convert.h"
#include "shapeset.h"
#include "draw.h"
#include <memory>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <cstring>
#include <string>

extern PKey FastKey;

namespace GameExtensions::Yard {
namespace {
constexpr const char* partNames[] = {
    "ADDON.SHP","TOP.SHP","CREDITS.SHP","RADAR.SHP","SELL.SHP","REPAIR.SHP","R-DN.SHP","R-UP.SHP",
    "TAB00.SHP","TAB01.SHP","TAB02.SHP","TAB03.SHP","DIPLOBTN.SHP","OPTBTN.SHP",
    "LSPACER.SHP","LENDCAP.SHP","BTTNBKGD.SHP","RENDCAP.SHP"
};
static_assert(std::size(partNames) == int(Part::Command0));
// Resolve only the three fixed subdirectories of the application. Keep
// their handles open without delete sharing during the entire skin change
// so none of the checked components can be replaced by a junction.
class NativeFolder {
    struct File {
        HANDLE handle=INVALID_HANDLE_VALUE;
        ~File() { if (handle!=INVALID_HANDLE_VALUE) CloseHandle(handle); }
        bool open(const wchar_t* path,bool folder) {
            handle=YR::Win::OpenFileW(path,folder?FILE_READ_ATTRIBUTES:GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                FILE_FLAG_OPEN_REPARSE_POINT|(folder?FILE_FLAG_BACKUP_SEMANTICS:0),nullptr);
            BY_HANDLE_FILE_INFORMATION info{};
            return handle!=INVALID_HANDLE_VALUE && GetFileType(handle)==FILE_TYPE_DISK &&
                GetFileInformationByHandle(handle,&info) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) &&
                bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==folder;
        }
    } parent,number,folder;
    std::wstring path;
    bool ready{};
public:
    explicit NativeFolder(int side) {
        if (side<0 || side>255) return;
        path.resize(32768);
        const DWORD size=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
        if (!size || size>=path.size()) return;
        path.resize(size);
        const auto end=path.find_last_of(L'\\');
        if (end==path.npos) return;
        path.resize(end+1);
        path+=L"sidebar";
        if (!parent.open(path.c_str(),true)) return;
        path+=L"\\"+std::to_wstring(side);
        if (!number.open(path.c_str(),true)) return;
        path+=L"\\native";
        ready=folder.open(path.c_str(),true);
        path+=L'\\';
    }
    int read(const char* name,unsigned char* dst,int limit) {
        // Names are constants from this translation unit, never archive keys.
        if (!ready || !name || !*name || strpbrk(name,"/\\:")) return 0;
        File file;
        const auto prefix=path.size();
        path.append(name,name+strlen(name));
        const bool opened=file.open(path.c_str(),false);
        path.resize(prefix);
        LARGE_INTEGER size{};
        DWORD done{};
        if (!opened || !GetFileSizeEx(file.handle,&size) || size.QuadPart<=0 || size.QuadPart>limit) return 0;
        return ReadFile(file.handle,dst,DWORD(size.QuadPart),&done,nullptr) && done==size.QuadPart ? int(done) : 0;
    }
};
struct Panel {
    PaletteClass palette, radarPalette;
    std::unique_ptr<ConvertClass> drawer, radarDrawer;
    std::vector<unsigned char> art[int(Part::Command0)+25];
    std::vector<unsigned char> head, body, foot;
    const ShapeSet* shape(const ShapeSet* original) const {
        const auto& part = original == SidebarClass::SidebarShape ? head :
            original == SidebarClass::SidebarMiddleShape ? body : foot;
        return reinterpret_cast<const ShapeSet*>(part.data());
    }
    bool load(int side) {
        const int configuredMix = AresUI::ForSide(side).mix;
        const int disk = configuredMix ? configuredMix : side+1;
        const bool yuri = AresUI::Yuri(side);
        constexpr int capacity = 1024 * 1024;
        auto bytes = std::make_unique_for_overwrite<unsigned char[]>(capacity);
        // On a target change only. Each optional asset has its own override
        // chain. Look up the fixed set of names, never enumerate an archive.
        auto collect = [&](auto member) {
            auto read = [&](const char* name, const ShapeSet* base, std::vector<unsigned char>& dest) {
                if (!dest.empty() || !base) return;
                const int n = member(name, bytes.get(), 65536);
                if (n && YR::Display::ValidSidebarPiece({bytes.get(),size_t(n)},
                    {name,0,0,base->Get_Width(),base->Get_Height()}))
                    dest.assign(bytes.get(),bytes.get()+n);
            };
            read("SIDE1.SHP", SidebarClass::SidebarShape, head);
            read("SIDE2.SHP", SidebarClass::SidebarMiddleShape, body);
            read("SIDE3.SHP", SidebarClass::SidebarBottomShape, foot);
            auto colors = [&](const char* name, PaletteClass& pal, std::unique_ptr<ConvertClass>& conversion) {
                unsigned char rgb[768];
                if (conversion || member(name,rgb,sizeof rgb) != sizeof rgb) return;
                for (int i=0; i<256; ++i)
                    pal[i] = RGBClass(rgb[3*i]<<2,rgb[3*i+1]<<2,rgb[3*i+2]<<2);
                conversion = std::make_unique<ConvertClass>(pal,GamePalette,*VisibleSurface,0x35,false);
            };
            colors("SIDEBAR.PAL",palette,drawer);
            if (yuri) colors("RADARYURI.PAL",radarPalette,radarDrawer);
            for (size_t i=0; i<std::size(art); ++i) {
                if (!art[i].empty()) continue;
                char button[24];
                const char* name;
                if (i >= std::size(partNames)) {
                    std::snprintf(button,sizeof button,"BUTTON%02d.SHP",int(i)-int(Part::Command0));
                    name = button;
                } else name = yuri && i == int(Part::Radar) ? "RADARY.SHP" : partNames[i];
                const int n = member(name,bytes.get(),i == int(Part::Radar) ? capacity : 65536);
                if (n > 0 && YR::Display::ValidSidebarArt({bytes.get(),size_t(n)}))
                    art[i].assign(bytes.get(),bytes.get()+n);
            }
        };
        const auto* fileApi=Lookup<YR_LooseAssetsV1>(YR_LOOSE_ASSETS_SERVICE,1);
        const auto* priority=fileApi && fileApi->struct_size>=sizeof(YR_ArchivePriorityV1)?
            reinterpret_cast<const YR_ArchivePriorityV1*>(fileApi):nullptr;
        NativeFolder loose(side);
        collect([&](const char* name,unsigned char* dst,int limit) {
            if (priority && priority->base.begin && priority->base.read && priority->preferred) {
                char path[96];
                std::snprintf(path,sizeof path,"sidebar/%d/native/%s",side,name);
                if (priority->preferred(path)) return 0;
            }
            return loose.read(name,dst,limit);
        });
        if (fileApi && fileApi->struct_size>=sizeof(YR_ArchiveAssetsV1)) {
            const auto* reader=reinterpret_cast<const YR_ArchiveAssetsV1*>(fileApi);
            if (reader->begin && reader->read) collect([&](const char* name,unsigned char* dst,int limit) {
                char path[96];
                std::snprintf(path,sizeof path,"sidebar/%d/native/%s",side,name);
                const int n=reader->read(path,dst,uint32_t(limit));
                return n>0 && n<=limit ? n : 0;
            });
        }
        if (disk >= 1 && disk <= 99) for (const char* pattern : {"SIDEC%02dMD.MIX","SIDEC%02d.MIX","SIDENC%02d.MIX"}) {
            char path[32];
            std::snprintf(path,sizeof path,pattern,disk);
            if (!CCFileClass(path).Is_Available()) continue;
            MixFileClass mix(path, &FastKey);
            collect([&](const char* name,unsigned char* dst,int limit) {
                return mix.Read_Member(name,dst,limit);
            });
        }
        if (yuri && !radarDrawer) art[int(Part::Radar)].clear();
        return drawer && !head.empty() && !body.empty() && !foot.empty();
    }
};
std::unique_ptr<Panel> shown, prior;
int requestedSide = -1, shownSide = -1, priorSide = -1, panelEdge = -1;
const YR_YardSkinV1* Api()
{
    return Lookup<YR_YardSkinV1>(YR_YARD_SKIN_SERVICE, 1);
}
int pending = -2;
// An opening action is borrowed only until this service group is reconfigured.
uint64_t pendingRevision{};
uint64_t configured{};
uint32_t tick{};
YR_YardFrameV1 frame{};
int boundary = -1;
// Local UI only. Keep no building or type pointer after the request.
// One running transition and one replaceable queued destination.
bool retirePanel = false;
struct Origin {
    int id = -1;
    int owner = -1;
    bool lost = false;
    void Invalidate(int key) {
        if (id == key) lost = true;
    }
};
struct Sources {
    Origin current{}, queued{};
    int queuedFrom = -1;
    bool returning = false;

    void Advance(const YR_YardFrameV1& sample) {
        if (queuedFrom >= 0 && (sample.from != queuedFrom || sample.from == sample.to)) {
            current = queued;
            queued = {};
            queuedFrom = -1;
            returning = false;
        }
        if (!current.lost && current.id >= 0 && (!PlayerPtr || current.owner != PlayerPtr->Fetch_ID())) {
            current.lost = true;
            retirePanel = true;
        }
    }
} origins;

bool Request(const YR_YardSkinV1* api, int cause, const BuildingClass* yard, int side) {
    if (!api || !api->request || !api->frame) return false;
    const auto now = GetTickCount();
    YR_YardFrameV1 before{};
    if (!api->frame(api->state,now,&before)) return false;
    origins.Advance(before);
    if (!api->request(api->state,now,cause,yard ? yard->Class->Name() : nullptr,side)) return false;
    Origin source;
    if (yard) source = {yard->Fetch_ID(),yard->House->Fetch_ID(),false};
    if (before.from != before.to) {
        origins.queued = source;
        origins.queuedFrom = before.from;
    } else {
        origins = {};
        origins.current = source;
    }
    return true;
}

YR::Display::SidebarFlash flash;
YR::Display::ModularSidebar layout;
uint64_t settingsRevision{}, hudRevision{};
uint64_t factoryRevision{};
std::unordered_map<int, int> factoryOverrides;
const PhobosFactoryHudV1* FactoryTabs()
{
    static uint64_t epoch{};
    static const PhobosFactoryHudV1* policy{};
    auto& module = GameModule();
    if (epoch != module.ServiceRevision()) {
        epoch = module.ServiceRevision();
        policy = static_cast<const PhobosFactoryHudV1*>(
            module.FindService("Phobos.HUD", 1, sizeof(PhobosFactoryHudV1)));
        if (policy && (policy->base.struct_size < sizeof(*policy) || !policy->factory_page))
            policy = nullptr;
    }
    return policy;
}
bool Active()
{
    return configured && configured == GameModule().ServiceRevision() && !Session.MultiplayerObserver;
}
}
bool Available() { return Api() != nullptr; }
bool FactoryTabsAvailable() { return FactoryTabs() != nullptr; }
bool BeginFactoryTabs(CCINIClass* map)
{
    factoryRevision = 0;
    factoryOverrides.clear();
    if (!PlayerPtr || Session.MultiplayerObserver || !FactoryTabsAvailable()) return false;
    int32_t enabled{};
    if (Client::Factory(Policies::Tail<YR_ClientFactoryV1>("Phobos.HUD"),ConfigView(map,""),nullptr,enabled)) {
        if (enabled) factoryRevision=GameModule().ServiceRevision();
        return enabled!=0;
    }
    constexpr auto key = "SetTabBySelectingFactory";
    const bool fallback = RuleINI && RuleINI->Get_Bool("General", key, false);
    if (!(map ? map->Get_Bool("General", key, fallback) : fallback)) return false;
    factoryRevision = GameModule().ServiceRevision();
    return true;
}

// Piggyback on the shared scenario load pass. Only explicit overrides get
// an entry. Never retain the borrowed map INI or inspect it during selection.
void ConfigureFactoryTab(CCINIClass* map, const BuildingTypeClass& type)
{
    int32_t page=-1;
    if (Client::Factory(Policies::Tail<YR_ClientFactoryV1>("Phobos.HUD"),ConfigView(map,""),type.Name(),page)) {
        if (page>=0) factoryOverrides[type.HeapID]=page;
        return;
    }
    constexpr auto key = "SetTabBySelecting";
    if (RuleINI) RuleINI->Reset();
    if (map) map->Reset();
    const int fallback = RuleINI ? RuleINI->Get_Int(type.Name(), key, -1) : -1;
    const int value = map ? map->Get_Int(type.Name(), key, fallback) : fallback;
    if (RuleINI) RuleINI->Reset();
    if (map) map->Reset();
    if (value >= 0) factoryOverrides[type.HeapID] = value;
}

int FactoryPage(const BuildingTypeClass& type, int active, bool six)
{
    if (!factoryRevision || factoryRevision != GameModule().ServiceRevision()) return -1;
    const auto* policy = FactoryTabs();
    if (!policy) return -1;
    int kind = PH_TAB_NONE;
    switch (type.ToBuild) {
        case RTTI_BUILDINGTYPE: kind = PH_TAB_BUILDING; break;
        case RTTI_INFANTRYTYPE: kind = PH_TAB_INFANTRY; break;
        case RTTI_UNITTYPE: kind = type.Naval ? PH_TAB_NAVAL : PH_TAB_UNIT; break;
        case RTTI_AIRCRAFTTYPE: kind = PH_TAB_AIRCRAFT; break;
        default: break;
    }
    const auto it = factoryOverrides.find(type.HeapID);
    const int configured = it == factoryOverrides.end() ? -1 : it->second;
    const int page = policy->factory_page(kind, configured, active, six);
    return unsigned(page) < (six ? 6u : 4u) ? page : -1;
}
const YR::Display::SidebarFlash* Effects()
{
    return hudRevision && hudRevision == GameModule().ServiceRevision() && !Session.MultiplayerObserver ? &flash : nullptr;
}
const YR::Display::ModularSidebar& Layout()
{
    static const YR::Display::ModularSidebar disabled{};
    return Effects() ? layout : disabled;
}
uint64_t SettingsRevision() { return settingsRevision; }
static bool externalPlatformMenu{};
bool ExternalPlatformMenu() { return externalPlatformMenu && Effects(); }

void Brighten(Surface& dst, const Rect& region, double factor)
{
    if (factor <= 1.0 || dst.Bytes_Per_Pixel() != 2 || DSurface::Build_Hicolor_Pixel(0,255,0) != 0x07e0) return;
    const auto clip = Intersect(region,dst.Get_Rect());
    if (!clip.Is_Valid()) return;
    if (auto* pixels = static_cast<uint16_t*>(dst.Lock(clip.TopLeft))) {
        const int pitch = dst.Stride();
        if (!(pitch & 1) && pitch / 2 >= clip.X + clip.Width)
            YR::Display::BrightenSidebar565(pixels,pitch/2,clip.Width,clip.Height,factor);
        dst.Unlock();
    }
}

void Configure(const YR_SidebarConfigV2* config)
{
    // A new scenario may change sides or enable a different set of loose
    // modules even without an active yard skin or six-category header.
    YR::Display::Reset_Sidebar_Modules();
    YR::Display::vehiclePages = {};
    origins = {};
    retirePanel = false;
    frame = {};
    shown.reset();
    prior.reset();
    requestedSide = shownSide = priorSide = panelEdge = -1;
    configured = 0;
    factoryRevision = 0;
    factoryOverrides.clear();
    boundary = -1;
    const int opening = pending >= -1 && pendingRevision == GameModule().ServiceRevision() ? pending : -2;
    pending = -2;
    pendingRevision = 0;
    ++settingsRevision;
    hudRevision = 0;
    const auto* menu=Policies::Tail<YR_PlatformClientV1>("Kaleidoscope.HUD");
    externalPlatformMenu=config && menu && menu->external_menu && menu->external_menu(config)==1;
    const auto* hud = Lookup<KaleidoscopeHudV1>("Kaleidoscope.HUD",1);
    const auto* plan=Client::current.Get(GameModule().ServiceRevision(),YR_CLIENT_SIDEBAR);
    if (plan && config && Scen && PlayerPtr && !Session.MultiplayerObserver) {
        Client::Apply(plan->panel,flash,layout);
        hudRevision=GameModule().ServiceRevision();
    } else if (hud && hud->hidden && config && config->read && Scen && PlayerPtr && !Session.MultiplayerObserver) {
        char value[64];
        YR::Display::ReadSidebarEffects([&](bool player, const char* section, const char* key) {
            value[0] = 0;
            config->read(config->context,player ? YR_INI_PLAYER : YR_INI_UI,section,key,value,sizeof value);
            return std::string_view(value);
        },flash,layout);
        hudRevision = GameModule().ServiceRevision();
    }
    auto* api = Api();
    if (!api || !api->configure) return;
    if (!config || Session.MultiplayerObserver || !Scen || !PlayerPtr) {
        api->configure(api->state,nullptr,-1,nullptr,0);
        return;
    }
    // Read side names once, while the map INI is still borrowed.
    std::vector<const char*> names;
    names.reserve(Sides.Count());
    for (int i = 0; i < Sides.Count(); ++i) names.push_back(Sides[i] ? Sides[i]->Name() : "");
    if (api->configure(api->state,config,Scen->PlayerSideIndex,names.data(),uint32_t(names.size()))) {
        configured = GameModule().ServiceRevision();
        if (opening >= -1) MapAction(opening);
    }
}

void MapAction(int side)
{
    if (side < -1 || side >= Sides.Count() || Session.MultiplayerObserver) return;
    auto* api = Api();
    if (!api || !api->request) return;
    if (Active()) {
        Request(api,YR_YARD_MAP,nullptr,side);
    } else {
        pending = side;
        pendingRevision = GameModule().ServiceRevision();
    }
}

void Lost(const BuildingClass& yard) noexcept
{
    if (origins.current.id < 0 && origins.queued.id < 0) return;
    const int id = yard.Fetch_ID();
    if (id < 0) return;
    if (origins.current.id == id) retirePanel = true;
    origins.current.Invalidate(id);
    origins.queued.Invalidate(id);
}

void Building(const BuildingClass& yard, bool primary)
{
    if (!PlayerPtr || yard.House != PlayerPtr || !yard.Class || yard.IsInLimbo ||
        !yard.IsActive || Session.MultiplayerObserver) return;
    if (yard.Class->ToBuild == RTTI_BUILDINGTYPE && Active()) {
        auto* api = Api();
        if (Request(api,primary ? YR_YARD_PRIMARY : YR_YARD_SELECT,&yard,-1)) return;
    }
    if (primary || !factoryRevision) return;
    const bool six = Layout().six && YR::Display::Floating_Radar() && YR::Display::vehiclePages.ready &&
        (!YR::Display::buildGrid.columns || YR::Display::buildGrid.six);
    const int page = FactoryPage(*yard.Class, Map.ActiveTabIndex, six);
    if (page < 0) return;
    // An empty six-category page consumes the selection without falling
    // through to the combined vehicle tab. The overlay wakes only on success.
    if (six) YR::Display::Select_Overlay_Category(page);
    else Map.SetTab(page);
}

void BeginFrame(unsigned now, int height)
{
    boundary = -1;
    if (!Active() || height <= 0) return;
    auto* api = Api();
    if (!api || !api->frame || !api->frame(api->state,now,&frame) ||
        frame.progress < 0 || frame.progress > 1000 ||
        unsigned(frame.from) >= unsigned(Sides.Count()) || unsigned(frame.to) >= unsigned(Sides.Count())) {
        frame.from = frame.to = Scen ? Scen->PlayerSideIndex : -1;
        return;
    }
    origins.Advance(frame);
    if (origins.current.lost) {
        // The old service queues a home request while a sweep is running.
        // Hide invalid art immediately, without replacing a newer valid request.
        const int home = Scen ? Scen->PlayerSideIndex : -1;
        if (origins.queuedFrom < 0) {
            if (frame.from == home && frame.to == home) origins = {};
            else if (!origins.returning && api->request)
                origins.returning = api->request(api->state,now,YR_YARD_MAP,nullptr,-1) != 0;
        }
        frame.from = frame.to = home;
        frame.progress = 1000;
        return;
    }
    if (frame.from == frame.to || frame.progress == 1000) return;
    tick = now;
    // First destination row not yet revealed. The 62-pixel tail exits below the HUD.
    boundary = Client::Wipe(frame.from,frame.to,frame.progress,height,
        (std::max)(0,int((int64_t(height)+62)*frame.progress/1000)-3));
}

int Effective(int requested)
{
    if (origins.current.lost && Scen) return Scen->PlayerSideIndex;
    return requestedSide == requested && shownSide >= 0 ? shownSide : requested;
}

bool PreparePanel(int height)
{
    if (!Active()) {
        const bool restore = bool(shown) || panelEdge >= 0;
        shown.reset();
        prior.reset();
        requestedSide = shownSide = priorSide = panelEdge = boundary = -1;
        if (restore) YR::Display::Reset_Sidebar_Modules();
        return restore;
    }
    if (!Scen || !VisibleSurface || !SidebarSurface || !SidebarDrawer || height <= 0 ||
        !SidebarClass::SidebarShape || !SidebarClass::SidebarMiddleShape || !SidebarClass::SidebarBottomShape) return false;
    BeginFrame(GetTickCount(), height);
    const int home = Scen->PlayerSideIndex;
    const int target = frame.to;
    bool changed = retirePanel;
    if (retirePanel) {
        // Another request may have arrived before the first draw after loss.
        // Never use a retired image as the source or the missing-art fallback.
        retirePanel = false;
        shown.reset();
        prior.reset();
        requestedSide = shownSide = priorSide = panelEdge = boundary = -1;
        YR::Display::Reset_Sidebar_Modules();
    }
    if (shownSide < 0) shownSide = home;
    if (requestedSide != target) {
        requestedSide = target;
        if (target != shownSide && unsigned(target) < unsigned(Sides.Count())) {
            std::unique_ptr<Panel> next;
            if (target != home) {
                try {
                    next = std::make_unique<Panel>();
                    if (!next->load(target)) next.reset();
                } catch (...) { next.reset(); }
            }
            if (Presentation::PanelSide(shownSide, home, target, Sides.Count(), bool(next)) != shownSide) {
                prior = std::move(shown);
                priorSide = shownSide;
                shown = std::move(next);
                shownSide = target;
                YR::Display::Reset_Sidebar_Modules();
                changed = true;
            }
        }
    }
    if (shownSide != target || priorSide != frame.from) boundary = -1;
    const int edge = boundary < 0 ? -1 : YR::Display::Sidebar_To_Design(boundary);
    changed |= edge != panelEdge;
    panelEdge = edge;
    if (edge < 0) { prior.reset(); priorSide = -1; }
    return changed;
}

const ShapeSet* PanelShape(const ShapeSet* original) { return shown ? shown->shape(original) : original; }
ConvertClass* PanelPalette() { return shown ? shown->drawer.get() : SidebarDrawer; }
bool CustomPanel() { return bool(shown) || bool(prior); }

bool PaintPart(Part part, Surface& dst, ConvertClass& palette, const ShapeSet* original, int index,
    int x, int y, const Rect& clip, bool faded)
{
    if (!CustomPanel() || !original || index < 0 || index >= original->Get_Count()) return false;
    auto paint = [&](Panel* skin, int top, int bottom) {
        if (bottom <= top) return;
        auto* image = original;
        auto* colors = &palette;
        if (skin) {
            const auto& bytes = skin->art[int(part)];
            const auto* replacement = reinterpret_cast<const ShapeSet*>(bytes.data());
            if (!bytes.empty() && replacement->Get_Width() == original->Get_Width() &&
                replacement->Get_Height() == original->Get_Height() && index < replacement->Get_Count()) {
                image = replacement;
                colors = part == Part::Radar && skin->radarDrawer ? skin->radarDrawer.get() : skin->drawer.get();
            } else if (part >= Part::Diplomacy) colors = skin->drawer.get();
        }
        Draw_Shape(dst,*colors,image,index,Point2D(x,y+clip.Y-top),Rect(clip.X,top,clip.Width,bottom-top),
            faded ? SHAPE_ALPHA : SHAPE_NORMAL);
    };
    const int bottom = clip.Y+clip.Height;
    const int edge = &dst == SidebarSurface ? panelEdge : boundary;
    const int split = edge < 0 ? bottom : std::clamp(edge,clip.Y,bottom);
    paint(shown.get(),clip.Y,split);
    paint(prior.get(),split,bottom);
    return true;
}

bool PaintButton(int id, Surface& dst, const ShapeSet* original, int index, int x, int y, bool faded)
{
    if (!CustomPanel() || !SidebarDrawer) return false;
    Part part;
    if (id >= 203 && id <= 206) part = Part(int(Part::Tab0)+id-203);
    else if (id >= 214 && id <= 238) part = Part(int(Part::Command0)+id-214);
    else switch (id) {
        case 101: part = Part::Repair; break;
        case 102: part = Part::Sell; break;
        case 200: part = Part::Up; break;
        case 201: part = Part::Down; break;
        case 240: case 241: part = Part::LeftCap; break;
        case 242: part = Part::Diplomacy; break;
        case 243: part = Part::Options; break;
        default: return false;
    }
    return PaintPart(part,dst,*SidebarDrawer,original,index,x,y,dst.Get_Rect(),faded);
}

void PaintPanel(const ShapeSet* original, int y)
{
    const auto bounds = SidebarSurface->Get_Rect();
    auto paint = [&](Panel* skin, int top, int bottom) {
        if (bottom <= top) return;
        Draw_Shape(*SidebarSurface, skin ? *skin->drawer : *SidebarDrawer, skin ? skin->shape(original) : original,
            0, Point2D(0,y-top), Rect(0,top,bounds.Width,bottom-top), SHAPE_WIN_REL);
    };
    const int split = panelEdge < 0 ? bounds.Height : (std::min)(panelEdge, bounds.Height);
    paint(shown.get(),0,split);
    paint(prior.get(),split,bounds.Height);
}

int Source(int target)
{
    return boundary >= 0 && frame.to == target ? frame.from : -1;
}

int Boundary(int previous, int target)
{
    return boundary >= 0 && previous == frame.from && target == frame.to ? boundary : -1;
}

void Blit(Surface& dst, Surface& next, Surface* previous, int edge,
    int x, int y, int width, int height, int sourceX, int sourceY, int sourceWidth)
{
    const int split = edge >= 0 && previous && next.Get_Width() == previous->Get_Width() &&
        next.Get_Height() == previous->Get_Height() ? std::clamp(edge-y,0,height) : height;
    const int w = sourceWidth ? sourceWidth : width;
    if (split) dst.Blit_From(Rect(x,y,width,split),next,Rect(sourceX,sourceY,w,split),true,true);
    if (split < height) dst.Blit_From(Rect(x,y+split,width,height-split),*previous,
        Rect(sourceX,sourceY+split,w,height-split),true,true);
}

void Decorate(Surface& dst, int x, int y, int width, int height, int origin)
{
    if (boundary < 0 || boundary < y+origin || boundary > y+origin+height+62 || !Active()) return;
    auto* api = Api();
    if (!api || !api->decorate || dst.Bytes_Per_Pixel() != 2 ||
        DSurface::Build_Hicolor_Pixel(0,255,0) != 0x07e0) return;
    const Rect r = Intersect(Rect(x,y,width,height),dst.Get_Rect());
    if (!r.Is_Valid()) return;
    if (auto* pixels = static_cast<uint16_t*>(dst.Lock(r.TopLeft))) {
        const int stride = dst.Stride();
        if (stride > 0 && !(stride&1) && stride/2 >= r.X + r.Width)
            api->decorate(api->state,tick,pixels,stride/2,r.Width,r.Height,boundary-1-r.Y-origin);
        dst.Unlock();
    }
}
}
