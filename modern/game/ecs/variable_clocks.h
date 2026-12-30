// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class TagClass;

namespace YR::ECS::VariableClocks {
// Derived, simulation-thread only. Invalidate for a restored world or an
// edited definition. Ordinary tag creation and removal are incremental.
void Invalidate();
void Added(TagClass& tag);
void Removed(const TagClass& tag);
void Changed(bool global, int variable);
}
