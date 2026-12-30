// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <set>

namespace YR::ECS {
// One sparse roster for the off-map actors that still owe death decisions.
// Keep native ID order. std::set insertion and erasure of another key leave
// the cursor valid. Erasing the current key invalidates the borrow even if
// a callback immediately registers its replacement under the same ID.
class HiddenActorTurn final {
    std::set<int> actors;
    int current{};
    bool running{}, retired{}, interrupted{};
public:
    void Clear() noexcept {
        interrupted=running;
        actors.clear();
    }
    bool Empty() const noexcept { return actors.empty(); }
    void Add(int id) { actors.insert(id); }
    void Remove(int id) noexcept {
        if (running && id==current) retired=true;
        actors.erase(id);
    }
    template<class Step>
    void Run(Step&& step) {
        if (running || actors.empty()) return;
        running=true;
        interrupted=false;
        struct Finish { bool& flag; ~Finish() { flag=false; } } finish{running};
        for (auto it=actors.begin();it!=actors.end();) {
            current=*it;
            retired=false;
            const bool done=step(current);
            if (interrupted) return;
            if (retired) it=actors.upper_bound(current);
            else if (done) it=actors.erase(it);
            else ++it;
        }
    }
};
}
