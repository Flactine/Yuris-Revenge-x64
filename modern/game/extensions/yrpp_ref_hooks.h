// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class AbstractClass;
namespace GameExtensions::References {
// Zero subscriptions incur no allocation, RTTI call or hash lookup.
inline void (*created)(AbstractClass&,int type,bool loading) noexcept{};
inline void (*retired)(const AbstractClass&,int id) noexcept{};
}
