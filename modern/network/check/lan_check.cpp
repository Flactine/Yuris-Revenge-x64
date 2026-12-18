// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "wspudp.h"
#include "connect.h"
#include "ipxgconn.h"
#include "session.h"
#include "ipxmgr.h"
#include "random.h"
#include "stimer.h"
#include "timer.h"
#include "packets.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

HWND MainWindow;
FixtureSession NetworkFixtureSession;
FixtureManager NetworkFixtureManager;
Random2Class NonCriticalRandomNumber(1);
int DAT_00841F34 = 1235, DAT_00841F38 = 1236;
extern int DAT_00841F3C;
extern WinsockInterfaceClass *PacketTransport;
extern int IPXProtocol;
void FUN_004068E0(const char *, ...) {}
int FixtureClock = 1000;
int SystemTimerClass::operator()() const { return FixtureClock; }
SystemTimerClass::operator int() const { return operator()(); }
TTimerClass<SystemTimerClass> TickCount;

// Same rotating checksum as queue.cpp; linking that TU pulls in the whole game.
void Add_CRC(unsigned int *crc, unsigned int value) { *crc = (*crc << 1) + (*crc >> 31) + value; }
void Check(bool result, const char *what)
{
    if (!result) { std::fprintf(stderr, "FAIL: %s (WSA %d)\n", what, WSAGetLastError()); std::exit(1); }
}
void Windows_Message_Handler()
{
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessage(&msg);
}

class Endpoint : public UDPInterfaceClass {
public:
    bool Open()
    {
        if (!Init()) return false;
        // Bind an ephemeral port, keeping this fixture isolated from other checks.
        Socket = socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in address{}; address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (bind(Socket, reinterpret_cast<sockaddr *>(&address), sizeof(address))) return false;
        int size = sizeof(address);
        if (getsockname(Socket, reinterpret_cast<sockaddr *>(&address), &size)) return false;
        port = ntohs(address.sin_port);
        return true;
    }
    SOCKET Handle() const { return Socket; }
    unsigned short port = 0;
    int IncomingUsed() const { return InBuffersUsed; }
    int OutgoingUsed() const { return OutBuffersUsed; }
    int IncomingCount() const { return InBuffers.Count(); }
    bool HasLanDiscovery() const
    {
        // Keep the real discovery packet queued, never broadcast it on the host LAN.
        const unsigned char broadcast[]{255, 255, 255, 255};
        if (OutBuffers.Count() < 1 || OutBuffers.Count() > int(YR::Network::UdpInterfaces::MaxTargets) ||
            AlternateSocket != INVALID_SOCKET || std::memcmp(OutBuffers[0]->Address + 4, broadcast, sizeof(broadcast)))
            return false;
        std::unordered_set<std::uint32_t> seen;
        for (int i = 0; i < OutBuffers.Count(); ++i) {
            const auto* packet = OutBuffers[i];
            std::uint32_t address;
            std::memcpy(&address, packet->Address + 4, sizeof(address));
            if (!packet->IsBroadcast || packet->SrcPort != port || !seen.insert(address).second) return false;
        }
        return true;
    }
    int AlternatePosition() const { return AltOutBufferArrayPos; }
    void SeedBroadcastCRC() { for (auto &buffer : StaticOutBuffers) buffer.CRC = 0xdeadbeef; }
    void Poll()
    {
        fd_set ready; FD_ZERO(&ready); FD_SET(Socket, &ready);
        timeval timeout{0, 100000};
        Check(select(0, &ready, nullptr, nullptr, &timeout) == 1, "receive deadline");
        Message_Handler(MainWindow, WM_UDPASYNCEVENT, Socket, FD_READ);
    }
};
Endpoint *Sending;
Endpoint *Listening[2]{};
LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_UDPASYNCEVENT) {
        if (Sending && !wParam) return Sending->Message_Handler(window, message, wParam, lParam);
        for (auto endpoint : Listening) if (endpoint && endpoint->Handle() == wParam)
            return endpoint->Message_Handler(window, message, wParam, lParam);
    }
    return DefWindowProc(window, message, wParam, lParam);
}
IPXAddressClass Loopback()
{
    NetNumType net{}; NetNodeType node{127, 0, 0, 1, 0, 0};
    return IPXAddressClass(net, node, 0);
}
void Send(Endpoint &from, Endpoint &to, PacketBytes bytes, bool broadcast = false)
{
    Sending = &from;
    if (broadcast) {
        from.SeedBroadcastCRC();
        from.Clear_Broadcast_Addresses();
        from.Set_Broadcast_Address("127.0.0.1", to.port);
        from.Broadcast(bytes.data(), static_cast<int>(bytes.size()), false);
    } else {
        auto address = Loopback();
        from.WriteTo(bytes.data(), static_cast<int>(bytes.size()), &address, sizeof(address), false, false, to.port);
    }
    Sending = nullptr;
    to.Poll();
}
PacketBytes Read(Endpoint &to, unsigned short expectedPort)
{
    std::array<std::uint8_t, 640> bytes{};
    IPXAddressClass address;
    int size = bytes.size(), addressSize = sizeof(address);
    unsigned short port = 0;
    Check(to.Read(bytes.data(), size, &address, addressSize, port) > 0, "datagram accepted");
    auto expectedAddress = Loopback();
    Check(address == expectedAddress && port == expectedPort, "direct loopback source address and port preserved");
    return {bytes.begin(), bytes.begin() + size};
}
class Reliable : public ConnectionClass {
public:
    Reliable(Endpoint &local, Endpoint &remote) : ConnectionClass(16, 16, 600, 0x1234, 0, 8, 1000), local(local), remote(remote) { Init(); }
    int Send(char *bytes, int size, void *, int, bool, unsigned short) override
    {
        ::Send(local, remote, PacketBytes(bytes, bytes + size));
        return 1;
    }
    Endpoint &local, &remote;
};
void Deliver(Endpoint &from, Endpoint &to, Reliable &connection)
{
    auto bytes = Read(to, from.port);
    Check(connection.Receive_Packet(bytes.data(), static_cast<int>(bytes.size())) == 1, "reliable packet accepted");
}

int main(int argc, char **argv)
{
    static_assert(sizeof(void *) == 8 && sizeof(CommHeaderType) == 14);
    Check(argc == 2, "case argument");
    IPXProtocol = 2; // The game's UDP address comparison includes the port.
    WNDCLASS cls{}; cls.lpfnWndProc = WindowProc; cls.lpszClassName = "ra2-lan-fixture";
    Check(RegisterClass(&cls) != 0, "register message window");
    MainWindow = CreateWindow(cls.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
    Check(MainWindow != nullptr, "create message window");
    auto first = std::make_unique<Endpoint>(), second = std::make_unique<Endpoint>();
    Check(first->Open() && second->Open(), "open isolated UDP endpoints");
    PacketBytes payload{1, 3, 5, 7, 9};
    auto mode = std::string(argv[1]);
    if (mode == "interfaces") {
        YR::Network::UdpInterfaces ips;
        ips.Reset(34835);
        const auto& targets = ips.Destinations();
        Check(targets.size() == 1 && targets[0].address == INADDR_BROADCAST && targets[0].port == 34835,
              "limited broadcast even without usable adapters");
        ips.AddLocal(0, 24);
        ips.AddLocal(htonl(0x7f000002u), 8);
        ips.AddLocal(htonl(0xe0000001u), 24);
        Check(!ips.Count() && targets.size() == 1, "ignore unspecified, loopback and multicast");
        ips.AddLocal(htonl(0xc0a80512u), 24);
        ips.AddLocal(htonl(0xc0a80512u), 24);
        ips.AddLocal(htonl(0xc0a80513u), 24);
        ips.AddLocal(htonl(0x0a001a09u), 20);
        Check(ips.Count() == 3 && ips.IsLocal(htonl(0xc0a80513u)) && !ips.IsLocal(htonl(0xc0a80514u)),
              "alias membership and duplicate local addresses");
        Check(targets.size() == 3 && targets[1].address == htonl(0xc0a805ffu) &&
              targets[2].address == htonl(0x0a001fffu) && targets[1].port == 34835 && targets[2].port == 34835,
              "one directed target per subnet including non-octet prefixes");
        for (unsigned prefix : {0u, 31u, 32u, 255u}) ips.AddLocal(htonl(0xac100001u + prefix), prefix);
        Check(ips.Count() == 7 && targets.size() == 3, "retain local addresses without a broadcast prefix");
        ips.Reset(33333);
        Check(!ips.Count() && !ips.IsLocal(htonl(0xc0a80513u)) && targets.size() == 1 &&
              targets[0].port == 33333, "reopen refreshes addresses and port");
        ips.Reset(0);
        ips.AddLocal(htonl(0x0a001a09u), 20);
        Check(ips.Count() == 1 && targets.empty(), "no automatic Internet broadcasts");
        ips.AddDestination("invalid", 1234);
        ips.AddDestination(nullptr, 1234);
        ips.AddDestination("127.0.0.1", 1234);
        ips.AddDestination("127.0.0.1", 1234);
        ips.AddDestination("127.0.0.1", 1235);
        ips.Reset(0);
        Check(targets.size() == 2 && targets[0].address == htonl(INADDR_LOOPBACK) &&
              targets[0].port == 1234 && targets[1].port == 1235, "preserve explicit Internet endpoints");
        ips.ClearDestinations();
        for (unsigned short port = 1; port <= 300; ++port) ips.AddDestination("127.0.0.1", port);
        Check(targets.size() == ips.MaxTargets && targets.back().port == ips.MaxTargets, "bounded target list");
        ips.ClearDestinations();
        ips.AddDestination("127.0.0.1", 1);
        Check(targets.size() == 1, "target reuse after clear");
    } else if (mode == "unicast" || mode == "broadcast" || mode == "maximum") {
        if (mode == "maximum") payload.assign(640, 0xa5);
        Send(*first, *second, payload, mode == "broadcast");
        Check(Read(*second, first->port) == payload, "payload roundtrip");
    } else if (mode == "pool" || mode == "malformed") {
        for (int i = 0; i < (mode == "pool" ? 260 : 4); ++i) {
            std::array<char, 9> bad{1,2,3,4,5,6,7,8,9};
            sockaddr_in destination{}; destination.sin_family = AF_INET;
            destination.sin_addr.s_addr = htonl(INADDR_LOOPBACK); destination.sin_port = htons(second->port);
            int size = mode == "pool" ? 9 : i;
            Check(sendto(first->Handle(), bad.data(), size, 0, reinterpret_cast<sockaddr *>(&destination), sizeof(destination)) == size, "send malformed datagram");
            second->Poll();
            Check(second->IncomingCount() == 0 && second->IncomingUsed() == 0 && second->OutgoingUsed() == 0, "rejected packet recycles receive pool only");
        }
        Send(*first, *second, payload);
        Check(Read(*second, first->port) == payload, "transport recovers after rejected datagrams");
    } else if (mode == "session" || mode == "events") {
        Reliable sender(*first, *second), receiver(*second, *first);
        const bool duplicate = mode == "events";
        sender.Link.options = {};
        sender.Link.options.adaptive = !duplicate;
        payload = mode == "session" ? JoinPacket(true) : EventPacketBytes();
        Check(sender.Send_Packet(payload.data(), static_cast<int>(payload.size()), 1, 0) == 1, "queue reliable payload");
        ++FixtureClock;
        Check(sender.Service() == 1, "send queued payload");
        Deliver(*first, *second, receiver); // The real connection emits its ACK through UDP.
        Deliver(*second, *first, sender);
        if (duplicate) {
            Deliver(*first, *second, receiver);
            Deliver(*second, *first, sender);
        }
        Check(sender.Service() && sender.Queue->Num_Send() == 0, "ACK retires send queue");
        std::array<std::uint8_t, 600> received{}; int size = 0;
        Check(receiver.Get_Packet(received.data(), &size) == 1, "read reliable payload");
        PacketBytes bytes(received.begin(), received.begin() + size);
        Check(bytes == payload, "reliable payload roundtrip");
        Check(sender.Link.rto && !receiver.Get_Packet(received.data(), &size),
            "duplicate UDP datagrams execute only once and retire one reliable send");
        Check(mode == "session" ? AcceptJoin(bytes) : AcceptEvents(bytes), "same-version join / event decoder accepts payload");
        Check(!AcceptJoin(JoinPacket(false)), "legacy protocol version rejected");
    } else if (mode == "async") {
        Listening[0] = first.get(); Listening[1] = second.get();
        Check(first->Start_Listening() && second->Start_Listening(), "register Winsock asynchronous events");
        Sending = first.get(); auto address = Loopback();
        first->WriteTo(payload.data(), payload.size(), &address, sizeof(address), false, false, second->port);
        Sending = nullptr;
        auto deadline = GetTickCount64() + 2000;
        while (!second->IncomingCount() && GetTickCount64() < deadline) {
            Windows_Message_Handler();
            if (!second->IncomingCount()) MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        }
        Check(Read(*second, first->port) == payload, "actual asynchronous read notification");
        first->Stop_Listening(); second->Stop_Listening();
        Listening[0] = Listening[1] = nullptr;
    } else if (mode == "native") {
        NetworkFixtureSession.Type = GAME_IPX;
        IPXProtocol = 1;
        const auto channel = htons(first->port);
        first->Close();
        Check(first->Open_Socket(channel) && first->Get_Port() == first->port, "open LAN manager channel");
        auto duplicate = std::make_unique<Endpoint>();
        Check(!duplicate->Open_Socket(channel), "busy LAN channel rejected");
        BOOL broadcast = FALSE;
        int length = sizeof(broadcast);
        Check(getsockopt(first->Handle(), SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char *>(&broadcast),
                         &length) == 0 && broadcast, "LAN discovery enabled");
        Check(first->Start_Listening(), "native LAN listener");
        first->Stop_Listening();
        first->Close_Socket();
        Check(first->Open_Socket(channel), "LAN reopens after returning to menu");
        first->Broadcast(payload.data(), payload.size(), false);
        Check(first->HasLanDiscovery(), "unique LAN broadcasts on the selected channel after reentry");
        Check(!first->Get_Local_Address(-1) && !first->Get_Local_Address(first->Get_Num_Local_Addresses()),
              "local address bounds");
        first->Discard_Out_Buffers();

        // Substitute a local peer for the broadcast destination. A matching
        // Internet router alias must have no effect in a LAN session.
        NetworkFixtureSession.PacketRouterAddressTranslate = Loopback();
        Send(*first, *second, payload, true);
        Check(Read(*second, first->port) == payload, "direct LAN discovery preserves the peer");
        Send(*second, *first, payload);
        Check(Read(*first, second->port) == payload, "direct LAN reply");
        first->Close();
        Check(duplicate->Open_Socket(channel), "failed listener can retry after release");
    } else if (mode == "openfailure") {
        auto unopened = std::make_unique<Endpoint>();
        Check(!unopened->Start_Listening(), "invalid primary socket cannot start listening");
        first->Close();
        Check(first->Init() && first->OpenSocket(first->port), "reserve wildcard primary port");
        UDPInterfaceClass::UDPListenPort = first->port; // Already bound by the first instance.
        Check(!unopened->Open_Socket(INVALID_SOCKET), "primary bind failure must fail session startup");
    } else if (mode == "global") {
        IPXGlobalConnClass sender(16, 16, 600, 0xaa01, 0x1235), receiver(16, 16, 600, 0xaa01, 0x1235);
        sender.Init(); receiver.Init();
        auto target = Loopback(); payload = JoinPacket(true);
        Check(sender.Send_Packet(payload.data(), payload.size(), &target, 1, second->port, 0), "queue global join");
        FixtureClock += 3;
        PacketTransport = first.get(); Sending = first.get();
        Check(sender.Service(), "service global join");
        second->Poll();
        auto wire = Read(*second, first->port);
        PacketTransport = second.get(); Sending = second.get();
        Check(receiver.Receive_Packet(wire.data(), wire.size(), &target, first->port), "receive global join");
        // Duplicate delivery should produce another ACK but one application packet.
        Check(receiver.Receive_Packet(wire.data(), wire.size(), &target, first->port), "receive duplicate global join");
        first->Poll();
        auto ack = Read(*first, second->port);
        Check(sender.Receive_Packet(ack.data(), ack.size(), &target, second->port), "receive global ACK");
        first->Poll(); ack = Read(*first, second->port);
        Check(sender.Receive_Packet(ack.data(), ack.size(), &target, second->port), "receive duplicate global ACK");
        Check(sender.Service() && sender.Queue->Num_Send() == 0, "global ACK retires queue");
        std::array<unsigned char, 600> bytes{}; int size = 0; unsigned short product = 0;
        Check(receiver.Get_Packet(bytes.data(), &size, &target, &product), "read global join");
        Check(product == 0xaa01 && AcceptJoin({bytes.begin(), bytes.begin() + size}), "global product and same-version join preserved");
        Check(!receiver.Get_Packet(bytes.data(), &size, &target, &product), "global duplicate suppressed");
        Sending = nullptr; PacketTransport = nullptr;
    } else if (mode == "lifecycle") {
        alignas(Endpoint) std::array<unsigned char, sizeof(Endpoint)> memory;
        memory.fill(0xa5);
        auto endpoint = new (memory.data()) Endpoint;
        Check(endpoint->AlternatePosition() == 0, "alternate buffer cursor initialized");
        endpoint->~Endpoint();
        // The real socket lifecycle must release its port for the next session.
        auto port = first->port;
        first->Close();
        Check(first->Init() && first->OpenSocket(port), "closed primary port can be reopened");
        first->Close();
    } else if (mode == "router") {
        NetworkFixtureSession.ViaPacketRouter = true;
        NetNumType net{}; NetNodeType node{10, 20, 30, 40, 0, 0};
        NetworkFixtureSession.PacketRouterAddressTranslate.Set_Address(net, node, 0);
        Send(*first, *second, payload);
        std::array<unsigned char, 640> bytes{}; IPXAddressClass address;
        int size = bytes.size(), addressSize = sizeof(address); unsigned short port = 99;
        Check(second->Read(bytes.data(), size, &address, addressSize, port) == payload.size(), "router payload accepted");
        Check(address == NetworkFixtureSession.PacketRouterAddressTranslate && port == 0, "router translation preserved");
    } else Check(false, "known case");
    first->Discard_In_Buffers(); first->Discard_Out_Buffers();
    second->Discard_In_Buffers(); second->Discard_Out_Buffers();
    first.reset(); second.reset();
    DestroyWindow(MainWindow);
    std::printf("PASS: x64 LAN %s\n", argv[1]);
}
