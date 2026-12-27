// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/seasonal_art.h"
#include <algorithm>
#include <span>

namespace YR::Display::Seasonal {
using Byte = std::uint8_t;
using Bytes = std::span<const Byte>;
inline constexpr int MaxSide = 2048;
inline constexpr int MaxAsset = 8 * 1024 * 1024;

struct Image {
    int x{}, y{}, w{}, h{};
    std::vector<Byte> palette;
    Byte Pixel(int px, int py) const noexcept {
        return unsigned(px - x) < unsigned(w) && unsigned(py - y) < unsigned(h) ?
            palette[std::size_t(py - y) * w + px - x] : 0;
    }
};
inline unsigned Word(Bytes data, std::size_t at) noexcept {
    return data[at] | (unsigned(data[at+1]) << 8);
}
inline unsigned Offset(Bytes data, std::size_t at) noexcept {
    return Word(data, at) | (Word(data, at+2) << 16);
}
inline bool Header(Bytes data, unsigned count) noexcept {
    return count && count <= 4096 && data.size() >= 8 + 24*count && data.size() <= MaxAsset &&
        !Word(data,0) && Word(data,6) == count && Word(data,2) && Word(data,4) &&
        Word(data,2) <= MaxSide && Word(data,4) <= MaxSide;
}

// Read only files of known length, never decode through a borrowed game
// pointer. Some Westwood encoders pad the last transparent run beyond width.
inline bool Decode(Bytes data, unsigned count, unsigned index, Image& img) {
    if (index >= count || !Header(data,count)) return false;
    const unsigned at = 8 + index*24;
    const int width = Word(data,2), height = Word(data,4);
    const int x = Word(data,at), y = Word(data,at+2);
    const int w = Word(data,at+4), h = Word(data,at+6);
    const auto codec = data[at+8];
    const auto offset = Offset(data,at+20);
    if (!w || !h || x+w > width || y+h > height || codec > 3 ||
        offset < 8 + count*24 || offset >= data.size()) return false;
    auto end = data.size();
    for (unsigned j = 0; j < count; ++j) {
        const auto other = Offset(data,28+j*24);
        if (other > offset && other < end) end = other;
    }
    img = {x-width/2, y-height/2, w,h, std::vector<Byte>(std::size_t(w)*h)};
    auto pos = std::size_t(offset);
    if (!(codec & 2)) {
        if (img.palette.size() > end-pos) return false;
        std::memcpy(img.palette.data(), data.data()+pos, img.palette.size());
        return true;
    }
    for (int row = 0; row < h; ++row) {
        if (pos+2 > end) return false;
        const auto length = Word(data,pos);
        if (length < 2 || length > end-pos) return false;
        const auto stop = pos+length;
        pos += 2;
        int col = 0;
        while (pos < stop) {
            const auto c = data[pos++];
            if (c) {
                if (col >= w) return false;
                img.palette[std::size_t(row)*w+col++] = c;
            } else {
                if (pos >= stop || !data[pos]) return false;
                col += data[pos++];
                if (col > w && pos != stop) return false;
            }
        }
        if (col < w) return false;
    }
    return true;
}

// The threshold field is attached to the sprite centre, not to the viewport,
// animation frame or damage state. Adjacent specks join into small drifts.
inline unsigned Grain(unsigned x, unsigned y) noexcept {
    auto v = x * 0x9e3779b9u + y * 0x85ebca6bu + 0xc2b2ae35u;
    v ^= v >> 16;
    v *= 0x7feb352du;
    return (v ^ (v >> 15)) & 255;
}
inline int Patch(unsigned x, unsigned y, unsigned size) noexcept {
    const auto i = x/size, j = y/size, a = x%size, b = y%size;
    const auto top = Grain(i,j)*(size-a) + Grain(i+1,j)*a;
    const auto bottom = Grain(i,j+1)*(size-a) + Grain(i+1,j+1)*a;
    return int((top*(size-b)+bottom*b)/(size*size));
}
inline unsigned Threshold(int dx, int dy) noexcept {
    const unsigned x = 5044+dx, y = 4452+dy;
    const int value = (Patch(x,y,11)*5 + Patch(x+103,y+79,4)*3 + int(Grain(x,y))*2)/10;
    // Filtered noise clusters around mid-grey. Redistribute it so neither
    // end of the snowfall consists of a long, almost motionless tail.
    const auto t = unsigned(std::clamp(value-47,0,160));
    constexpr unsigned scale = 160*160*160;
    return 1 + (t*t*(480-2*t)*(SeasonalClock::Native-1)+scale/2)/scale;
}

// Output one indexed frame. Keep the host palette (including house remap),
// Z shape and original shadow frame. Return null for unsupported art.
inline std::shared_ptr<const SeasonalFrame> Blend(Bytes warm, Bytes snow, unsigned count,
    unsigned frame, unsigned stage) {
    if (stage >= SeasonalClock::Native) return {};
    Image a,b;
    if (!Decode(warm,count,frame,a) || !Decode(snow,count,frame,b)) return {};
    const int left = (std::min)(a.x,b.x), top = (std::min)(a.y,b.y);
    const int right = (std::max)(a.x+a.w,b.x+b.w), bottom = (std::max)(a.y+a.h,b.y+b.h);
    if (right-left > MaxSide || bottom-top > MaxSide) return {};
    auto mixed = std::make_shared<SeasonalFrame>();
    mixed->left = left + int(Word(snow,2))/2;
    mixed->top = top + int(Word(snow,4))/2;
    mixed->width = right-left;
    mixed->height = bottom-top;
    auto& out = mixed->rle;
    out.reserve(std::size_t(mixed->width+4)*mixed->height);
    unsigned intersect = 0, total = 0, changes = 0;
    for (int y = top; y < bottom; ++y) {
        const auto start = out.size();
        out.resize(start+2);
        int run = 0;
        auto skip = [&] {
            if (run) { out.push_back(0); out.push_back(Byte(run)); run = 0; }
        };
        for (int x = left; x < right; ++x) {
            const auto dry = a.Pixel(x,y), icy = b.Pixel(x,y);
            intersect += dry && icy;
            total += dry || icy;
            changes += dry != icy;
            const auto c = dry == icy || !stage || stage < Threshold(x,y) ? dry : icy;
            if (c) { skip(); out.push_back(c); }
            else if (++run == 255) skip();
        }
        skip();
        const auto length = out.size()-start;
        out[start] = Byte(length);
        out[start+1] = Byte(length >> 8);
    }
    if (!changes || !total || 100*intersect < 85*total) return {};
    return mixed;
}
} // namespace YR::Display::Seasonal
