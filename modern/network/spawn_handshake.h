// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../game/spawn.h"
#include "protocol.h"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace YR::Spawn {
class Handshake {
    // Native x64 wire layout. All fields are fixed-width integers, including
    // flags. No pointers, padding, bool representations or unaligned reads.
    enum Role : std::uint8_t { Guest, Host, Decline };
    struct Packet {
        char magic[4] = {'Y', 'R', 'H', '1'};
        std::uint32_t version = NetworkProtocol::Version;
        std::uint32_t gameID, seed;
        std::uint64_t settings;
        std::uint32_t rules, ai, art;
        std::uint8_t house, role, seen, count;
    };
    static_assert(std::endian::native == std::endian::little);
    static_assert(sizeof(Packet) == 40 && offsetof(Packet, gameID) == 8 && offsetof(Packet, seen) == 38);

    Packet local{};
    std::uint32_t policyVersion = 0;
    std::uint8_t houses[8]{};
    std::uint8_t everyone = 0, confirmed = 0;
    int hostIndex = -1;
    bool failed = false;
    bool declined = false;

    // Compute the comparison value once per launch. Config is local-first
    // and holds endpoint and display data that legitimately differ by peer.
    // Hash the common settings and active MultiN slots in house order only.
    static std::uint64_t Digest(const Config& cfg, const int byHouse[8])
    {
        std::uint64_t result = 14695981039346656037ULL;
        const auto add = [&](std::uint32_t value) {
            result = (result ^ value) * 1099511628211ULL;
        };
        // Old peers save mid-event. Require the same frame boundary and timer.
        add(0x4e455401);
        add(cfg.disableSaveLoad);
        add(cfg.disableSaveLoad ? 0 : cfg.autoSaveInterval);
        add(cfg.protocol);
        if (!cfg.protocol) add(cfg.maxLatencyLevel);
        add(cfg.frameSendRate);
        add(cfg.maxAhead);
        add(cfg.gameMode);
        add(cfg.gameSpeed);
        add(cfg.credits);
        add(cfg.unitCount);
        add(cfg.techLevel);
        add(cfg.bases);
        add(!cfg.startWithConstructionYard ? 0u : (*cfg.startWithConstructionYard ? 2u : 1u));
        add(cfg.bridgeDestroy);
        add(cfg.crates);
        add(cfg.shortGame);
        add(cfg.superweapons);
        add(cfg.buildOffAlly);
        add(cfg.multiEngineer);
        add(cfg.alliesAllowed);
        add(cfg.harvesterTruce);
        add(cfg.fogOfWar);
        add(cfg.mcvRedeploy);
        add(cfg.specialHouseIsAlly);
        add(cfg.continueWithoutHumans);
        add(cfg.defeatedBecomesObserver);
        add(cfg.connTimeout);
        add(cfg.reconnectTimeout);
        add(cfg.playerCount);
        add(cfg.aiPlayers);
        add(cfg.aiDifficulty);
        for (unsigned char ch : cfg.scenario) {
            add(ch);
            if (!ch) break;
        }
        for (int h = 0; h < cfg.playerCount + cfg.aiPlayers; ++h) {
            const auto& slot = cfg.slots[h];
            add(slot.country);
            add(slot.color);
            add(slot.start);
            add(slot.startingCredits);
            add(slot.difficulty);
            add(slot.handicapDifficulty);
            add(slot.allies);
            add(slot.spectator);
            if (h < cfg.playerCount) {
                for (wchar_t ch : cfg.players[byHouse[h]].name) {
                    add(ch);
                    if (!ch) break;
                }
            }
        }
        return result;
    }

public:
    // Once per launch, after the original map or the save has been read.
    // No second pass over the roster, rules INI or game mode list.
    void BindSnapshot(std::uint32_t map, std::uint32_t frame, std::uint32_t crc)
    {
        if (!map && !frame) return;
        for (auto word : {map, frame, crc})
            local.settings = (local.settings ^ word) * 1099511628211ULL;
    }

    // Bind numeric slots to the same scheme names before deriving the match key.
    void BindColors(std::uint64_t palette) noexcept {
        local.settings=(local.settings ^ palette)*1099511628211ULL;
    }
    // Fold the canonical provider manifest into both barriers. No process
    // pointers, load positions, local shortcuts or presentation channels.
    void BindModules(std::uint64_t manifest) noexcept {
        if (manifest) local.settings=(local.settings ^ manifest)*1099511628211ULL;
    }

    // Before binding a map or a resume frame, this identifies the original
    // match independently of the client's local-first order and UDP endpoints.
    std::uint64_t MatchKey() const
    {
        auto key = local.settings;
        for (auto word : {local.gameID, local.seed, local.rules, local.ai, local.art})
            key = (key ^ word) * 1099511628211ULL;
        return key;
    }

    Handshake(const Config& cfg, std::uint32_t rules, std::uint32_t ai, std::uint32_t art,
              std::uint32_t mapCrc = 0, std::uint32_t policy = 0) : policyVersion(policy)
    {
        if (cfg.mode != Mode::Network || cfg.playerCount < 2 || cfg.playerCount > 8 ||
            cfg.aiPlayers < 0 || cfg.aiPlayers > 8 - cfg.playerCount ||
            (cfg.protocol != 2 && (cfg.protocol != 0 || !cfg.maxLatencyLevel || cfg.maxLatencyLevel > 9))) {
            failed = true;
            return;
        }
        // At most eight records. Establish both directions once so each
        // name is read once (20 code units max), without sorting or allocating.
        // Polling, packet generation and receipt never scan the roster.
        int byHouse[8]{};
        for (int i = 0; i < cfg.playerCount; ++i) {
            const int h = cfg.players[i].house;
            if (h < 0 || h >= cfg.playerCount || (everyone & (1u << h))) {
                failed = true;
                return;
            }
            everyone |= std::uint8_t(1u << h);
            byHouse[h] = i;
            houses[i] = std::uint8_t(h);
        }
        local.gameID = cfg.gameID;
        local.seed = cfg.seed;
        // The map is not loaded yet. Negotiate simulation support here;
        // never include UI-only services or DLL load addresses.
        local.settings = (Digest(cfg, byHouse) ^ policyVersion) * 1099511628211ULL;
        if (mapCrc || cfg.resumeFrame) BindSnapshot(mapCrc, cfg.resumeFrame, cfg.resumeCRC);
        local.rules = rules;
        local.ai = ai;
        local.art = art;
        local.house = houses[0];
        local.role = cfg.host ? Host : Guest;
        local.count = std::uint8_t(cfg.playerCount);
        local.seen = confirmed = std::uint8_t(1u << local.house);
        if (cfg.host) hostIndex = 0;
    }

    // Second barrier, after map overrides. Reuse the agreed roster and host,
    // but not a single acknowledgement. The phase marker keeps retries from
    // either round out of the other round and the game queue.
    Handshake LoadedRules(std::uint32_t semantics, std::uint32_t types,
                          std::uint32_t features, std::uint64_t digest) const
    {
        Handshake check = *this;
        auto& packet = check.local;
        check.failed = !Complete() || local.magic[3] != '1' || semantics != (policyVersion & 1u) ||
            (!semantics && (types || features || digest)) || (semantics && !types);
        packet.magic[3] = '2';
        packet.settings = digest;
        packet.rules = semantics;
        packet.ai = types;
        packet.art = features;
        packet.seen = check.confirmed = std::uint8_t(1u << packet.house);
        return check;
    }

    static bool IsLoadedRules(const void* data, int len)
    {
        return data && len >= 4 && !std::memcmp(data, "YRH2", 4);
    }

    int Make(void* out, int capacity) const
    {
        if (failed || !out || capacity < int(sizeof(Packet))) return 0;
        std::memcpy(out, &local, sizeof local);
        return int(sizeof local);
    }

    // A mismatch may be found on the first received packet, before the
    // sender has seen us. Let waiting peers leave without a 30-second wait.
    // A received decline is terminal and never rebroadcast.
    int MakeDecline(void* out, int capacity) const
    {
        if (!failed || declined || !local.count || !out || capacity < int(sizeof(Packet))) return 0;
        Packet reply = local;
        reply.role = Decline;
        std::memcpy(out, &reply, sizeof reply);
        return int(sizeof reply);
    }

    // True consumes this round, including late packets from an old game.
    // False leaves an ordinary game datagram for the normal receiver.
    bool Accept(int peerIndex, const void* data, int len)
    {
        if (!data || len < 4 || std::memcmp(data, local.magic, 4)) return false;
        if (failed || peerIndex <= 0 || peerIndex >= local.count) return true;
        if (len != int(sizeof(Packet))) {
            // Only attribute a malformed announcement to this game if it
            // actually contains the game ID.
            if (len >= int(offsetof(Packet, seed)) &&
                !std::memcmp(static_cast<const char*>(data) + offsetof(Packet, gameID),
                             &local.gameID, sizeof local.gameID)) failed = true;
            return true;
        }
        Packet remote;
        std::memcpy(&remote, data, sizeof remote);
        if (remote.gameID != local.gameID) return true;
        if (remote.role == Decline) {
            declined = failed = true;
            return true;
        }
        const auto bit = std::uint8_t(1u << houses[peerIndex]);
        if (!NetworkProtocol::Matches_Build(remote.version) || remote.seed != local.seed ||
            remote.rules != local.rules || remote.ai != local.ai || remote.art != local.art ||
            remote.settings != local.settings || remote.count != local.count ||
            remote.house != houses[peerIndex] || remote.role > Host ||
            (remote.seen & ~everyone) || !(remote.seen & bit) ||
            (remote.role == Host && hostIndex >= 0 && hostIndex != peerIndex) ||
            (remote.role != Host && hostIndex == peerIndex) ||
            ((local.seen & bit) && remote.role == Host && hostIndex != peerIndex)) {
            failed = true;
            return true;
        }
        if (remote.role == Host) hostIndex = peerIndex;
        local.seen |= bit;
        // Acknowledgements only accumulate. A delayed first announcement
        // cannot revoke a later confirmation from the same player.
        if (remote.seen & (1u << local.house)) confirmed |= bit;
        if (local.seen == everyone && hostIndex < 0) failed = true;
        return true;
    }

    bool Failed() const { return failed; }
    bool Complete() const { return !failed && confirmed == everyone && hostIndex >= 0; }
    int HostIndex() const { return failed ? -1 : hostIndex; }
};
}
