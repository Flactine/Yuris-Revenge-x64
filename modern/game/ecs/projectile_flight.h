// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "fuse.h"
#include "velocity.h"
#include "game/extensions/yrpp_b_api.h"
#include <cstdint>

namespace YR::ECS {
// Flight replies encode signed altitude in an unsigned field. Reject the
// whole point before looking up a cell, including on origin and impact events.
template<class Valid>
bool ReadFlightPoint(const YR_BReplyV1& reply, Coord& point, Valid valid) {
    const auto z = std::int32_t(reply.count);
    if (unsigned(reply.dx) >= MAP_CELL_W*CELL_LEPTON ||
        unsigned(reply.dy) >= MAP_CELL_H*CELL_LEPTON || z < -32767 || z > 32767) return false;
    const Coord proposed(reply.dx,reply.dy,z);
    if (!valid(proposed.As_Cell())) return false;
    point = proposed;
    return true;
}

// Short-lived views. Object links and object lifetimes stay with the caller.
struct FlightControl {
    TVelocity3D<double>& velocity;
    Coord& destination;
    FuseClass& fuse;

    enum class Result { Continue, Remove, Explode };
    enum class Target { Missing, Ordinary, Aircraft };

    template<class AssignPoint, class AssignObject>
    Result Apply(const YR_BReplyV1& reply, bool hasWarhead, const Coord& position, int delay,
                 AssignPoint assignPoint, AssignObject assignObject) const {
        Coord aim;
        switch (reply.value) {
        case YR_B_REMOVE: return Result::Remove;
        case YR_B_EXPLODE: return hasWarhead ? Result::Explode : Result::Continue;
        case YR_B_VELOCITY:
            velocity.Set(reply.vx,reply.vy,reply.vz);
            return Result::Continue;
        case YR_B_RETARGET_POINT:
            if (!assignPoint(aim)) return Result::Continue;
            break;
        case YR_B_RETARGET: {
            const auto kind = assignObject(aim);
            if (kind == Target::Missing) return Result::Continue;
            if (kind == Target::Aircraft) delay = 0;
            break;
        }
        default: return Result::Continue;
        }
        destination = aim;
        fuse.Arm_Fuse(position,aim,delay);
        return Result::Continue;
    }
};

// A falling object was already integrated by ObjectClass::AI. Its final
// landing tick also skips path requests, collision clipping and a second move.
struct FlightSegment {
    enum class Mode { Native, Falling, Step, Managed, Origin, End };
    Mode mode;
    explicit FlightSegment(bool falling) : mode(falling ? Mode::Falling : Mode::Native) {}
    bool Native() const { return mode == Mode::Native; }
    bool Falling() const { return mode == Mode::Falling; }
    bool Managed() const { return !Native() && mode != Mode::Step; }
    bool Rebased() const { return mode == Mode::Origin; }
    bool Final() const { return mode == Mode::End; }

    // Invalid input leaves the native step intact. False means the turn
    // destroyed or detached the shot, so no member may be written afterwards.
    template<class ReadPoint, class Turn, class Rebase>
    bool Apply(const YR_BReplyV1& reply, bool hasWarhead, bool canTurn,
               Coord& end, TVelocity3D<double>& velocity,
               ReadPoint readPoint, Turn turn, Rebase rebase) {
        Mode next;
        switch (reply.value) {
        case YR_B_SEGMENT: next = Mode::Step; break;
        case YR_B_MANAGED: next = Mode::Managed; break;
        case YR_B_MANAGED_ORIGIN: next = Mode::Origin; break;
        case YR_B_END_SEGMENT:
            if (!hasWarhead) return true;
            next = Mode::End;
            break;
        default: return true;
        }
        Coord proposed;
        if (!readPoint(reply,proposed)) return true;
        const bool reset = next == Mode::Origin;
        if (canTurn && (reset || (velocity.Z >= 0. && reply.vz < 0.)) && !turn()) return false;
        if (reset) rebase(proposed);
        end = proposed;
        velocity.Set(reply.vx,reply.vy,reply.vz);
        mode = next;
        return true;
    }
};

struct HomingMotion {
    bool& launching;
    int& lockTicks;
    int& samples;
    double& closure;

    void Accelerate(TVelocity3D<double>& velocity, int maximum, int duration, int acceleration, int frame) const {
        const double speed = velocity.Magnitude();
        if (!duration) {
            if (maximum >= 40 || speed + 0.5 >= maximum) launching = false;
            if (launching) acceleration = frame % 2 == 0 ? 1 : 0;
        } else if (lockTicks < duration && ++lockTicks >= duration) {
            launching = false;
        }
        if (speed < maximum) {
            const double next = speed + acceleration;
            velocity.Set_Speed(next >= maximum ? maximum : next);
        } else if (speed > maximum) {
            // Half acceleration uses native integer division, even for odd rates.
            const double next = speed - acceleration / 2;
            velocity.Set_Speed(next <= 0 ? 0 : next);
        }
    }

    bool Stalled(const Coord& from, const Coord& to, const Coord& aim, int window) const {
        if (launching) return false;
        const int delta = Coord(from - aim).Length() - Coord(to - aim).Length();
        if (samples < window) {
            ++samples;
            closure += delta;
            return false;
        }
        closure = closure * ((window - 1.0) / window) + delta;
        return closure >= 0 && closure < window;
    }
};
}
