// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <vector>
#include <unordered_map>

namespace GameExtensions::Environment {
// Only an enabled, physically submerged hull may borrow the water lane.
constexpr bool PlatformPassage(bool platform,bool enhanced,bool submerged,bool cross,bool bridge) {
    return platform && enhanced && submerged && cross && !bridge;
}
// Ordinary zone IDs start at 2. Negative IDs are distinct submerged
// cells, even though their top faces all share the same blocked zone.
class WaterLinks {
    struct Group { int parent; unsigned rank; };
    std::unordered_map<int,Group> nodes;
    int Root(int id) {
        auto& n=nodes.at(id);
        if (n.parent!=id) n.parent=Root(n.parent);
        return n.parent;
    }
public:
    bool ready{};
    void Invalidate() { ready=false; }
    template<class Build>
    bool Route(int start,int end,Build build) {
        if (!start || !end || start==end) return false;
        if (!ready) {
            Reset();
            build();
            ready=true;
        }
        return Cross(start,end);
    }
    void Reset() { nodes.clear(); ready=false; }
    static int Zone(int zone) { return zone>1 && zone<65535 ? zone : 0; }
    static int Deck(int key) { return -1-key; }
    void Join(int a,int b) {
        if (!a || !b || a==b) return;
        nodes.try_emplace(a,Group{a,0});
        nodes.try_emplace(b,Group{b,0});
        a=Root(a); b=Root(b);
        if (a==b) return;
        if (nodes.at(a).rank<nodes.at(b).rank) std::swap(a,b);
        nodes.at(b).parent=a;
        if (nodes.at(a).rank==nodes.at(b).rank) ++nodes.at(a).rank;
    }
    bool Cross(int a,int b) {
        return a && b && a!=b && nodes.contains(a) && nodes.contains(b) && Root(a)==Root(b);
    }
};
// Only the touched cell's distinct profiles are examined. Refreshing a
// profile moves it to the top without extending other profiles' lifetimes.
// The timer index has at most one entry per cell, including busy retries.
inline bool PaveDue(int& timer) {
    if (timer>0 && --timer) return false;
    timer=30;
    return true;
}
// Only flat land or ice from the current theater can be used as deck art.
template<class Check>
int DeckTile(int requested,int size,int fallback,Check valid) {
    return requested>0 && requested<size && valid(requested) ? requested : fallback;
}
class Layers {
public:
    struct Layer {
        char name[128]{};
        int32_t hp{};
        int64_t end{};
        uint8_t ice{}, cracked{};
    };
    static constexpr size_t limit=64;
    static constexpr int64_t never=INT64_MAX;
    std::vector<Layer> stack;
    int64_t wake=never;

    static bool Valid(const Layer& l) {
        return l.hp>0 && l.end>0 && l.ice<=1 && l.cracked<=l.ice &&
            (!l.cracked || l.end!=never) && l.name[0] && std::memchr(l.name,0,sizeof l.name);
    }
    // Cracking shortens the existing deadline, so leaving the cell cannot
    // cancel it. A heavier vehicle may shorten it again but never extend it.
    bool LoadIce(double weight,double crack,double breaking,int delay,int now) {
        if (stack.empty() || !stack.back().ice || now<0 || delay<=0 ||
            !std::isfinite(weight) || !std::isfinite(crack) || !std::isfinite(breaking) ||
            crack<0 || breaking<crack || weight<crack) return false;
        auto& l=stack.back();
        const bool force=weight>=breaking;
        if (l.cracked && !force) return false;
        l.cracked=1;
        const auto deadline=(std::max)(int64_t(1),int64_t(now)+(force ? 0 : delay));
        l.end=(std::min)(l.end,deadline);
        wake=(std::min)(wake,l.end);
        return true;
    }
    bool Put(const Layer& item,bool allowGrowth=true) {
        if (!Valid(item)) return false;
        const auto old=std::find_if(stack.begin(),stack.end(),
            [&](const auto& l){return !std::strcmp(item.name,l.name);});
        if (old!=stack.end()) stack.erase(old);
        else if (!allowGrowth || stack.size()>=limit) return false;
        stack.push_back(item);
        Update();
        return true;
    }
    bool Damage(int amount,bool force,bool restore) {
        if (stack.empty()) return false;
        if (restore) stack.clear();
        else if (force || amount>=stack.back().hp) stack.pop_back();
        else if (amount>0) { stack.back().hp-=amount; return true; }
        else return false;
        Update();
        return true;
    }
    void Expire(int64_t now) {
        if (wake>now) return;
        std::erase_if(stack,[now](const auto& l){return l.end<=now;});
        Update();
    }
    void Retry(int64_t now) {
        if (stack.empty()) wake=now+30;
    }
    bool ValidState() const {
        if (stack.size()>limit || wake<0) return false;
        if (stack.empty()) return wake!=never;
        int64_t next=never;
        // A loaded cell must contain distinct IDs and one exact deadline.
        for (size_t i=0;i<stack.size();++i) {
            const auto& l=stack[i];
            if (!Valid(l)) return false;
            next=(std::min)(next,l.end);
            for (size_t j=0;j<i;++j) if (!std::strcmp(l.name,stack[j].name)) return false;
        }
        return next==wake;
    }
private:
    void Update() {
        wake=never;
        for (const auto& l:stack) wake=(std::min)(wake,l.end);
    }
};
}
