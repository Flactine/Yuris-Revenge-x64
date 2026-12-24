// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace GameExtensions {
// A normal reward consumes exactly the native sequence of draws. After a
// full pool's worth of misses, check feasibility once without rolling. No
// counter can encode session base rules, player control and per-type odds.
// The fallback only fires if no type could ever pass, even at maximum roll.
template<class Draw,class Accept>
int CrateChoice(int first,int end,Draw draw,Accept accept)
{
    if (end<=first) return -1;
    int left=end-first;
    for (;;) {
        const int index=draw();
        if (accept(index,true)) return index;
        if (left && !--left) {
            int i=first;
            while (i<end && !accept(i,false)) ++i;
            if (i==end) return -1;
        }
    }
}
}
