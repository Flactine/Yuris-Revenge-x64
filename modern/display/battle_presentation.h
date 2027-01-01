// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <cstdint>

namespace YR::Display {

// The logical HUD stays at its native size. The command bar follows the
// source world's last row and the right sidebar follows the wider world.
struct BattlePresentation {
    SIZE source{};
    SIZE logical{};
    RECT sourceWorld{};
    RECT logicalWorld{};
    // Total overflow per axis when the centered view is larger than the map.
    SIZE outside{};
    // Local source rectangle sampled during a zoom. Empty means the full world.
    RECT crop{};
    // Logical pixels hidden at the left and replaced by trim at the right.
    UINT shift{}, panelWidth{}, panelHeight{};
    UINT drawerWidth{}, radarLift{};
    bool smoothDownscale{};
    RECT image{}; // Local letterbox destination. Empty uses the entire logical world.

    POINT shake{}; // Logical displacement of the world, never part of input mapping.

    bool Matches(UINT width, UINT height) const noexcept
    {
        return source.cx > 0 && source.cy > 0 && UINT(source.cx) == width && UINT(source.cy) == height;
    }

    LONG Right_Sidebar_Offset() const noexcept
    {
        return sourceWorld.right > logicalWorld.right ? sourceWorld.right - logicalWorld.right : 0;
    }
};

// Published and consumed on the window thread. Retained redraws use the
// same transform, but stale dimensions cannot remap another surface.
inline thread_local BattlePresentation battlePresentation{};

// Native 100% views normally have no camera layout. Keep their temporary
// draw transform separate so shake cannot enable the zoom HUD or remap input.
inline thread_local BattlePresentation nativeShake{};

inline const BattlePresentation& Frame_Layout() noexcept
{
    return nativeShake.source.cx ? nativeShake : battlePresentation;
}

inline void Clear_Battle_Shake() noexcept
{
    nativeShake.source.cx = 0;
    battlePresentation.shake = {};
}

inline bool Set_Battle_Shake(SIZE source, RECT world, POINT offset) noexcept
{
    Clear_Battle_Shake();
    if ((!offset.x && !offset.y) || source.cx <= 0 || source.cy <= 0) return false;
    if (battlePresentation.source.cx) {
        if (!battlePresentation.Matches(source.cx, source.cy)) return false;
        battlePresentation.shake = offset;
    } else {
        if (world.left < 0 || world.top < 0 || world.right <= world.left || world.bottom <= world.top ||
            world.right > source.cx || world.bottom > source.cy) return false;
        nativeShake = {source, source, world, world};
        nativeShake.shake = offset;
    }
    return true;
}

struct BattleHud {
    struct Layer {
        const unsigned short* data;
        UINT pitch;
        RECT bounds;
        std::uint64_t revision;
        UINT backdropOpacity; // Optional black backing for RGB565 text. Percentage.
        UINT opacity = 1000; // Keyed foreground opacity in thousandths.
        float backdropBlur{}; // Tooltip only, in logical pixels (0..64).
        UINT backdropRGB{}; // Tooltip tint in 0xRRGGBB, beneath keyed text.
        UINT cornerRadius{}, border565{}; // Optional tooltip outline in logical pixels.
        // Vector tooltips append coverage after each RGB565 row. Other HUD
        // layers retain their ordinary keyed layout and upload size.
        bool glyphCoverage{};
        UINT inkRGB{};
        UINT RowWidth() const noexcept { return UINT(bounds.right - bounds.left) * (glyphCoverage ? 2u : 1u); }
    };
    static constexpr unsigned PerformanceSlot = 1;
    static constexpr unsigned DrawerSlot = 4;
    static constexpr unsigned RadarSlot = 5;
    static constexpr unsigned TooltipSlot = 10;
    // An observer replay can show production cards and the transport
    // simultaneously. Neither may replace the other's layer or dirty bit.
    static constexpr unsigned ProductionSlot = TooltipSlot + 1;
    static constexpr unsigned ReplaySlot = ProductionSlot + 1;
    static constexpr unsigned CinemaTopSlot = ReplaySlot + 1;
    static constexpr unsigned CinemaBottomSlot = CinemaTopSlot + 1;
    static constexpr unsigned CinemaPanelSlot = CinemaBottomSlot + 1;
    static constexpr unsigned SubtitleSlot = CinemaPanelSlot + 1;
    static constexpr unsigned BriefSlot = SubtitleSlot + 1;
    static constexpr unsigned ProtocolSlot = BriefSlot + 1;
    static constexpr unsigned MissionSlot = ProtocolSlot + 1;
    static constexpr unsigned BalanceSlot = MissionSlot + 1;
    static constexpr unsigned SidebarBalanceSlot = BalanceSlot + 1;
    static constexpr unsigned UpgradeSlot = SidebarBalanceSlot + 1;
    static constexpr unsigned ControlSlot = UpgradeSlot + 1;
    static constexpr unsigned LightingSlot = ControlSlot + 1;
    static constexpr unsigned UniqueSlot = LightingSlot + 1;
    static constexpr unsigned PlatformSlot = UniqueSlot + 1;
    static constexpr unsigned PlatformSubSlot = PlatformSlot + 1;
    static constexpr unsigned ObserverSlot = PlatformSubSlot + 1;
    // Presented separately above native dialogs, never copied into the world.
    static constexpr unsigned TutorialSlot = ObserverSlot + 1;
    static constexpr unsigned CollectionSlot = TutorialSlot + 1;
    static constexpr unsigned Capacity = CollectionSlot + 1;
    static_assert(Capacity <= 32);
    Layer layers[Capacity]{};
    unsigned mask{};
    // Native diagnostic overlays must not activate zoom or remap input.
    SIZE native{};
    SIZE Logical() const noexcept { return battlePresentation.source.cx ? battlePresentation.logical : native; }
    bool MatchesNative(UINT w, UINT h) const noexcept
    {
        return !battlePresentation.source.cx && native.cx > 0 && native.cy > 0 &&
            UINT(native.cx) == w && UINT(native.cy) == h;
    }
};
inline thread_local BattleHud battleHud{};

inline void Clear_Battle_Hud() noexcept
{
    battleHud = {};
}

// Caller retains each RGB565 rectangle until replaced or cleared. Re-publish
// after changing content, even if the storage was reused.
inline void Set_Battle_Hud(const unsigned short* data, int pitchBytes, RECT bounds, unsigned slot = 0,
    UINT backdropOpacity = 0) noexcept
{
    if (slot >= BattleHud::Capacity) return;
    const SIZE size = slot == BattleHud::ObserverSlot ||
        slot == BattleHud::LightingSlot || slot == BattleHud::PerformanceSlot ||
        slot == BattleHud::SidebarBalanceSlot || slot == BattleHud::CollectionSlot || slot == BattleHud::TooltipSlot
        ? battleHud.Logical() : battlePresentation.logical;
    if (!data || bounds.left < 0 || bounds.top < 0 || bounds.right <= bounds.left ||
        bounds.bottom <= bounds.top || bounds.right > size.cx ||
        bounds.bottom > size.cy || pitchBytes / 2 < bounds.right - bounds.left) {
        battleHud.layers[slot] = {};
        battleHud.mask &= ~(1u << slot);
        return;
    }
    static thread_local std::uint64_t revision = 0;
    battleHud.layers[slot] = {data, UINT(pitchBytes), bounds, ++revision, backdropOpacity > 100 ? 100 : backdropOpacity};
    battleHud.mask |= 1u << slot;
}

inline void Set_Battle_Presentation(const BattlePresentation& layout = {}) noexcept
{
    Clear_Battle_Shake();
    Clear_Battle_Hud();
    const auto& s = layout.sourceWorld;
    const auto& d = layout.logicalWorld;
    const auto& c = layout.crop;
    const bool validCrop = (!c.left && !c.top && !c.right && !c.bottom) ||
        (c.left >= 0 && c.top >= 0 && c.right > c.left && c.bottom > c.top &&
            c.right <= s.right - s.left && c.bottom <= s.bottom - s.top);
    const bool valid = validCrop && s.left == d.left && s.top == d.top && d.left >= 0 && d.top >= 0 &&
        d.right > d.left && d.bottom > d.top && s.right > s.left && s.bottom > s.top &&
        d.right <= layout.logical.cx && d.bottom <= layout.logical.cy &&
        layout.logical.cx <= layout.source.cx && layout.logical.cy <= layout.source.cy &&
        s.right <= layout.source.cx - (layout.logical.cx - d.right) &&
        s.bottom <= layout.source.cy - (layout.logical.cy - d.bottom);
    battlePresentation = valid ? layout : BattlePresentation{};
}

} // namespace YR::Display
