// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "pixel_color.h"
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <new>
#include <span>
#include <vector>

struct ID3D11ShaderResourceView;

namespace YR::Display {

// Effective local rendering mode after INI selection and device/output checks.
// Display changes can temporarily disable it. Never part of the simulation.
inline std::atomic_bool requestRgb888{false};

// A side table for the queued and published command streams. The existing
// vector of 565 values remains the sole owner of the compatible table. A
// captured prefix may be shorter (a missing converter or a failed allocation).
// It is eligible again only after rollback removes the incomplete suffix.
class SceneColors888 {
  public:
    enum class Role { Legacy, Shades, Palette, Emission, Hud };

    // Capture at the same offset as a successful Store_Table. The palette
    // belongs to a converter which may retint or disappear before the draw.
    void Capture(std::span<const unsigned> packed, unsigned offset, Role role,
                 std::span<const BGRA8> colors = {}) noexcept
    {
        if (role == Role::Legacy || offset != rgb.size() || offset >= packed.size()) return;
        const auto count = packed.size() - offset;
        if (count % 256 || count > 256 * 256) return;
        Range range{};
        if (role == Role::Shades) {
            if (count != 256) return;
            // The shader uses 8-bit alpha as an offset into this row.
            // Validate all possible addresses once, never per scene pixel.
            for (auto shade : packed.subspan(offset)) {
                if ((shade & 255u) || shade > 0xff00u) return;
                range.required = (std::max)(range.required, shade + 256u);
            }
        } else if (role != Role::Emission || !colors.empty()) {
            if (colors.size() != count && (role != Role::Hud || !colors.empty())) return;
            range.available = static_cast<unsigned>(count);
        }
        if (!Resize(packed.size())) return;
        if (range.available) {
            if (!colors.empty()) std::memcpy(rgb.data() + offset, colors.data(), colors.size_bytes());
            else PromoteHud(packed, offset);
        }
        ranges[offset / 256] = range;
        Seal(packed);
    }

    // Compare only the foreground that Publish would otherwise copy. The
    // published side can have a separate HUD suffix. Equal pixels alone do
    // not prove equal shade/palette coverage after a role change.
    bool SameForeground(const SceneColors888& source, std::size_t begin) const noexcept
    {
        const auto end = source.rgb.size();
        if (!revision || !source.revision || begin >= end || end > rgb.size() || ((begin | end) & 255u))
            return false;
        return !std::memcmp(ranges.data() + begin / 256, source.ranges.data() + begin / 256,
                    (end - begin) / 256 * sizeof(Range)) &&
            !std::memcmp(rgb.data() + begin, source.rgb.data() + begin, (end - begin) * sizeof(BGRA8));
    }

    // Called alongside the existing suffix copy. A retained terrain stream
    // identifies immutable entries. Publication never borrows the live bank.
    void Publish(std::span<const unsigned> packed, const SceneColors888& source, std::size_t keep) noexcept
    {
        if (!source.revision || source.rgb.size() != packed.size()) {
            Reset();
            return;
        }
        if (keep > rgb.size() || keep > packed.size() || keep % 256) keep = 0;
        if (!Resize(packed.size())) {
            Reset();
            return;
        }
        if (keep != packed.size()) {
            std::memcpy(rgb.data() + keep, source.rgb.data() + keep, (packed.size() - keep) * sizeof(BGRA8));
            std::memcpy(ranges.data() + keep / 256, source.ranges.data() + keep / 256,
                        (packed.size() - keep) / 256 * sizeof(Range));
        }
        pairedCount = packed.size();
        identity = packed.data();
        revision = source.revision;
    }

    // Explicitly opt into a command-only batch. No empty/missing palette may
    // claim provenance for a nonempty legacy table through this entry point.
    bool BindBase(std::span<const unsigned> packed) noexcept
    {
        if (!packed.empty()) return false;
        Reset();
        Seal(packed);
        return true;
    }

    // Called once while copying each immutable HUD packet's existing table
    // suffix. Missing original colors deliberately keep its old displayed 565
    // colors. Never infer high world colors or rescan unrelated converters.
    void AppendHud(std::span<const unsigned> packed, std::size_t priorCount,
        std::span<const BGRA8> colors = {}) noexcept
    {
        if (!revision || priorCount != pairedCount || priorCount != rgb.size() || packed.size() < priorCount ||
            ((packed.size() | priorCount) & 255u)) return Reset();
        const auto count = packed.size() - priorCount;
        if (!colors.empty() && colors.size() != count) return Reset();
        if (!count) {
            identity = packed.data();
            return;
        }
        if (!Resize(packed.size())) return Reset();
        if (colors.empty()) PromoteHud(packed, priorCount);
        else std::memcpy(rgb.data() + priorCount, colors.data(), colors.size_bytes());
        // One record for each complete 256-entry HUD palette, including
        // fallbacks. Traversal is necessary only at publication of that suffix.
        for (auto i = priorCount / 256; i < ranges.size(); ++i) ranges[i] = {0, 256};
        Seal(packed);
    }

    // Compact using the already computed relocation plan. No allocation is
    // allowed after terrain packing commits. The caller finishes with Trim.
    void Relocate(std::size_t to, std::size_t from, std::size_t count) noexcept
    {
        if (to == from || rgb.empty()) return;
        if (to > from || from > rgb.size() || count > rgb.size() - from || ((from | to | count) & 255u)) {
            Reset();
            return;
        }
        std::memmove(rgb.data() + to, rgb.data() + from, count * sizeof(BGRA8));
        std::memmove(ranges.data() + to / 256, ranges.data() + from / 256, count / 256 * sizeof(Range));
        revision = 0;
    }

    void Trim(std::span<const unsigned> packed) noexcept
    {
        if (packed.empty() || packed.size() % 256) return Reset();
        if (packed.size() > rgb.size()) return;
        if (packed.size() == rgb.size() && revision) {
            pairedCount = packed.size();
            identity = packed.data(); // Rollback after a possible vector reallocation.
            return;
        }
        rgb.resize(packed.size());
        ranges.resize(packed.size() / 256);
        Seal(packed);
    }

    void Reset() noexcept
    {
        rgb.clear();
        ranges.clear();
        pairedCount = 0;
        identity = nullptr;
        revision = 0;
    }

    std::span<const BGRA8> Colors() const { return rgb; }
    std::size_t ReservedBytes() const noexcept
    {
        return rgb.capacity() * sizeof(BGRA8) + ranges.capacity() * sizeof(Range);
    }
    std::uint64_t Revision() const { return revision; }
    bool Matches(std::span<const unsigned> values) const
    {
        return revision && values.data() == identity && values.size() == pairedCount;
    }

    bool Covers(unsigned shade, unsigned palette) const
    {
        if (palette & 255u || palette >= rgb.size()) return false;
        if (shade == ~0u) return ranges[palette / 256].available >= 256;
        if (shade & 255u || shade >= rgb.size()) return false;
        const auto required = ranges[shade / 256].required;
        return required && ranges[palette / 256].available >= required;
    }

  private:
    struct Range {
        unsigned required{}, available{};
    };
    std::vector<BGRA8> rgb;
    std::vector<Range> ranges;
    std::size_t pairedCount{};
    const unsigned* identity{}; // Comparison only, never dereferenced.
    std::uint64_t revision{};
    static inline std::atomic<std::uint64_t> serial{};

    bool Resize(std::size_t count) noexcept
    {
        // Two terrain-history soft limits. Also bound uncommitted foreground
        // data. A failure leaves the last valid prefix usable by rollback.
        if (count > 8u * 1024 * 1024) return false;
        try {
            ranges.resize(count / 256);
            rgb.resize(count);
        } catch (const std::bad_alloc&) {
            ranges.resize(rgb.size() / 256);
            return false;
        }
        return true;
    }

    void PromoteHud(std::span<const unsigned> packed, std::size_t first) noexcept
    {
        // Existing HUD input is quantized. This bounded copy is the only
        // defensible fallback and runs alongside its table capture, not per pixel draw.
        for (auto i = first; i < packed.size(); ++i)
            rgb[i] = BGRA8::Pack(RGB8::Display565(static_cast<std::uint16_t>(packed[i])));
    }

    void Seal(std::span<const unsigned> packed) noexcept
    {
        pairedCount = packed.size();
        identity = packed.data();
        revision = serial.fetch_add(1, std::memory_order_relaxed) + 1;
    }
};

// The packed RGB565/Z view is always produced by the normal scene raster.
// A non-null additional view proves that the complete batch also produced
// BGRA8. Like the packed view it expires on the next render or device change.
enum class ColorStatus888 {
    Pending,
    Ready,
    MissingTable,
    UnsupportedBatch,
    Budget,
    Allocation,
    Shader,
    RenderFailed,
    Composite,
    Software
};
struct ColorOutput888 {
    static constexpr std::size_t DefaultBudget = 64u * 1024 * 1024;
    const SceneColors888& tables;
    std::size_t byteBudget; // Extra color, shadow, warp and palette GPU buffers.
    ColorStatus888 status = ColorStatus888::Pending;
    ID3D11ShaderResourceView* view{};
    std::size_t uploadedBytes{};
    unsigned rejectedMode = ~0u;
};
} // namespace YR::Display
