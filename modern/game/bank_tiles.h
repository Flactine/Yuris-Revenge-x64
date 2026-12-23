// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bank_path.h"
#include "map_limits.h"
#include <bit>
#include <memory>
#include <span>

namespace YR::BankPath::Tiles {
// The simulation owner tracks dirty cells. Readers only see immutable
// movement costs and cannot retain pointers to the live game.
constexpr int Side=MapLimits::Pitch, Block=8, Across=Side/Block;
constexpr int RowWords=(Across+63)/64;
static_assert(Side%Block==0 && Block*Block==64);
using Bits=std::uint64_t;
struct Window {
    int left,top,right,bottom; // inclusive block coordinates
    bool Valid() const {
        return left>=0 && left<=right && right<Across && top>=0 && top<=bottom && bottom<Across;
    }
    Bits Mask(int word) const {
        const int first=(std::max)(left-word*64,0), last=(std::min)(right-word*64,63);
        return (~Bits{}<<first) & (~Bits{}>>(63-last));
    }
};
constexpr Window Bounds(int x,int y,int dx,int dy) {
    // A probed cell p satisfies |start-p| + |p-goal| <= Radius
    // separately on each axis, even before looking up the edge cost.
    if (unsigned(x)>=Side || unsigned(y)>=Side || dx < -Span || dx>Span ||
        dy < -Span || dy>Span || unsigned(x+dx)>=Side || unsigned(y+dy)>=Side)
        return {0,0,-1,-1};
    return {(std::max)(0,x-(Radius-dx)/2)/Block,(std::max)(0,y-(Radius-dy)/2)/Block,
            (std::min)(Side-1,x+(Radius+dx)/2)/Block,(std::min)(Side-1,y+(Radius+dy)/2)/Block};
}
class Cache;
class Grid {
    friend class Cache;
    std::uint16_t cost[Side*Side]{};
public:
    // Only call inside the windows passed to Acquire.
    int Get(int x,int y) const {
        return unsigned(x)<Side && unsigned(y)<Side ? cost[y*Side+x] : 0;
    }
};
using Lease=std::shared_ptr<const Grid>;
class Cache {
    std::shared_ptr<Grid> data;
    Bits ready[Across*RowWords]{}, dirty[Across*Across]{};
public:
    Cache()=default;
    Cache(const Cache&)=delete;
    Cache& operator=(const Cache&)=delete;
    // Reset when world, rules, height or movement profile changes.
    // An outstanding lease continues to own its old storage.
    void Reset() {
        data.reset();
        std::fill_n(ready,Across*RowWords,Bits{});
        std::fill_n(dirty,Across*Across,Bits{});
    }
    // A fresh world starts completely blocked. The map loader supplies
    // all real cells in its existing pass. Off-map holes stay blocked.
    void BeginWorld() {
        Reset();
        data=std::make_shared<Grid>();
        std::fill_n(ready,Across*RowWords,~Bits{});
    }
    void Update(int x,int y,int sample) {
        if (!data || unsigned(x)>=Side || unsigned(y)>=Side) return;
        if (data->Get(x,y)==sample) return;
        if (data.use_count()==1) {
            data->cost[y*Side+x]=static_cast<std::uint16_t>(sample);
        } else Invalidate(x,y);
    }
    void Invalidate(int x,int y) {
        if (unsigned(x)>=Side || unsigned(y)>=Side) return;
        const int bx=x/Block, by=y/Block;
        const Bits bit=Bits{1}<<(bx%64);
        auto& changes=dirty[by*Across+bx];
        if (ready[by*RowWords+bx/64]&bit) ready[by*RowWords+bx/64]&=~bit;
        else if (!changes) return; // never materialized, fill the whole block later
        changes|=Bits{1}<<((y%Block)*Block+x%Block);
    }
    // Passability is also recomputed on ordinary movement. Only a
    // changed static value can invalidate this profile's frozen terrain.
    template<class Read>
    void Recheck(int x,int y,Read read) {
        if (unsigned(x)>=Side || unsigned(y)>=Side) return;
        const int bx=x/Block, by=y/Block;
        const auto changes=dirty[by*Across+bx];
        if (!(ready[by*RowWords+bx/64] & (Bits{1}<<(bx%64))) && !changes) return;
        if (changes & (Bits{1}<<((y%Block)*Block+x%Block))) return;
        if (data->Get(x,y)!=read(x,y)) Invalidate(x,y);
    }
    bool Current(const Lease& view,Window w) const {
        if (!view || view!=data || !w.Valid()) return false;
        for (int word=w.left/64;word<=w.right/64;++word) {
            const auto mask=w.Mask(word);
            for (int y=w.top;y<=w.bottom;++y)
                if (mask & ~ready[y*RowWords+word]) return false;
        }
        return true;
    }
    // Never wait for readers or build an unbounded chain of versions.
    // A missing lease means run the ordinary serial search for this batch.
    template<class Read>
    Lease Acquire(std::span<const Window> windows,Read read) {
        if (windows.empty()) return {};
        if (!data) data=std::make_shared<Grid>();
        for (auto w:windows) {
            if (!w.Valid()) return {};
            for (int word=w.left/64;word<=w.right/64;++word) {
                const auto mask=w.Mask(word);
                for (int by=w.top;by<=w.bottom;++by) {
                    Bits need=mask & ~ready[by*RowWords+word];
                    if (!need) continue;
                    if (data.use_count()!=1) return {};
                    for (;need;need&=need-1) {
                        const int bx=word*64+std::countr_zero(need);
                        auto& changes=dirty[by*Across+bx];
                        // Zero mask on a missing block means cold fill.
                        for (Bits todo=changes ? changes : ~Bits{};todo;todo&=todo-1) {
                            const int n=std::countr_zero(todo);
                            const int x=bx*Block+n%Block, y=by*Block+n/Block;
                            data->cost[y*Side+x]=static_cast<std::uint16_t>(read(x,y));
                        }
                        changes=0;
                        ready[by*RowWords+bx/64]|=Bits{1}<<(bx%64);
                    }
                }
            }
        }
        return data;
    }
};
#ifdef YR_PATH_BENCHMARK
// Installed only for the lifetime of the offline terrain experiment.
inline Cache world;
inline int prepared{}, refreshes{};
inline void (*observed)(int,int){};
struct OnRefresh {
    int x,y;
    ~OnRefresh() { if (observed) observed(x,y); }
};
#endif
}
