// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_COUNTRY_CREW_SERVICE "yr.country_crew"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Resolve an existing infantry type by ID. Negative means not found.
typedef int32_t (__cdecl *YR_FindInfantryV1)(const char* name);
typedef struct YR_CountryCrewV1 {
    uint32_t struct_size;
    void* state;
    // Rebuild on scenario change and restore. Null ends the current session.
    void (__cdecl *configure)(void*, const YR_SidebarConfigV2*);
    // Called only after native crew eligibility and random draws. Return a
    // current-session infantry index or -1 to retain the original result.
    // The configuration, name and resolver are borrowed for this call.
    int32_t (__cdecl *resolve)(void*, const YR_SidebarConfigV2*, const char* country, YR_FindInfantryV1);
} YR_CountryCrewV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
