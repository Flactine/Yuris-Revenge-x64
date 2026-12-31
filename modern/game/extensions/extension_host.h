// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bootstrap.h"
#include "controls_api.h"
#include "local_events_api.h"

#include <windows.h>
#include <memory>

namespace GameExtensions {
namespace Controls { class Scene; }

class Module {
public:
    using Logger = void (__cdecl *)(void* context, const char* message);

    // Optional game-owned tables are published before any DLL binds.
    using Publisher = int32_t (__cdecl *)(const YR_ServicesV1*);
    using SkinCheck = bool (*)(const YR_ControlSkinV1&);
    using Watch = bool (*)(uint32_t,YR_LocalCallbackV1,void*);
    enum class Stage { Connecting, Connected, Stopping, Disconnected, CanStop };
    using Lifecycle = bool (*)(Stage) noexcept;
    explicit Module(Logger logger, void* log_context = nullptr, Publisher publisher = nullptr,
                    SkinCheck check = nullptr, Watch watch = nullptr, Lifecycle lifecycle = nullptr);
    Controls::Scene* Widgets() const;
    ~Module();
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    // Returns a diagnostic on failure and nullptr on success.
    [[nodiscard]] const char* Load(const wchar_t* path);
    // Discover once. Only opt-in providers run now. The late path list is
    // consumed at the usual Load_Configured point, after window creation.
    void Prepare_Startup(YR_BootstrapNamesV1& names);
    void Load_Configured();
    bool HasFrameObservers() const noexcept;
    void After_Logic(uint32_t frame) const;
    void Stop();

    // Cache only until the service revision changes. Null denotes an
    // absent, incompatible or undersized capability.
    const void* FindService(const char* name, uint32_t version, uint32_t minimum_bytes) const;
    uint64_t ServiceRevision() const { return ServiceEpoch; }

    uint64_t DisplayRevision() const { return Revision; }
    const YR_DisplayExtrasV2& Extras() const { return Display; }
    void* DisplayState() const { return State; }
    bool HasSidebar() const { return Api.configure_sidebar != nullptr; }
    void InvalidateSidebar() { Configured = false; }
    bool NeedsSidebar(uint64_t generation, int side) const {
        return !Configured || Generation != generation || Side != side;
    }
    void ConfigureSidebar(uint64_t generation, int side, const YR_SidebarConfigV2& config);
    uint32_t Inputs() const { return Configured ? Mask : 0; }
    int CreditStep(int distance, int fallback) const;
    const YR_SidebarLabelsV2& Labels(const YR_SidebarValuesV2& values, bool hidden, bool& changed);

private:
    YR_ExtensionHostV1 Host;
    Publisher PublishHost;
    SkinCheck CheckSkin;
    Watch WatchLocal;
    Lifecycle Notify;
    YR_ExtensionApiV2 Api{};
    YR_DisplayExtrasV2 Display{};
    uint64_t Revision{};
    uint64_t Generation{};
    int Side{};
    uint32_t Mask{};
    bool Configured{}, Cached{}, Hidden{};
    YR_SidebarValuesV2 Previous{};
    YR_SidebarLabelsV2 Output{};
    struct Group;
    struct Plan;
    std::unique_ptr<Plan> Deferred;
    std::unique_ptr<Group> Active;
    bool Changing{};
    uint64_t ServiceEpoch{};
    const char* Activate(const wchar_t* primary, const wchar_t* companions, bool& retry_primary);
    void* State{};
};

Module& GameModule();

// Dispatches to the game-owned instance on the game thread.
void After_Logic(uint32_t frame);

} // namespace GameExtensions
