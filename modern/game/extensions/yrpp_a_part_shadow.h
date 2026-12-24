// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions {
struct PartShadowScope {
    static inline thread_local const PartShadowScope* active{};
    const PartShadowScope* previous=active;
    int part,frame;
    PartShadowScope(int p,int f) noexcept : part(p),frame(f) { active=this; }
    ~PartShadowScope() { active=previous; }
    PartShadowScope(const PartShadowScope&)=delete;
};
}
