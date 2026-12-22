// SPDX-License-Identifier: GPL-3.0-or-later
#include "bank_path.h"
#include <cstdio>
#include <limits>
#include <queue>
#include <random>
#include <vector>

using namespace YR::BankPath;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#test); return 1; } } while (false)

namespace {
constexpr int N=17, Origin=N/2;
using Grid=std::array<int,N*N>;

// Deliberately independent of the production heap, pruning and heuristic.
int Reference(const Grid& cells,int tx,int ty) {
    using Item=std::pair<int,int>;
    std::priority_queue<Item,std::vector<Item>,std::greater<Item>> open;
    Grid best;
    best.fill(std::numeric_limits<int>::max());
    best[N*N/2]=0;
    open.emplace(0,N*N/2);
    while (!open.empty()) {
        const auto [score,id]=open.top();
        open.pop();
        if (score!=best[id]) continue;
        if (id==ty*N+tx) return score<=Limit ? score : 0;
        for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i) {
            const int x=id%N+i, y=id/N+j;
            if (x<0 || y<0 || x>=N || y>=N || !(i||j)) continue;
            const auto next=y*N+x;
            if (!cells[next]) continue;
            const int candidate=score+(cells[next]*(i && j ? 362:256)+128)/256;
            if (candidate<best[next]) {
                best[next]=candidate;
                open.emplace(candidate,next);
            }
        }
    }
    return 0;
}
}

int main() {
    static Work work;
    const auto plain=[](int,int) {return 256;};
    CHECK(Step(0)==0 && Step(-1)==0 && Step(2)==256 && Step(.5f)==512);
    CHECK(Step(std::numeric_limits<float>::quiet_NaN())==0);
    CHECK(!work.Find(0,0,plain).length);
    CHECK(!work.Find(Span+1,0,plain).length);
    CHECK(work.Find(Span,0,plain).cost==Span*256);
    CHECK(work.Find(-17,0,plain).length==17);
    CHECK(work.Find(8,-8,plain).cost==8*362);
    CHECK(!work.Find(5,0,[](int x,int){return x==2 ? 0 : 256;}).length);
    for (const auto speed : {1.f,.10f}) {
        for (int side : {-1,1}) for (int across : {-1,1}) for (int gap : {1,2,4,8,16}) {
            const auto river=[&](int x,int y) {
                const int d=std::abs(y*across-6);
                if (x*side<gap && d<=3) return Step(d==3 ? .599f : speed);
                return Step(.799f);
            };
            auto path=work.Find(0,12*across,river);
            CHECK(path.length);
            int x=0,y=0;
            bool wet=false;
            for (int i=0;i<path.length;++i) {
                x+=DX[path.moves[i]];
                y+=DY[path.moves[i]];
                wet|=std::abs(y*across-6)<3 && x*side<gap;
            }
            CHECK(x==0 && y==12*across && wet==(speed==1.f));
        }
    }
    std::mt19937 rng(382);
    for (int seed=0;seed<2000;++seed) {
        Grid tiles;
        for (auto& cost:tiles) {
            constexpr int values[]={0,0,256,256,256,320,427,675,2560};
            cost=values[rng()%9];
        }
        tiles[N*N/2]=256;
        int a=rng()%N,b=rng()%N;
        if (a==Origin && b==Origin) ++a;
        const auto get=[&](int x,int y) {
            x+=Origin; y+=Origin;
            return x<0 || y<0 || x>=N || y>=N ? 0 : tiles[y*N+x];
        };
        std::array<bool,(N+2)*(N+2)> read{};
        bool repeated=false;
        const auto path=work.Find(a-Origin,b-Origin,[&](int x,int y) {
            auto& hit=read[(y+Origin+1)*(N+2)+x+Origin+1];
            repeated|=hit;
            hit=true;
            return get(x,y);
        });
        CHECK(!repeated);
        CHECK(path==work.Find<false>(a-Origin,b-Origin,get));
        CHECK(path==work.Find(a-Origin,b-Origin,get));
        CHECK(path.cost==Reference(tiles,a,b));
        int x=0,y=0,total=0;
        for (int i=0;i<path.length;++i) {
            const int d=path.moves[i];
            CHECK(d<8);
            x+=DX[d]; y+=DY[d];
            CHECK(get(x,y)>0);
            total+=Travel(get(x,y),d);
        }
        CHECK(total==path.cost && (!path.length || (x+Origin==a && y+Origin==b)));
    }
    std::puts("2000 Dijkstra comparisons, 40 river crossings and limits passed");
}
