// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#define YR_BOLT_TRAILS_SERVICE "phobos.bolt_trails"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push,8)
// Presentation only. Borrowed arguments valid until the callback returns.
// Colors are 0xRRGGBB or -1 for the native palette.
typedef struct YR_BoltTrailV1 {
    uint32_t struct_size;
    int32_t x,y,z,tx,ty,tz,age,plots,z_adjust,alternate,hidden,rgb[3];
} YR_BoltTrailV1;
typedef int32_t (__cdecl *YR_BoltSinkV1)(void*,const YR_BoltTrailV1*);
typedef struct YR_BoltTrailsV1 {
    uint32_t struct_size;
    const void* context;
    void (__cdecl *visit)(const void*,int32_t tick,void*,YR_BoltSinkV1);
} YR_BoltTrailsV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
