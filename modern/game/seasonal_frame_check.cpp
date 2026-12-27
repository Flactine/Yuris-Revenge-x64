// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/seasonal_frame.h"
#include <cstdio>

namespace {
using namespace YR::Display;
using namespace YR::Display::Seasonal;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr,"%d: %s\n",__LINE__,#c); return 1; } } while(0)

void Put(std::vector<Byte>& dst, unsigned at, unsigned v) {
    dst[at] = Byte(v);
    dst[at+1] = Byte(v>>8);
}

std::vector<Byte> Make(int canvas, int left, int width, int height, unsigned codec,
                       const std::vector<Byte>& pixels) {
    std::vector<Byte> data(32,0);
    Put(data,2,canvas); Put(data,4,height); Put(data,6,1);
    Put(data,8,left); Put(data,12,width); Put(data,14,height);
    data[16] = Byte(codec);
    Put(data,28,32);
    data.insert(data.end(),pixels.begin(),pixels.end());
    return data;
}

int Run() {
    // Differently sized canvases have the same centre-relative anchor.
    constexpr int w=320,h=24;
    std::vector<Byte> a(w*h),b(w*h);
    for (int y=0;y<h;++y) {
        for (int x=0;x<w;++x) {
            if (y==1 && x<301) continue; // multiple zero runs
            a[y*w+x] = Byte(1+x%200);
            b[y*w+x] = Byte(255-x%200);
        }
    }
    b[w-1]=0; // Snow and dry silhouettes can differ slightly.
    auto warm=Make(w+32,16,w,h,1,a);
    auto snow=Make(w+4,2,w,h,1,b);
    std::vector<Byte> previous=a;
    for (unsigned stage=0;stage<SeasonalClock::Native;++stage) {
        auto f=Blend(warm,snow,1,0,stage);
        CHECK(f && f->left==2 && f->width==w && f->top==0 && f->height==h);
        Image out;
        CHECK(Decode(Make(w+4,2,w,h,3,f->rle),1,0,out));
        if (!stage) CHECK(out.palette==a);
        for (int i=0;i<w*h;++i) {
            CHECK(out.palette[i]==a[i] || out.palette[i]==b[i]);
            if (previous[i]==b[i]) CHECK(out.palette[i]==b[i]);
        }
        CHECK(Blend(warm,snow,1,0,stage)->rle==f->rle);
        previous=out.palette;
    }
    CHECK(!Blend(warm,snow,1,0,SeasonalClock::Native));
    CHECK(!Blend(warm,snow,2,0,1) && !Blend(warm,snow,1,1,1));
    CHECK(!Blend(warm,warm,1,0,1));
    CHECK(!Blend(Make(w*3,0,w,h,1,a),snow,1,0,1));
    Image out;
    auto padded=Make(4,0,4,1,3,{6,0,16,17,0,3});
    CHECK(Decode(padded,1,0,out) && out.palette==std::vector<Byte>({16,17,0,0}));
    for (unsigned len=0;len<padded.size();++len)
        CHECK(!Decode(Bytes(padded).first(len),1,0,out));
    for (auto bad:std::vector<std::vector<Byte>>{{2,0},{0,0},{4,0,0,0},{3,0,0},{5,0,0,9,1},
        {7,0,1,1,1,1,1},{3,1,2}}) CHECK(!Decode(Make(4,0,4,1,3,bad),1,0,out));
    Put(padded,28,6);
    CHECK(!Decode(padded,1,0,out));
    std::puts("PASS aligned SHP, RLE, stable monotone coverage, mismatch and bounds");
    return 0;
}
}
int main() { return Run(); }
