// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions {
namespace Modules {
// The stand-alone battle library has no simulation host. Only a connected
// host can authorize read-only map queries before normal simulation begins.
inline bool (*terrainAdmission)() noexcept = nullptr;
inline bool TerrainQueriesAllowed() noexcept {
    return terrainAdmission && terrainAdmission();
}
}
class ReadOnlyScope final {
    inline static thread_local unsigned depth{};
public:
    ReadOnlyScope() noexcept { ++depth; }
    ReadOnlyScope(const ReadOnlyScope&) = delete;
    ReadOnlyScope& operator=(const ReadOnlyScope&) = delete;
    ~ReadOnlyScope() { --depth; }
    static bool Active() noexcept { return depth != 0; }
};
}
