// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <climits>
#include <cstdio>
#include <memory>
#include <type_traits>
#include <vector>
#include "hidden_order.h"

namespace GameExtensions::HiddenDelivery {
// A retry must never observe a partially published hidden grant.
template<class Ledger>
bool Grant(Ledger& book,int type,int group,int output,int drain,int boonKind=-1,int boonType=-1) noexcept {
    try {
        char aggregate[64],item[64];
        sprintf_s(aggregate,"$Virtual:%d",type);
        sprintf_s(item,"$Limbo:%d:%d",type,group);
        const auto oldTotal=book.entries.find(aggregate),oldGroup=book.entries.find(item);
        const bool newType=oldTotal==book.entries.end() || !oldTotal->second.extra;
        const bool powered=output>0 || drain>0;
        const std::size_t missing=(oldTotal==book.entries.end())+(oldGroup==book.entries.end())+
            (powered && !book.entries.contains("$HiddenGrid"));
        if (book.entries.size()+missing>65536 ||
            (oldTotal!=book.entries.end() && oldTotal->second.extra==INT_MAX) ||
            (oldGroup!=book.entries.end() && oldGroup->second.extra==INT_MAX)) return false;
        if (newType) {
            if (!book.hiddenTypes) book.hiddenTypes=std::make_unique<std::vector<int>>();
            // Only first delivery of a type can copy this house's type index.
            // Geometric growth avoids reallocating it on every new type.
            if (book.hiddenTypes->size()==book.hiddenTypes->capacity())
                book.hiddenTypes->reserve((std::max)(std::size_t(4),book.hiddenTypes->size()*2));
        }
        if (!book.hiddenOrder) book.hiddenOrder=std::make_unique<Order>();
        if (!book.hiddenOrder->CanAdd(type,group)) return false;
        if (powered) book.power();
        using Entries=std::remove_reference_t<decltype(book.entries)>;
        typename Entries::iterator inserted[3];
        unsigned added=0;
        try {
            const auto prepare=[&](const char* key) {
                const auto result=book.entries.try_emplace(key);
                if (result.second) inserted[added++]=result.first;
                return result.first;
            };
            const auto total=prepare(aggregate),part=prepare(item);
            const auto grid=powered ? prepare("$HiddenGrid") : book.entries.end();
            if (!book.hiddenOrder->Add(type,group,1,boonKind,boonType)) {
                while (added) book.entries.erase(inserted[--added]);
                return false;
            }
            // Vector capacity and ledger nodes are ready before publication.
            if (newType) book.hiddenTypes->push_back(type);
            if (powered) {
                const auto add=[](int a,int v) {return a+(std::clamp)(v,0,INT_MAX-a);};
                book.grid->generated=add(book.grid->generated,output);
                book.grid->drain=add(book.grid->drain,drain);
                grid->second={double(book.grid->generated),0,book.grid->drain};
            }
            ++total->second.extra;
            ++part->second.extra;
            return true;
        } catch (...) {
            // Failure only: undo at most three nodes from this single grant.
            while (added) book.entries.erase(inserted[--added]);
            return false;
        }
    } catch (...) { return false; }
}
}
