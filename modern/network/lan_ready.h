// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>

namespace LanReady {
enum class Reply { Ignore, Ready, RequestMap, Left, Timeout };

// A fresh game receives its frame delay in NET_GO. Saved games still
// calculate it from local timing, rounded up to a whole send period.
template<class ResponseTime>
unsigned GuestMaxAhead(bool newGame, unsigned announced, unsigned period, unsigned minimum, ResponseTime response)
{
    if (newGame) return announced;
    const unsigned periods = (response() / 8 + period - 1) / period;
    return (periods < minimum ? minimum : periods) * period;
}

// Keep pumping the lobby until the reliable READY leaves the queue. The
// caller's deadline must expire before the channel drops undelivered sends.
template<class Network, class Packet, class Address, class Pump>
bool SendReady(Network &network, Packet &packet, Address &host, Pump pump)
{
    if (!network.Send_Global_Message(&packet, sizeof(packet), 1, &host)) return false;
    while (network.Global_Num_Send() > 0) {
        if (!pump()) return false;
    }
    return true;
}

// A successful exchange returns the slots that still need the scenario.
// Slot zero is the host. Only the first answer from each guest counts.
template<int Limit, class Players, class Address, class Send, class Poll>
std::optional<unsigned> Confirm(Players &players, Address &sender, Send send, Poll poll)
{
    static_assert(Limit > 1 && Limit < 32);
    const int count = players.Count();
    if (count < 2 || count > Limit) return std::nullopt;

    for (int i = 1; i < count; ++i) {
        if (!send(players[i]->Address)) return std::nullopt;
    }

    unsigned pending = (1u << count) - 2u;
    unsigned requests = 0;
    while (pending) {
        const auto reply = poll();
        if (reply == Reply::Timeout || players.Count() != count) return std::nullopt;
        if (reply == Reply::Ignore) continue;

        // Replies carry an address, not a slot ID. Reuse the lobby roster for
        // this one startup exchange instead of maintaining a second index.
        for (int i = 1; i < count; ++i) {
            if (players[i]->Address == sender) {
                if (reply == Reply::Left) return std::nullopt;
                const auto bit = 1u << i;
                if ((pending & bit) && reply == Reply::RequestMap) requests |= bit;
                pending &= ~bit;
                break;
            }
        }
    }
    return requests;
}
} // namespace LanReady
