// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_MOUSE_CONTROL_SERVICE "yr.mouse_control"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum { YR_MOUSE_NATIVE = -1, YR_MOUSE_CLASSIC = 0, YR_MOUSE_RIGHT = 1 };
typedef struct YR_MouseControlV1 {
    uint32_t struct_size;
    void* state;
    // A missing override must leave all native input paths intact.
    void (__cdecl *configure)(void*, const YR_SidebarConfigV2*, int32_t native_right);
    int32_t (__cdecl *mode)(void*);
    void (__cdecl *clear_clicks)(void*);
    uint32_t (__cdecl *radar_buttons)(void*, uint32_t flags);
    // Screen pixels, unsigned milliseconds. Return non-zero to request exact
    // mobile type selection at the released object. A negative range selects
    // the tactical view, otherwise use inclusive cell offsets on both axes.
    int32_t (__cdecl *release)(void*, int32_t x, int32_t y, uint32_t now,
        uint32_t double_click_ms, int32_t* range);
} YR_MouseControlV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "service_lookup.h"
namespace GameExtensions {
inline const YR_MouseControlV1* MouseControl()
{
    const auto* s = Lookup<YR_MouseControlV1>(YR_MOUSE_CONTROL_SERVICE, 1);
    return s && s->configure && s->mode && s->clear_clicks && s->radar_buttons && s->release ? s : nullptr;
}
inline int MouseMode()
{
    const auto* s = MouseControl();
    return s ? s->mode(s->state) : YR_MOUSE_NATIVE;
}
}
#endif
#endif
