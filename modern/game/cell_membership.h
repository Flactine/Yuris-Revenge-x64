// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class ObjectClass;

namespace YR::CellMembership {
// A Foot has one intrusive Next link, shared with cargo. Detach from the
// actual cell before switching layer, reusing Next or retiring the actor.
void Release(ObjectClass& object, bool retiring = false);
}
