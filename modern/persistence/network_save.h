// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "network/protocol.h"
#include <objidl.h>
#include <cstdint>

namespace NativeSave {
inline constexpr int Network = 3;

// Additional mandatory stream for x64 CnCNet saves only. The regular save
// version/layout checks still apply to the entire compound file.
struct NetworkRecord {
    std::uint64_t match;
    std::uint32_t house, map, frame, crc;
    std::uint32_t revision = 1;
    std::int32_t protocol = NetworkProtocol::Version;

    bool Write(IStorage* storage) const
    {
        IStream* stream = nullptr;
        if (FAILED(storage->CreateStream(L"YRNetwork", STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE,
            0, 0, &stream))) return false;
        ULONG bytes = 0;
        const HRESULT result = stream->Write(this, sizeof *this, &bytes);
        stream->Release();
        return SUCCEEDED(result) && bytes == sizeof *this;
    }

    bool Read(IStorage* storage)
    {
        IStream* stream = nullptr;
        if (FAILED(storage->OpenStream(L"YRNetwork", nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE,
            0, &stream))) return false;
        NetworkRecord disk{};
        STATSTG stat{};
        ULONG bytes = 0;
        const bool ok = SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME)) &&
            stat.cbSize.QuadPart == sizeof disk &&
            SUCCEEDED(stream->Read(&disk, sizeof disk, &bytes)) && bytes == sizeof disk;
        stream->Release();
        if (!ok || disk.protocol != NetworkProtocol::Version || disk.revision != 1 ||
            disk.house >= 8 || disk.house != house || disk.match != match ||
            !disk.frame || disk.frame > 0x7ffff000u) return false;
        *this = disk;
        return true;
    }
};
static_assert(sizeof(NetworkRecord) == 32);

struct NetworkLoad {
    NetworkRecord record;
    bool (*checkPlayers)(std::uint32_t frame);
};
bool LoadNetwork(const char* file, NetworkLoad& request);
bool LoadNetworkCheckpoint(ILockBytes* memory, NetworkLoad& request);
}
