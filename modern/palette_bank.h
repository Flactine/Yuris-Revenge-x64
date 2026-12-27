// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "palette_tint.h"
#include "palette.h"
#include <array>
#include <bitset>
#include <map>
#include <memory>

namespace YR::Display {

// Opt-in, single render-thread lifetime. Start before constructing converters.
// No extra fields in ConvertClass or legacy tables. A miss always means that
// the caller must retain the original rendering path for the whole operation.
class PaletteBank888 {
public:
    struct View {
        std::span<const BGRA8> pixels;
        std::uint64_t revision{};
    };
    struct Stats {
        std::size_t tableBytes{}, peakTableBytes{}, live{}, rowsBuilt{}, failures{};
    };

    explicit PaletteBank888(std::size_t tableBudget);
    ~PaletteBank888();
    PaletteBank888(const PaletteBank888&) = delete;
    PaletteBank888& operator=(const PaletteBank888&) = delete;
    static PaletteBank888* Active() noexcept { return active; }

    // Converter events. Never retain an external palette, mask or object.
    void Register(const unsigned short* first, int levels, const PaletteClass& palette, bool quick);
    void Retint(const unsigned short* first, const PaletteClass& palette, const bool* mask, LightRamp ramp);
    void Invalidate(const unsigned short* first);
    void Forget(const unsigned short* first);

    // Mutable color ranges in a flat (single, unlit row) converter.
    // Save and restore the actual RGB source, never a 565 reconstruction.
    bool ReadFlat(const unsigned short* first, unsigned index, std::span<RGBClass> colors) const;
    void PatchFlat(const unsigned short* first, unsigned index, std::span<const RGBClass> colors);

    // Accept only complete rows from the same live translator. The returned
    // data is borrowed until patch, retint, invalidation or teardown.
    // A deferred draw must copy it into its own packet before returning.
    View Lookup(const void* first, std::size_t entries);
    const Stats& Counters() const { return stats; }

private:
    struct Table {
        PaletteClass source;
        std::array<bool, 256> mask;
        std::array<BGRA8, 256> bloom;
        LightRamp ramp{};
        std::unique_ptr<BGRA8[]> pixels;
        std::bitset<256> ready;
        std::uint64_t revision{};
        int levels{}, rowsReady{};
        bool initialized{};
    };
    static thread_local PaletteBank888* active;
    static thread_local std::uint64_t revision;
    std::size_t budget;
    // One range per live table, including its neutral and Bloom slices.
    std::map<std::uintptr_t, Table> tables;
    Stats stats;
};
} // namespace YR::Display
