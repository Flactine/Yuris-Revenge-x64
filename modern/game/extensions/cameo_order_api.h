// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Names and the configuration view are borrowed for one call only.
// A country ID is the country type index, never a player's slot.
typedef int32_t (__cdecl *PhobosCameoCountry)(const char* country);
typedef struct PhobosCameoKeyV1 {
    int32_t priority;
    uint32_t houses;
} PhobosCameoKeyV1;
typedef struct PhobosCameoOrderV1 {
    uint32_t struct_size;
    int32_t (__cdecl *by_name)(const YR_SidebarConfigV2*);
    void (__cdecl *read)(const YR_SidebarConfigV2*, const char* section,
        PhobosCameoCountry resolve, PhobosCameoKeyV1* out);
    // Negative: left first. Zero: defer to the next native criterion.
    int32_t (__cdecl *priority)(PhobosCameoKeyV1 left, PhobosCameoKeyV1 right, int32_t country);
    int32_t (__cdecl *name)(const char* left, const char* right);
} PhobosCameoOrderV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
