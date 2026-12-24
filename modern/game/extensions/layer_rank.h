// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <bit>
#include <cstdint>
#include <memory>
#include <utility>

namespace GameExtensions::LayerOrder {
// Compressed binary radix tree. A split consumes at least one serial bit,
// so lookup, insertion, removal and selection visit at most 64 branches.
// One leaf and at most one split per live record. No tombstones, random
// priorities or renumbering of unrelated recipients on expiry.
template<class Value>
class Ranks {
    struct Node;
    using Link=std::unique_ptr<Node>;
    struct Node {
        uint64_t bit{};
        uint32_t count=1;
        virtual ~Node()=default;
    };
    struct Leaf final : Node {
        uint64_t key;
        Value value;
        Leaf(uint64_t k,const Value& v) : key(k),value(v) {}
    };
    struct Split final : Node {
        Link children[2];
        Link& branch(uint64_t key) { return children[(key & this->bit)!=0]; }
        void update() { this->count=children[0]->count+children[1]->count; }
    };
    Link root;
    static Leaf* closest(Node* n,uint64_t key) noexcept {
        while (n && n->bit) n=static_cast<Split*>(n)->branch(key).get();
        return static_cast<Leaf*>(n);
    }
    static void splice(Link& p,uint64_t bit,Link& leaf,Link& split,uint64_t key) noexcept {
        if (p->bit>bit) {
            auto& parent=static_cast<Split&>(*p);
            splice(parent.branch(key),bit,leaf,split,key);
            parent.update();
            return;
        }
        auto& node=static_cast<Split&>(*split);
        node.bit=bit;
        node.branch(key)=std::move(leaf);
        node.branch(~key)=std::move(p);
        node.update();
        p=std::move(split);
    }
    static bool remove(Link& p,uint64_t key) noexcept {
        if (!p) return false;
        if (!p->bit) {
            if (static_cast<Leaf&>(*p).key!=key) return false;
            p.reset();
            return true;
        }
        auto& node=static_cast<Split&>(*p);
        auto& child=node.branch(key);
        if (!remove(child,key)) return false;
        if (child) node.update();
        else {
            Link survivor=std::move(node.branch(~key));
            p=std::move(survivor);
        }
        return true;
    }
public:
    uint32_t size() const noexcept { return root ? root->count : 0; }
    Value* find(uint64_t key) noexcept {
        auto* leaf=closest(root.get(),key);
        return leaf && leaf->key==key ? &leaf->value : nullptr;
    }
    const Value* at(uint32_t index) const noexcept {
        if (index>=size()) return nullptr;
        const auto* p=root.get();
        while (p->bit) {
            const auto& pair=static_cast<const Split&>(*p).children;
            const auto left=pair[0]->count;
            p=pair[index>=left].get();
            if (index>=left) index-=left;
        }
        return &static_cast<const Leaf&>(*p).value;
    }
    bool insert(uint64_t key,const Value& v) {
        if (!key || size()>=INT32_MAX) return false;
        auto* existing=closest(root.get(),key);
        if (existing && existing->key==key) return false;
        Link leaf=std::make_unique<Leaf>(key,v);
        if (!existing) root=std::move(leaf);
        else {
            Link split=std::make_unique<Split>();
            splice(root,std::bit_floor(key^existing->key),leaf,split,key);
        }
        return true;
    }
    bool erase(uint64_t key) noexcept { return remove(root,key); }
};
}
