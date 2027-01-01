// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rect.h"
#include "ecs/progress_view.h"

class ShapeSet;

namespace YR::Display {
// Borrowed on the game thread from visibility checks to submission only.
// The ECS view and the reusable command programs never own these pointers.
struct ProgressMaterials {
    const ShapeSet* shapes[unsigned(ECS::ProgressArt::Count)]{};
    const ShapeSet*& operator[](ECS::ProgressArt slot) noexcept { return shapes[unsigned(slot)]; }
    void Draw(const ECS::ProgressView& view, const Rect& clip) const;
};
} // namespace YR::Display
