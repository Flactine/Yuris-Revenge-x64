// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "matrix3d.h"

namespace YR::ECS {
// Render-only values captured by the game thread. No simulation object or
// locomotor is retained, and none of these results is written back to either.
struct AircraftPoseInput {
    int heightAGL;
    int direction32;
    float facingRadians;
    bool crashing;
    bool abovePitchSpeed;
    bool rotatingCW;
    bool rotatingCCW;
    double pitchAngle;
    double rollAngle;
    float crashRoll;
    float crashPitch;
};

struct AircraftPoseResult {
    Matrix3D matrix;
    int key;
};

inline AircraftPoseResult Prepare_Aircraft_Pose(const AircraftPoseInput& input, int key) {
    AircraftPoseResult result{Matrix3D(true), key | (input.direction32 << 3)};
    result.matrix.Rotate_Z(input.facingRadians);
    if (input.heightAGL <= 0) return result;
    if (input.crashing) {
        result.matrix.Rotate_X(input.crashRoll);
        result.matrix.Rotate_Y(input.abovePitchSpeed ?
            float(input.crashPitch + input.pitchAngle) : input.crashPitch);
        result.key = -1;
        return result;
    }
    if (input.abovePitchSpeed) {
        if (input.pitchAngle != 0.0) {
            result.key |= 4;
            result.matrix.Rotate_Y(float(input.pitchAngle));
        }
        if (input.rollAngle != 0.0) {
            if (input.rotatingCW) {
                result.key |= 1;
                result.matrix.Rotate_X(float(input.rollAngle));
            } else if (input.rotatingCCW) {
                result.key |= 2;
                result.matrix.Rotate_X(float(-input.rollAngle));
            }
        }
    }
    return result;
}

inline AircraftPoseResult Prepare_Aircraft_Shadow_Pose(Matrix3D slope,
    int ramp, int direction32, float facingRadians, int key) {
    slope.Rotate_Z(facingRadians);
    if (key != -1) key = (32 * (ramp + (key << 6))) | direction32;
    return {slope, key};
}

// The receiving plane is display data; never impersonate it by changing AGL,
// bridge membership, coordinates or occupancy while asking for a matrix.
constexpr bool Aircraft_Shadow_On_Bridge(int heightAGL, bool onBridge,
    int bridgeHeight, bool underBridge, bool adjacentUnderBridge) noexcept {
    return heightAGL >= (onBridge ? 0 : bridgeHeight) &&
        underBridge && adjacentUnderBridge;
}

static_assert(!Aircraft_Shadow_On_Bridge(99, false, 100, true, true));
static_assert(Aircraft_Shadow_On_Bridge(100, false, 100, true, true));
static_assert(Aircraft_Shadow_On_Bridge(0, true, 100, true, true));
static_assert(!Aircraft_Shadow_On_Bridge(-1, true, 100, true, true));
static_assert(!Aircraft_Shadow_On_Bridge(100, false, 100, true, false));
}
