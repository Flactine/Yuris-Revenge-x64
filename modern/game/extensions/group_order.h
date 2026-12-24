// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "action.hh"
#include "path.hh"
class ObjectClass;
namespace GameExtensions::GroupOrder {
ActionType Hover(ObjectClass*);
bool Dispatch(ObjectClass*,ActionType,PathType,char);
}
