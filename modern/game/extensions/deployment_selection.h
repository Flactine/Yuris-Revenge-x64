// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Units {
template<class T,class Candidate,class LowPriority>
const T* SelectDeployment(int count,Candidate candidate,LowPriority lowPriority)
{
    const T* low=nullptr;
    // Per deployment preview/input query, only selected objects are inspected;
    // live eligibility and selection order cannot be replaced by a type count.
    for (int i=0;i<count;++i) {
        const T* actor=candidate(i);
        if (!actor) continue;
        if (!lowPriority(*actor)) return actor;
        if (!low) low=actor;
    }
    return low;
}
}
