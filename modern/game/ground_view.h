// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ecs/world_lifetime.h"
#include "ecs/layer_mask.h"
#include <algorithm>
#include <memory>
#include <new>

namespace YR::Display {

// Pixel_To_Lepton uses the logical viewport and the first two matrix rows.
// Neither the viewer nor the layer contents change these projected bounds.
struct ObjectCamera {
    int x{}, y{}, width{}, height{};
    float rows[8]{};
    bool operator==(const ObjectCamera&) const noexcept = default;
};

// A spatial query cached in draw order. A set bit certifies that this slot
// was already cleared and is outside the padded world rectangle. Unclassified
// slots always draw normally. Neither object addresses nor layer pointers live
// in this index. The single-pass ground sort need not produce a sorted array.
class GroundView {
    static constexpr int Bits = ECS::LayerMask::Bits;
    static constexpr int Capacity = ECS::LayerMask::Capacity;
    static constexpr int Margin = 8 * 256; // Eight cells of camera travel.
    ECS::LayerMask outside;

    // A sort, insertion or erase may move a slot. Don't pay to maintain a
    // reverse index on each edit. Confirm one suggested ordinal against the
    // live layer only when a mover actually enters the viewport. Two excluded
    // occurrences in the same bucket are ambiguous, even for the same actor.
    struct Reentry {
        struct Hint { std::uint32_t epoch; int slot; };
        static constexpr unsigned Buckets = 2048;
        Hint hints[Buckets]{};
        std::uint32_t epoch = 1;

        Hint& At(int id) noexcept { return hints[unsigned(id) % Buckets]; }
        void Remember(int id, int slot) noexcept
        {
            auto& hint = At(id);
            hint = {epoch, hint.epoch == epoch ? -1 : slot};
        }
    };
    std::unique_ptr<Reentry> reentry;
    bool attempted = false;
    std::uint64_t lifetime{};
    int size = 0;
    bool populated = false, drawing = false;
    std::int64_t left{}, top{}, right{}, bottom{};

    // Camera geometry survives a layer edit, but never a world retirement.
    ObjectCamera camera{};
    struct Bounds { int x, y, width, height; } bounds{}, viewport{};
    std::uint64_t cameraWorld{};

    bool Covers(int x, int y, int width, int height) const noexcept
    {
        return x >= left && y >= top && std::int64_t(x) + width <= right && std::int64_t(y) + height <= bottom &&
            right - left <= std::int64_t(width) + 3 * Margin && bottom - top <= std::int64_t(height) + 3 * Margin;
    }

public:
    static constexpr int Minimum = 256;
    void Reset() noexcept { size = 0; }
    void ForgetCamera() noexcept { cameraWorld = 0; Reset(); }

    template<class Project>
    auto Resolve(const ObjectCamera& input, Project&& project) noexcept
    {
        const auto current = ECS::WorldLifetime();
        if (cameraWorld != current || camera != input) {
            const auto rect = project();
            bounds = {rect.X, rect.Y, rect.Width, rect.Height};
            camera = input;
            cameraWorld = current;
        }
        using Rect = decltype(project());
        return Rect{bounds.x, bounds.y, bounds.width, bounds.height};
    }
    bool Matches(int count) const noexcept { return count == size; }
    bool Active() const noexcept { return size != 0; }
    bool Populated() const noexcept { return Active() && populated; }

    // A nested render may visit a different camera, yet leave exactly
    // the same number of slots. Its mask cannot be used by the outer walk.
    struct DrawScope {
        GroundView& owner;
        bool nested;
        explicit DrawScope(GroundView& view) noexcept : owner(view), nested(view.drawing)
        {
            owner.drawing = true;
            if (nested) owner.Reset();
        }
        DrawScope(const DrawScope&) = delete;
        ~DrawScope()
        {
            if (nested) owner.Reset();
            owner.drawing = nested;
        }
    };

    // Refill lazily in the normal draw walk. A camera jump, load or lost
    // correspondence never needs an extra walk through the object list.
    bool Begin(int count, int x, int y, int width, int height) noexcept
    {
        if (count < Minimum || count > Capacity || width <= 0 || height <= 0) {
            Reset();
            return false;
        }
        // Pixel-to-world rounding may vary by a few leptons during a pan.
        // Containment is sufficient for correctness. Refresh on a substantial
        // shrink as well to avoid keeping a large candidate set after zoom.
        viewport = {x, y, width, height};
        const auto current = ECS::WorldLifetime();
        if (lifetime == current && size == count && Covers(x, y, width, height)) return false;
        lifetime = current;
        size = count;
        populated = false;
        left = std::int64_t(x) - Margin;
        top = std::int64_t(y) - Margin;
        right = std::int64_t(x) + width + Margin;
        bottom = std::int64_t(y) + height + Margin;
        outside.Clear(size);
        // No table clearing per camera change. Never match a wrapped stamp.
        if (reentry && !++reentry->epoch) reentry.reset();
        attempted = false;
        return true;
    }

    bool Contains(int x, int y) const noexcept
    {
        return x >= left && x < right && y >= top && y < bottom;
    }

    // The layer is only partially sorted. Classify each distant actor
    // independently, stopping at the first live slot on either edge. No
    // assumption is made about the middle, even if both ends were outside.
    template<class View, class More, class Position>
    bool Prepare(int count, const ObjectCamera& input, View&& project, More&& more, Position&& sample) noexcept
    {
        if (drawing || count < Minimum || count > Capacity) return false;
        if (Matches(count) && lifetime == cameraWorld && cameraWorld == ECS::WorldLifetime() &&
            camera == input && Covers(bounds.x, bounds.y, bounds.width, bounds.height)) return false;
        if (!more()) return false;
        const auto rect = Resolve(input, project);
        if (!Begin(count, rect.X, rect.Y, rect.Width, rect.Height)) return false;
        int first = 0, end = count;
        bool reverse = false;
        for (int visited = 0; first < end; ++visited) {
            // Share the same budget across the turn. Never re-read the
            // slot that stopped the forward walk or cross it in reverse.
            if (visited && !(visited % Bits) && !more()) break;
            const int i = reverse ? --end : first++;
            int x{}, y{}, id{};
            if (!sample(i, x, y, id) || Contains(x, y)) {
                if (reverse) break;
                reverse = true;
            } else Exclude(i, id);
        }
        return true;
    }

    // All excluded positions are outside [left,right) x [top,bottom).
    // A step into the travel margin can shrink this certificate without
    // changing a single slot. Use the axis with more room at corners.
    // Entering the viewport reopens only a proven slot. Stale or ambiguous
    // hints resume the native walk, without a second pass to find an object.
    template<class SameSlot>
    void Move(int x, int y, int newX, int newY, int id, SameSlot&& same) noexcept
    {
        if (!Populated() || Contains(x, y) || !Contains(newX, newY)) return;
        const auto dx = std::int64_t(newX) - viewport.x;
        const auto dy = std::int64_t(newY) - viewport.y;
        const auto gapX = (std::max)(-1 - dx, dx - viewport.width);
        const auto gapY = (std::max)(-1 - dy, dy - viewport.height);
        if (gapX >= 0 && gapX >= gapY) {
            if (dx < 0) left = std::int64_t(newX) + 1;
            else right = newX;
        } else if (gapY >= 0) {
            if (dy < 0) top = std::int64_t(newY) + 1;
            else bottom = newY;
        } else {
            if (reentry && id > 0 && lifetime == ECS::WorldLifetime()) {
                auto& hint = reentry->At(id);
                if (hint.epoch == reentry->epoch && unsigned(hint.slot) < unsigned(size) &&
                    outside.Excluded(hint.slot) && same(hint.slot, size)) {
                    outside.Include(hint.slot);
                    hint = {};
                    return;
                }
            }
            Reset();
        }
    }

    void Move(int x, int y, int newX, int newY) noexcept
    {
        Move(x, y, newX, newY, 0, [](int, int) { return false; });
    }

    void Exclude(int i, int id = 0) noexcept
    {
        // Allocate only on a keyed ECS exclusion, never in a position write.
        if (id > 0) {
            if (!reentry && !attempted) {
                attempted = true;
                reentry.reset(new (std::nothrow) Reentry);
            }
            if (reentry) reentry->Remember(id, i);
        }
        outside.Exclude(i);
        populated = true;
    }

    int Next(int i) const noexcept { return outside.Next(i, size); }
    void SwapAdjacent(int i) noexcept { outside.SwapAdjacent(i); }

    void Insert(int i, int oldSize) noexcept
    {
        if (!Active()) return;
        if (oldSize != size || size == Capacity || i < 0 || i > size) return Reset();
        if (populated || size % Bits == 0) outside.Insert(populated ? i : size, size);
        ++size;
    }

    void Erase(int i, int oldSize) noexcept
    {
        if (!Active()) return;
        if (oldSize != size || i < 0 || i >= size) return Reset();
        if (populated) outside.Erase(i, size);
        --size;
    }
};

inline thread_local GroundView groundView;
} // namespace YR::Display
