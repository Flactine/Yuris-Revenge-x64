// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Battle::Weeds {
constexpr bool Collect(bool weeder,bool harvester,bool solidVeins,bool ore) noexcept {
    return weeder ? solidVeins : harvester && ore;
}
constexpr int Accepted(int offered,int slot,int capacity,double stored) noexcept {
    if (unsigned(slot)>=4 || offered<=0 || !(stored>=0 && stored<capacity)) return 0;
    const int room=int(capacity-stored);
    return offered<room ? offered : room;
}
}
