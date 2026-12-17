// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_PRODUCTION_GATE_SERVICE "yr.production.gate"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Borrowed during a call. Indices are valid for one loaded scenario only.
typedef int32_t (__cdecl *YR_BuildingIndexV1)(const char* name);
typedef int32_t (__cdecl *YR_BuildingCountV1)(const void* owner, int32_t index);
typedef int32_t (__cdecl *YR_EntryExistsV1)(void* context, uint32_t source, const char* section, const char* key);
typedef struct YR_ProductionGateV1 {
    uint32_t struct_size;
    void* state;
    // Some parallel lists distinguish a missing entry from an explicitly empty override.
    int32_t (__cdecl *keep_empty)(const char* key);
    void (__cdecl *reset)(void*);
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char*, YR_BuildingIndexV1, YR_EntryExistsV1);
    int32_t (__cdecl *allows)(void*, const char*, const void* owner, YR_BuildingCountV1);
    int32_t (__cdecl *watches)(void*, int32_t index);
} YR_ProductionGateV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
