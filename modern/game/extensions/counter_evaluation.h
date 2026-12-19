// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <map>
#include <vector>
namespace counter_evaluation {
struct Result { int status{-1}; double value{},capacity{}; bool cycle{}; };
template<class Key> class Evaluation {
    struct Entry { Result result; bool active{},ready{}; };
    using Table=std::map<Key,Entry>;
    using Iterator=typename Table::iterator;
    Table entries;
    std::vector<Iterator> stack;
    Iterator pending=entries.end();
    bool cyclic{};
public:
    Result request(const Key& key) {
        auto it=entries.try_emplace(key).first;
        if (it->second.ready) {
            cyclic|=it->second.result.cycle;
            return it->second.result;
        }
        if (it->second.active) {cyclic=true;return {-1,0.,0.,true};}
        if (pending==entries.end()) pending=it;
        return {};
    }
    // Re-evaluate only the suspended read after its dependency completes.
    // This per-query graph owns no simulation state and never scans actors.
    template<class Read> Result run(const Key& root,Read read) {
        auto first=entries.try_emplace(root).first;
        first->second.active=true;
        stack.push_back(first);
        while (!stack.empty()) {
            pending=entries.end();cyclic=false;
            Result result=read(stack.back()->first);
            if (cyclic) {result={-1,0.,0.,true};pending=entries.end();}
            if (pending!=entries.end()) {
                pending->second.active=true;
                stack.push_back(pending);
                continue;
            }
            auto& entry=stack.back()->second;
            entry.result=result;entry.ready=true;entry.active=false;
            stack.pop_back();
        }
        return first->second.result;
    }
};
}
