// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "techno_ref_api.h"
#include "yrpp_coord.hpp"

// Local C++ values only. No native layout, object pointer or registry escapes.
// Resolve the handle again when a later callback needs current data.
namespace YRpp {
inline constexpr int32_t Unavailable = -5;

struct CellView {
    CellStruct MapCoords;
    int32_t Level;
    bool HasBridge;
};

struct TechnoView {
    YR_TechnoSnapshotV1 value{};
    int32_t TypeIndex() const noexcept { return value.type_index; }
    int32_t OwnerID() const noexcept { return value.owner_id; }
    int32_t Health() const noexcept { return value.strength; }
    bool InLimbo() const noexcept { return (value.flags & YR_TECHNO_IN_LIMBO) != 0; }
};

// Same motion facts for individual queries and borrowed placement batches.
struct MotionView {
    uint32_t flags;
    bool HasDestination() const noexcept { return (flags & YR_FOOT_HAS_DESTINATION) != 0; }
    bool IsMovingNow() const noexcept { return (flags & YR_FOOT_MOVING) != 0; }
};

struct FootView {
    YR_FootSnapshotV1 value{};
    TechnoView Techno() const noexcept { return {value.techno}; }
    CoordStruct GetCoords() const noexcept { return {value.x, value.y, value.z}; }
    CellView GetCell() const noexcept {
        return {{value.cell_x, value.cell_y}, value.cell_height, (value.flags & YR_FOOT_HAS_BRIDGE) != 0};
    }
    bool IsOnBridge() const noexcept { return (value.flags & YR_FOOT_ON_BRIDGE) != 0; }
    bool HasDestination() const noexcept { return MotionView{value.flags}.HasDestination(); }
    bool IsMovingNow() const noexcept { return MotionView{value.flags}.IsMovingNow(); }
};

class Reader final {
    decltype(YR_TechnoReaderV1::read) basic_ = nullptr;
    decltype(YR_TechnoReaderV1::read_foot) foot_ = nullptr;

public:
    Reader() = default;
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    // Bind only during connect. Check both the registered prefix and the
    // reported table length before dereferencing each optional callback.
    void Connect(const YR_ServicesV1* registry) noexcept {
        Disconnect();
        if (!registry || registry->struct_size < offsetof(YR_ServicesV1, find) + sizeof(registry->find)
            || registry->abi_version != YR_SERVICES_ABI_V1 || !registry->find) return;
        const auto find = [registry](uint32_t bytes) {
            return static_cast<const YR_TechnoReaderV1*>(
                registry->find(registry->context, YR_TECHNO_READER_SERVICE, 1, bytes));
        };
        constexpr uint32_t base = offsetof(YR_TechnoReaderV1, read) + sizeof(basic_);
        constexpr uint32_t full = offsetof(YR_TechnoReaderV1, read_foot) + sizeof(foot_);
        const auto* table = find(base);
        if (!table || table->struct_size < base || !table->read) return;
        basic_ = table->read;
        if (table->struct_size >= full && find(full) == table) foot_ = table->read_foot;
    }
    void Disconnect() noexcept { basic_ = nullptr; foot_ = nullptr; }

    int32_t Read(const YR_TechnoRefV1* ref, int32_t expected, YR_TechnoSnapshotV1* out) const noexcept {
        if (!out) return YR_TECHNO_INVALID;
        *out = {};
        if (!ref) return YR_TECHNO_INVALID;
        if (!basic_) return Unavailable;
        const int32_t status = basic_(ref, expected, out);
        if (status != YR_TECHNO_OK && status != YR_TECHNO_LIMBO) *out = {};
        return status;
    }
    int32_t Read(const YR_TechnoRefV1& ref, TechnoView& out, int32_t expected = YR_TECHNO_ANY_TYPE) const noexcept {
        return Read(&ref, expected, &out.value);
    }
    int32_t ReadFoot(const YR_TechnoRefV1& ref, FootView& out, int32_t expected = YR_TECHNO_ANY_TYPE) const noexcept {
        out = {};
        if (!foot_) return Unavailable;
        const int32_t status = foot_(&ref, expected, &out.value);
        if (status != YR_TECHNO_OK) out = {};
        return status;
    }
};

// Read-only placement sample. Only inspect a handle supplied by the caller.
// Never turn missing spatial data into a stationary blocker on cell (0,0).
inline int32_t InspectFoot(const Reader& reader, const YR_TechnoRefV1* ref,
                           int32_t expected, YR_FootSnapshotV1* out) noexcept {
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    if (!ref) return YR_TECHNO_INVALID;
    FootView foot;
    const auto status = reader.ReadFoot(*ref, foot, expected);
    if (status == YR_TECHNO_OK) *out = foot.value;
    return status;
}
} // namespace YRpp
