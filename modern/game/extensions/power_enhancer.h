// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_POWER_ENHANCER_SERVICE "yr.power.enhancer"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Game-thread calls. All borrowed views and callbacks expire on return.
// Sources retain building type indices. Plant keys are opaque nonnegative
// values assigned by the host resolver for this session. Radius is
// in leptons, nonpositive means unrestricted. Count only active sources.
typedef int32_t (__cdecl *YR_CountEnhancersV1)(void*,int32_t source,int32_t radius);
typedef int32_t (__cdecl *YR_FindPlantV1)(const char* name);
typedef struct YR_PowerEnhancerV1 {
    uint32_t struct_size;
    void (__cdecl *reset)();
    void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_FindPlantV1,int32_t source,const char* name);
    int32_t (__cdecl *source)(int32_t type);
    // Success supplies the multiplier before damage and the additive term
    // after damage. Failure leaves the native component unmodified.
    int32_t (__cdecl *adjust)(int32_t plant,void*,YR_CountEnhancersV1,double* factor,int64_t* bonus);
} YR_PowerEnhancerV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
