// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "controls_api.h"
#include "local_events_api.h"
#include "yrpp_cell.hpp"
#include "yrpp_space.hpp"
#include "yrpp_ini.hpp"
#include "yrpp_simulation.hpp"
#include "yrpp_state.hpp"
#include "yrpp_a_api.h"
#include "yrpp_a_refs_api.h"
#include "yrpp_a_sync_api.h"
#include "yrpp_a_space_api.h"
#include "yrpp_a_actions_api.h"

namespace YRpp {
// One plugin-local binding for the native services. No authorization
// token is stored. Keep light consumers on the individual headers if desired.
// Call only during connect. No registration is made by Runtime implicitly.
inline bool Observe(const YR_ServicesV1* registry,uint32_t channels,
                    YR_LocalCallbackV1 callback,void* user) noexcept {
    if (!channels || (channels&~7u) || !callback) return false;
    const auto* events=FindV1<YR_LocalEventsV1>(registry,YR_LOCAL_EVENTS_SERVICE);
    return events && events->context && events->subscribe &&
        events->subscribe(events->context,channels,callback,user)==1;
}

class Runtime final {
    Reader reader_;
    Simulation simulation_;
    YR_ListEntriesV1 keys_{};
    const YR_ControlsV1* controls_{};
public:
    void Connect(const YR_ServicesV1* registry) noexcept {
        reader_.Connect(registry);
        simulation_.Connect(registry);
        keys_=IniKeys(registry);
        auto* ui=FindV1<YR_ControlsV1>(registry,YR_CONTROLS_SERVICE);
        controls_=ui && ui->context && ui->create && ui->open && ui->close && ui->set_parent &&
            ui->set_view && ui->set_text && ui->set_skin && ui->bind_input && ui->activate &&
            ui->set_checked && ui->layout && ui->select_page && ui->page_info && ui->refresh ? ui : nullptr;
    }
    void Disconnect() noexcept {
        controls_=nullptr;
        keys_=nullptr;
        simulation_.Disconnect();
        reader_.Disconnect();
    }
    YR_ListEntriesV1 Entries() const noexcept { return keys_; }
    const YR_ControlsV1* Controls() const noexcept { return controls_; }
    const Reader& Objects() const noexcept { return reader_; }
    const Simulation& Commands() const noexcept { return simulation_; }
    // Only during the host configuration callback. A successful empty
    // enumeration is distinct from an unavailable service.
    bool VisitKeys(const YR_SidebarConfigV2& cfg,uint32_t source,const char* section,
                   YR_EntryVisitV1 visit,void* context) const noexcept {
        if (!keys_ || (source!=YR_INI_RULES && source!=YR_INI_MAP) || !section || !*section || !visit)
            return false;
        keys_(cfg.context,source,section,visit,context);
        return true;
    }
};
} // namespace YRpp
