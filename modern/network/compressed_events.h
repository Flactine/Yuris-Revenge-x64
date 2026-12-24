// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "event.h"
#include "eventpacket.h"
#include "queue.h"
#include <memory>
#include <array>
#include <span>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <algorithm>

namespace NetworkEvents {
struct Cache {
    std::array<int, 64> counts{};
    xTargetClass targets[64][128]{};
};
struct Decoded {
    EventClass event;
    std::span<const std::uint8_t> payload;
};

inline bool Decode_Uncompressed(std::span<const std::uint8_t> input, std::vector<Decoded> &output)
{
    if (input.size() > 65536) return false;
    std::vector<Decoded> decoded;
    while (!input.empty()) {
        Decoded next;
        if (!EventPacket::Read(input, next.event, next.payload)) return false;
        if (next.event.ID < 0 || next.event.ID >= 8) return false;
        if (next.event.Type==EventClass::MODULE_INPUT && (decoded.empty() ||
            decoded.front().event.Type!=EventClass::FRAMEINFO ||
            decoded.front().event.ID!=next.event.ID)) return false;
        if (next.event.Type == EventClass::FRAMESYNC) continue;
        next.event.IsExecuted = false;
        decoded.push_back(next);
    }
    output = std::move(decoded);
    return true;
}

template<int capacity>
inline int Enqueue(std::vector<Decoded> &events, QueueClass<EventClass, capacity> &queue)
{
    if (queue.Count < 0 || queue.Count > capacity || events.size() > static_cast<size_t>(capacity - queue.Count)) return -1;
    // Finish every allocation before publishing any commands to the game queue.
    std::vector<std::unique_ptr<char[]>> owned(events.size());
    for (size_t i = 0; i < events.size(); ++i) {
        if (!events[i].payload.empty()) {
            owned[i] = std::make_unique<char[]>(events[i].payload.size());
            std::memcpy(owned[i].get(), events[i].payload.data(), events[i].payload.size());
            events[i].event.Data.Variable.Pointer = owned[i].get();
        }
    }
    for (size_t i = 0; i < events.size(); ++i) {
        queue.Add(events[i].event);
        owned[i].release();
    }
    return static_cast<int>(events.size());
}

// Commit the cache and output only after the entire datagram is validated.
inline bool Decode(std::span<const std::uint8_t> input,
    std::span<const unsigned char, EventClass::LAST_EVENT> lengths,
    Cache &cache, std::vector<Decoded> &output)
{
    if (input.empty() || input.size() > 65536) return false;
    Cache next = cache;
    std::vector<Decoded> decoded;
    EventClass context;
    std::memset(&context, 0, sizeof(context));
    bool haveContext = false;
    auto take = [&](void *dest, size_t size) {
        if (size > input.size()) return false;
        std::memcpy(dest, input.data(), size);
        input = input.subspan(size);
        return true;
    };
    auto append = [&](const EventClass &event, std::span<const std::uint8_t> payload = {}) {
        if (decoded.size() == 4096) return false;
        decoded.push_back({event, payload});
        return true;
    };
    while (!input.empty()) {
        auto type = input.front();
        if (type >= EventClass::LAST_EVENT) return false;
        if (type == EventClass::FRAMEINFO || type == EventClass::FRAMESYNC) {
            EventClass header;
            std::memset(&header, 0, sizeof(header));
            constexpr size_t size = offsetof(EventClass, Data) + sizeof(header.Data.FrameInfo);
            if (!take(&header, size) || header.ID < 0 || header.ID >= 8) return false;
            if (haveContext && header.ID != context.ID) return false;
            context = header;
            haveContext = true;
            if (type == EventClass::FRAMEINFO && !append(header)) return false;
            continue;
        }
        if (!haveContext) return false;
        input = input.subspan(1);
        EventClass event = context;
        event.Type = type;
        event.IsExecuted = false;
        std::memset(&event.Data, 0, sizeof(event.Data));
        size_t size = lengths[type];
        if (size > sizeof(event.Data)) return false;
        if (type == EventClass::MEGAMISSION) {
            std::uint8_t units;
            if (size != sizeof(event.Data.MegaMission) || !take(&units, 1) ||
                !take(&event.Data.MegaMission, size) || units > 128) return false;
            int slot = event.Data.MegaMission.Slot;
            if (slot < 0 || slot >= 8) return false;
            int index = context.ID * 8 + slot;
            if (units == 0) {
                int count = next.counts[index];
                if (count <= 0 || count > 128) return false;
                for (int i = 0; i < count; ++i) {
                    event.Data.MegaMission.Whom = next.targets[index][i];
                    if (!append(event)) return false;
                }
            } else {
                xTargetClass targets[128];
                targets[0] = event.Data.MegaMission.Whom;
                if (units > 1 && !take(targets + 1, (units - 1) * sizeof(xTargetClass))) return false;
                if (units > 1) {
                    next.counts[index] = units;
                    std::memcpy(next.targets[index], targets, units * sizeof(xTargetClass));
                }
                for (int i = 0; i < units; ++i) {
                    event.Data.MegaMission.Whom = targets[i];
                    if (!append(event)) return false;
                }
            }
        } else if (type == EventClass::ADDPLAYER) {
            if (size != sizeof(event.Data.Variable.Size) || !take(&event.Data.Variable.Size, size)) return false;
            size = event.Data.Variable.Size;
            if (size > input.size()) return false;
            if (!append(event, input.first(size))) return false;
            input = input.subspan(size);
        } else {
            if (type == EventClass::RESPONSE_TIME) {
                if (size != 1 || !take(&event.Data.FrameInfo.Delay, size)) return false;
            } else if (!take(&event.Data, size)) return false;
            if (!append(event)) return false;
        }
    }
    cache = next;
    output = std::move(decoded);
    return true;
}
}
