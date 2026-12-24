// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "environment_policy.h"

namespace GameExtensions::Environment {
// Invoked only during the shared load pass. Providers decide whether the
// type has a binding, including defaults not backed by any per-type key.
inline bool ReadBinding(const YR_EnvironmentV1* api,const YR_SidebarConfigV2& cfg,
                        YR_EntryExistsV1 has,const char* id,bool unit,YR_EnvBindingV1& out) {
    if (!api || api->struct_size<sizeof(*api) || !api->bind || !id || !has ||
        api->bind(&cfg,has,id,unit,&out)!=1) return false;
    return !unit || (out.cone>0 && out.distance>0);
}
}
