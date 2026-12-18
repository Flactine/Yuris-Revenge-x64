// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network/protocol.h"

namespace YR::Spawn::Replay {
// First-frame extension. Revision 1 only identified the event layout, so
// it could replay orders under a different set of simulation rules.
struct NativeMarker {
    unsigned bytes = 8;
    unsigned tag = 0x02343658; // X64, revision 2
    unsigned protocol = NetworkProtocol::Version;

    bool Compatible() const {
        return bytes == NativeMarker{}.bytes && tag == NativeMarker{}.tag &&
            NetworkProtocol::Matches_Build(protocol);
    }
};
static_assert(sizeof(NativeMarker) == 12);
}
