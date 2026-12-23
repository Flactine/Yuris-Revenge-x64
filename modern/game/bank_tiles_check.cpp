// SPDX-License-Identifier: GPL-3.0-or-later
#include "bank_tiles.h"
#include "bank_index.h"
#include "flat_rows.h"
#include "corridor.h"
#include "local_flow.h"
#include <cstdio>
#include <random>
#include <thread>
using namespace YR::BankPath;
using namespace YR::BankPath::Tiles;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while (false)

int main() {
    using YR::Navigation::LocalFlow;
    {
        LocalFlow field;
        LocalFlow::Key k{101,77,2,1,3,0,233,200,2};
        constexpr unsigned east[]={1005,1002,1006};
        const auto open=[](int,int) { return true; };
        CHECK(!field.Request(k,65,0) && !field.Request(k,20,13));
        CHECK(!field.Extend(50,east,open));
        const auto activate=[&]() {
            for (int n=1;n<LocalFlow::Threshold;++n) {
                CHECK(!field.Request(k,20,n));
                CHECK(!field.Request(k,20,n)); // one stalled caller cannot build a field
            }
            CHECK(field.Request(k,20,LocalFlow::Threshold));
            return 0;
        };
        CHECK(activate()==0);
        CHECK(field.Extend(20,east,open)>0);
        CHECK(field.Request(k,16,-4) && field.Extend(16,east,open)==0);
        CHECK(field.Extend(64,east,open)==44*9);
        for (int n=1;n<=64;++n) for (int t=-LocalFlow::Radius;t<=LocalFlow::Radius;++t) {
            const auto& node=field.At(n,t);
            if (std::abs(t)>n) { CHECK(node.cost==LocalFlow::Infinite); continue; }
            CHECK(node.direct && node.step==(t<0)-(t>0));
            CHECK(node.cost==n*1002+std::abs(t)*(t>0 ? 3 : 4));
            CHECK(node.cost==field.At(n-1,t+node.step).cost+east[node.step+1]);
        }
        for (auto member:{&LocalFlow::Key::house,&LocalFlow::Key::height,&LocalFlow::Key::zone,
                          &LocalFlow::Key::speed,&LocalFlow::Key::x,&LocalFlow::Key::y,&LocalFlow::Key::facing}) {
            auto other=k;
            ++(other.*member);
            CHECK(!field.Request(other,24,1));
        }
        ++k.generation;
        // A topology edit must not issue a second field in the same tick.
        for (int n=1;n<=LocalFlow::Threshold;++n) CHECK(!field.Request(k,20,n));
        ++k.frame;
        CHECK(activate()==0 && field.At(20,1).cost==LocalFlow::Infinite);
        field.Extend(10,east,[](int n,int t) { return n!=2 || t!=0; });
        CHECK(field.At(2,0).cost==LocalFlow::Infinite);
        CHECK(!field.At(3,0).direct && field.At(3,0).cost==3013);
        CHECK(field.At(3,0).step==-1);
        ++k.frame;
        CHECK(activate()==0);
        field.Extend(10,east,[](int n,int) { return n!=5; });
        CHECK(field.At(4,0).direct && field.At(6,0).cost==LocalFlow::Infinite);
    }
    using YR::Navigation::Corridor;
    Corridor pool;
    Corridor::Lane lane{};
    Corridor::Key key{101,77,2,1,3,64,0};
    int moves[64]{};
    CHECK(!Corridor::Span(0,0) && !Corridor::Span(-7,0) && !Corridor::Span(8,9));
    CHECK(Corridor::Span(0,-8)==8 && Corridor::Span(-64,64)==64 && !Corridor::Span(0,65));
    CHECK(!pool.Lookup(key,100,100,lane));
    moves[63]=1;
    pool.Learn(key,100,100,64,0,moves);
    moves[63]=0;
    pool.Learn(key,100,100,63,0,moves);
    CHECK(!pool.Lookup(key,100,100,lane));
    pool.Learn(key,100,100,64,0,moves);
    CHECK(pool.Lookup(key,116,84,lane) && lane.length==64 && lane.facing==0);
    CHECK(!pool.Lookup(key,117,100,lane) && !pool.Lookup(key,100,83,lane));
    for (auto member:{&Corridor::Key::frame,&Corridor::Key::house,&Corridor::Key::speed,
                      &Corridor::Key::zone,&Corridor::Key::dx,&Corridor::Key::dy}) {
        auto other=key;
        ++(other.*member);
        CHECK(!pool.Lookup(other,100,100,lane));
    }
    auto next=key;
    ++next.generation;
    CHECK(!pool.Lookup(next,100,100,lane));
    pool.Learn(next,100,100,64,0,moves);
    CHECK(!pool.Lookup(key,100,100,lane) && pool.Lookup(next,100,100,lane));

    // Compare against MapClass::In_Local_Radar's original inequalities.
    // Alternate maps, local play areas, heights, and a restored old area.
    YR::Navigation::FlatRows rows;
    CHECK(!rows.Inside(200,200,0));
    const int bounds[][5]={{200,0,0,200,225},{200,15,31,130,122},
                           {81,2,3,76,64},{200,0,0,200,225}};
    for (const auto& box:bounds) {
        const auto [width,left,top,w,h]=box;
        rows.SetBounds(width,left,top,w,h);
        for (int z:{0,1,12,0}) {
            for (int y=0;y<512;++y) {
                for (int x=0;x<512;++x) {
                    const bool inside=x+y>width+2*top+z && x+y<=width+2*(top+h+1)+z &&
                        x-y<2*(left+w)-width && y-x<width-2*left;
                    CHECK(rows.Inside(x,y,z)==inside);
                }
            }
        }
    }
    CHECK(!rows.Inside(512,200,0) && !rows.Inside(200,-1,0) &&
          !rows.Inside(-1,200,0) && !rows.Inside(200,512,0));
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
    // Every alignment, including windows straddling two 64-bit words.
    CHECK(!dry.OpenDestination(64,6));
    for (int y=0;y<=12;++y)
        for (int x=0;x<512;++x) dry.Set(x,y,false);
    CHECK(!dry.OpenDestination(5,6) && !dry.OpenDestination(506,6));
    CHECK(!dry.OpenDestination(6,5) && !dry.OpenDestination(505,506));
    for (int x=6;x<=505;++x) {
        CHECK(dry.OpenDestination(x,6));
        for (int dx : {-6,0,6}) {
            dry.Set(x+dx,dx+6,true);
            CHECK(!dry.OpenDestination(x,6));
            dry.Set(x+dx,dx+6,false);
        }
    }
    dry.Set(64,0,true);
    CHECK(dry.OpenDestination(57,6) && !dry.OpenDestination(58,6));
    dry.Clear();
    CHECK(!dry.OpenDestination(57,6));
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
