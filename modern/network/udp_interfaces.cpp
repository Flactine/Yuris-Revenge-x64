// SPDX-License-Identifier: GPL-3.0-or-later
// Keep Winsock 2 and IP Helper separate from the engine's Winsock 1 headers.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <memory>
#include "udp_interfaces.h"

namespace YR::Network {

void UdpInterfaces::AddTarget(std::uint32_t address, unsigned short port)
{
    const auto key = (std::uint64_t(address) << 16) | port;
    if (destinations.size() < MaxTargets && targets.insert(key).second)
        destinations.push_back({address, port});
}

void UdpInterfaces::AddDestination(const char* address, unsigned short port)
{
    IN_ADDR ipv4{};
    if (address && InetPtonA(AF_INET, address, &ipv4) == 1)
        AddTarget(ipv4.s_addr, port);
}

void UdpInterfaces::ClearDestinations()
{
    destinations.clear();
    targets.clear();
}

void UdpInterfaces::Reset(unsigned short discoveryPort)
{
    local.clear();
    localSet.clear();
    // Internet peers can be configured before Open_Socket. Never append LAN
    // broadcasts to their list, or keep stale LAN targets on a mode switch.
    if (lanPort || discoveryPort) ClearDestinations();
    lanPort = discoveryPort;
    if (lanPort) AddTarget(INADDR_BROADCAST, lanPort);
}

void UdpInterfaces::AddLocal(std::uint32_t address, unsigned prefix)
{
    const auto host = ntohl(address);
    if (!host || (host >> 24) == 127 || (host >> 28) >= 14) return;
    if (localSet.insert(address).second) local.push_back(address);

    // /31 and /32 have no broadcast host. /0 adds nothing to the limited broadcast.
    if (!lanPort || !prefix || prefix > 30) return;
    AddTarget(htonl(host | (0xffffffffu >> prefix)), lanPort);
}

unsigned long UdpInterfaces::Refresh(unsigned short discoveryPort)
{
    Reset(discoveryPort);
    ULONG size = 15 * 1024;
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
        GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_FRIENDLY_NAME;
    // The interface list can grow between sizing and enumeration.
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        auto buffer = std::make_unique_for_overwrite<unsigned char[]>(size);
        auto* first = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.get());
        const auto result = GetAdaptersAddresses(AF_INET, flags, nullptr, first, &size);
        if (result == ERROR_BUFFER_OVERFLOW) continue;
        if (result != NO_ERROR) return result;
        for (auto* adapter = first; adapter; adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (auto* entry = adapter->FirstUnicastAddress; entry; entry = entry->Next) {
                const auto& socket = entry->Address;
                if (!socket.lpSockaddr || socket.iSockaddrLength < int(sizeof(sockaddr_in)) ||
                    socket.lpSockaddr->sa_family != AF_INET) continue;
                if (entry->DadState != IpDadStatePreferred && entry->DadState != IpDadStateDeprecated) continue;
                const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(socket.lpSockaddr);
                AddLocal(ipv4->sin_addr.s_addr, entry->OnLinkPrefixLength);
            }
        }
        return NO_ERROR;
    }
    return ERROR_BUFFER_OVERFLOW;
}

} // namespace YR::Network
