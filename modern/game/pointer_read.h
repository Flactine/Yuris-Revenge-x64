// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "action.hh"
#include "battlefield_camera.h"
#include "ecs/battle_view.h"
#include "pointer_sight.h"

class HouseClass;
class ObjectClass;
class Tactical;

namespace YR::Display {
// A callback can change visibility without releasing the object.
struct PointerSubject {
    const TechnoClass* actor{};
    const HouseClass* owner{};
    Coord position{};
    int cloak{};
    bool owned{}, hiddenBuilding{};

    PointerSubject() = default;
    explicit PointerSubject(const ObjectClass*) noexcept;
    // Only after the registration / detach guard succeeded.
    bool Current() const noexcept;
};

// A single synchronous input message. Never stored in the display queue,
// across WM_* messages, or in a UI extension. A nested message may revoke
// an outer object even if its address is immediately used again.
class BattlePointRead final {
    static inline thread_local BattlePointRead* active{};
    BattlePointRead* previous{};
    BattleInputView view{};
    ECS::BattleView audience{};
    View::PointerSight sight{};
    PointerSubject subject{};
    const Tactical* camera{};
    const HouseClass* viewer{};
    const ObjectClass* target{};
    const CellClass* tile{};
    Cell hit{};
    std::uint64_t sequence{};
    int live{}, id{}, height{};
    unsigned pass{};
    char fogFrame{};
    bool fogRule{}, revealed{}, mapped{}, obscured{}, shadow{}, fog{};

public:
    BattlePointRead() = default;
    ~BattlePointRead();
    BattlePointRead(const BattlePointRead&) = delete;
    BattlePointRead& operator=(const BattlePointRead&) = delete;
    static void Detach(const void* object) noexcept;
    // Reuse one ray and the actual sensor cell of the winning candidate.
    bool Resolve(const Point2D& relative, Cell&, Coord&, ObjectClass*&, bool& fog, bool& shadow);
    bool Registered() const noexcept;
    bool Current() const noexcept;
    // Becomes false on any interrupted read. ACTION_NONE is an actual
    // command in several modes and is never a substitute for a failed read.
    void Cancel() noexcept { camera = nullptr; }
    bool Action(ObjectClass* object, bool checkFog, ActionType& result);
};
}
