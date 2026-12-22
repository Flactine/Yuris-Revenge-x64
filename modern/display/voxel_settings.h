// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace YR::Display::VoxelSettings {

// Read once per process. Old launchers may explicitly request either
// baseline. Atlas pages require immutable shared models for their lifetime.
inline bool Enabled(const char* name)
{
    char value[2]{};
    const auto length = GetEnvironmentVariableA(name, value, sizeof(value));
    return !length || (length == 1 && value[0] == '1');
}

inline bool SharedModels()
{
    static const bool enabled = Enabled("YR_X64_VXL_SHARED_MODELS");
    return enabled;
}

inline bool Atlas()
{
    static const bool enabled = SharedModels() && Enabled("YR_X64_VXL_ATLAS");
    return enabled;
}

} // namespace YR::Display::VoxelSettings
