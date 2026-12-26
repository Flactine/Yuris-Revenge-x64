// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "network/spawn_handshake.h"
#include "game/yrpp_module_protocol.h"
#include "game/extensions/yrpp_a.h"
#include "game/spawn_save.h"
#include "game/spawn_colors.h"
#include "game/client_options.h"
#include "persistence/network_save.h"
#include "goptions.h"
#include "game/extensions/techno_policy.h"
#include <optional>
#include "geometry.h"
#include "ccfile.h"
#include "crc.h"
#include "_rules.h"
#include "globals.h"
#include "ipxmgr.h"
#include "msgloop.h"
#include "rules.h"
#include "session.h"
#include "wsproto.h"

void __fastcall FUN_0053F1F0(int);
namespace Game { extern unsigned char EnableMPSyncDebug; }

namespace YR::Spawn {
namespace {
bool MapChecksum(const char* path, unsigned& value)
{
    CCFileClass map(path);
    if (!map.Open(FileClass::READ)) return false;
    int remaining = map.Size();
    if (remaining <= 0) return false;
    CRCEngine crc;
    // Before loading a match we only have a path. Read its bytes once in
    // bounded chunks; identical spawnmap.ini names and lengths cannot
    // establish that every machine has the same map.
    char bytes[16384];
    while (remaining) {
        int count = remaining < int(sizeof bytes) ? remaining : int(sizeof bytes);
        if (map.Read(bytes, count) != count) return false;
        crc(bytes, count);
        remaining -= count;
    }
    value = crc();
    return true;
}

// The stock multiplayer pump services IPX queues even with zero connections.
// Supply only the queue lifecycle. Never initialize Winsock or bind a port.
class LocalTransport final : public WinsockInterfaceClass {
public:
    bool Open_Socket(SOCKET) override { return true; }
    bool Start_Listening() override { return true; }
    void Stop_Listening() override {}
    void Close_Socket() override {}
    int Read(void*, int&, void*, int&, unsigned short&) override { return 0; }
    void WriteTo(void*, int, void*, int, bool, bool, unsigned short) override {}
    void Broadcast(void*, int, bool) override {}
};

void ConfigureSession(const Config& config)
{
    FUN_0053F1F0(1);
    clientOptions.ApplyDebug(config.quickMatch, Session.EnableMultiplayerDebug,
        Session.DrawMPDebugStats, Game::EnableMPSyncDebug);
    Session.NetOpen = false;
    Session.ViaPacketRouter = false;
    Session.UsePacketRouter = false;
    Session.UniqueID = config.gameID;
    Session.CommProtocol = COMM_PROTOCOL_MULTI_E_COMP;
    Session.FrameSendRate = config.frameSendRate;
    Session.MaxAhead = config.maxAhead;
    Session.LatencyFudge = Session.PrecalcMaxAhead = Session.PrecalcDesiredFrameRate = 0;
}

// A spawned game has a fixed roster, no lobby discovery. The queue and
// retransmission protocol above this layer is the ordinary LAN game code.
class SpawnTransport final : public WinsockInterfaceClass {
    const Config& config;
    Handshake hello;
    sockaddr_in endpoints[8]{};
    IPXAddressClass addresses[8];
    int byHouse[8]{};
    std::optional<Handshake> loaded;

    // Optional CnCNet routing IDs precede the native x64 datagram. The
    // sender's house is a constant-time index even for peers sharing an IP.
    struct Datagram {
        unsigned short from, to;
        unsigned char house;
        unsigned char game[4], crc[4], data[WS_INTERNET_BUFFER_LEN];
    };
    static constexpr int Header = offsetof(Datagram, data);
    static constexpr unsigned AwaitingReply = 0x80;
    static_assert(Header == 13);

    void Send(int peer, const void* data, int size, bool waiting = false)
    {
        if (!data || size <= 0 || size > WS_INTERNET_BUFFER_LEN || peer <= 0 || peer >= config.playerCount) return;
        WinsockBufferType buffer;
        buffer.BufferLen = size;
        memcpy(buffer.Buffer, data, size);
        Build_Packet_CRC(&buffer);
        Datagram packet;
        packet.from = htons(config.players[0].port);
        packet.to = htons(config.players[peer].port);
        packet.house = static_cast<unsigned char>(config.players[0].house | (waiting ? AwaitingReply : 0));
        memcpy(packet.game, &config.gameID, 4);
        memcpy(packet.crc, &buffer.CRC, 4);
        memcpy(packet.data, buffer.Buffer, size);
        const int skip = config.tunnelPort ? 0 : 4;
        sendto(Socket, reinterpret_cast<const char*>(&packet) + skip, size + Header - skip, 0,
            reinterpret_cast<const sockaddr*>(&endpoints[peer]), sizeof(sockaddr_in));
    }

    void SendAll(const void* data, int size, bool waiting = false)
    {
        // Once per broadcast or handshake retry. Direct and tunnel mode
        // both require a separate datagram per destination (1..7).
        for (int i = 1; i < config.playerCount; ++i) Send(i, data, size, waiting);
    }

    void Announce(const Handshake& round, int peer = 0)
    {
        unsigned char body[64];
        const int size = round.Make(body, sizeof body);
        if (peer) Send(peer, body, size);
        else SendAll(body, size, !round.Complete());
    }

public:
    SpawnTransport(const Config& cfg, const Handshake& match) : config(cfg), hello(match) {}

    ~SpawnTransport() override { Discard_In_Buffers(); }

    ProtocolEnum Get_Protocol() override { return PROTOCOL_UDP; }
    int Protocol_Event_Message(SOCKET) override { return WM_UDPASYNCEVENT; }

    bool Open_Socket(SOCKET) override
    {
        if (hello.Failed() || Socket != INVALID_SOCKET) return false;
        // Populate routes once at launch. A separate index for all possible
        // IPs/ports would require extra storage and still need validation.
        for (int i = 1; i < config.playerCount; ++i) {
            const Peer& peer = config.players[i];
            byHouse[peer.house] = i;
            addresses[i] = Session.Players[i]->Address;
            auto& target = endpoints[i];
            target.sin_family = AF_INET;
            target.sin_port = htons(config.tunnelPort ? config.tunnelPort : peer.port);
            target.sin_addr.s_addr = inet_addr(config.tunnelPort ? config.tunnelIp : peer.ip);
            if (!target.sin_addr.s_addr || target.sin_addr.s_addr == INADDR_NONE) return false;
        }
        Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (Socket == INVALID_SOCKET) return false;
        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_port = config.tunnelPort ? 0 : htons(config.players[0].port);
        if (!Set_Socket_Options() || bind(Socket, reinterpret_cast<sockaddr*>(&local), sizeof local)) {
            Close_Socket();
            return false;
        }
        return true;
    }

    void WriteTo(void* data, int size, void* address, int length, bool, bool, unsigned short) override
    {
        if (!address || length < int(sizeof(IPXAddressClass))) return;
        NetNodeType node;
        static_cast<IPXAddressClass*>(address)->Get_Node(node);
        if (node[3] && node[3] <= config.playerCount) Send(byHouse[node[3] - 1], data, size);
    }

    void Broadcast(void* data, int size, bool) override
    {
        SendAll(data, size);
    }

    int Message_Handler(HWND, UINT message, WPARAM socketId, LPARAM event) override
    {
        if (message != WM_UDPASYNCEVENT || socketId != Socket || WSAGETSELECTEVENT(event) != FD_READ) return 0;
        sockaddr_in source{};
        int length = sizeof source;
        Datagram packet;
        const int skip = config.tunnelPort ? 0 : 4;
        const int bytes = recvfrom(Socket, reinterpret_cast<char*>(&packet) + skip, sizeof packet - skip,
            0, reinterpret_cast<sockaddr*>(&source), &length);
        if (bytes <= Header - skip) return 0;
        const bool waiting = (packet.house & AwaitingReply) != 0;
        packet.house &= ~AwaitingReply;
        if (packet.house >= config.playerCount ||
            memcmp(packet.game, &config.gameID, 4)) return 0;
        const int peer = byHouse[packet.house];
        if (!peer || endpoints[peer].sin_addr.s_addr != source.sin_addr.s_addr ||
            endpoints[peer].sin_port != source.sin_port) return 0;
        if (config.tunnelPort && (ntohs(packet.from) != config.players[peer].port ||
            ntohs(packet.to) != config.players[0].port)) return 0;
        WinsockBufferType received;
        received.BufferLen = bytes + skip - Header;
        memcpy(&received.CRC, packet.crc, 4);
        memcpy(received.Buffer, packet.data, received.BufferLen);
        if (!Passes_CRC_Check(&received)) return 0;
        // A faster peer may send YRH2 while our map is loading. Do not
        // acknowledge until we have our own digest; its next retry suffices.
        if (Handshake::IsLoadedRules(received.Buffer, received.BufferLen)) {
            if (loaded && loaded->Accept(peer, received.Buffer, received.BufferLen) &&
                loaded->Complete() && waiting) Announce(*loaded, peer);
            return 0;
        }
        if (hello.Accept(peer, received.Buffer, received.BufferLen)) {
            // Do not turn two finished players into an echo loop.
            if (hello.Complete() && waiting) Announce(hello, peer);
            return 0;
        }
        if (!hello.Complete() || InBuffers.Count() >= WS_MAX_STATIC_BUFFERS) return 0;
        auto* item = static_cast<WinsockBufferType*>(Get_New_In_Buffer());
        if (!item) return 0;
        memset(item->Address, 0, sizeof item->Address);
        static_assert(sizeof(IPXAddressClass) <= sizeof item->Address);
        memcpy(item->Address, &addresses[peer], sizeof(IPXAddressClass));
        item->SrcPort = 0;
        item->BufferLen = received.BufferLen;
        memcpy(item->Buffer, received.Buffer, item->BufferLen);
        if (!InBuffers.Add(item)) {
            if (item->IsAllocated) delete item;
            else { item->InUse = false; --InBuffersUsed; }
        }
        return 0;
    }

    int Connect() { return Exchange(hello); }

    int Confirm(const GameExtensions::TechnoRuleSummary& policy)
    {
        if (loaded) return -2;
        loaded.emplace(hello.LoadedRules(policy.semantics, policy.types, policy.features, policy.digest));
        loaded->BindModules(GameExtensions::ModuleProtocol::Loaded());
        return Exchange(*loaded);
    }

private:
    int Exchange(Handshake& round)
    {
        const auto deadline = GetTickCount64() + 30000;
        ULONGLONG next = 0;
        while (!round.Complete() && !round.Failed()) {
            const auto now = GetTickCount64();
            if (now >= deadline) return -1;
            if (now >= next) {
                Announce(round);
                next = now + 250;
            }
            Windows_Message_Handler();
            if (!round.Complete()) MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        }
        if (round.Failed()) {
            unsigned char refusal[64];
            const int size = round.MakeDecline(refusal, sizeof refusal);
            if (size) Broadcast(refusal, size, false);
            return -2;
        }
        Announce(round);
        return round.HostIndex();
    }
};
}

bool ConfirmTechnoRules()
{
    auto* transport = dynamic_cast<SpawnTransport*>(PacketTransport);
    if (!transport) return Fail(L"Missing multiplayer transport for the loaded rules check.");
    const auto policy = GameExtensions::TechnoRules();
    const int host = transport->Confirm(policy);
    if (host == -1) return Fail(L"Timed out waiting for the other players to confirm the loaded rules.");
    if (host < 0) return Fail(L"The loaded type rules or simulation module settings differ or could not be prepared.");
    if (policy.semantics) GameExtensions::TechnoPolicy::ConfirmNetwork();
    GameExtensions::Modules::ConfirmNetwork();
    return true;
}


bool StartLocalMultiplayer(const Config& config)
{
    if (!config.LocalMultiplayer() || Session.Type != GAME_SKIRMISH || PacketTransport ||
        Session.NumPlayers != 1 || Session.Players.Count() != 1 || !Session.Players[0])
        return Fail(L"Forced multiplayer requires exactly one local skirmish player.");

    auto& local = *Session.Players[0];
    NetNumType net{};
    NetNodeType address{};
    local.Address.Set_Address(net, address, 0);
    Session.HostAddress = local.Address;
    wcsncpy_s(Session.MasterPlayerName, local.Name, _TRUNCATE);
    wcsncpy_s(Session.GameName, local.Name, _TRUNCATE);
    Session.Type = GAME_IPX;
    ConfigureSession(config);
    PacketTransport = new LocalTransport;
    if (!Ipx.Init() || Ipx.Num_Connections() != 0) {
        delete PacketTransport;
        PacketTransport = nullptr;
        Session.Type = GAME_SKIRMISH;
        return Fail(L"Unable to initialize local multiplayer queues.");
    }
    Session.LoadGame = config.mode == Mode::Load;
    Session.EmergencySave = false;
    Ipx.Set_Timing(30, static_cast<unsigned>(-1), 600);
    return true;
}

bool StartNetwork(Config& config)
{
    if (PacketTransport || Session.Players.Count() != config.playerCount)
        return Fail(L"Network session was not initialized correctly.");
    // Capture the launch rules before a scenario applies any map overrides.
    Handshake match(config, RulesClass::Get_Rule_Unique_ID(), RulesClass::Get_AI_Unique_ID(),
        RulesClass::Get_Art_Unique_ID(), 0, GameExtensions::TechnoPolicy::Capabilities());
    if (match.Failed()) return Fail(L"Invalid network roster.");
    GameExtensions::ModuleProtocol::network=0;
    match.BindModules(GameExtensions::ModuleProtocol::Declared());
    match.BindColors(ColorSignature());
    config.networkKey = match.MatchKey();
    if (config.saveGame[0]) {
        NativeSave::NetworkLoad load{{config.networkKey, unsigned(config.players[0].house), 0, 0, 0},
            CheckRestoredPlayers};
        const auto path = SavePath(config.saveGame, &config);
        if (!NativeSave::LoadNetwork(path.c_str(), load))
            return Fail(L"Cannot resume this .NET save. Use your own x64 save for the same match and player slots.");
        BindRestoredObserver(config);
        config.networkMap = load.record.map;
        config.resumeFrame = load.record.frame;
        config.resumeCRC = load.record.crc;
        Session.LoadGame = true;
        Session.EmergencySave = false;
        Options.GameSpeed = Session.Options.GameSpeed;
    } else if (!MapChecksum(config.scenario, config.networkMap)) {
        return Fail(L"Unable to read the multiplayer map.");
    }
    ConfigureSession(config);
    match.BindSnapshot(config.networkMap, config.resumeFrame, config.resumeCRC);
    auto* transport = new SpawnTransport(config, match);
    PacketTransport = transport;
    const auto abort = [&](const wchar_t* message) {
        PacketTransport = nullptr;
        delete transport;
        Session.Type = GAME_NORMAL;
        return Fail(message);
    };
    if (!transport->Init() || !Ipx.Init()) return abort(L"Unable to open the configured multiplayer port.");
    const int host = transport->Connect();
    if (host == -2) return abort(L"Different x64 protocol, Phobos rule support, game data, host or multiplayer settings.");
    if (host < 0) return abort(L"Timed out waiting for the other x64 players.");
    Session.HostAddress = Session.Players[host]->Address;
    wcscpy_s(Session.MasterPlayerName, config.players[host].name);
    wcscpy_s(Session.GameName, config.players[host].name);
    if (config.saveGame[0] && !ConfirmTechnoRules()) return abort(L"Resume rule negotiation failed.");
    Ipx.Set_Timing(30, static_cast<unsigned>(-1), 600);
    return true;
}
}
