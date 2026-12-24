// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_scene.h"
#include "techno.h"
#include "techtype.h"
#include <unordered_map>
#include <optional>
namespace GameExtensions::Battle {
// Command-local only. Neither pointer escapes this selection operation.
inline int GunnerMode(const TechnoClass& t) {
    return t.TClass && t.TClass->Gunner && t.CurrentWeaponNumber>=0 &&
        t.CurrentWeaponNumber<t.TClass->WeaponCount ? t.CurrentWeaponNumber : -1;
}
inline bool TypeMatch(const TechnoClass* first,const TechnoClass* other) noexcept {
    if (!first || !other || first==other || !Enabled(YR_B_UI_OPTION)) return true;
    const int a=GunnerMode(*first),b=GunnerMode(*other);
    if (a<0 || b<0) return true;
    auto event=Native(YR_B_UI_OPTION,1,first->House,first,other);
    event.kind=YR_B_UI_TYPE_MATCH;
    event.data.type_match={first->TClass->Name(),other->TClass->Name(),a,b};
    return Reduce(event,0,1)!=0;
}
// Built while collecting native names. Compare each distinct candidate
// mode to distinct selected modes once per command, never per selected unit.
// The common single selection and commands without gunners allocate nothing.
class ModeSelection {
    const TechnoClass* first=nullptr;
    using Key=std::pair<const TechnoTypeClass*,int>;
    struct Hash {
        size_t operator()(Key k) const { return (reinterpret_cast<uintptr_t>(k.first)>>4)^unsigned(k.second); }
    };
    struct Multiple {
        std::unordered_map<Key,const TechnoClass*,Hash> extra;
        std::unordered_map<Key,bool,Hash> decided;
    };
    std::optional<Multiple> multi;
    static Key Id(const TechnoClass* t) {return {t->TClass,GunnerMode(*t)};}
public:
    void Add(const TechnoClass* t) {
        if (!t || GunnerMode(*t)<0 || !Enabled(YR_B_UI_OPTION)) return;
        if (!first) first=t;
        else if (Id(first)!=Id(t)) {
            if (!multi) multi.emplace();
            multi->extra.try_emplace(Id(t),t);
        }
    }
    bool Accept(const TechnoClass* t) {
        if (!first || !t || GunnerMode(*t)<0) return true;
        if (!multi) return TypeMatch(first,t);
        auto& [extra,decided]=*multi;
        const auto key=Id(t);
        if (Id(first)==key || extra.contains(key)) return true;
        auto [found,inserted]=decided.try_emplace(key,false);
        if (inserted) {
            found->second=TypeMatch(first,t);
            if (!found->second) for (const auto& entry:extra)
                if (TypeMatch(entry.second,t)) { found->second=true; break; }
        }
        return found->second;
    }
};
}
