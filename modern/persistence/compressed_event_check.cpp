// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "network/compressed_events.h"
#include "network/protocol.h"
#include "network/wol_text.h"
#include <cstdio>
#include <cstdlib>

using Bytes = std::vector<std::uint8_t>;
constexpr auto& lengths = EventClass::EventLength;
static_assert(lengths[EventClass::MEGAMISSION] == sizeof(EventClass{}.Data.MegaMission));
static_assert(lengths[EventClass::POWERON] == sizeof(EventClass{}.Data.Power));
static_assert(lengths[EventClass::POWEROFF] == sizeof(EventClass{}.Data.Power));
static_assert(lengths[EventClass::TOGGLE_POWER] == sizeof(EventClass{}.Data.Power));
void Check(bool value) { if (!value) { std::puts("compressed event check failed"); std::exit(1); } }
void Append(Bytes &bytes, const void *p, size_t size) {
    auto begin = static_cast<const std::uint8_t *>(p); bytes.insert(bytes.end(), begin, begin + size);
}
Bytes Header() {
    EventClass event; std::memset(&event, 0, sizeof(event));
    event.Type = EventClass::FRAMEINFO; event.Frame = 234; event.ID = 2;
    Bytes bytes; Append(bytes, &event, offsetof(EventClass, Data) + sizeof(event.Data.FrameInfo)); return bytes;
}
int main() {
    static_assert(sizeof(void*) == 8);
    Check(Channel_Version() == NetworkProtocol::Version && Channel_Version() != 1001);
    const wchar_t text[] = {L'A', 0x4e2d, 0xd83d, 0xde00, 0};
    auto wireText = NetworkWOL::Text(text);
    Check(wireText.size() == 5 && wireText.back() == 0 && NetworkWOL::Text(wireText.data()) == text);
    Check(NetworkWOL::Text(static_cast<const wchar_t*>(nullptr)).size() == 1);
    NetworkEvents::Cache cache;
    std::vector<NetworkEvents::Decoded> events;
    {
        // EventClass's default constructor initializes only Type. Store_Header
        // copies the entire record, including the validated player ID.
        EventClass ordinary;
        std::memset(&ordinary, 0, sizeof(ordinary));
        ordinary.Type = EventClass::FRAMEINFO;
        std::array<std::uint8_t, sizeof(EventClass) * 2> bytes{};
        EventPacket::Store_Header(bytes.data(), ordinary);
        EventPacket::Store_Header(bytes.data() + sizeof(EventClass), ordinary);
        Check(NetworkEvents::Decode_Uncompressed(bytes, events) && events.size() == 2);
        QueueClass<EventClass, 4> queue;
        Check(queue.Add(ordinary) && queue.Add(ordinary) && queue.Add(ordinary));
        Check(NetworkEvents::Enqueue(events, queue) == -1 && queue.Count == 3);
        queue.Next();
        Check(NetworkEvents::Enqueue(events, queue) == 2 && queue.Count == 4);
        bytes.back() = 0;
        Check(!NetworkEvents::Decode_Uncompressed(std::span(bytes).first(bytes.size() - 1), events) && events.size() == 2);
        ordinary.ID = -1; EventPacket::Store_Header(bytes.data(), ordinary);
        Check(!NetworkEvents::Decode_Uncompressed(bytes, events));
        QueueClass<EventClass, 1024> large;
        for (int i = 0; i < 600; ++i) Check(large.Add(ordinary));
        Check(NetworkEvents::Enqueue(events, large) == 2 && large.Count == 602);
    }
    {
        auto toggles = Header();
        EventClass command{};
        command.Data.Power.Whom.ID = 817;
        command.Data.Power.Whom.RTTI = RTTI_ABSTRACT;
        command.Data.Power.Stamp = 0x12345678u;
        for (auto type : {EventClass::TOGGLE_POWER, EventClass::TOGGLE_POWER, EventClass::POWERON, EventClass::POWEROFF}) {
            toggles.push_back(type);
            Append(toggles, &command.Data.Power, lengths[type]);
            ++command.Data.Power.Stamp;
        }
        Check(NetworkEvents::Decode(toggles, lengths, cache, events) && events.size() == 5 &&
            events[1].event.Type == EventClass::TOGGLE_POWER && events[2].event.Type == EventClass::TOGGLE_POWER &&
            events[3].event.Type == EventClass::POWERON && events[4].event.Type == EventClass::POWEROFF);
        for (unsigned i = 1; i <= 4; ++i) {
            const auto& e = events[i].event;
            Check(e.Data.Power.Whom.ID == 817 && e.Data.Power.Whom.RTTI == RTTI_ABSTRACT &&
                e.Data.Power.Stamp == 0x12345677u + i && e.Frame == 234);
        }
        toggles.pop_back();
        Check(!NetworkEvents::Decode(toggles, lengths, cache, events) && events.size() == 5);
        toggles.resize(Header().size() + 1 + sizeof(xTargetClass));
        Check(!NetworkEvents::Decode(toggles, lengths, cache, events) && events.size() == 5);
    }
    auto packet = Header(); auto headerSize = packet.size();
    EventClass::EventData::MegaMissionData mission{};
    mission.Whom.ID = 123; mission.Whom.RTTI = RTTI_ABSTRACT; mission.Slot = 3; mission.Mission = 5;
    packet.push_back(EventClass::MEGAMISSION); packet.push_back(128);
    Append(packet, &mission, sizeof(mission));
    for (int i = 1; i < 128; ++i) { auto target = mission.Whom; target.ID += i; Append(packet, &target, sizeof(target)); }
    Check(NetworkEvents::Decode(packet, lengths, cache, events));
    Check(events.size() == 129 && events.back().event.Data.MegaMission.Whom.ID == 250 && cache.counts[19] == 128);
    for (size_t i = headerSize + 1; i < packet.size(); ++i) {
        auto saved = cache; auto outputSize = events.size();
        Check(!NetworkEvents::Decode(std::span(packet).first(i), lengths, cache, events));
        Check(cache.counts == saved.counts && events.size() == outputSize);
    }
    auto reuse = Header(); reuse.push_back(EventClass::MEGAMISSION); reuse.push_back(0); Append(reuse, &mission, sizeof(mission));
    Check(NetworkEvents::Decode(reuse, lengths, cache, events) && events.size() == 129);
    NetworkEvents::Cache empty;
    Check(!NetworkEvents::Decode(reuse, lengths, empty, events));
    auto corrupt = packet; corrupt[headerSize + 1] = 129;
    Check(!NetworkEvents::Decode(corrupt, lengths, cache, events));
    corrupt = packet; corrupt[headerSize + 2 + offsetof(decltype(mission), Slot)] = 8;
    Check(!NetworkEvents::Decode(corrupt, lengths, cache, events));
    corrupt = Header(); corrupt[offsetof(EventClass, ID)] = 8;
    Check(!NetworkEvents::Decode(corrupt, lengths, cache, events));
    auto variable = Header(); variable.push_back(EventClass::ADDPLAYER);
    std::uint32_t size = 3; Append(variable, &size, 4); variable.insert(variable.end(), {9,8,7});
    variable.push_back(EventClass::RESPONSE_TIME); variable.push_back(42);
    Check(NetworkEvents::Decode(variable, lengths, cache, events));
    Check(events.size() == 3 && events[1].payload[2] == 7 && events[1].event.Data.Variable.Pointer == nullptr && events[2].event.Data.FrameInfo.Delay == 42);
    variable.push_back(255); Check(!NetworkEvents::Decode(variable, lengths, cache, events));
    auto noPayload = Header(); noPayload.push_back(EventClass::ADDPLAYER); size = 0xffffffff;
    Append(noPayload, &size, 4); Check(!NetworkEvents::Decode(noPayload, lengths, cache, events));
    std::puts("x64 compressed events: 128-unit runs, reuse, payloads, truncation and invalid indices passed");
}
