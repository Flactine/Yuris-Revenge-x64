// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b.h"
class AbstractClass;
class AnimTypeClass;
class HouseClass;
class TechnoClass;
namespace GameExtensions::Battle {
void MapLighting(const YR_BMapChangeV1&);
const AnimTypeClass* Wake(const TechnoClass&,int,const AnimTypeClass*) noexcept;
YR_BEventV1 Native(uint32_t stage,int32_t value,const HouseClass* owner=nullptr,
    const AbstractClass* actor=nullptr,const AbstractClass* target=nullptr) noexcept;
int Scene(uint32_t stage,int kind,int id,int type,YR_BPointV1 point,
    const YR_BSceneV1&,int value,int low,int high) noexcept;
}
