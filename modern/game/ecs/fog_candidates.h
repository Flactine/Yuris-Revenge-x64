// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../map_limits.h"
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace YR::ECS {
// Owner-maintained membership, in MapClass::Iterate order (X+Y, then X).
// All three flags are updated by native write notifications. At each fog tick
// the owner snapshots only words with output, never the full map array.
class FogCandidates {
public:
    using Word = std::uint64_t;
    static constexpr unsigned Pitch = MapLimits::Pitch;
    static constexpr unsigned Words = 2 * Pitch * Pitch / 64;
    static constexpr unsigned Blocks = (Words + 63) / 64;
    static constexpr unsigned Roots = (Blocks + 63) / 64;
    struct Input { unsigned word, offset; Word selected; };
    // Keep small gathers on the owner. One range reads 4 KiB of compact input
    // and may expand to as many as 16,384 keys, depending on visibility.
    static constexpr unsigned WordsPerJob = 4096 / sizeof(Input);
    bool ready = false;
private:
    struct Storage {
        Word blocks[Blocks]{}, roots[Roots]{};
        Word mapped[Words]{}, visible[Words]{}, pending[Words]{};
    };
    std::unique_ptr<Storage> storage;
    std::vector<Input> inputs;
public:
    void Invalidate() noexcept { ready = false; }
    void Begin() {
        if (!storage) storage=std::make_unique<Storage>();
        else std::memset(storage.get(),0,sizeof(Storage));
        ready = true;
    }
    void Set(unsigned key, unsigned flags) noexcept {
        if (!storage || key>=Words*64) { Invalidate(); return; }
        auto& [blocks,roots,mapped,visible,pending]=*storage;
        const unsigned w=key/64, b=w/64;
        const Word bit=Word{1}<<(key%64), wb=Word{1}<<(w%64), bb=Word{1}<<(b%64);
        // Derive membership from the two flags already stored, without a
        // fourth per-cell mirror. Visible alone never produces a candidate.
        const bool wasActive = (mapped[w] | pending[w]) != 0;
        mapped[w]=(mapped[w]&~bit) | ((flags&1) ? bit : 0);
        visible[w]=(visible[w]&~bit) | ((flags&2) ? bit : 0);
        pending[w]=(pending[w]&~bit) | ((flags&4) ? bit : 0);
        const bool nowActive = (mapped[w] | pending[w]) != 0;
        if (wasActive == nowActive) return;
        if (nowActive) { blocks[b]|=wb; roots[b/64]|=bb; }
        else {
            blocks[b]&=~wb;
            if (!blocks[b]) roots[b/64]&=~bb;
        }
    }
    // Snapshot is called only by the owner. Workers receive no world pointers.
    // Snapshot supplies a valid-cell word. Traversal visits active words only;
    // roots are a fixed small index. Snapshot storage is reused across ticks.
    template<class Snapshot, class Dispatch>
    void Select(bool grow, std::vector<unsigned>& output, Snapshot snapshot, Dispatch dispatch) {
        if (!ready) { output.clear(); return; }
        const auto& [blocks,roots,mapped,visible,pending]=*storage;
        inputs.clear();
        unsigned total=0;
        for (unsigned r=0;r<Roots;++r) {
            Word bs=roots[r];
            while (bs) {
                const unsigned b=r*64+std::countr_zero(bs); bs&=bs-1;
                Word ws=blocks[b];
                while (ws) {
                    const unsigned w=b*64+std::countr_zero(ws); ws&=ws-1;
                    // Select and assign offsets while visiting this active word.
                    // A pending mark survives even on a visible or unmapped cell.
                    const Word mappedToFog=grow ? mapped[w] : (mapped[w]&~visible[w]);
                    const Word selected=snapshot(w)&(mappedToFog|pending[w]);
                    if (!selected) continue;
                    inputs.push_back({w,total,selected});
                    total+=std::popcount(selected);
                }
            }
        }
        output.resize(total);
        if (!total) return;
        const auto* values=inputs.data();
        auto* keys=output.data();
        dispatch(unsigned(inputs.size()),[=](unsigned begin,unsigned end) noexcept {
            for (unsigned i=begin;i<end;++i) {
                Word selected=values[i].selected;
                unsigned at=values[i].offset;
                while (selected) {
                    keys[at++]=values[i].word*64+std::countr_zero(selected);
                    selected&=selected-1;
                }
            }
        });
    }
};
}
