// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "persiststream.h"
#include <unordered_map>
#include <vector>
class FootClass;
class AbstractClass;

namespace NativeSave::Motion {
struct Key { int32_t kind, ordinal, identity; };
struct Pair { Key destination, target; };
static_assert(sizeof(Pair)==24);
class Scope final {
    struct Pending {
        FootClass* actor;
        Pair keys;
        AbstractClass *destination{}, *target{};
    };
    Scope* previous;
    std::unordered_map<const AbstractClass*,int> ordinals;
    std::vector<Pending> pending;
    uint32_t indexed{};
    bool Encode(const AbstractClass*,Key&);
public:
    static inline thread_local Scope* current{};
    Scope() : previous(current) { current=this; }
    Scope(const Scope&)=delete;
    ~Scope() { current=previous; }
    HRESULT Write(IStream*,const FootClass&);
    HRESULT Stage(IStream*,FootClass&);
    bool Resolve();
};
}
