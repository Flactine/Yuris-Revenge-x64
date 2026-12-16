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

YR_SidebarConfigV2 ConfigView(CCINIClass* map, const char* side);
void ConfigureScenarioDisplay(CCINIClass* map);
void RestoreScenarioDisplay(const char* name);
void ClearScenarioDisplay();
}
