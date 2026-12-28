// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include <algorithm>
#include <unordered_map>
#include <vector>

// Derived state only. Never retain an iterator across Fire_Out or
// AnimPointerExpired: either callback can detach the same animation.
template<class Owner, class Anim>
class AnimAttachmentIndex {
    struct Group {
        Anim* first;
        std::vector<Anim*> more;
    };
    std::unordered_map<Owner*, Group> groups;
    // Resolve loop handles even before scenario publication and after swizzle.
    // Animations are not registered in the unit/terrain TargetTracker.
    struct Entry { Anim* anim; int x=0,y=0; };
    std::unordered_map<int,Entry> ids;
    bool loading = false;

public:
    void BeginLoad() {
        // Swizzle requests can refer to objects not loaded yet. Defer the
        // rebuild to the existing post-load animation pass.
        if (!loading) {
            groups.clear();
            ids.clear();
            loading = true;
        }
    }

    void Clear() {
        groups.clear();
        ids.clear();
        loading = false;
    }

    Anim* Find(int id) const {
        if (id<=0) return nullptr;
        const auto it=ids.find(id);
        return it==ids.end() ? nullptr : it->second.anim;
    }

    // Presentation-only instance offsets share the attachment lifetime.
    // Loading, detaching and destruction discard them with the ID entry.
    bool SetOffset(int id,int x,int y) {
        const auto it=ids.find(id);
        if (it==ids.end()) return false;
        it->second.x=x;it->second.y=y;
        return true;
    }
    bool Offset(int id,int& x,int& y) const {
        const auto it=ids.find(id);
        if (it==ids.end()) return false;
        x=it->second.x;y=it->second.y;
        return x!=0 || y!=0;
    }

    void Add(Anim* anim) {
        if (loading || !anim->OwnerObject || anim->Fetch_ID() == -2) return;
        if (anim->Fetch_ID()>0) {
            auto [entry,inserted]=ids.try_emplace(anim->Fetch_ID(),Entry{anim});
            if (!inserted && entry->second.anim!=anim) entry->second=Entry{anim};
        }
        auto [it, inserted] = groups.try_emplace(anim->OwnerObject, Group{anim, {}});
        if (!inserted) it->second.more.push_back(anim);
    }

    void Remove(Anim* anim) {
        if (loading) return;
        const auto found=ids.find(anim->Fetch_ID());
        if (found!=ids.end() && found->second.anim==anim) ids.erase(found);
        if (!anim->OwnerObject) return;
        const auto it = groups.find(anim->OwnerObject);
        if (it == groups.end()) return;
        auto& group = it->second;
        if (group.first == anim) {
            if (group.more.empty()) {
                groups.erase(it);
                return;
            }
            group.first = group.more.back();
        } else {
            auto pos = std::find(group.more.begin(), group.more.end(), anim);
            if (pos == group.more.end()) return;
            *pos = group.more.back();
        }
        group.more.pop_back();
    }

    template<class List>
    bool HasOther(Anim* anim, const List& all) const {
        if (loading) {
            for (int i = 0; i < all.Count(); ++i)
                if (all[i] != anim && all[i]->OwnerObject == anim->OwnerObject) return true;
            return false;
        }
        const auto it = groups.find(anim->OwnerObject);
        return it != groups.end() && (it->second.first != anim || !it->second.more.empty());
    }

    // For display-layer changes only. Submission must not detach animations.
    template<class Submit>
    void Resubmit(Owner* owner, Submit submit) const {
        const auto it = groups.find(owner);
        if (it == groups.end()) return;
        submit(it->second.first);
        for (Anim* anim : it->second.more) submit(anim);
    }

    template<class List>
    void Shorten(Owner* owner, const List& all) const {
        if (loading) {
            for (int i = 0; i < all.Count(); ++i)
                if (all[i]->OwnerObject == owner) all[i]->RemainingIterations = 0;
            return;
        }
        const auto it = groups.find(owner);
        if (it == groups.end()) return;
        it->second.first->RemainingIterations = 0;
        for (Anim* anim : it->second.more) anim->RemainingIterations = 0;
    }
};
