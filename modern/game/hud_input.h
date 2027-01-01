// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_capture.h"

namespace YR::Display {
// A chrono capture and a nested paint may enter the same sidebar draw.
// Only the owner of this tactical Begin can record into its input history.
class HudPaintScope {
    inline static thread_local BattleCapture::Stamp active{};
    BattleCapture::Stamp saved;
public:
    explicit HudPaintScope(BattleCapture::Stamp source) noexcept : saved(active) { active=source; }
    ~HudPaintScope() { active=saved; }
    HudPaintScope(const HudPaintScope&)=delete;
    HudPaintScope& operator=(const HudPaintScope&)=delete;
    static bool Current() noexcept
    {
        return active.world && active==battleCapture.Read() && battleCapture.Waiting();
    }
};

// A native gadget can receive a queued down after another paint. Remember
// its image independently of the keyboard ring and of a nested Get(). Only
// the actual button dispatch uses this value; hover and Alt+pin are immediate.
class NativeHudPress {
    inline static thread_local BattleCapture::Stamp fetched{}, active{};
    BattleCapture::Stamp saved;
public:
    static void Fetched(BattleCapture::Stamp image) noexcept { fetched=image; }
    explicit NativeHudPress(bool down) noexcept : saved(active)
    {
        active=down ? fetched : BattleCapture::Stamp{};
    }
    ~NativeHudPress() { active=saved; }
    NativeHudPress(const NativeHudPress&)=delete;
    NativeHudPress& operator=(const NativeHudPress&)=delete;
    static bool Includes(BattleCapture::Stamp since) noexcept
    {
        return !active.world || (active.world==since.world && since.revision<=active.revision);
    }
};

// Bind a *single* routed event across callbacks which can pump the window.
// A drag is different: it keeps its input transform across normal paints.
struct HudEvent {
    BattleCapture::InputStamp input = battleCapture.Input();
    BattleCapture::Stamp shown = battleCapture.PresentedPixels();
    bool Current() const noexcept
    {
        return battleCapture.Accepts(input) && battleCapture.PresentedPixels() == shown;
    }
};

// Game/window thread only. Publish a panel's value state through the exact
// same receipt as its world image. A visible image, a sealed raster and
// a producer can coexist. A rejected paint can overwrite only the producer.
// Missing draws are implicit empty panels, without a global panel registry.
template<class T>
class HudInputs {
    struct Bank {
        BattleCapture::Stamp pixels{};
        T value{};
    } banks[3];

    static BattleCapture::Stamp Visible() noexcept
    {
        // Hosts without a tactical window (including SDK clients) draw
        // synchronously. A real battle must wait for its first Present.
        return battleCapture.TracksHud() ? battleCapture.PresentedPixels() : battleCapture.Read();
    }
public:
    // Called in the panel's existing draw walk. Reuse vector capacity and
    // explicitly initialize the fields of the new layout before filling it.
    T& Begin() noexcept
    {
        const auto visible = Visible();
        const auto source = battleCapture.Read();
        const bool tracked = battleCapture.TracksHud();
        const bool recording = !tracked || (battleCapture.Waiting() && source != visible);
        // A pass boundary can acknowledge the preceding raster between two
        // visits to one panel. Keep just one bank per recording, even when
        // a lower slot has become available in the meantime.
        if (tracked && recording) {
            for (auto& bank : banks)
                if (bank.pixels == source) return bank.value;
        }
        // After Copy but before Present, the current stamp is the queued
        // picture. An auxiliary pass must protect it as well as the visible one.
        const auto pending = recording ? battleCapture.InFlightPixels() : source;
        const auto reserved = [&](const Bank& bank) {
            return tracked && bank.pixels.world && (bank.pixels == visible || bank.pixels == pending);
        };
        auto& next = banks[!reserved(banks[0]) ? 0 : !reserved(banks[1]) ? 1 : 2];
        next.pixels = recording ? source : BattleCapture::Stamp{};
        return next.value;
    }

    const T* Shown() const noexcept
    {
        if (!battleCapture.InputReady()) return nullptr;
        const auto visible = Visible();
        if (!visible.world) return nullptr;
        if (banks[0].pixels == visible) return &banks[0].value;
        if (banks[1].pixels == visible) return &banks[1].value;
        if (banks[2].pixels == visible) return &banks[2].value;
        return nullptr;
    }
    T* Shown() noexcept
    {
        return const_cast<T*>(static_cast<const HudInputs&>(*this).Shown());
    }
    void Reset() noexcept { banks[0].pixels = banks[1].pixels = banks[2].pixels = {}; }
};
} // namespace YR::Display
