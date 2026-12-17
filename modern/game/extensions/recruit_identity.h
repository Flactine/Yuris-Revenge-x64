// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define YR_RECRUIT_IDENTITY_SERVICE "yr.recruit.identity"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
enum { YR_RECRUIT_INFANTRY, YR_RECRUIT_VEHICLE, YR_RECRUIT_AIRCRAFT, YR_RECRUIT_KINDS };
// Only the engine binds definitions. Consumers such as Phobos may call same()
// for AI task-force matching after finalize. Indices are category-local.
typedef struct YR_RecruitIdentityV1 {
    uint32_t struct_size;
    void* state;
    int32_t (__cdecl *keep_empty)(const char*);
    void (__cdecl *reset)(void*);
    void (__cdecl *add)(void*, const YR_SidebarConfigV2*, const char*, uint32_t kind, int32_t index, YR_EntryExistsV1);
    int32_t (__cdecl *finalize)(void*);
    int32_t (__cdecl *same)(void*, uint32_t kind, int32_t first, int32_t second);
} YR_RecruitIdentityV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
