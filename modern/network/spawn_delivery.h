// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace YR::Spawn {
struct DeliveryOptions {
    bool fast = true, backoff = true, redundant = true, adaptive = true;
    unsigned copies = 2; // Total physical sends for a reliable packet.
};

// Per private connection. The queue already visits each ACK and each send,
// so a slow or lossy route does not require polling any of the other peers.
struct LinkTiming {
    DeliveryOptions options{false, false, false, false, 1};
    unsigned srtt = 0, variance = 0, rto = 0;
    unsigned credit = 0, last = 0;

    void Sample(unsigned ticks, unsigned sends)
    {
        if (!options.fast || sends != 1 || ticks > 250) return;
        if (!rto) {
            srtt = ticks;
            variance = ticks / 2;
        } else {
            const unsigned error = ticks > srtt ? ticks - srtt : srtt - ticks;
            variance = (3 * variance + error) / 4;
            srtt = (7 * srtt + ticks) / 8;
        }
        if (!variance) variance = 1;
        rto = srtt + 4 * variance;
        if (rto > 250) rto = 250;
    }

    unsigned Retry(unsigned original, unsigned sends) const
    {
        if (!sends || !options.fast || !rto || rto >= original) return original;
        const unsigned retries = sends > 5 ? 4 : sends - 1;
        const unsigned delay = options.backoff ? rto + rto * retries / 2 : rto;
        return delay < original ? delay : original;
    }

    bool Duplicate(unsigned now, unsigned sends)
    {
        if (!options.redundant || options.copies != 2) return false;
        if (!options.adaptive) return true;
        // System timer is 60 Hz. Each retry buys one second of protection.
        const unsigned elapsed = now - last;
        last = now;
        credit = elapsed < credit ? credit - elapsed : 0;
        if (sends) credit = credit > 240 ? 300 : credit + 60;
        return credit != 0;
    }
};

struct FrameGate {
    unsigned peers = 0, ahead = 0, period = 0, guard = 0;
    unsigned before[7]{}; // Exclusive. Commands inside a packet can target its own frame.

    void Update(unsigned count, unsigned frame, unsigned lead, unsigned rate)
    {
        if (count != peers || lead < ahead || rate < period) {
            const unsigned end = frame + 2 * ahead + 4;
            const unsigned until = end > guard ? end : guard;
            *this = FrameGate{};
            peers = count;
            guard = until;
        }
        ahead = lead;
        period = rate;
    }

    // Extend the sender's 16-bit counter. Even the full outstanding network
    // queue fits within a half range. Ignore old reports arriving out of order.
    static constexpr unsigned Extend(unsigned sent, unsigned reported)
    {
        const auto delta = static_cast<std::uint16_t>(reported - sent);
        return delta < 0x8000 ? sent + delta : sent;
    }

    void Record(unsigned index, int target, unsigned delay, unsigned reported, unsigned received)
    {
        if (index >= peers || index >= 7 || delay != ahead || target <= 0 ||
            reported > received || received >= 65535 || unsigned(target) <= guard) return;
        if (unsigned(target) > before[index]) before[index] = unsigned(target);
    }

    constexpr bool Allows(unsigned index, unsigned frame, unsigned sent) const
    {
        return index < peers && index < 7 && sent < 65535 && frame >= guard && frame < before[index];
    }
};
}
