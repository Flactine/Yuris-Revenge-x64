// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <unordered_set>
#include <vector>

namespace YR::Network {

// Addresses are in network byte order, ports in host byte order.
class UdpInterfaces {
public:
    struct Destination {
        std::uint32_t address;
        unsigned short port;
    };
    static constexpr unsigned MaxTargets = 256;

    // A zero discovery port requests local addresses only (Internet session).
    unsigned long Refresh(unsigned short discoveryPort);
    void Reset(unsigned short discoveryPort);
    void AddLocal(std::uint32_t address, unsigned prefix);
    bool IsLocal(std::uint32_t address) const { return localSet.contains(address); }
    int Count() const { return static_cast<int>(local.size()); }
    unsigned char* Address(int index)
    {
        return unsigned(index) < local.size() ? reinterpret_cast<unsigned char*>(&local[index]) : nullptr;
    }

    void AddDestination(const char* address, unsigned short port);
    void ClearDestinations();
    const auto& Destinations() const { return destinations; }

private:
    void AddTarget(std::uint32_t address, unsigned short port);
    unsigned short lanPort = 0;
    std::vector<std::uint32_t> local;
    std::unordered_set<std::uint32_t> localSet;
    std::vector<Destination> destinations;
    std::unordered_set<std::uint64_t> targets;
};

} // namespace YR::Network
