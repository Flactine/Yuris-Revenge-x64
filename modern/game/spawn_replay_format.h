// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network/protocol.h"
#include "game/yrpp_module_protocol.h"

namespace YR::Spawn::Replay {
// First-frame extension. Revision 1 only identified the event layout, so
// it could replay orders under a different set of simulation rules.
struct NativeMarker {
    unsigned bytes = 24;
    // Revision 4 recorded only shared providers. Revision 5 binds all local
    // rules for single-player. Network recordings retain revision 4.
    static constexpr unsigned Shared = 0x04343658, Local = 0x05343658;
    unsigned tag = Shared;
    unsigned protocol = NetworkProtocol::Version;

    unsigned modulesLo = unsigned(GameExtensions::ModuleProtocol::Declared());
    unsigned modulesHi = unsigned(GameExtensions::ModuleProtocol::Declared()>>32);

    unsigned loadedLo = unsigned(GameExtensions::ModuleProtocol::Loaded());
    unsigned loadedHi = unsigned(GameExtensions::ModuleProtocol::Loaded()>>32);
    uint64_t Loaded() const { return (uint64_t(loadedHi)<<32)|loadedLo; }
    bool Compatible(bool network) const {
        return bytes == NativeMarker{}.bytes && (tag == Shared || (!network && tag == Local)) &&
            NetworkProtocol::Matches_Build(protocol) && modulesLo==NativeMarker{}.modulesLo &&
            modulesHi==NativeMarker{}.modulesHi && bool(Loaded())==bool(modulesLo || modulesHi);
    }
};
static_assert(sizeof(NativeMarker) == 28);
}
