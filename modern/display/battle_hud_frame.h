// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_presentation.h"
#include "bloom_settings.h"
#include <bit>
#include <cstring>
#include <memory>
#include <new>

namespace YR::Display {
struct ScenePresentation {
    BattlePresentation layout{};
    BloomSettings bloom{};
    bool rgb888{};
};

// One-shot claim on an installed raster. Neither the views nor their
// immutable composition settings leave the presenter. A worker result can
// be collected just before Draw_Then_Present, a sync result inside it.
struct PendingSceneComposition {
    std::uint64_t device{}, serial{};
    explicit operator bool() const noexcept { return device && serial; }
};

// Resolve the pipeline once, before device creation. Explicit stage switches
// still allow the original synchronous and intermediate diagnostic paths.
struct BattlePipeline {
    bool sealed, deferred, overlap, crossTick, doubleFrame;

    static BattlePipeline Read() noexcept
    {
        const auto setting = [](const char* name) {
            char value[2]{};
            const auto length = GetEnvironmentVariableA(name, value, sizeof value);
            return length == 0 ? -1 : int(length == 1 && value[0] == '1');
        };
        const int seal = setting("YR_X64_SEALED_FRAME");
        const int defer = setting("YR_X64_DEFER_PRESENT");
        const int parallel = setting("YR_X64_FRAME_OVERLAP");
        const int carry = setting("YR_X64_CROSS_TICK");
        const int record = setting("YR_X64_DOUBLE_FRAME");
        const bool automatic = record == 1 ||
            (record < 0 && seal < 0 && defer < 0 && parallel < 0 && carry < 0);
        const auto on = [automatic](int stage) { return stage < 0 ? automatic : stage == 1; };
        const bool raster = on(seal) && on(defer) && on(parallel);
        const bool cross = raster && on(carry);
        return {on(seal), on(defer), raster, cross, cross && on(record)};
    }
};

inline const BattlePipeline& Battle_Pipeline() noexcept
{
    static const auto pipeline = BattlePipeline::Read();
    return pipeline;
}

inline bool UseSealedFrame() noexcept { return Battle_Pipeline().sealed; }

// Includes the final, logical-resolution layers rendered after the world.
// Texture revisions identify pixel content only. Opacity, backdrop and crop
// can change independently, notably during subtitles and sidebar transitions.
struct BattleHudView {
    const BattleHud::Layer* layers{};
    unsigned mask{};
    SIZE logical{};
    UINT drawerWidth{}, radarLift{};

    static BattleHudView Current() noexcept
    {
        return {battleHud.layers, battleHud.mask, battleHud.Logical(),
            battlePresentation.drawerWidth, battlePresentation.radarLift};
    }
};

// Cinematic bars first. Sidebar balances cover the drawer and radar but
// remain below tooltips. Only visit published layers, in the same order on
// both presenters.
class BattleHudOrder {
    static constexpr int first = BattleHud::CinemaTopSlot;
    static constexpr unsigned balance = 1u << BattleHud::SidebarBalanceSlot;
    static constexpr int radar = 32 - first + BattleHud::RadarSlot;
    unsigned mask;
    static constexpr unsigned collection = 1u << BattleHud::CollectionSlot;
    unsigned sidebar;
public:
    explicit BattleHudOrder(unsigned bits) noexcept
        : mask(std::rotr(bits & ~(balance | collection), first)), sidebar(bits & (balance | collection)) {}
    explicit operator bool() const noexcept { return mask || sidebar; }
    unsigned Next() noexcept
    {
        const int bit = std::countr_zero(mask);
        if (sidebar && bit > radar) {
            // Publish the flyout over the drawer and its balances, below tooltip text.
            const int slot = std::countr_zero(sidebar);
            sidebar &= sidebar - 1;
            return slot;
        }
        mask &= mask - 1;
        return (bit + first) % 32u;
    }
};

class BattleHudFrame {
    struct Image {
        std::unique_ptr<unsigned short[]> pixels;
        std::size_t bytes{};
    };
    Image images[BattleHud::Capacity];
    BattleHud::Layer layers[BattleHud::Capacity]{};
    BattleHudView view{};
    std::size_t allocated{}, copied{};

    bool Fail() noexcept { Reset(); return false; }
    void Release(unsigned mask) noexcept
    {
        // Only layers disappearing from the published mask own obsolete storage.
        while (mask) {
            const auto index = std::countr_zero(mask);
            mask &= mask - 1;
            allocated -= images[index].bytes;
            images[index] = {};
            layers[index] = {};
        }
    }
public:
    static constexpr std::size_t MaxBytes = 16u * 1024 * 1024;
    BattleHudFrame() = default;
    BattleHudFrame(const BattleHudFrame&) = delete;
    BattleHudFrame& operator=(const BattleHudFrame&) = delete;
    const BattleHudView& View() const noexcept { return view; }
    std::size_t CopiedBytes() const noexcept { return copied; }
    std::size_t AllocatedBytes() const noexcept { return allocated; }
    void Reset() noexcept
    {
        Release(view.mask);
        view = {};
        copied = 0;
    }

    // One pass over enabled bits at publication. No read of a prior source
    // pointer, no full-screen copy and no per-frame allocation for stable sizes.
    bool Capture(const BattleHudView& source, std::size_t budget = MaxBytes) noexcept
    {
        constexpr unsigned valid = ~0u >> (32 - BattleHud::Capacity);
        if (!source.mask) { Reset(); return true; }
        if (!source.layers || (source.mask & ~valid) || source.logical.cx <= 0 || source.logical.cy <= 0)
            return Fail();
        Release(view.mask & ~source.mask);
        if (budget > MaxBytes || allocated > budget) return Fail();
        view = source;
        view.layers = layers;
        copied = 0;
        unsigned active = source.mask;
        while (active) {
            const auto index = std::countr_zero(active);
            active &= active - 1;
            const auto& layer = source.layers[index];
            const auto& r = layer.bounds;
            if (!layer.data || !layer.revision || r.left < 0 || r.top < 0 ||
                r.right <= r.left || r.bottom <= r.top ||
                r.right > source.logical.cx || r.bottom > source.logical.cy) return Fail();
            const auto row = std::size_t(layer.RowWidth()) * sizeof(unsigned short);
            const auto height = std::size_t(r.bottom - r.top);
            auto& image = images[index];
            // Count even the old layers we have not reached yet. A resize
            // may otherwise temporarily hold almost two complete HUDs.
            if (row > layer.pitch || row > (budget - allocated + image.bytes) / height) return Fail();
            const auto bytes = row * height;
            auto& saved = layers[index];
            if (saved.revision != layer.revision || saved.pitch != row || image.bytes != bytes) {
                if (image.bytes != bytes) {
                    allocated -= image.bytes;
                    image = {};
                    image.pixels.reset(new (std::nothrow) unsigned short[bytes / sizeof(unsigned short)]);
                    if (!image.pixels) return Fail();
                    allocated += bytes;
                    image.bytes = bytes;
                }
                auto* dest = reinterpret_cast<unsigned char*>(image.pixels.get());
                const auto* src = reinterpret_cast<const unsigned char*>(layer.data);
                if (row == layer.pitch) std::memcpy(dest, src, bytes);
                else {
                    // Padded rows may start in a larger surface. Copy only the
                    // published rectangle, never a neighbour's pixels or pitch.
                    for (std::size_t y = 0; y < height; ++y)
                        std::memcpy(dest + y * row, src + y * layer.pitch, row);
                }
                copied += bytes;
            }
            saved = layer;
            saved.data = image.pixels.get();
            saved.pitch = UINT(row);
        }
        return true;
    }
};
}
