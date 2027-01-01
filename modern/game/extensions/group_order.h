// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "action.hh"
#include "path.hh"
class ObjectClass;
#if defined(YR_X64_DX11)
namespace YR::Display { class BattlePointRead; }
#endif
namespace GameExtensions::GroupOrder {
#if defined(YR_X64_DX11)
ActionType Hover(ObjectClass*, YR::Display::BattlePointRead* read);
#endif
ActionType Hover(ObjectClass*);
bool Dispatch(ObjectClass*,ActionType,PathType,char);
}
