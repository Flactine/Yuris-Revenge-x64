// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "persiststream.h"
#include <comdef.h>
#include <cstdint>
#include <vector>

namespace NativeSave {
struct ModuleSnapshot {
    static constexpr wchar_t Stream[]=L"YR.SimulationModules";
    static constexpr unsigned Limit=36u<<20;
    std::vector<uint8_t> bytes;
    uint32_t Checksum() const noexcept {
        // Once per stream write/read, cover every byte including private data.
        uint32_t sum=2166136261u;
        for (auto byte:bytes) sum=(sum^byte)*16777619u;
        return sum;
    }
    bool Write(IStorage* storage) const {
        if (!storage || bytes.size()>Limit || bytes.empty()) return false;
        IStreamPtr stream;
        uint32_t header[]={uint32_t(bytes.size()),Checksum()};
        return SUCCEEDED(storage->CreateStream(Stream,STGM_CREATE|STGM_WRITE|STGM_SHARE_EXCLUSIVE,0,0,&stream)) &&
            SUCCEEDED(Write_Exact(stream,header,sizeof header)) &&
            SUCCEEDED(Write_Exact(stream,bytes.data(),ULONG(bytes.size())));
    }
    bool Read(IStorage* storage) try {
        IStreamPtr stream;
        uint32_t h[2]{};
        STATSTG stat{};
        if (!storage || FAILED(storage->OpenStream(Stream,nullptr,STGM_READ|STGM_SHARE_EXCLUSIVE,0,&stream)) ||
            FAILED(Read_Exact(stream,h,sizeof h)) || h[0]<172 || h[0]>Limit ||
            FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || stat.cbSize.QuadPart!=sizeof h+h[0]) return false;
        bytes.resize(h[0]);
        return SUCCEEDED(Read_Exact(stream,bytes.data(),h[0])) && Checksum()==h[1];
    } catch (...) { return false; }
};
}
