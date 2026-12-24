// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"

namespace GameExtensions::Battle::Overload {
enum { Step=1, Delay, Damage, System, Particles };
struct Query {
    const HouseClass* house;
    const AbstractClass* actor;
    int type, captives;
    int Read(int kind,int stage,int original,int limit=INT32_MAX) const noexcept {
        const auto channel=kind ? YR_B_OVERLOAD : YR_B_OVERLOAD_SOUND;
        if (!Enabled(channel)) return original;
        auto e=Native(channel,original,house,actor);
        e.kind=kind;
        e.instance=stage;
        e.type_index=type;
        e.position.x=captives;
        return Reduce(e,kind==System || !kind ? -1 : 0,limit);
    }
};
template<class List>
int At(const List& list,int stage) {
    const int size=list.Count();
    return size ? list[stage<size ? stage : size-1] : 0;
}
}
