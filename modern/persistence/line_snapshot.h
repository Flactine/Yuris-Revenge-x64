// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "persiststream.h"
#include <comdef.h>
#include <cstdint>
#include <vector>

namespace NativeSave {
// One variable-length record per active/queued site or manager. Object pointers
// live only in the native graph. An empty stream payload needs no provider.
struct LineSnapshot {
    static constexpr wchar_t Stream[] = L"YR.ProductionLines";
    static constexpr unsigned Limit = 4u << 20;
    std::vector<uint32_t> words;
    uint32_t checksum() const {
        uint32_t result=2166136261u;
        for (auto w:words) result=(result^w)*16777619u;
        return result;
    }
    bool Write(IStorage* storage) const {
        if (!storage || words.size()>Limit) return false;
        IStreamPtr stream;
        uint32_t header[]={0x314E494C, uint32_t(words.size()), checksum()};
        return SUCCEEDED(storage->CreateStream(Stream, STGM_CREATE|STGM_WRITE|STGM_SHARE_EXCLUSIVE,0,0,&stream)) &&
            SUCCEEDED(Write_Exact(stream,header,sizeof header)) &&
            (words.empty() || SUCCEEDED(Write_Exact(stream,words.data(),ULONG(words.size()*4))));
    }
    bool Read(IStorage* storage) {
        IStreamPtr stream;
        uint32_t header[3]{};
        STATSTG stat{};
        if (!storage || FAILED(storage->OpenStream(Stream,nullptr,STGM_READ|STGM_SHARE_EXCLUSIVE,0,&stream)) ||
            FAILED(Read_Exact(stream,header,sizeof header)) || header[0]!=0x314E494C || header[1]>Limit ||
            FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || stat.cbSize.QuadPart!=sizeof header+4ull*header[1]) return false;
        words.resize(header[1]);
        if ((!words.empty() && FAILED(Read_Exact(stream,words.data(),ULONG(words.size()*4)))) || header[2]!=checksum()) return false;
        for (size_t i=0;i<words.size();) {
            // owner, manager, name hash, site ID (0 for manager), cursor or (lane<<1)|global,
            // active type, count. Product tokens carry category bits and one-based registry IDs.
            if (words.size()-i<7 || words[i+6]>100000 || words[i+6]>words.size()-i-7) return false;
            i+=7+words[i+6];
        }
        return true;
    }
};
}
