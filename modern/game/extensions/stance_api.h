// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#define YR_STANCE_SERVICE "yr.techno.stance"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
typedef struct YR_StanceV1 {
    uint32_t struct_size,abi_version;
    // Local selected, owned actors only. mode 1 aggressive or 2 cease-fire.
    // Returns desired group state 0/1, or -1 when no eligible selection.
    int32_t (__cdecl *selection)(int32_t mode);
    // Synchronized module token; expected owner is revalidated immediately.
    int32_t (__cdecl *apply)(uint64_t,const YR_TechnoRefV1*,int32_t owner,int32_t mode,int32_t desired);
    int32_t (__cdecl *read)(const YR_TechnoRefV1*); // override bits << 2 | active bits, -1 expired
} YR_StanceV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
