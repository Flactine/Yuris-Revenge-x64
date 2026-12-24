// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include <climits>

namespace GameExtensions::B2 {
inline int Decision(const YR_WorldChoicesV1* table,int op,int a,int b,int c,int d,
                    int fallback,int low=0,int high=1) noexcept {
    if (!table || table->base.base.base.struct_size<sizeof(*table) ||
        table->base.base.base.semantics!=1 || !table->choose) return fallback;
    int32_t out=INT_MIN;
    return table->choose(op,a,b,c,d,&out)==1 && out>=low && out<=high ? out : fallback;
}
inline int SitePermutation(int value) noexcept {
    if (unsigned(value)>511) return 0xe4;
    const unsigned mask=(1u<<(value&3)) | (1u<<((value>>2)&3)) |
        (1u<<((value>>4)&3)) | (1u<<((value>>6)&3));
    return mask==15 ? value : 0xe4;
}
inline int SaveFlags(const YR_WorldChoicesV1* table,int type,bool ready,bool once,int owner) noexcept {
    const int flags=Decision(table,YR_B2_MANUAL_SAVE,type,ready,once,owner,once ? 1 : 3,0,3);
    return once ? flags&1 : flags;
}
template<class Debit,class Credit,class Refund>
void Transfer(const YR_WorldChoicesV1* table,int from,int to,int balance,
              Debit debit,Credit credit,Refund refund) {
    if (balance<=0) return;
    const int amount=Decision(table,YR_B2_INHERIT_AMOUNT,from,to,balance,0,balance,0,balance);
    if (!amount) return;
    const int paid=debit(amount);
    if (paid<=0) return;
    const int gain=credit(paid);
    if (gain<paid) refund(paid-gain);
}
}
