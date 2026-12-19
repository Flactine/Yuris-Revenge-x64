// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension_host.h"
class CCINIClass;

namespace GameExtensions {
// Game thread only. Each table type identifies a single service/version.
// An absent optional service is cached too. Never retain a result over Stop().
template<class Table>
const Table* Lookup(const char* name, uint32_t version)
{
    static uint64_t epoch = 0;
    static const Table* table = nullptr;
    auto& module = GameModule();
    if (epoch != module.ServiceRevision()) {
        epoch = module.ServiceRevision();
        table = static_cast<const Table*>(module.FindService(name, version, sizeof(Table)));
        if (table && table->struct_size < sizeof(Table)) table = nullptr;
    }
    return table;
}

// Keep the owner alive until the last synchronous callback, including when
// the C view is copied into another input. A missing map keeps a null context.
class ConfigView final : public YR_SidebarConfigV2 {
    struct Source { CCINIClass* map; } source;
public:
    ConfigView(CCINIClass* map, const char* sideName);
    ConfigView(const ConfigView&) = delete;
    ConfigView& operator=(const ConfigView&) = delete;
    static CCINIClass* Map(void* ctx) noexcept {
        return ctx ? static_cast<Source*>(ctx)->map : nullptr;
    }
};
void ConfigureScenarioDisplay(CCINIClass* map);
void RestoreScenarioDisplay(const char* name);
void ClearScenarioDisplay();
}
