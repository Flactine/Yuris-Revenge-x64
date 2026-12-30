// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/parallel.h"
#include "ecs/assault_routes.h"
#include "ecs/shroud_frames.h"
#include "shroud_changes.h"
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (0)

namespace {
#include "ecs/assault_routes_check.inc"

int CheckShroudFrames()
{
    // A rectangle inside the larger cell array gives the five diagonal
    // runs different lengths. Include all 256 neighbour masks in each plane.
    constexpr int w = 181, h = 127, x0 = 17, y0 = 5;
    constexpr int dx[]{1,1,1,0,-1,-1,-1,0}, dy[]{-1,0,1,1,1,0,-1,-1};
    std::vector<unsigned char> flags(w * h);
    for (int i = 0; i < w*h; ++i) flags[i] = (i * 37 + i / 17) % 16;
    for (unsigned mask = 0; mask < 256; ++mask) {
        const int pos = 3 + int(mask % 16) * 4 + (3 + int(mask / 16) * 4) * w;
        flags[pos] = 5;
        for (int bit = 0; bit < 8; ++bit)
            flags[pos + dx[bit] + dy[bit] * w] = (mask >> bit) & 1 ? 4 : 1;
    }
    const auto expected = [&](int pos, int mapped) {
        if (!(flags[pos] & mapped)) return flags[pos] & (2 * mapped) ? -1 : -2;
        unsigned mask{};
        for (int bit = 0; bit < 8; ++bit)
            if (!(flags[pos + dx[bit] + dy[bit] * w] & mapped)) mask |= 1u << bit;
        return int(CellShadow::Frames[mask]);
    };
    YR::ECS::ShroudFrames frames;
    for (bool fog : {false, true}) {
        CHECK(frames.Begin());
        for (int d = 0; d < w + h - 1; ++d) {
            for (int x = (std::max)(0, d - h + 1); x <= (std::min)(w - 1, d); ++x) {
                const int y = d - x, f = flags[x + y * w];
                CHECK(frames.Add(x + x0, y + y0, f & 1, f & 2, f & 4, f & 8));
            }
        }
        char a{}, b{};
        CHECK(!frames.Read(x0 + 1, y0 + 1, fog, a, b));
        YR::ECS::WorkTotals work{};
        CHECK(frames.Prepare(fog, [&](unsigned n, unsigned grain, auto&& compute) {
            if (fog) YR::ECS::ParallelFor(n, grain, compute, &work);
            else while (n) { --n; compute(n, n + 1); }
        }));
        if (fog) CHECK(work.batches == 1 && work.items == w + h - 5 && work.offloaded <= work.items);
        CHECK(!frames.Read(x0 + 1, y0 + 1, !fog, a, b));
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            a = b = 77;
            const bool inside = x && y && x < w - 1 && y < h - 1;
            CHECK(frames.Read(x0 + x, y0 + y, fog, a, b) == inside);
            CHECK(a == (inside ? expected(x + w * y, 1) : 77));
            CHECK(b == (inside && fog ? expected(x + w * y, 4) : 77));
        }
        frames.Cancel();
        CHECK(!frames.Read(x0 + 1, y0 + 1, fog, a, b));
    }
    // Missing slot, out-of-order diagonal, invalid location and reuse.
    CHECK(frames.Begin() && frames.Add(1, 3, true, false, true, true));
    CHECK(!frames.Add(3, 1, true, true, false, false));
    CHECK(frames.Begin() && frames.Add(3, 1, true, true, false, false));
    CHECK(!frames.Add(1, 1, false, false, true, true));
    CHECK(frames.Begin() && !frames.Add(MapLimits::Pitch, 1, true, true, true, true));
    CHECK(frames.Begin() && frames.Add(1, 1, false, false, false, false));
    CHECK(!frames.Prepare(true, [](unsigned, unsigned, auto&&) {}));
    CHECK(CellShadow::Frames[0] == -1 && CellShadow::Frames[255] == -2);
    return 0;
}

int CheckWords()
{
    // Pure candidate extraction: sparse diagonal order, x=63/64 boundaries,
    // visibility notifications, additions/removals and existing pending bits.
    {
        static YR::ECS::FogCandidates candidates;
        struct Flags { unsigned key, value; };
        std::vector<Flags> flags;
        static ShroudChanges::Mask valid;
        std::memset(&valid,0,sizeof valid);
        for (unsigned diagonal=100;diagonal<750;diagonal+=7)
            for (unsigned x : {63u,64u,95u})
                flags.push_back({diagonal*MapLimits::Pitch+x,unsigned(flags.size()%8)});
        std::vector<unsigned> expected, actual, reverse;
        for (auto flag : flags) valid.Set(flag.key);
        auto snapshot=[&](unsigned word) { return valid.bits[word]; };
        auto dispatch=[](unsigned count,auto&& fn) {
            YR::ECS::ParallelFor(count,YR::ECS::FogCandidates::WordsPerJob,fn);
        };
        auto backwards=[](unsigned count,auto&& fn) {
            // Deliberately reverse completion order of independent ranges.
            while (count) { const unsigned begin=count>17 ? count-17 : 0; fn(begin,count); count=begin; }
        };
        candidates.Begin();
        for (auto flag : flags) candidates.Set(flag.key,flag.value);
        // Deliberately add an out-of-diamond value; valid masks exclude it.
        candidates.Set(5,7);
        bool equal=true;
        for (unsigned edit=0;edit<6;++edit) {
            for (unsigned i=0;i<flags.size();++i) {
                auto& flag=flags[i];
                if (edit==1) { flag.value^=2; candidates.Set(flag.key,flag.value); }
                else if (edit>1 && i%5==edit%5) {
                    flag.value=(flag.value+3)%8;
                    candidates.Set(flag.key,flag.value);
                }
            }
            for (bool grow : {false,true}) {
                expected.clear();
                for (auto flag : flags)
                    if ((flag.value&4) || ((flag.value&1) && (grow || !(flag.value&2)))) expected.push_back(flag.key);
                candidates.Select(grow,actual,snapshot,dispatch);
                candidates.Select(grow,reverse,snapshot,backwards);
                equal &= actual==expected && reverse==expected;
            }
        }
        candidates.Invalidate();
        equal &= !candidates.ready;
        candidates.Begin();
        candidates.Select(true,actual,snapshot,dispatch);
        equal &= actual.empty();
        CHECK(equal);
    }
    return 0;
}

int CheckCompactJobs()
{
    using Fog = YR::ECS::FogCandidates;
    static_assert(sizeof(Fog::Input)==16);
    Fog candidates;
    candidates.Begin();
    std::vector<unsigned> expected, actual{0};
    unsigned visits=0;
    auto snapshot=[&](unsigned) { ++visits; return ~Fog::Word{2}; };
    YR::ECS::WorkTotals totals{};
    auto dispatch=[&](unsigned n,auto&& compute) {
        YR::ECS::ParallelFor(n,Fog::WordsPerJob,compute,&totals);
    };
    // More than a chunk of visible words, invalid pending marks and no output.
    // Cross block and root boundaries in the active index.
    constexpr unsigned first=4090, words=Fog::WordsPerJob*3+1;
    static_assert(first+words<=Fog::Words);
    for (unsigned i=0;i<words;++i) {
        const unsigned key=(first+i)*64;
        candidates.Set(key,3);
        candidates.Set(key+1,4);
    }
    candidates.Select(false,actual,snapshot,dispatch);
    CHECK(actual.empty() && visits==words && !totals.batches);
    // Exactly one compact chunk must not wake helpers.
    for (unsigned i=0;i<Fog::WordsPerJob;++i) {
        const unsigned key=(first+i)*64+63;
        candidates.Set(key,6);
        expected.push_back(key);
    }
    visits=0;
    candidates.Select(false,actual,snapshot,dispatch);
    CHECK(actual==expected && visits==words);
    CHECK(totals.batches==1 && totals.items==Fog::WordsPerJob && !totals.submissions);
    // Unequal output ranges, including a full final partial job. Each selected
    // word gets exactly one ordered output span regardless of completion order.
    for (unsigned i=Fog::WordsPerJob;i<words;++i) {
        const unsigned key=(first+i)*64;
        for (unsigned bit=2;bit<=2+i%62;++bit) {
            candidates.Set(key+bit,1);
            expected.push_back(key+bit);
        }
    }
    totals={};
    visits=0;
    candidates.Select(false,actual,snapshot,dispatch);
    CHECK(actual==expected && visits==words && totals.batches==1 && totals.items==words);
    auto reverse=[](unsigned n,auto&& fn) {
        while (n) {
            const unsigned begin=(n-1)/Fog::WordsPerJob*Fog::WordsPerJob;
            fn(begin,n);
            n=begin;
        }
    };
    candidates.Select(false,actual,snapshot,reverse);
    CHECK(actual==expected);
    return 0;
}

struct Coord { int X, Y; };
struct Tile {
    Coord CellID;
    bool IsFogMapped, IsFogVisible, IsToFog;
    bool IsToShroud{};
    char ShadowFrame = -1, FogFrame = -1;
};
struct Board {
    std::vector<Tile*> Array = std::vector<Tile*>(MapLimits::Pitch * MapLimits::Pitch);
    Tile*& At(Coord c) { return Array[c.Y * MapLimits::Pitch + c.X]; }
};

int CheckRevealIndex()
{
    // Include cross-word neighbours, map holes, an old dirty bit, a pending
    // gap and non-default frame values. Compare with nine scalar lookups.
    auto& state = ShroudChanges::state;
    Board world;
    constexpr int width = 140, height = 13;
    Tile tiles[width * height]{};
    const auto present = [](int x, int y) {
        return unsigned(x) < width && unsigned(y) < height &&
            !(x == 64 && y == 3) && !(x == 126 && y == 9);
    };
    for (const bool fog : {false, true}) {
        state.BeginMap();
        for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
            if (!present(x, y)) continue;
            auto& t = tiles[y * width + x];
            t.CellID = {x,y};
            t.ShadowFrame = x == 30 ? 3 : -1;
            t.FogFrame = x == 98 ? 2 : -1;
            t.IsToShroud = x == 20 && y == 6;
            world.At(t.CellID) = &t;
            state.Include(x, y, false);
        }
        state.ForEach(state.shadow, [](int,int) {});
        state.shadow.Set(state.Key(22, 7));
        state.fog.Begin();
        state.BeginReveal();
        CHECK(state.ready && !state.fog.ready);
        ShroudChanges::State::RevealCursor cursor;
        for (int d = 0; d < width + height - 1; ++d) {
            for (int x = 0; x < width; ++x) {
                const int y = d - x;
                if (!present(x, y)) continue;
                auto& t = tiles[y * width + x];
                state.Revealed(world, t, cursor, fog);
                bool border = false;
                for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i)
                    border |= !present(x + i, y + j);
                const bool expected = border || t.ShadowFrame != -1 || (fog && t.FogFrame != -1)
                    || (x == 22 && y == 7);
                CHECK(state.shadow.Has(state.Key(x,y)) == expected);
                CHECK(state.pending.Has(state.Key(x,y)) == t.IsToShroud);
            }
        }
        state.Changed(Coord{69, 4});
        CHECK(state.shadow.Has(state.Key(70, 5)));
        world.At({10, 5}) = nullptr;
        state.Revealed(world, tiles[5 * width + 10], cursor, fog);
        CHECK(!state.ready);
    }
    state.Invalidate();
    return 0;
}

int CheckLifetime()
{
    auto& updates = ShroudChanges::state;
    Board world;
    // Native diagonal order. The third cell only has a pending flag,
    // independent of its current mapped/visible state.
    Tile a{{63,70},true,false,false}, b{{64,69},true,true,false}, c{{10,124},false,false,true};
    for (auto* tile : {&a,&b,&c}) world.At(tile->CellID) = tile;
    std::vector<Tile*> pending;
    auto select = [&](bool grow) {
        return updates.GatherFog(world,grow,pending,[](unsigned n,auto&& compute) {
            YR::ECS::ParallelFor(n,1,compute);
        });
    };
    auto fill = [&] {
        for (auto* tile : {&a,&b,&c}) updates.IncludeFog(world,*tile);
    };
    updates.Invalidate();
    CHECK(!select(false) && !updates.fog.ready);
    updates.BeginMap();
    for (auto* tile : {&a,&b,&c}) updates.Include(tile->CellID.X,tile->CellID.Y,false);
    CHECK(!select(false) && updates.fog.ready);
    fill();
    CHECK(select(false) && pending.size()==2 && pending[0]==&a && pending[1]==&c);
    CHECK(select(true) && pending.size()==3 && pending[0]==&a && pending[1]==&b && pending[2]==&c);
    // A look cancels a mark and exposes a neighbour before the commit.
    a.IsToFog=true; updates.FogChanged(world,a.CellID);
    a.IsToFog=false; a.IsFogVisible=true; updates.FogChanged(world,a.CellID);
    b.IsFogVisible=false; updates.FogChanged(world,b.CellID);
    c.IsToFog=false; updates.FogChanged(world,c.CellID);
    CHECK(select(false) && pending.size()==1 && pending[0]==&b);
    updates.Reshroud();
    CHECK(!select(true) && pending.empty());
    fill();
    CHECK(select(true) && pending.size()==2);
    // Removal/reuse of an indexed slot must not return a partial prefix.
    world.At(b.CellID)=&c;
    CHECK(!select(true) && pending.empty() && !updates.ready && !updates.fog.ready);
    world.At(b.CellID)=&b;
    updates.BeginMap();
    updates.Include(a.CellID.X,a.CellID.Y,false);
    CHECK(!select(false));
    updates.IncludeFog(world,a);
    CHECK(select(true) && pending.size()==1 && pending.front()==&a);
    updates.InvalidateFogCandidates();
    CHECK(!select(true) && pending.empty());
    updates.IncludeFog(world,a);
    CHECK(select(true) && pending.size()==1);
    updates.Invalidate();
    CHECK(!select(true) && pending.empty());
    return 0;
}
}

int main()
{
    int result = CheckAssaultRoutes();
    if (!result) result = CheckWords();
    if (!result) result = CheckShroudFrames();
    if (!result) result = CheckCompactJobs();
    if (!result) result = CheckRevealIndex();
    if (!result) result = CheckLifetime();
    YR::ECS::ShutdownParallelWork();
    if (!YR::Workers::ShutdownWorkers()) return 1;
    if (!result) std::printf("PASS assault routes, shroud neighbourhoods, fog ordering, growth, cancellations, invalidation and rebinding (helpers=%u)\n",
        YR::Workers::SimulationLimit());
    return result;
}
