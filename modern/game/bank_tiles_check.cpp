// SPDX-License-Identifier: GPL-3.0-or-later
#include "bank_tiles.h"
#include "bank_index.h"
#include <cstdio>
#include <random>
#include <thread>
using namespace YR::BankPath;
using namespace YR::BankPath::Tiles;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while (false)

int main() {
    static Cache cache;
    static Work work;
    static std::array<int,Side*Side> terrain;
    terrain.fill(256);
    int reads=0;
    const auto read=[&](int x,int y){ ++reads; return terrain[y*Side+x]; };
    Window boxes[]={{0,0,0,0},{0,0,0,0},{Across-1,Across-1,Across-1,Across-1}};
    Window invalid[]={Bounds(Side-1,Side-1,1,0)};
    static DryIndex dry;
    CHECK(!dry.Dry(0,0) && !dry.Dry(-1,0) && !dry.Dry(Side,0));
    for (int i=0;i<32;++i) dry.Set(48+i,7,false);
    CHECK(dry.AllDry(48,7,31,0,31) && dry.AllDry(79,7,-31,0,31));
    dry.Set(64,7,true);
    CHECK(!dry.AllDry(48,7,31,0,31) && !dry.AllDry(79,7,-31,0,31));
    CHECK(dry.Dry(63,7) && dry.Dry(65,7));
    dry.Clear();
    CHECK(!dry.Dry(63,7));
    Rate rate;
    rate.Set(0.6f,false);
    CHECK(rate.Read(0.6f,false)==Step(0.6f));
    CHECK(rate.Read(0.1f,false)==Step(0.1f));
    rate.Set(0.1f,true);
    CHECK(rate.Read(0.1f,true)==256 && !rate.Read(0.f,true));
    cache.BeginWorld();
    cache.Update(0,0,256);
    cache.Update(Side-1,Side-1,512);
    auto preloaded=cache.Acquire(boxes,read);
    CHECK(preloaded && !reads && preloaded->Get(0,0)==256 && preloaded->Get(Side-1,Side-1)==512);
    cache.Update(0,0,256);
    CHECK(cache.Current(preloaded,boxes[0]));
    cache.Update(0,0,0);
    CHECK(!cache.Current(preloaded,boxes[0]) && cache.Current(preloaded,boxes[2]));
    CHECK(preloaded->Get(0,0)==256 && !cache.Acquire(boxes,read));
    cache.BeginWorld();
    CHECK(!cache.Current(preloaded,boxes[2]));
    auto nextWorld=cache.Acquire(boxes,read);
    CHECK(nextWorld->Get(Side-1,Side-1)==0 && preloaded->Get(Side-1,Side-1)==512 && !reads);
    preloaded.reset();
    nextWorld.reset();
    cache.Reset();
    CHECK(!cache.Acquire(invalid,read));
    cache.Invalidate(-1,0);
    cache.Invalidate(Side-1,Side-1);
    auto first=cache.Acquire(boxes,read);
    CHECK(first && reads==128 && first->Get(-1,0)==0 && first->Get(Side,Side)==0);
    CHECK(cache.Acquire(boxes,read) && reads==128);
    cache.Recheck(Side-1,Side-1,[](int,int){ return 256; });
    CHECK(cache.Current(first,boxes[2]));
    terrain.back()=0;
    cache.Recheck(Side-1,Side-1,[](int,int){ return 0; });
    cache.Invalidate(Side-1,Side-1);
    CHECK(!cache.Current(first,boxes[2]) && cache.Current(first,boxes[0]));
    CHECK(!cache.Acquire(boxes,read) && reads==128);
    CHECK(first->Get(Side-1,Side-1)==256);
    first.reset();
    first=cache.Acquire(boxes,read);
    CHECK(reads==129 && first->Get(Side-1,Side-1)==0);
    cache.Reset();
    CHECK(!cache.Current(first,boxes[0]));
    terrain.back()=512;
    auto second=cache.Acquire(boxes,read);
    CHECK(second->Get(Side-1,Side-1)==512 && first->Get(Side-1,Side-1)==0);
    first.reset();
    second.reset();

    Window crossing[]={{63,1,64,1}};
    auto both=cache.Acquire(crossing,read);
    CHECK(both && both->Get(511,8)==256 && both->Get(512,8)==256);
    cache.Invalidate(512,8);
    CHECK(!cache.Current(both,crossing[0]) && cache.Current(both,Window{63,1,63,1}));
    both.reset();

    Window area[]={Bounds(128,128,0,12)};
    auto lease=cache.Acquire(area,read);
    const auto solve=[](const Lease& view,Work& scratch) {
        return scratch.Find(0,12,[&](int x,int y){return view->Get(128+x,128+y);});
    };
    const auto direct=solve(lease,work);
    CHECK(direct.cost==12*256);
    Route old;
    std::thread reader([&old,copy=lease,solve] {
        static Work async;
        old=solve(copy,async);
    });
    const auto before=reads;
    for (int x=120;x<=136;++x) {
        terrain[134*Side+x]=0;
        cache.Invalidate(x,134);
    }
    const bool rejected=!cache.Acquire(area,read) && !cache.Current(lease,area[0]);
    reader.join();
    CHECK(rejected && old==direct);
    lease.reset();
    lease=cache.Acquire(area,read);
    CHECK(reads-before==17 && solve(lease,work).cost>direct.cost);
    lease.reset();
    for (int x=120;x<=136;++x) {
        terrain[134*Side+x]=256;
        cache.Invalidate(x,134);
    }
    CHECK(solve(cache.Acquire(area,read),work)==direct);
    // For each generated search, prove that all probes are covered and
    // that patching changed cells yields the same route as uncached input.
    std::mt19937 rand(382);
    for (int i=0;i<1500;++i) {
        const int x=rand()%Side, y=rand()%Side;
        const int dx=std::clamp(int(rand()%45)-22,-x,Side-1-x);
        const int dy=std::clamp(int(rand()%45)-22,-y,Side-1-y);
        const auto w=Bounds(x,y,dx,dy);
        for (int k=0;k<30;++k) {
            const int a=std::clamp(x+int(rand()%33)-16,0,Side-1);
            const int b=std::clamp(y+int(rand()%33)-16,0,Side-1);
            terrain[b*Side+a]=rand()%2 ? 0 : 640;
            cache.Invalidate(a,b);
        }
        auto view=cache.Acquire(std::span(&w,1),read);
        CHECK(cache.Current(view,w));
        bool valid=true;
        const auto path=work.Find(dx,dy,[&](int u,int v) {
            const int a=x+u, b=y+v;
            if (unsigned(a)<Side && unsigned(b)<Side &&
                (a/Block<w.left || a/Block>w.right || b/Block<w.top || b/Block>w.bottom)) valid=false;
            return view->Get(a,b);
        });
        CHECK(valid);
        CHECK(path==work.Find<false>(dx,dy,[&](int u,int v){
            const int a=x+u, b=y+v;
            return unsigned(a)<Side && unsigned(b)<Side ? terrain[b*Side+a] : 0;
        }));
    }
    std::puts("Terrain coverage, dirty cells, reset, stale reader and 1500 differential queries passed");
}
