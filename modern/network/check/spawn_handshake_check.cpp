// SPDX-License-Identifier: GPL-3.0-or-later
#include "../spawn_handshake.h"
#include "../spawn_latency.h"
#include "../../game/extensions/techno_policy_api.h"

#include <cstdio>
#include <cstdlib>
#include <optional>

namespace {
using namespace YR::Spawn;

void Check(bool result, const char* step)
{
    if (!result) {
        std::fprintf(stderr, "Spawn handshake failed: %s\n", step);
        std::exit(1);
    }
}

Config Room(int local, int count, int host)
{
    Config cfg;
    cfg.mode = Mode::Network;
    cfg.gameID = 0x12345678;
    cfg.playerCount = count;
    cfg.host = local == host;
    cfg.aiPlayers = count < 8 ? 1 : 0;
    for (int i = 0; i < count; ++i) {
        const int house = (local + i) % count;
        auto& peer = cfg.players[i];
        peer.house = house;
        peer.name[0] = wchar_t(0x4e00 + house);
        peer.port = std::uint16_t(41100 + house);
        auto& slot = cfg.slots[house];
        slot.country = 7 - house;
        slot.color = house;
        slot.start = house;
    }
    if (cfg.aiPlayers) cfg.slots[count] = {3, 8, -1, 2, 1, false};
    cfg.name[0] = cfg.players[0].name[0];
    return cfg;
}

struct Message {
    unsigned char bytes[64]{};
    int size;
    explicit Message(const Handshake& from, const char* marker = "YRH1") : size(from.Make(bytes, sizeof bytes))
    {
        Check(size == 40 && !std::memcmp(bytes, marker, 4), "fixed wire size and prefix");
    }
};

void DeliveryChecks()
{
    LinkTiming link;
    link.Sample(5, 1);
    Check(!link.rto && !link.Duplicate(10, 2), "no delivery changes outside live rooms");
    link.options = {};
    link.Sample(5, 2);
    link.Sample(251, 1);
    Check(!link.rto && link.Retry(25, 1) == 25, "discard ambiguous and stale RTTs");
    link.Sample(4, 1);
    Check(link.Retry(25, 0) == 25 && link.Retry(25, 1) == 12 &&
        link.Retry(25, 2) == 18 && link.Retry(25, 5) == 25 &&
        link.Retry(50, 99) == 36, "fast retry with bounded backoff");
    link.options.backoff = false;
    Check(link.Retry(25, 4) == 12 && link.Retry(7, 1) == 7, "never raise original retry");
    Check(!link.Duplicate(0xfffffff0u, 0) && link.Duplicate(0xfffffff0u, 1) &&
        link.Duplicate(43, 0) && !link.Duplicate(44, 0), "loss window across timer wrap");
    link.options.adaptive = false;
    Check(link.Duplicate(45, 0), "forced duplicate");
    link.options.copies = 1;
    Check(!link.Duplicate(46, 1), "single copy override");

    FrameGate gate;
    gate.Update(2, 0, 12, 2);
    gate.Record(0, 110, 12, 4, 4);
    gate.Record(0, 108, 12, 3, 4);
    gate.Record(0, 120, 12, 5, 4);
    gate.Record(1, 120, 8, 2, 2);
    Check(gate.Allows(0, 109, 5) && !gate.Allows(0, 110, 5) && !gate.Allows(1, 109, 3),
        "ordered evidence never covers own target or missing earlier commands");
    Check(!gate.Allows(0, 109, 65535) && FrameGate::Extend(65534, 1) == 65537 &&
        FrameGate::Extend(65537, 65533) == 65537, "wrap uses strict extended counter");
    gate.Update(2, 100, 4, 1);
    Check(!gate.Allows(0, 101, 6) && gate.guard == 128, "shrink invalidates old evidence");
    gate.Record(1, 135, 4, 3, 3);
    Check(gate.Allows(1, 132, 4), "other link ready");
    gate.Update(1, 132, 4, 1);
    Check(!gate.Allows(1, 133, 4) && !gate.before[1], "disconnect clears compacted peer slots");
}

void DynamicTiming()
{
    Latency state;
    state.Begin(7000);
    Check(!state.SampleDue(7241) && state.SampleDue(7242), "warm up from restored frame");
    for (unsigned tier = 1; tier <= 9; ++tier) {
        const unsigned lead = Latency::Lead(tier);
        Check(Latency::Level(lead) == tier && lead % tier == 0, "level and CRC alignment");
        if (tier < 9) Check(Latency::Level(lead + 1) == tier + 1, "latency boundary");
    }
    state.Observe(65535, 6);
    state.Observe(1, 6);
    Check(state.Pending() == 6, "bounded maximum over all synchronized reports");
    state.proposed = 6;
    Check(!state.Pending(), "no duplicate timing proposal");
    state.Begin(0);
    Check(!state.Pending() && !state.peak, "fresh timing epoch");
    auto a = Room(0, 2, 0), b = Room(1, 2, 0);
    a.protocol = b.protocol = 0;
    Handshake left(a, 1, 2, 3);
    Message report(left);
    const auto agrees = [&] {
        Handshake right(b, 1, 2, 3);
        return right.Accept(1, report.bytes, report.size) && !right.Failed();
    };
    Check(agrees(), "dynamic timing accepted");
    b.maxLatencyLevel = 5;
    Check(!agrees(), "different latency caps");
    b.protocol = 2;
    Check(!agrees(), "mixed timing protocols");
}

void TwoPlayers()
{
    Config alice = Room(0, 2, 1), bob = Room(1, 2, 1);
    // Local address information, translated titles and AI labels may differ.
    bob.players[1].port = 42345;
    bob.mapName[0] = L'B';
    bob.aiNamesByDifficulty = true;
    bob.uiGameMode[0] = L'B';
    bob.observerShowAI = true;
    alice.slots[0].handicapDifficulty = bob.slots[0].handicapDifficulty = 2;
    alice.slots[2].handicapDifficulty = bob.slots[2].handicapDifficulty = 0;
    Handshake guest(alice, 1, 2, 3), host(bob, 1, 2, 3);
    Message first(guest);
    Check(!guest.Complete() && guest.HostIndex() == -1 && host.HostIndex() == 0, "initial state");
    Check(first.bytes[8] == 0x78 && first.bytes[11] == 0x12 && first.bytes[38] == 1, "little endian and own bit");
    unsigned char scratch[65]{};
    Check(!host.Make(nullptr, 40) && !host.Make(scratch, 39) && !scratch[0], "no partial output");
    Check(!host.Accept(1, "GAME", 4) && !host.Accept(1, nullptr, 40) && !host.Accept(1, "YR", 2),
        "pass ordinary game traffic through");
    Check(host.Accept(1, first.bytes, first.size) && !host.Complete(), "one-way contact is insufficient");
    const int length = host.Make(scratch + 1, 64);
    Check(guest.Accept(1, scratch + 1, length) && guest.Complete() && guest.HostIndex() == 1,
        "guest recognizes host at nonzero index from an unaligned packet");
    Message final(guest);
    Check(host.Accept(1, final.bytes, final.size) && host.Complete(), "host receives final confirmation");
    auto noPolicy = guest.LoadedRules(0, 0, 0, 0);
    auto vanilla = host.LoadedRules(0, 0, 0, 0);
    const Message ready(noPolicy, "YRH2");
    vanilla.Accept(1, ready.bytes, ready.size);
    const Message echo(vanilla, "YRH2");
    noPolicy.Accept(1, echo.bytes, echo.size);
    const Message done(noPolicy, "YRH2");
    Check(vanilla.Accept(1, done.bytes, done.size) && vanilla.Complete() && noPolicy.Complete() &&
        host.LoadedRules(0, 1, 0, 0).Failed(), "both peers without optional policy");
    Check(host.Accept(1, final.bytes, final.size) && host.Accept(1, first.bytes, first.size) &&
        host.Complete() && !host.Failed(), "duplicate and out-of-order announcements");
}

void LoadedRules(std::uint32_t capabilities)
{
    const auto alice = Room(0, 2, 1), bob = Room(1, 2, 1);
    Handshake guest(alice, 1, 2, 3, 4, capabilities), host(bob, 1, 2, 3, 4, capabilities);
    Message first(guest);
    // Same v1 prefix, different optional timer support. Reject before map load.
    Handshake absent(bob, 1, 2, 3, 4), changed(bob, 1, 2, 3, 4, capabilities ^ 16u);
    Check(absent.Accept(1, first.bytes, first.size) && absent.Failed() &&
        changed.Accept(1, first.bytes, first.size) && changed.Failed(), "missing or incompatible type policy");
    constexpr auto digest = 0x1122334455667788ull;
    constexpr std::uint32_t features = 31u | PH_BUILDING_WAYPOINTS;
    Check(host.LoadedRules(1, 100, features, digest).Failed(), "cannot skip the lobby check");
    host.Accept(1, first.bytes, first.size);
    Message reply(host);
    guest.Accept(1, reply.bytes, reply.size);
    Message final(guest);
    host.Accept(1, final.bytes, final.size);
    Check(guest.Complete() && host.Complete() && guest.LoadedRules(0, 0, 0, 0).Failed() &&
        guest.LoadedRules(1, 0, 0, 0).Failed(), "required policy disappeared or failed to prepare");
    auto left = guest.LoadedRules(1, 100, features, digest);
    auto right = host.LoadedRules(1, 100, features, digest);
    Message packet(left, "YRH2");
    Check(!right.Complete() && !left.Complete() && !right.Accept(1, final.bytes, final.size) &&
        Handshake::IsLoadedRules(packet.bytes, packet.size) && !host.Accept(1, packet.bytes, packet.size),
        "each phase requires separate acknowledgements");
    auto rejects = [&](Handshake other) {
        auto receiver = right;
        Message wrong(other, "YRH2");
        return receiver.Accept(1, wrong.bytes, wrong.size) && receiver.Failed() &&
            receiver.MakeDecline(wrong.bytes, sizeof wrong.bytes) == wrong.size &&
            other.Accept(1, wrong.bytes, wrong.size) && other.Failed();
    };
    Check(rejects(guest.LoadedRules(1, 101, features, digest)) &&
        rejects(guest.LoadedRules(1, 100, 15, digest)) &&
        rejects(guest.LoadedRules(1, 100, features ^ PH_BUILDING_WAYPOINTS, digest)) &&
        rejects(guest.LoadedRules(1, 100, features, digest ^ (1ull << 63))), "type count, flags and full digest");
    right.Accept(1, packet.bytes, packet.size);
    Message response(right, "YRH2");
    left.Accept(1, response.bytes, response.size);
    Check(left.Complete() && !right.Complete(), "second phase needs a return packet");
    Message done(left, "YRH2");
    right.Accept(1, done.bytes, done.size);
    Check(right.Complete() && left.HostIndex() == 1 && right.HostIndex() == 0, "map rules confirmed");
    auto altered = guest.LoadedRules(1, 100, features, digest);
    response.bytes[37] = 0;
    Check(altered.Accept(1, response.bytes, response.size) && altered.Failed(), "host cannot change after load");
}

void EightPlayers(bool observers)
{
    std::optional<Handshake> peers[8];
    for (int i = 0; i < 8; ++i) {
        auto room = Room(i, 8, 5);
        if (observers) {
            room.slots[0].spectator = room.slots[5].spectator = room.slots[7].spectator = true;
            room.slots[0].start = room.slots[5].start = room.slots[7].start = -1;
        }
        peers[i].emplace(room, 1, 2, 3);
    }
    // Different local-first peer orders. Delay one confirmation until last.
    for (int sender = 0; sender < 8; ++sender) {
        const Message msg(*peers[sender]);
        for (int receiver = 7; receiver >= 0; --receiver) {
            if (receiver == sender) continue;
            Check(peers[receiver]->Accept((sender + 8 - receiver) % 8, msg.bytes, msg.size),
                "eight-player first contact");
        }
    }
    Check(!peers[7]->Complete(), "all players seen without full acknowledgements");
    for (int sender = 7; sender >= 0; --sender) {
        const Message msg(*peers[sender]);
        Check(msg.bytes[38] == 0xff, "every house accounted for");
        for (int receiver = 0; receiver < 8; ++receiver) {
            if (receiver == sender || (receiver == 7 && sender == 0)) continue;
            peers[receiver]->Accept((sender + 8 - receiver) % 8, msg.bytes, msg.size);
        }
    }
    Check(!peers[7]->Complete(), "one missing confirmation still blocks completion");
    const Message last(*peers[0]);
    peers[7]->Accept(1, last.bytes, last.size);
    for (int i = 0; i < 8; ++i) {
        Check(peers[i]->Complete() && peers[i]->HostIndex() == (5 + 8 - i) % 8,
            "all eight peers agree on the same host house");
    }
}

void NegativeCases()
{
    const Config guest = Room(0, 2, 1), host = Room(1, 2, 1);
    Handshake local(guest, 1, 2, 3);
    Message stale(Handshake(host, 1, 2, 3));
    stale.bytes[8] ^= 1;
    Check(local.Accept(1, stale.bytes, stale.size) && local.Accept(1, stale.bytes, stale.size - 1) &&
        !local.Failed() && !local.Complete() && local.HostIndex() == -1, "ignore old game ID");
    stale.bytes[8] ^= 1;
    Check(local.Accept(0, stale.bytes, stale.size) && local.Accept(8, stale.bytes, stale.size) &&
        local.HostIndex() == -1 && !local.Failed(), "ignore self and unknown peer");
    auto rejectVersion = [&](Handshake& recipient, std::uint32_t version) {
        Message packet = stale;
        std::memcpy(packet.bytes + 4, &version, sizeof version);
        return recipient.Accept(1, packet.bytes, packet.size) && recipient.Failed() && !recipient.Complete();
    };
    for (auto version : {0x640700C9u, 0x640700CAu, 0x640700CBu}) {
        Handshake previous(guest, 1, 2, 3);
        Check(rejectVersion(previous, version), "reject pre-merge shield and movement protocols");
    }
    Handshake future(guest, 1, 2, 3);
    Handshake prior(guest, 1, 2, 3);
    Handshake oldFields(guest, 1, 2, 3);
    Check(rejectVersion(oldFields, 0x640700BBu), "reject engine predating ordered map tags and cell crossings");
    Check(rejectVersion(oldFields, 0x640700BAu), "reject engine predating exact radiation and guarded debris");
    Handshake oldFactories(guest, 1, 2, 3);
    Check(rejectVersion(oldFactories, 0x640700B9u), "reject engine predating ordered factory clocks and independent docks");
    Handshake oldTeamTurn(guest, 1, 2, 3);
    Check(rejectVersion(oldTeamTurn, 0x640700B8u), "reject engine predating ordered team steps and GUARD deadlines");
    Handshake oldGroups(guest, 1, 2, 3);
    Check(rejectVersion(oldGroups, 0x64030017u), "reject engine without reinforcement preflight");
    Handshake oldTerrain(guest, 1, 2, 3);
    Check(rejectVersion(oldTerrain, 0x64020017u), "reject engine without synchronized terrain refresh");
    Check(rejectVersion(prior, 0x6401000fu), "reject engine without nested team scripts");
    Check(rejectVersion(local, 0x6401000cu), "reject engine without loaded rules handshake");
    Check(rejectVersion(future, NetworkProtocol::Version + 1u), "reject unknown future engine");
    Check(local.Accept(1, stale.bytes, stale.size) && local.Failed() && !local.Make(stale.bytes, 64),
        "failure cannot be cleared by a later packet");
    auto rejects = [&](Handshake other) {
        Handshake receiver(guest, 1, 2, 3);
        Message packet(other);
        return receiver.Accept(1, packet.bytes, packet.size) && receiver.Failed() && !receiver.Complete();
    };
    Handshake extension(host,1,2,3);
    extension.BindModules(0x17a5f8421001ULL);
    Check(rejects(extension), "missing simulation manifest");
    Handshake partner(guest,1,2,3);
    partner.BindModules(0x17a5f8421001ULL);
    Check(extension.MatchKey()==partner.MatchKey(), "same modules across local-first rosters");
    Handshake incompatible(guest,1,2,3);
    incompatible.BindModules(0x17a5f8421002ULL);
    Message request(extension);
    Check(incompatible.Accept(1,request.bytes,request.size) && incompatible.Failed(), "different module digest");
    Check(partner.Accept(1,request.bytes,request.size) && !partner.Failed(), "matching module digest");
    auto resumed = host;
    resumed.resumeFrame = 8000;
    resumed.resumeCRC = 354;
    Check(rejects(Handshake(resumed, 1, 2, 3)), "resuming peers cannot join a fresh match");
    auto other = guest;
    other.players[0].port = 54000;
    Check(Handshake(host, 1, 2, 3).MatchKey() == Handshake(other, 1, 2, 3).MatchKey(),
        "local-first order and new endpoint do not change the save key");
    const auto acceptsResume = [&] {
        Handshake receiver(other, 1, 2, 3);
        Message packet(Handshake(resumed, 1, 2, 3));
        return receiver.Accept(1, packet.bytes, packet.size) && !receiver.Failed();
    };
    other.resumeFrame = resumed.resumeFrame;
    other.resumeCRC = resumed.resumeCRC;
    Check(acceptsResume(), "same multiplayer snapshot");
    Handshake bound(host, 1, 2, 3);
    bound.BindSnapshot(1234, resumed.resumeFrame, resumed.resumeCRC);
    Message snapshot(bound);
    Handshake loading(other, 1, 2, 3, 1234);
    Check(loading.Accept(1, snapshot.bytes, snapshot.size) && !loading.Failed(),
        "late binding the saved map and frame reuses the original match digest");
    ++other.resumeCRC;
    Check(!acceptsResume(), "different snapshot checksum");
    other.resumeCRC = resumed.resumeCRC;
    ++other.resumeFrame;
    Check(!acceptsResume(), "different restored frame");
    other = guest;
    ++other.autoSaveInterval;
    Check(rejects(Handshake(other, 1, 2, 3)), "different network save interval");
    Check(rejects(Handshake(host, 1, 2, 3, 1234)), "different map with the same file name");
    Handshake waiting(host, 1, 2, 3, 1234), mismatch(guest, 1, 2, 3);
    Message hello(waiting);
    Check(!waiting.MakeDecline(hello.bytes, 64) && mismatch.Accept(1, hello.bytes, hello.size) &&
        mismatch.Failed() && mismatch.MakeDecline(hello.bytes, 64) == hello.size &&
        waiting.Accept(1, hello.bytes, hello.size) && waiting.Failed() &&
        !waiting.MakeDecline(hello.bytes, 64), "map mismatch notifies sender without a reply cycle");
    Check(rejects(Handshake(host, 0, 2, 3)) && rejects(Handshake(host, 1, 0, 3)) &&
        rejects(Handshake(host, 1, 2, 0)), "rules, AI or art differ");
    auto changed = [&](auto mutate) {
        Config altered = host;
        mutate(altered);
        return rejects(Handshake(altered, 1, 2, 3));
    };
    Check(changed([](Config& c) { ++c.seed; }) && changed([](Config& c) { ++c.maxAhead; }) &&
        changed([](Config& c) { c.players[1].name[0] = L'X'; }) &&
        changed([](Config& c) { c.slots[0].allies = 2; }) &&
        changed([](Config& c) { c.slots[1].spectator = true; }) &&
        changed([](Config& c) { ++c.slots[1].start; }) &&
        changed([](Config& c) { --c.slots[2].difficulty; }) &&
        changed([](Config& c) { c.startWithConstructionYard = true; }) &&
        changed([](Config& c) { c.startWithConstructionYard = false; }) &&
        changed([](Config& c) { c.shortGame = true; }), "seed, timing, name, house or match settings differ");
    Check(!changed([](Config& c) { c.disableChat = true; c.quickMatch = true; }),
        "local chat and name preferences do not affect the handshake");
    Check(changed([](Config& c) { ++c.connTimeout; }) &&
        changed([](Config& c) { ++c.reconnectTimeout; }), "load or reconnect timeout differs");
    Check(changed([](Config& c) { ++c.slots[0].startingCredits; }) &&
        changed([](Config& c) { ++c.slots[2].startingCredits; }) &&
        changed([](Config& c) { c.continueWithoutHumans = true; }) &&
        changed([](Config& c) { c.defeatedBecomesObserver = true; }), "credits or defeat settings differ");
    Check(changed([](Config& c) { c.slots[0].handicapDifficulty = 0; }) &&
        changed([](Config& c) { c.slots[2].handicapDifficulty = 1; }), "human or computer handicap differs");
    Check(changed([](Config& c) { c.host = false; }), "no host");
    Handshake duplicateHost(Room(0, 2, 0), 1, 2, 3);
    Check(duplicateHost.Accept(1, stale.bytes, stale.size) && duplicateHost.Failed(), "two hosts");
    Handshake truncated(guest, 1, 2, 3);
    Check(truncated.Accept(1, stale.bytes, stale.size - 1) && truncated.Failed(), "truncated current game packet");
    auto bad = host;
    bad.players[0].house = bad.players[1].house;
    Check(Handshake(bad, 1, 2, 3).Failed(), "duplicate house in local configuration");
    Handshake wrongPeer(Room(0, 8, 5), 1, 2, 3);
    const Message wrongHouse(Handshake(Room(2, 8, 5), 1, 2, 3));
    Check(wrongPeer.Accept(1, wrongHouse.bytes, wrongHouse.size) && wrongPeer.Failed(), "house must match sender");
}
}

int main()
{
    DeliveryChecks();
    DynamicTiming();
    TwoPlayers();
    LoadedRules(1u);  // base service only
    LoadedRules(31u); // all current tails, still v1 semantics
    EightPlayers(false);
    EightPlayers(true); // Host and two guests observing five active players.
    NegativeCases();
    std::puts("PASS x64 spawn handshake: two and eight players, settings and loaded rules");
}
