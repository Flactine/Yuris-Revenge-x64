// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class LayerClass;
class ObjectClass;

namespace YR::ECS {
// Unlike fixed-range passes, Logic admits new objects at the tail today.
// Removing and immediately appending the current object closes that tail.
// A callback may run another layer, erase an earlier entry, empty a layer
// or release the current owner. Borrow no vector storage across callbacks.
class ObjectTurn final {
    inline static ObjectTurn* active{};
    ObjectTurn* const outer=active;
    const LayerClass* const layer;
    const ObjectClass* current{};
    int next{};
    int stop=-1;
    bool live{};
    bool interrupted{};

public:
    explicit ObjectTurn(const LayerClass& owner) : layer(&owner) {
        for (auto* p=outer;p;p=p->outer) if (p->layer==layer) interrupted=true;
        active=this;
    }
    ~ObjectTurn() { active=outer; }
    ObjectTurn(const ObjectTurn&)=delete;
    ObjectTurn& operator=(const ObjectTurn&)=delete;

    bool Root() const noexcept { return !outer; }
    bool Interrupted() const { return interrupted; }
    bool Live() const { return live; }
    template<class List>
    ObjectClass* Take(List& objects) {
        live=!interrupted && next<objects.Count() && (stop<0 || next<stop);
        auto* entry=live ? objects[next++] : nullptr;
        current=entry;
        return entry;
    }
    static void Erased(const LayerClass& owner,int slot,const ObjectClass* object) {
        for (auto* p=active;p;p=p->outer) {
            if (p->layer!=&owner) continue;
            if (object==p->current) p->live=false;
            if (slot<p->next) --p->next;
            if (slot<p->stop) --p->stop;
        }
    }
    static void Inserted(const LayerClass& owner,int slot,const ObjectClass* object) {
        for (auto* p=active;p;p=p->outer) {
            if (p->layer!=&owner) continue;
            const bool before=slot<p->next;
            if (before) ++p->next;
            if (slot<p->stop) ++p->stop;
            if (!before && object==p->current && (p->stop<0 || slot<p->stop)) p->stop=slot;
        }
    }
    static void Cleared(const LayerClass& owner) {
        for (auto* p=active;p;p=p->outer) {
            if (p->layer!=&owner) continue;
            p->interrupted=true;
            p->live=false;
        }
    }
};
}
