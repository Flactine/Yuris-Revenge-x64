// SPDX-License-Identifier: GPL-3.0-or-later
#include "extension_host.h"
#include "extension_discovery.h"
#include "bootstrap_names.hpp"
#include "../ui_controls.h"
#include "settlement_api.h"

#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

namespace GameExtensions {
namespace {

bool Is_Local_Path(const wchar_t* path)
{
    if (!path || !((path[0] >= L'A' && path[0] <= L'Z') ||
        (path[0] >= L'a' && path[0] <= L'z')) || path[1] != L':' ||
        (path[2] != L'\\' && path[2] != L'/')) {
        return false;
    }
    const wchar_t drive[] = {path[0], L':', L'\\', L'\0'};
    return GetDriveTypeW(drive) != DRIVE_REMOTE;
}

} // namespace

// The host owns all DLL lifetimes together. Only startup/shutdown walks the
// loaded modules (one start/stop per DLL); frames only call subscribers.
// Lookup uses a name/version index. No module scan or allocation on lookup.
struct Module::Group {
    struct Resident {
        Controls::Client controls;
        bool subscribed{};
        YR_ExtensionHostV1 host{};
        HMODULE library{};
        const YR_ExtensionApiV1* api{};
        const YR_ServiceHooksV1* hooks{};
        void* state{};
        bool started{}, bound{};

        ~Resident() {
            if (started) { try { api->stop(state); } catch (...) {} }
            if (library) FreeLibrary(library);
        }
    };
    struct Service {
        const void* table;
        uint32_t bytes;
    };
    using Versions = std::map<uint32_t, Service>;
    std::map<std::string, Versions, std::less<>> registry;
    std::vector<std::unique_ptr<Resident>> loaded;
    std::vector<const Resident*> frames;
    enum Phase { Idle, Publishing, Binding } phase = Idle;
    bool badPublication = false;
    std::unique_ptr<Controls::Scene> widgets;
    Resident* binding{};
    struct Listener { YR_LocalCallbackV1 callback; void* user; };
    std::vector<Listener> management, objects, maps;
    Watch watch{};
    Lifecycle lifecycle{};
    uint32_t channels{};
    const std::thread::id thread=std::this_thread::get_id();
    bool notifying{};
    static void __cdecl Deliver(void* context,const YR_LocalNoticeV1* notice) {
        auto& g=*static_cast<Group*>(context);
        if (!notice || g.thread!=std::this_thread::get_id() || g.phase!=Idle || g.notifying ||
            !g.channels || notice->struct_size<sizeof(*notice)) return;
        const auto& list=notice->channel==YR_NOTICE_OBJECT ? g.objects :
                         notice->channel==YR_NOTICE_MAP ? g.maps : g.management;
        g.notifying=true;
        for (const auto& listener:list) {
            try { listener.callback(listener.user,notice); } catch (...) { continue; }
        }
        g.notifying=false;
    }
    static int32_t __cdecl Subscribe(void* context,uint32_t mask,YR_LocalCallbackV1 callback,void* user) {
        if (!context || !mask || (mask&~7u) || !callback) return 0;
        auto& g=*static_cast<Group*>(context);
        if (g.thread!=std::this_thread::get_id() || g.phase!=Binding ||
            !g.binding || g.binding->subscribed || !g.watch) return 0;
        const auto next=g.channels | mask | YR_NOTICE_SESSION;
        if (next!=g.channels && !g.watch(next,Deliver,&g)) return 0;
        g.channels=next;
        g.binding->subscribed=true;
        const Listener listener{callback,user};
        g.management.push_back(listener);
        if (mask&YR_NOTICE_OBJECT) g.objects.push_back(listener);
        if (mask&YR_NOTICE_MAP) g.maps.push_back(listener);
        return 1;
    }
    YR_LocalEventsV1 events{sizeof(events),this,Subscribe};
    YR_SettlementEventsV1 decisions{sizeof(YR_SettlementEventsV1)};
    bool escapeConflict{}, experienceConflict{};

    // Accumulate only while publishing. No per-event provider walk.
    void IndexDecisions(const void* table, uint32_t bytes) {
        static_assert(sizeof(YR_SettlementEventsV1) == 24 &&
            sizeof(YR_EscapeInputV1) == 32 && sizeof(YR_ExperienceInputV1) == 32);
        uint32_t size{};
        if (bytes < sizeof(size)) return;
        std::memcpy(&size, table, sizeof(size));
        if (size > bytes || size < offsetof(YR_SettlementEventsV1,price_experience)) return;
        YR_SettlementEventsV1 input{};
        std::memcpy(&input, table, size < sizeof(input) ?
            offsetof(YR_SettlementEventsV1,price_experience) : sizeof(input));
        if (input.try_escape && !escapeConflict) {
            escapeConflict = decisions.try_escape != nullptr;
            decisions.try_escape = escapeConflict ? nullptr : input.try_escape;
        }
        if (input.price_experience && !experienceConflict) {
            experienceConflict = decisions.price_experience != nullptr;
            decisions.price_experience = experienceConflict ? nullptr : input.price_experience;
        }
    }

    ~Group() {
        phase=Idle;
        binding=nullptr;
        if (lifecycle) lifecycle(Stage::Stopping);
        if (channels) {
            channels=0;
            watch(0,nullptr,this);
        }
        if (widgets) widgets->Shutdown();
        decisions = {};
        // Even an unsuccessful connect may already hold references.
        for (auto it = loaded.rbegin(); it != loaded.rend(); ++it) {
            auto& dll = **it;
            if (dll.bound) {
                // One broken cleanup callback must not leak the remaining providers.
                try { dll.hooks->disconnect(dll.state); } catch (...) {}
            }
        }
        if (lifecycle) lifecycle(Stage::Disconnected);
        registry.clear();
        while (!loaded.empty()) loaded.pop_back();
    }

    const void* FindService(const char* name, uint32_t version, uint32_t minimum) const {
        if (!name || !*name || !version || !minimum) return nullptr;
        auto service = registry.find(name);
        if (service == registry.end()) return nullptr;
        auto v = service->second.find(version);
        if (v == service->second.end() || v->second.bytes < minimum) return nullptr;
        return v->second.table;
    }

    static int32_t __cdecl Publish(void* context, const char* name, uint32_t version,
        const void* table, uint32_t bytes) {
        auto& group = *static_cast<Group*>(context);
        if (group.phase != Publishing) return 1;
        if (name && *name && version && table && bytes &&
            group.registry[name].try_emplace(version, Service{table, bytes}).second) {
            constexpr auto prefix = sizeof(YR_SETTLEMENT_PROVIDER_PREFIX)-1;
            if (version==1 && !std::strncmp(name,YR_SETTLEMENT_PROVIDER_PREFIX,prefix) && name[prefix])
                group.IndexDecisions(table,bytes);
            return 0;
        }
        group.badPublication = true;
        return 1;
    }

    static const void* __cdecl FindDuringConnect(void* context, const char* name,
        uint32_t version, uint32_t minimum) {
        auto& group = *static_cast<Group*>(context);
        if (group.phase != Binding || !group.binding) return nullptr;
        auto* table = group.FindService(name, version, minimum);
        if (group.widgets && table == &group.widgets->api)
            return &group.binding->controls.api;
        return table;
    }

    const char* Start(const wchar_t* path, const YR_ExtensionHostV1& host,
                      const char* entryName = YR_EXTENSION_QUERY_EXPORT) {
        if (!Is_Local_Path(path)) return "Native extension requires an absolute local DLL path";
        auto entry = std::make_unique<Resident>();
        entry->library = LoadLibraryExW(path, nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!entry->library) return "Could not load the native extension DLL";
        // Compare handles, not names. Different spellings may load one DLL.
        for (const auto& previous : loaded)
            if (previous->library == entry->library) return "Duplicate native extension DLL";

        const auto query = reinterpret_cast<YR_ExtensionQuery>(
            GetProcAddress(entry->library, entryName));
        const auto* api = query ? query(YR_EXTENSION_ABI_V2) : nullptr;
        const bool v2 = api != nullptr;
        if (!v2 && query) api = query(YR_EXTENSION_ABI_V1);
        entry->host = host;
        entry->host.abi_version = v2 ? YR_EXTENSION_ABI_V2 : YR_EXTENSION_ABI_V1;
        if (!api || api->struct_size < (v2 ? sizeof(YR_ExtensionApiV2) : sizeof(YR_ExtensionApiV1))
            || api->abi_version != entry->host.abi_version || !api->start || !api->stop)
            return "Native extension ABI is incompatible";
        entry->api = api;

        if (auto services = reinterpret_cast<YR_ExtensionServicesQuery>(
            GetProcAddress(entry->library, YR_SERVICES_QUERY_EXPORT))) {
            entry->hooks = services(YR_SERVICES_ABI_V1);
            auto* hooks = entry->hooks;
            if (!hooks || hooks->struct_size < sizeof(*hooks) || hooks->abi_version != YR_SERVICES_ABI_V1
                || (hooks->connect && !hooks->disconnect))
                return "Native extension service ABI is incompatible";
        }
        if (api->start(&entry->host, &entry->state)) return "Native extension initialization failed";
        entry->started = true;
        if (api->after_logic) frames.push_back(entry.get());
        loaded.push_back(std::move(entry));
        return nullptr;
    }

    const char* Bind(Publisher host) {
        const YR_ServicesV1 services{sizeof(YR_ServicesV1), YR_SERVICES_ABI_V1, this, Publish, FindDuringConnect};
        phase = Publishing;
        if ((watch && services.publish(services.context,YR_LOCAL_EVENTS_SERVICE,1,&events,sizeof(YR_LocalEventsV1))) ||
            (widgets && services.publish(services.context, YR_CONTROLS_SERVICE, 1,
                &widgets->api, sizeof(YR_ControlsV1))) ||
            (host && (host(&services) || badPublication))) {
            phase = Idle;
            return "Native game service registration failed";
        }
        for (const auto& dll : loaded) {
            if (dll->hooks && dll->hooks->publish &&
                (dll->hooks->publish(dll->state, &services) || badPublication)) {
                phase = Idle;
                return "Native extension service registration failed";
            }
        }
        phase = Binding;
        for (const auto& dll : loaded) {
            if (dll->hooks && dll->hooks->connect) {
                binding = dll.get();
                if (widgets) widgets->Bind(dll->controls);
                dll->bound = true;
                if (lifecycle) lifecycle(Stage::Connecting);
                int32_t failed=1;
                try { failed=dll->hooks->connect(dll->state, &services); }
                catch (...) { failed=1; }
                if (lifecycle) lifecycle(Stage::Connected);
                if (failed) {
                    phase = Idle;
                    return "Native extension service connection failed";
                }
            }
        }
        binding = nullptr;
        phase = Idle;
        return nullptr;
    }
};

struct Module::Plan {
    std::vector<std::wstring> regular, startup;
    bool automatic{};

    // A startup-only DLL must not occupy the regular primary slot, even
    // when an explicit list contains just that DLL. Keep bad regular paths
    // for the normal diagnostics and group rollback. Never probe UNC paths.
    void Add(const wchar_t* path) {
        bool early = false;
        const bool late = Is_Local_Path(path) && Discovery::IsExtension(path, &early);
        if (early) startup.emplace_back(path);
        if (late || !early) regular.emplace_back(path);
    }
    const char* Read() {
        wchar_t *primary = nullptr, *others = nullptr;
        size_t length = 0;
        const auto ep = _wdupenv_s(&primary, &length, L"YR_X64_EXTENSION");
        const auto eo = _wdupenv_s(&others, &length, L"YR_X64_EXTENSIONS");
        using Value = std::unique_ptr<wchar_t, decltype(&std::free)>;
        const Value owner(primary, &std::free), list(others, &std::free);
        if (ep || eo) return "Could not read native extension configuration";
        if ((primary && *primary) || (others && *others)) {
            if (primary && *primary) Add(primary);
            auto* next = others;
            while (next && *next) {
                auto* path = next;
                next = std::wcschr(path, L';');
                if (next) *next++ = 0;
                Add(path);
            }
            return nullptr;
        }
        wchar_t* setting = nullptr;
        const auto error = _wdupenv_s(&setting, &length, L"YR_X64_AUTOLOAD");
        const Value autoload(setting, &std::free);
        if (error || (setting && *setting && std::wcscmp(setting, L"0") && std::wcscmp(setting, L"1")))
            return "Invalid native extension autoload setting";
        if (setting && !std::wcscmp(setting, L"0")) return nullptr;
        automatic = true;
        return Discovery::BesideExecutable(regular, &startup);
    }
};

void Module::Prepare_Startup(YR_BootstrapNamesV1& names)
try {
    names = {};
    if (Active || Changing || Deferred) return;
    Deferred = std::make_unique<Plan>();
    if (const auto error = Deferred->Read()) {
        Deferred->regular.clear();
        if (Host.log) Host.log(Host.log_context, error);
        return;
    }
    auto early = std::move(Deferred->startup);
    if (early.empty()) return;
    Group isolated;
    for (const auto& path : early) {
        if (const auto error = isolated.Start(path.c_str(), Host, YR_BOOTSTRAP_QUERY_EXPORT)) {
            if (Host.log) Host.log(Host.log_context, error);
            return;
        }
    }
    if (const auto error = isolated.Bind(nullptr)) {
        if (Host.log) Host.log(Host.log_context, error);
        return;
    }
    static_assert(YR_BOOTSTRAP_NAMES_ABI == 1);
    const auto* source = static_cast<const YR_BootstrapNamesV1*>(
        isolated.FindService(YR_BOOTSTRAP_NAMES_SERVICE, 1, sizeof(YR_BootstrapNamesV1)));
    if (!source) return;
    if (!YR::Bootstrap::Valid(*source)) {
        if (Host.log) Host.log(Host.log_context, "Rejected invalid startup name table");
        return;
    }
    names = *source;
    if (Host.log) Host.log(Host.log_context, "Accepted native startup names");
} catch (...) {
    names = {};
    if (Host.log) Host.log(Host.log_context, "Startup extension configuration failed");
}

Module::Module(Logger logger, void* log_context, Publisher publisher, SkinCheck check, Watch watch, Lifecycle lifecycle)
    : Host{sizeof(Host), YR_EXTENSION_ABI_V1, log_context, logger}, PublishHost(publisher), CheckSkin(check), WatchLocal(watch), Notify(lifecycle)
{
}

Module::~Module()
{
    Stop();
}

const char* Module::Activate(const wchar_t* primary, const wchar_t* companions, bool& retry_primary)
try {
    retry_primary = false;
    if (Changing) return "Native extension lifecycle is busy";
    struct Reset { bool& value; ~Reset() { value=false; } } reset{Changing};
    Changing=true;
    if (Active) return "Native extension is already loaded";
    auto group = std::make_unique<Group>();
    group->watch=WatchLocal;
    group->lifecycle=Notify;
    if (CheckSkin) group->widgets = std::make_unique<Controls::Scene>(CheckSkin);
    if (auto error = group->Start(primary, Host)) return error;
    if (companions && *companions) {
        retry_primary = true;
        std::wstring paths(companions);
        wchar_t* next = paths.data();
        while (next) {
            wchar_t* path = next;
            next = std::wcschr(path, L';');
            if (next) *next++ = L'\0';
            if (auto error = group->Start(path, Host)) return error;
        }
    }
    if (auto error = group->Bind(PublishHost)) return error;
    if (Host.log && group->escapeConflict)
        Host.log(Host.log_context,"Conflicting escape policies; using native passenger rules");
    if (Host.log && group->experienceConflict)
        Host.log(Host.log_context,"Conflicting experience policies; using native kill valuation");
    // Preserve a primary sidebar. A service-only primary may instead be paired
    // with a V2 sidebar provider. Resolve one owner once, never per frame.
    auto* owner = group->loaded.front().get();
    for (const auto& candidate : group->loaded) {
        if (candidate->api->abi_version == YR_EXTENSION_ABI_V2 &&
            reinterpret_cast<const YR_ExtensionApiV2*>(candidate->api)->configure_sidebar) {
            owner = candidate.get();
            break;
        }
    }
    const auto& first = *owner;
    if (first.api->abi_version == YR_EXTENSION_ABI_V2) {
        Api = *reinterpret_cast<const YR_ExtensionApiV2*>(first.api);
        if (first.api->struct_size >= sizeof(YR_ExtensionApiV2Display))
            Display = reinterpret_cast<const YR_ExtensionApiV2Display*>(first.api)->extras;
    } else Api.base = *first.api;
    State = first.state;
    InvalidateSidebar();
    ++Revision;
    ++ServiceEpoch;
    Active = std::move(group);
    return nullptr;
} catch (...) {
    return "Native extension activation failed";
}

const char* Module::Load(const wchar_t* path)
{
    bool unused;
    return Activate(path, nullptr, unused);
}

void Module::Load_Configured()
try {
    if (Active || Changing) {
        if (Host.log) Host.log(Host.log_context, "Native extension is already loaded or changing");
        return;
    }
    auto plan = std::move(Deferred);
    if (!plan) {
        plan = std::make_unique<Plan>();
        if (const auto error = plan->Read()) {
            if (Host.log) Host.log(Host.log_context, error);
            return;
        }
    }
    const auto& paths = plan->regular;
    if (paths.empty()) return;
    if (plan->automatic && Host.log) Host.log(Host.log_context, "Discovered native extensions beside executable");
    const auto* primary = paths.front().c_str();
    std::wstring companions;
    for (size_t i = 1; i < paths.size(); ++i) {
        if (i > 1) companions += L';';
        companions += paths[i];
    }

    bool retry;
    auto error = Activate(primary, companions.c_str(), retry);
    if (error && retry) {
        if (Host.log) {
            Host.log(Host.log_context, error);
            Host.log(Host.log_context, "Native extension group rolled back; retrying primary only");
        }
        error = Load(primary);
        // An incomplete group may have lost a competing provider (including
        // an invalid duplicate service ID). Keep the usual primary recovery,
        // but do not choose a simulation policy by load order.
        if (!error) Active->decisions = {};
    }
    if (Host.log) Host.log(Host.log_context, error ? error : "Native extension loaded");
} catch (...) {
    if (Host.log) Host.log(Host.log_context, "Native extension configuration failed");
}

const void* Module::FindService(const char* name, uint32_t version, uint32_t minimum_bytes) const
{
    // Group-owned view for the engine only. Peers bind the original provider
    // tables through the unchanged registry, never this merged view.
    if (Active && name && !std::strcmp(name,YR_SETTLEMENT_SERVICE)) {
        const auto& d=Active->decisions;
        return version==1 && minimum_bytes && minimum_bytes<=sizeof(d) &&
            (d.try_escape || d.price_experience) ? &d : nullptr;
    }
    return Active ? Active->FindService(name, version, minimum_bytes) : nullptr;
}

Controls::Scene* Module::Widgets() const { return Active ? Active->widgets.get() : nullptr; }

bool Module::HasFrameObservers() const noexcept
{
    return Active && !Active->frames.empty();
}

void Module::After_Logic(uint32_t frame) const
{
    if (Active) {
        for (const auto* dll : Active->frames) dll->api->after_logic(dll->state, frame);
    }
}

void Module::ConfigureSidebar(uint64_t generation, int side, const YR_SidebarConfigV2& config)
{
    ++Revision;
    Mask = HasSidebar() ? Api.configure_sidebar(State, &config) : 0;
    if (!Api.credit_step) Mask &= ~YR_UI_CREDITS;
    if (!Api.sidebar_labels) Mask &= ~(YR_UI_POWER | YR_UI_WEEDS);
    if (!Display.harvester || !Display.counted) Mask &= ~YR_UI_HARVEST;
    if (!Display.progress) Mask &= ~YR_UI_PROGRESS;
    Generation = generation;
    Side = side;
    Configured = true;
    Cached = false;
    Output = {};
}

int Module::CreditStep(int distance, int fallback) const
{
    if (!(Inputs() & YR_UI_CREDITS) || distance <= 0) return fallback;
    const int result = Api.credit_step(State, distance);
    return result > 0 && result <= distance ? result : fallback;
}

const YR_SidebarLabelsV2& Module::Labels(const YR_SidebarValuesV2& v, bool hidden, bool& changed)
{
    changed = false;
    if (!(Inputs() & (YR_UI_POWER | YR_UI_WEEDS))) {
        static constexpr YR_SidebarLabelsV2 empty{};
        return empty;
    }
    if (!Cached || Hidden != hidden || Previous.output != v.output || Previous.drain != v.drain ||
        Previous.blackout != v.blackout || Previous.has_buildings != v.has_buildings ||
        Previous.weeds != v.weeds) {
        Output = {};
        changed = true;
        Hidden = hidden;
        if (!hidden) Api.sidebar_labels(State, &v, &Output);
        Output.power.text[95] = Output.weeds.text[95] = 0;
        Previous = v;
        Cached = true;
    }
    return Output;
}

void Module::Stop()
{
    if (Changing || !Active || Active->notifying || (Notify && !Notify(Stage::CanStop))) return;
    Changing=true;
    InvalidateSidebar();
    State = nullptr;
    Api = {};
    Display = {};
    ++Revision;
    ++ServiceEpoch;
    Active.reset();
    Changing=false;
}

} // namespace GameExtensions
