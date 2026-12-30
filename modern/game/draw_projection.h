// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/visible_draw.h"
#include "ecs/animation_view.h"

class ObjectClass;
class Coord;
class Point2D;

namespace YR::Display {
// Bridge the existing virtual Render call without changing the engine ABI.
// There is no extension callback between layer culling and ObjectClass::Render.
// Consume the sample before ExtendFrame or Draw_It can perform nested draws.
// A skipped Render (LoopDelay, limbo, etc.) discards it on scope exit.
class AnimationProjectionScope {
    static inline thread_local AnimationProjectionScope* pending{};
    AnimationProjectionScope* previous = pending;
    const ObjectClass* subject;
    ECS::AnimationCenter center;
public:
    AnimationProjectionScope(const ObjectClass& object, ECS::AnimationCenter position) noexcept
        : subject(&object), center(position) { pending = this; }
    ~AnimationProjectionScope() { pending = previous; }
    AnimationProjectionScope(const AnimationProjectionScope&) = delete;
    template<class Object> static auto TakeOrRenderCoord(const Object& object)
    {
        if (auto* sample = pending; sample && sample->subject == &object) {
            pending = nullptr;
            const auto p = sample->center;
            return decltype(object.Render_Coord())(p.x, p.y, p.z);
        }
        return object.Render_Coord();
    }
};

// Project only. The owner still decides visibility, chooses the anchor after
// extension callbacks and applies the destination clip offset afterwards.
bool ProjectObject(const ObjectClass& subject, const Coord& coord, Point2D& pixel);
}
