// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define YR_REACTOR_POWER_SERVICE "yr.reactor.power"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
typedef struct YR_ReactorPowerV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *keep_empty)(const char* key);
    void (__cdecl *reset)(void*);
    // The engine registers infantry types only. All input views are borrowed.
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type, YR_EntryExistsV1);
    int32_t (__cdecl *active)(void*);
    // Per occupant, before building-level modifiers. -1 retains native power,
    // zero replaces the normal contribution with no power.
    int32_t (__cdecl *power)(void*, const char* type);
} YR_ReactorPowerV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
