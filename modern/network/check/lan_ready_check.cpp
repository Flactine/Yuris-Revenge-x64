// SPDX-License-Identifier: GPL-3.0-or-later
#include "../lan_ready.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace {
using LanReady::Reply;

void Check(bool ok, const char *step)
{
    if (!ok) {
        std::fprintf(stderr, "LAN start confirmation: %s\n", step);
        std::exit(1);
    }
}

struct Room {
    struct Player { int Address; };
    Player members[8]{{10}, {21}, {32}, {43}, {54}, {65}, {76}, {87}};
    int count = 3;
    int Count() const { return count; }
    Player *operator[](int index) { return &members[index]; }
};

struct Message { int sender; Reply reply; };

struct Delivery {
    int pending = 0;
    bool Send_Global_Message(int *packet, std::size_t size, int reliable, int *host)
    {
        Check(*packet == 42 && size == sizeof(int) && reliable == 1 && *host == 10,
            "send a reliable READY to the host");
        return pending != 0;
    }
    int Global_Num_Send() const { return pending; }
};

std::optional<unsigned> Attempt(Room &room, std::initializer_list<Message> messages, int failedSend = -1)
{
    int sender = 0;
    int sent = 0;
    auto next = messages.begin();
    return LanReady::Confirm<8>(room, sender, [&](int address) {
        Check(address == room[++sent]->Address, "send to guests in roster order");
        return address != failedSend;
    }, [&]() {
        Check(sent == room.Count() - 1, "send to every guest before waiting");
        if (next == messages.end()) return Reply::Timeout;
        sender = next->sender;
        return (next++)->reply;
    });
}
}

int main()
{
    Room room;
    Check(!Attempt(room, {}), "silence cannot start a game");
    Check(!Attempt(room, {{21, Reply::Ready}, {21, Reply::Ready}, {10, Reply::Ready},
        {99, Reply::Ready}, {32, Reply::Ignore}}), "duplicate or unrelated replies cannot fill a missing slot");
    Check(!Attempt(room, {{32, Reply::Ready}}), "a retry cannot inherit earlier replies");
    Check(!Attempt(room, {{21, Reply::Ready}, {21, Reply::Left}, {32, Reply::Ready}}),
        "departure while another guest is pending cancels the start");
    Check(!Attempt(room, {{21, Reply::Ready}, {32, Reply::Ready}}, 32), "failed send cancels the start");
    Check(Attempt(room, {{99, Reply::Left}, {32, Reply::Ready}, {21, Reply::Ready}}) == 0u,
        "the same room can retry with replies in reverse order");
    Check(Attempt(room, {{32, Reply::RequestMap}, {32, Reply::Ready}, {21, Reply::Ready}}) == (1u << 2),
        "preserve the first scenario request");
    room.count = 8;
    Check(Attempt(room, {{87, Reply::RequestMap}, {21, Reply::RequestMap}, {32, Reply::Ready},
        {43, Reply::Ready}, {54, Reply::Ready}, {65, Reply::Ready}, {76, Reply::Ready}}) == 0x82u,
        "a full room includes the highest guest slot");
    room.count = 2;
    Check(Attempt(room, {{21, Reply::Ready}}) == 0u, "two players can start");
    int sender = 21;
    Check(!LanReady::Confirm<8>(room, sender, [](int) { return true; }, [&]() {
        room.count = 1;
        return Reply::Ready;
    }), "a shrinking roster cannot satisfy the original guest count");
    Check(!Attempt(room, {}), "a host on its own cannot start");
    Delivery queue;
    int packet = 42, host = 10, pumps = 0;
    Check(!LanReady::SendReady(queue, packet, host, [&] { ++pumps; return false; }) && pumps == 0,
        "guest cannot start when READY fails to enqueue");
    queue.pending = 1;
    Check(!LanReady::SendReady(queue, packet, host, [] { return false; }), "guest timeout");
    Check(LanReady::SendReady(queue, packet, host, [&] { queue.pending = 0; return true; }),
        "guest pumps until READY leaves the queue");

    int samples = 0;
    auto response = [&] { ++samples; return 168u; };
    Check(LanReady::GuestMaxAhead(true, 15, 5, 2, response) == 15 && samples == 0,
        "new game takes the host delay without measuring local latency");
    Check(LanReady::GuestMaxAhead(false, 15, 5, 2, response) == 25 && samples == 1,
        "loaded game rounds a local delay up to the send period");
    Check(LanReady::GuestMaxAhead(false, 15, 5, 2, [] { return 7u; }) == 10,
        "loaded game keeps the minimum delay");
    Check(LanReady::GuestMaxAhead(false, 15, 1, 2, response) == 21,
        "uncompressed load keeps the unrounded local delay");
    std::puts("LAN start confirmation passed");
}
