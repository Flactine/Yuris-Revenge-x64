// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "lcw_codec.h"
#include <cstdint>
#include <cstring>
#include <memory>

namespace GameExtensions::OverlayPack {
constexpr int block=8192;
constexpr int empty=0xffff;
constexpr int Limit(int size) noexcept {
    return ((size+block-1)/block)*int(4+LCW::EncodedCapacity(block));
}
constexpr bool Valid(int id,int count) noexcept {
    return id==empty || (id>=0 && id<empty && id<count);
}
// LCW blocks are independent. A single linear pass over compressed blocks
// is needed at scenario load/export. The native x64 word order is LE.
inline int Pack(const uint8_t* src,int size,uint8_t* dst,int capacity) {
    int out=0;
    while (size>0) {
        const int n=size<block ? size : block;
        if (capacity-out<4+int(LCW::EncodedCapacity(n))) return 0;
        const int used=LCW::Encode({src,size_t(n)},{dst+out+4,size_t(capacity-out-4)});
        if (used<=0 || used>int(LCW::EncodedCapacity(n))) return 0;
        const uint16_t h[2]={uint16_t(used),uint16_t(n)};
        std::memcpy(dst+out,h,4);
        src+=n;
        size-=n;
        out+=used+4;
    }
    return out;
}
inline bool Unpack(const uint8_t* src,int packed,uint8_t* dst,int size) {
    while (size>0) {
        if (packed<4) return false;
        uint16_t h[2];
        std::memcpy(h,src,4);
        src+=4;
        packed-=4;
        if (!h[0] || h[0]>packed || h[0]>LCW::EncodedCapacity(block) ||
            !h[1] || h[1]>block || h[1]>size ||
            LCW::Decode({src,h[0]},{dst,h[1]})!=h[1]) return false;
        size-=h[1];
        dst+=h[1];
        src+=h[0];
        packed-=h[0];
    }
    return !packed;
}
template<class Ini>
bool Read(const Ini& ini,const char* name,void* dst,int size,uint8_t* scratch) {
    const int len=ini.Get_UUBlock(name,scratch,Limit(size)+1);
    return len>0 && len<=Limit(size) && Unpack(scratch,len,static_cast<uint8_t*>(dst),size);
}
}
