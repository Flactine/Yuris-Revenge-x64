// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_INI_KEYS_SERVICE "yr.ini.keys"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef void (__cdecl *YR_EntryVisitV1)(void*,const char* text);
typedef void (__cdecl *YR_ListEntriesV1)(void*,uint32_t,const char*,YR_EntryVisitV1,void*);
// Host service. Only during scenario configuration with the current
// YR_SidebarConfigV2.context. RULES, MAP and ART are separate, never merged.
// Shared simulation wrappers expose ART only for a synchronized provider;
// unsupported or local-only sources still produce no visits.
// Visit each stored key (including preserved empty overrides) in section
// order. Missing sources/sections produce no calls. Text and context are
// borrowed; copy the key before returning. No writes, reentry or exceptions.
typedef struct YR_IniKeysV1 {
    uint32_t struct_size;
    YR_ListEntriesV1 keys;
} YR_IniKeysV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
