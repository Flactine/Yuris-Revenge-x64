// SPDX-License-Identifier: GPL-3.0-or-later
#include "palette_bank.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <stdexcept>

namespace YR::Display {

static_assert(PaletteClass::COLOR_COUNT == 256);
constexpr std::size_t RowBytes = 256 * sizeof(BGRA8);
constexpr std::size_t LegacyRowBytes = 256 * sizeof(unsigned short);
thread_local PaletteBank888* PaletteBank888::active;
thread_local std::uint64_t PaletteBank888::revision;

PaletteBank888::PaletteBank888(std::size_t tableBudget) : budget(tableBudget)
{
    if (active) throw std::logic_error("Palette bank already active on this thread");
    active = this;
}

PaletteBank888::~PaletteBank888()
{
    active = nullptr;
}

void PaletteBank888::Register(const unsigned short* first, int levels, const PaletteClass& palette, bool quick)
{
    Forget(first);
    // The existing shade index uses its high byte for a 0..255 row.
    if (!first || levels < 1 || levels > 256 || budget - stats.tableBytes < RowBytes) {
        ++stats.failures;
        return;
    }
    try {
        auto& t = tables.try_emplace(reinterpret_cast<std::uintptr_t>(first)).first->second;
        t.levels = levels;
        t.initialized = !quick;
        t.source = palette;
        // Bloom always uses the original neutral colors, even if the caller
        // edits its art palette in place before applying a later tint.
        RemapRow888(palette, t.bloom, 0, 1);
        t.revision = ++revision;
        ++stats.live;
        ++stats.rowsBuilt;
        stats.tableBytes += RowBytes;
        stats.peakTableBytes = (std::max)(stats.peakTableBytes, stats.tableBytes);
    } catch (const std::bad_alloc&) {
        ++stats.failures;
    }
}

void PaletteBank888::Retint(const unsigned short* first, const PaletteClass& palette,
    const bool* mask, LightRamp ramp)
{
    const auto it = tables.find(reinterpret_cast<std::uintptr_t>(first));
    if (it == tables.end()) return;
    auto& t = it->second;
    if (!mask || ramp.levels != t.levels) {
        Forget(first);
        ++stats.failures;
        return;
    }
    t.source = palette;
    std::memcpy(t.mask.data(), mask, 256 * sizeof(bool));
    t.ramp = ramp;
    t.initialized = true;
    t.ready.reset();
    t.rowsReady = 0;
    t.revision = ++revision;
}

void PaletteBank888::Invalidate(const unsigned short* first)
{
    const auto it = tables.find(reinterpret_cast<std::uintptr_t>(first));
    if (it == tables.end()) return;
    it->second.ready.reset();
    it->second.rowsReady = 0;
    it->second.revision = ++revision;
}

void PaletteBank888::Forget(const unsigned short* first)
{
    const auto it = tables.find(reinterpret_cast<std::uintptr_t>(first));
    if (it == tables.end()) return;
    stats.tableBytes -= (1 + (it->second.pixels ? it->second.levels : 0)) * RowBytes;
    --stats.live;
    tables.erase(it);
}

bool PaletteBank888::ReadFlat(const unsigned short* first, unsigned index, std::span<RGBClass> colors) const
{
    const auto it = tables.find(reinterpret_cast<std::uintptr_t>(first));
    if (it == tables.end() || index >= 256 || colors.empty() || colors.size() > 256 - index) return false;
    const auto& t = it->second;
    if (!t.initialized || t.levels != 1 || t.ramp.levels) return false;
    std::memcpy(colors.data(), &t.source[index], colors.size_bytes());
    return true;
}

void PaletteBank888::PatchFlat(const unsigned short* first, unsigned index, std::span<const RGBClass> colors)
{
    const auto it = tables.find(reinterpret_cast<std::uintptr_t>(first));
    if (it == tables.end() || colors.empty()) return;
    auto& t = it->second;
    if (!t.initialized || t.levels != 1 || t.ramp.levels || index >= 256 || colors.size() > 256 - index) {
        // Never keep a possibly stale table if the legacy writer is not a flat converter.
        Forget(first);
        ++stats.failures;
        return;
    }
    if (!std::memcmp(&t.source[index], colors.data(), colors.size_bytes())) return;
    std::memcpy(&t.source[index], colors.data(), colors.size_bytes());
    if (t.ready[0]) {
        // Update the eight changed cursor entries only. Bloom stays neutral.
        for (const auto& c : colors) {
            t.pixels[index++] = BGRA8::Pack({std::uint8_t(c.Get_Red()), std::uint8_t(c.Get_Green()),
                std::uint8_t(c.Get_Blue())});
        }
    }
    t.revision = ++revision;
}

PaletteBank888::View PaletteBank888::Lookup(const void* first, std::size_t entries)
{
    if (!first || !entries || entries % 256) return {};
    const auto address = reinterpret_cast<std::uintptr_t>(first);
    auto it = tables.upper_bound(address);
    if (it == tables.begin()) return {};
    --it;
    auto& t = it->second;
    const auto offset = address - it->first;
    if (offset % LegacyRowBytes) return {};
    const auto begin = offset / LegacyRowBytes;
    const auto rows = entries / 256;
    const auto levels = std::size_t(t.levels);
    if (begin == levels && rows == 1) return {t.bloom, t.revision};
    if (!t.initialized || begin >= levels || rows > levels - begin) return {};

    if (!t.pixels) {
        const auto bytes = levels * RowBytes;
        if (bytes <= budget - stats.tableBytes)
            t.pixels.reset(new (std::nothrow) BGRA8[levels * 256]);
        if (!t.pixels) {
            ++stats.failures;
            return {};
        }
        stats.tableBytes += bytes;
        stats.peakTableBytes = (std::max)(stats.peakTableBytes, stats.tableBytes);
    }

    const View result{{t.pixels.get() + 256 * begin, entries}, t.revision};
    if (t.rowsReady == t.levels || (rows == 1 && t.ready[begin])) return result;
    for (std::size_t i = begin; i < begin + rows; ++i) {
        if (t.ready[i]) continue;
        std::span<BGRA8, 256> row{t.pixels.get() + 256 * i, 256};
        if (t.ramp.levels) {
            const auto f = t.ramp.At(int(i));
            TintRow888(t.source, row, f.red, f.green, f.blue, f.intensity, t.mask);
        } else {
            RemapRow888(t.source, row, int(i), t.levels);
        }
        t.ready.set(i);
        ++t.rowsReady;
        ++stats.rowsBuilt;
    }
    return result;
}
} // namespace YR::Display
