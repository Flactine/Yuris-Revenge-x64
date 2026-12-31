// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "game/terrain_plan.h"
#include "game/gpu_sprite_batch.h"
#include "display/render_budget.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "dsurface.h"
#include "_surface.h"

class Tactical;

namespace YR::Display {

// The game thread owns exactly one open PAN -> BACKGROUND transaction.
// This also covers software rendering and frames without a TerrainPlan.
// Pointer values are identity checks only. Never restore a saved pointer.
class TerrainHandoff {
    struct Ring {
        const void* owner{};
        int offset{};
        unsigned scroll{};
        bool operator==(const Ring&) const noexcept = default;

        static Ring Read(const auto* ring) noexcept
        {
            return ring ? Ring{ring, ring->Ring_Offset(), ring->Get_Scroll()} : Ring{};
        }
    };
    const Tactical* camera{};
    TerrainStamp<Rect> stamp{};
    const Surface* tile{};
    const Surface* composite{};
    Ring depth{}, alpha{};
    bool valid{}, full{}, moved{}, gpu{};

public:
    bool Pending() const noexcept { return camera != nullptr; }

    void Publish(const Tactical& from, const TerrainStamp<Rect>& at, bool cleared, bool swapped) noexcept
    {
        camera = &from;
        stamp = at;
        tile = TileSurface;
        composite = CompositeSurface;
        depth = Ring::Read(DepthBuffer);
        alpha = Ring::Read(AlphaBuffer);
        valid = true;
        full = cleared;
        moved = swapped;
        gpu = renderBudget.useGPU;
    }

    // Only a complete match transfers the old pan. A late request for a
    // full redraw must also clear the rings if PAN did not do so already.
    bool Take(const Tactical& from, const TerrainStamp<Rect>& at, bool& redraw) noexcept
    {
        if (camera != &from || !valid || (redraw && !full) || stamp != at ||
            gpu != renderBudget.useGPU || tile != TileSurface || composite != CompositeSurface ||
            depth != Ring::Read(DepthBuffer) || alpha != Ring::Read(AlphaBuffer)) return false;
        camera = nullptr;
        redraw = full;
        return true;
    }

    void Invalidate() noexcept { valid = false; }
    void Forget(const Surface* surface) noexcept
    {
        if (Pending() && (surface == tile || surface == composite)) {
            valid = false;
            tile = composite = nullptr;
        }
    }
    void Forget_Rings() noexcept
    {
        valid = false;
        depth = alpha = {};
    }
    // Direct producers can finish the exact background copy without a
    // second Tactical::Render call. A clipped or unrelated blit cannot.
    void Copied(const Surface* src, const Surface* dst, const Rect& area) noexcept
    {
        if (Pending() && valid && tile == src && composite == dst && stamp.view == area)
            camera = nullptr;
    }

    // A replacement, dropped pass or invalidated plane needs a new full
    // background. Discard deferred copies before changing which surface
    // is the tile. Keep the physical ring origins: the full clear rewrites
    // every logical sample without a second pan or an inverse pixel copy.
    void Abandon(const Tactical& from, const TerrainStamp<Rect>& at) noexcept
    {
        Discard_Battlefield_Frame();
        const bool undo = camera == &from && moved && stamp.audience.world == at.audience.world;
        camera = nullptr;
        if (!undo) return;
        if (tile && tile == TileSurface && composite == CompositeSurface) {
            const bool active = LogicalSurface == CompositeSurface;
            Surface* old = CompositeSurface;
            CompositeSurface = static_cast<DSurface*>(TileSurface);
            TileSurface = old;
            if (active) LogicalSurface = CompositeSurface;
        }
        const auto dy = unsigned(stamp.previousY) - unsigned(stamp.y);
        if (DepthBuffer && depth.owner == DepthBuffer && depth.scroll == DepthBuffer->Get_Scroll())
            DepthBuffer->Set_Scroll(static_cast<unsigned short>(depth.scroll - dy));
        if (AlphaBuffer && alpha.owner == AlphaBuffer && alpha.scroll == AlphaBuffer->Get_Scroll())
            AlphaBuffer->Set_Scroll(int(alpha.scroll - dy));
    }
};

inline thread_local TerrainHandoff terrainHandoff;
} // namespace YR::Display
