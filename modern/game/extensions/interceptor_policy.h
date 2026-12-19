// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#define YR_INTERCEPTOR_SERVICE "phobos.interceptor"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// RulesActive offline only. Strings and config are borrowed during calls.
// -1 uses native weapon selection. A non-negative result is a zero-based slot.
typedef struct YR_InterceptorV1 {
    uint32_t struct_size;
    void (__cdecl *reset)(void);
    void (__cdecl *configure)(const YR_SidebarConfigV2*,const char*,int32_t (__cdecl *)(void*,uint32_t,const char*,const char*));
    int32_t (__cdecl *weapon)(const char*);
} YR_InterceptorV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
