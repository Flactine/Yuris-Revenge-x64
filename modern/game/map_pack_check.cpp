// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/map_pack.h"
#include "lcw_codec.h"
#include <cstdio>
#include <algorithm>

namespace {
int failures;
void Check(bool value, const char *name) {
    std::printf("%s %s\n", value ? "PASS" : "FAIL", name);
    failures += !value;
}
void Word(std::vector<std::uint8_t>& out, unsigned value) {
    out.push_back(std::uint8_t(value)); out.push_back(std::uint8_t(value >> 8));
}
std::vector<std::uint8_t> Pack(std::span<const std::uint8_t> raw, bool lzo) {
    std::vector<std::uint8_t> out;
    while (!raw.empty()) {
        auto chunk = raw.first((std::min)(std::size_t(8192), raw.size()));
        std::vector<std::uint8_t> compressed;
        if (lzo) {
            if (chunk.size() <= 238) compressed.push_back(std::uint8_t(chunk.size() + 17));
            else {
                compressed.push_back(0);
                auto left = chunk.size() - 18;
                while (left > 255) { compressed.push_back(0); left -= 255; }
                compressed.push_back(std::uint8_t(left));
            }
            compressed.insert(compressed.end(), chunk.begin(), chunk.end());
            compressed.insert(compressed.end(), {17,0,0});
        } else {
            compressed.resize(LCW::EncodedCapacity(chunk.size()));
            const auto size = LCW::Encode(chunk, compressed);
            if (size < 0) return {};
            compressed.resize(size);
        }
        Word(out, unsigned(compressed.size())); Word(out, unsigned(chunk.size()));
        out.insert(out.end(), compressed.begin(), compressed.end());
        raw = raw.subspan(chunk.size());
    }
    return out;
}
std::vector<std::uint8_t> Terrain(std::size_t records, int format) {
    std::vector<std::uint8_t> raw;
    for (std::size_t i=0;i<records;++i) {
        Word(raw, unsigned(i%511)+1); Word(raw, unsigned(i/511)+1);
        Word(raw, unsigned(i)); Word(raw, unsigned(i>>16));
        raw.push_back(std::uint8_t(i)); raw.push_back(std::uint8_t(i%15));
        if (format==5) raw.push_back(std::uint8_t(i%2));
    }
    return raw;
}
}
int main() {
    static_assert(MapLimits::Valid(400,400) && MapLimits::Valid(600,200) && MapLimits::Valid(200,600));
    static_assert(!MapLimits::Valid(401,400) && !MapLimits::Valid(-1,1) &&
        !MapLimits::Valid(400,0) && !MapLimits::Valid(2,2147483647));
    static_assert(MapPack::OverlaySide(256,256)==512 && MapPack::OverlaySide(257,256)==800);
    for (int side : {512,800,832,1024}) {
        std::vector<std::uint8_t> plane(side*side,255), recovered;
        plane[side-1]=5;
        plane[side]=6;
        plane.back()=7;
        MapPack::Buffer bytes;
        Check(MapPack::EncodeOverlay(plane,bytes) &&
            MapPack::DecodeOverlay(bytes.Bytes,recovered)==side && recovered==plane,
            "overlay stride and boundary cells survive LCW round trip");
        bytes.Bytes.pop_back();
        Check(!MapPack::DecodeOverlay(bytes.Bytes,recovered),"reject truncated overlay");
    }
    for (int format=2;format<=5;++format) {
        auto raw = Terrain(17,format);
        auto packed = format==3 ? raw : Pack(raw,format>=4);
        std::vector<std::uint8_t> decoded;
        Check(MapPack::Decode(packed,format,decoded) && raw==decoded,"each sparse format round trips last tile and height without a terminator");
        auto invalid=packed;
        invalid.pop_back();
        Check(!MapPack::Validate(invalid,format),"truncated last block or terrain record is rejected");
        raw.insert(raw.end(),404,0);
        packed = format==3 ? raw : Pack(raw,format>=4);
        Check(MapPack::Validate(packed,format),"old editor trailing terminator padding is accepted");
    }
    const std::size_t amounts[]={46000,47000};
    for(auto n:amounts) {
        auto raw=Terrain(n,5), packed=Pack(raw,true);
        Check((packed.size()>512000)==(n==47000),"fixture straddles original 512000-byte staging capacity");
        MapPack::Buffer buffer;
        Check(buffer.Append(packed.data(),int(packed.size()))==int(packed.size()) && !buffer.Failed,"read/write staging retains a full detailed map");
        std::vector<std::uint8_t> decoded;
        Check(MapPack::Decode(buffer.Bytes,5,decoded) && decoded==raw,"last record beyond old capacity survives unchanged");
    }
    auto raw=Terrain(MapPack::CellCount,5),packed=Pack(raw,true);
    Check(MapPack::Validate(packed,5),"full grid is accepted");
    auto over=Terrain(MapPack::CellCount+1,5);
    Check(!MapPack::Validate(Pack(over,true),5),"excess record count is rejected");
    MapPack::Buffer capped;
    auto size=MapPack::PackedLimit;
    std::vector<std::uint8_t> full(size,0);
    Check(capped.Append(full.data(),int(size))==int(size) && capped.Append(full.data(),1)==0 && capped.Failed && capped.Bytes.size()==size,"packed output fails without partial writes at its limit");
    auto bad=Pack(Terrain(1,5),true);bad[2]=255;bad[3]=255;
    Check(!MapPack::Validate(bad,5),"oversized advertised decompression block is rejected");
    bad={3,0,11,0,17,0,0};
    Check(!MapPack::Validate(bad,5),"LZO output shorter than advertised is rejected");
    bad={4,0,11,0,33,255,255,0};
    Check(!MapPack::Validate(bad,5),"invalid LZO backreference is rejected");
    raw.assign(128*128*4,0);
    Check(MapPack::Validate(Pack(raw,false),1),"planar version one has all three arrays");
    raw.pop_back();
    Check(!MapPack::Validate(Pack(raw,false),1),"short planar version one is rejected");
    return failures ? 1 : 0;
}
