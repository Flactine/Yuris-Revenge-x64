// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "target.h"

namespace YR::ECS {
// Valid only across a synchronous simulation callback. Serial advances on
// every registration, including reusing the same address and ID. Without
// any registrations, removal is visible in Count(). No node is borrowed.
struct CallbackRegistration {
    const AbstractClass* actor;
    unsigned long long sequence;
    int count,id;

    template<class Index>
    CallbackRegistration(const AbstractClass& unit,const Index& index)
        : actor(&unit),sequence(index.RegistrationSequence()),count(index.Count()),id(unit.ID) {}

    template<class Index>
    bool Current(const Index& index,const AbstractClass* object,int key) const {
        if (key<=0 || (sequence==index.RegistrationSequence() && count==index.Count())) return true;
        const auto* entry=index.Find_Index(key);
        return entry && entry->Data==object && entry->Registration<=sequence;
    }
    template<class Index>
    bool Current(const Index& index) const { return Current(index,actor,id); }
};
}
