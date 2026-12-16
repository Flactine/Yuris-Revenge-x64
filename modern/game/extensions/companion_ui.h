// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Optional game-thread UI bridge. 1 means handled. Side IDs are engine
// indices. The companion owns all state, including the active skin.
#pragma pack(push, 8)
typedef struct KaleidoscopeHudV1 {
    uint32_t struct_size;
    void* context;
    int32_t (__cdecl *hidden)(void*);
    int32_t (__cdecl *skin)(void*, int32_t* side);
    int32_t (__cdecl *protocol_status)(void*, int32_t* points, int32_t* progress);
    int32_t (__cdecl *open_protocol)(void*);
} KaleidoscopeHudV1;
typedef struct PhobosHudV1 {
    uint32_t struct_size;
    const KaleidoscopeHudV1* companion;
} PhobosHudV1;
#pragma pack(pop)
