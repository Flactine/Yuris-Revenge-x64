// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network/protocol.h"
#include "game/yrpp_module_protocol.h"

namespace YR::Spawn::Replay {
// First-frame extension. Revision 1 only identified the event layout, so
// it could replay orders under a different set of simulation rules.
struct NativeMarker {
    unsigned bytes = 24;
    unsigned tag = 0x04343658; // X64, revision 4
    unsigned protocol = NetworkProtocol::Version;

    unsigned modulesLo = unsigned(GameExtensions::ModuleProtocol::Declared());
    unsigned modulesHi = unsigned(GameExtensions::ModuleProtocol::Declared()>>32);

    unsigned loadedLo = unsigned(GameExtensions::ModuleProtocol::Loaded());
    unsigned loadedHi = unsigned(GameExtensions::ModuleProtocol::Loaded()>>32);
    uint64_t Loaded() const { return (uint64_t(loadedHi)<<32)|loadedLo; }
    bool Compatible() const {
        return bytes == NativeMarker{}.bytes && tag == NativeMarker{}.tag &&
            NetworkProtocol::Matches_Build(protocol) && modulesLo==NativeMarker{}.modulesLo &&
            modulesHi==NativeMarker{}.modulesHi && bool(Loaded())==bool(modulesLo || modulesHi);
    }
};
static_assert(sizeof(NativeMarker) == 28);
}
