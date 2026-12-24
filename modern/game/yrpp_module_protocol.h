// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace GameExtensions::ModuleProtocol {
// Native little-endian payload. event.h keeps the union at 104 bytes.
struct Wire {
    uint64_t provider,manifest;
    uint32_t sequence,event,size;
    int32_t sender;
    uint8_t bytes[64];
    int32_t actor,kind; // zero pair on ordinary input, never a runtime handle
};
static_assert(sizeof(Wire)==104);
inline uint64_t manifest{},bound{};
inline uint64_t Loaded() noexcept { return manifest ? (bound ? bound : manifest) : 0; }
// Synchronous configuration pass only. Include the provider, names, read
// order and returned bytes, never addresses, locale or unused buffer tails.
inline void Mix(uint64_t value) noexcept { bound=(bound^value)*1099511628211ull; }
inline void Text(const char* value) noexcept {
    if (value) while (*value) Mix(static_cast<unsigned char>(*value++));
    Mix(256);
}
inline bool ready{},binding{};
inline uint64_t network{},playback{};
inline bool Network() noexcept { return ready && manifest && network==Loaded(); }
inline bool Playback() noexcept { return ready && manifest && playback==Loaded(); }
inline uint64_t Declared() noexcept { return ready ? manifest : 0; }
inline void Reset() noexcept { network=playback=manifest=bound=0; ready=false; }
// Standalone reader/codec tests do not link the engine or extension loader.
inline bool (*route)(const Wire&,int,bool,uint32_t) noexcept{};
inline bool Receive(const Wire& data,int slot,bool commit,uint32_t pending=0) noexcept {
    return route && route(data,slot,commit,pending);
}
}
