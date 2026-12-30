// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "fuse.h"
#include "game/extensions/yrpp_b_api.h"
#include "globals.h"

namespace YR::ECS {
// Fuse checks update the native proximity sample. Never query twice or
// query a terminal/exhausted step, even when the projectile is homing.
struct ProjectileFuse {
    FuseResultType result;
    bool detonate;

    template<class Check, class JumpJet>
    static ProjectileFuse Evaluate(bool finalStep, bool guidedOrFueled, bool forced,
                                   bool dropping, Check check, JumpJet jumpJet) {
        auto result = !finalStep && guidedOrFueled ? check() : FUSE_WAIT;
        if (result == FUSE_EXPLODE_FAR && jumpJet()) result = FUSE_EXPLODE_CLOSE;
        return {result, forced || (!dropping && result != FUSE_WAIT)};
    }

    void Decay(bool degenerate, int& strength) const {
        if (!detonate && degenerate && strength > 5) --strength;
    }
};

// Shared by the contact frame and the eventual explosion. A delayed shot
// re-reads the current target; no target or animation is held in this view.
struct ImpactAim {
    bool accurate;
    bool airburst;
    bool splits;
    bool straightInvisible;

    template<class Type>
    static ImpactAim Read(const Type& type, bool clipped) {
        return {!clipped && !type.IsInaccurate,type.IsAirburst,type.Splits,
            type.IsInvisible && !type.FlakScatter && !type.Splits};
    }
    bool CenterAllowed() const { return accurate && (!airburst || straightInvisible); }
    bool AdjustAllowed(bool electromagnetic) const {
        return accurate && ((!electromagnetic && !airburst && !splits) || straightInvisible);
    }

    template<class TargetPoint, class Speed>
    bool Snap(const Coord& contact, FuseResultType fuse, bool collided, TargetPoint targetPoint, Speed speed) const {
        if (!CenterAllowed()) return false;
        if (fuse == FUSE_EXPLODE_CLOSE) return true;
        if (!collided) return false;
        const Coord target = targetPoint();
        Coord midpoint = contact;
        midpoint.Z = (midpoint.Z + target.Z)/2;
        const int distance = midpoint.Distance_To(target)/3;
        return distance <= CELL_LEPTON/2 || distance <= speed()*2;
    }

    // The native distance for layer correction is measured from the live
    // projectile, even when the candidate point came from the fuse.
    template<class Center>
    void NearCenter(Coord& point, Center center) const {
        if (!CenterAllowed()) return;
        const Coord at = center();
        if (point.Distance_To(at) < 32) point = at;
    }
    template<class ReadFuse>
    static void RestoreFuse(Coord& point, bool forced, bool arcing, bool homing, ReadFuse readFuse) {
        if (forced || arcing || homing) return;
        const Coord destination = readFuse();
        if (destination != COORD_NONE) point = destination;
    }
    static bool InReach(bool airborne, int distance) { return distance < (airborne ? 128 : 42); }

    template<class ReadPoint>
    static bool ApplyTerminal(const YR_BReplyV1& reply, Coord& point, int& strength, ReadPoint readPoint) {
        if (reply.value == 2) return false;
        if (reply.value == 1 && readPoint(reply,point)) strength = reply.impact_damage;
        return true;
    }
};

struct DelayedImpact {
    enum class Phase { Flying, Waiting, Ready };

    // Keep the existing save representation. Detach drops the animation
    // reference, then the next AI tick consumes the pending bit exactly once.
    static Phase Consume(bool& pending, bool hasAnimation) {
        if (!pending) return Phase::Flying;
        if (hasAnimation) return Phase::Waiting;
        pending = false;
        return Phase::Ready;
    }

    template<class Options, class Fallback>
    static auto Animation(const Options& options, bool nuke, Fallback fallback) {
        return nuke && !options.HasPreAnim ? fallback() : options.PreAnim;
    }

    template<class ReadPoint, class OnMap, class Commit>
    static void Detach(bool clipped, bool moves, ReadPoint readPoint, OnMap onMap, Commit commit) {
        if (clipped || !moves) return;
        const Coord point = readPoint();
        if (onMap(point)) commit(point);
    }
};
}
