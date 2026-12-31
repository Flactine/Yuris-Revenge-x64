// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class ObjectClass;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class Surface;
class Tactical;
namespace YR::Display {
// Producer-only pass after Draw_Objects and before tactical controls.
void Draw_Tactical_Effects(Tactical& camera, Surface& target);
}
#endif

#if defined(YR_X64_DX11)
#include "ecs/actor_layers.h"
#include "ecs/effect_projection.h"

class AbstractClass;
class HouseClass;
class Coord;
class Point2D;

namespace YR::Display {
// The only effect state shared by candidates in this Draw_Objects call.
// Native particle and animation lists have no Techno registration serial.
struct EffectFrame {
    ECS::ActorFrame source;
    bool fog;

    static EffectFrame Capture(ECS::BattleView view) noexcept;
    bool Current() const noexcept;
};

// Stack-only borrow for one accepted candidate. No retained emitter table,
// polling or allocation. Object destruction revokes nested borrows before
// the same address can be reused. Only ActorFrame is visible to the queue.
class RenderEffectScope final {
    struct Identity {
        const void* type{};
        const AbstractClass *host{}, *parent{}, *invoker{};
        const HouseClass *owner{}, *hostHouse{};
        int id{}, x{}, y{}, z{}, hostX{}, hostY{}, hostZ{}, color{};
        unsigned mode{};
        ECS::ActorPass layer = ECS::ActorPass::Animation;
        bool active{}, limbo{}, attached{}, fogged{}, hidden{};
        static Identity Read(const ObjectClass& object) noexcept;
        bool operator==(const Identity&) const noexcept = default;
    };
    static inline thread_local RenderEffectScope* active{};
    static inline thread_local RenderEffectScope* boundary{};
    RenderEffectScope* previous = active;
    const EffectFrame& frame;
    const ObjectClass* subject;
    Identity identity;
    unsigned revision;
    ECS::EffectProjection projection;
    bool projected, retired{};
    ECS::ActorPassScope pass;

    bool Valid() const noexcept;
    static void Revoke(const ObjectClass* object) noexcept;
    bool Reuse(const Coord& coord, Point2D& pixel) const noexcept;
public:
    // Hide the outer projection while keeping its borrow in Revoke's
    // destruction chain. A nested callback can retire the outer emitter.
    class Pause final {
        RenderEffectScope* previous = boundary;
    public:
        Pause() noexcept { boundary = active; }
        ~Pause() { boundary = previous; }
        Pause(const Pause&) = delete;
    };
    RenderEffectScope(const EffectFrame& view, const ObjectClass& object,
        const ECS::EffectProjection* point = nullptr) noexcept;
    RenderEffectScope(const RenderEffectScope&) = delete;
    ~RenderEffectScope() { active = previous; }
    // Before the next virtual dispatch only the lifetime matters. Do not
    // read the emitter a second time on every projectile or particle.
    bool Attached() const noexcept;
    static void Retire(const ObjectClass* object) noexcept
    { if (active) Revoke(object); }
    static bool Current(const ObjectClass* object) noexcept
    { return active == boundary || !active || active->subject != object || active->Valid(); }
    static bool Project(const ObjectClass* object, const Coord& coord, Point2D& pixel) noexcept
    {
        return active && active != boundary && active->projected && active->subject == object && !active->retired &&
            active->Reuse(coord, pixel);
    }
};

inline bool EffectCurrent(const ObjectClass* subject) noexcept
{ return RenderEffectScope::Current(subject); }
} // namespace YR::Display
#else
namespace YR::Display {
inline bool EffectCurrent(const ObjectClass*) noexcept { return true; }
}
#endif
