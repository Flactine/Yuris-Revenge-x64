// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstddef>

namespace YR::Simd {

// Relative to a known unequal pixel. Copy [0,end), skip the proven equal
// interval [end,resume), then look for the next edit at or after resume.
struct ChangedRun {
    unsigned end;
    unsigned resume;
};

using FindChanges = ChangedRun(const unsigned short*, const unsigned short*, unsigned, bool) noexcept;
using RunKernel = FindChanges*;
FindChanges runSse2, runAvx, runAvx2, runAvx512;
extern RunKernel findRun;

using Match = std::size_t(const unsigned short*, const unsigned short*, std::size_t) noexcept;
Match matchSse2, matchAvx, matchAvx2, matchAvx512;
extern Match* matchRow;
extern Match* matchLarge;

inline std::size_t EqualPrefix(const unsigned short* a, const unsigned short* b, std::size_t count) noexcept
{
    if (!count || *a != *b) return 0;
    if (count < 128) return std::size_t(std::mismatch(a, a + count, b).first - a);
    return (count < 16384 ? matchRow : matchLarge)(a, b, count);
}

// The packed world scan already found the first changed pixel. Other callers
// (depth, alpha and panels) supply a clipped row or one side of a ring seam.
template<Match* Locate = EqualPrefix, class Visit>
inline void VisitChanges(const unsigned short* before, const unsigned short* after, unsigned count,
    bool firstKnown, bool split, Visit visit)
{
    unsigned pos = 0;
    while (pos < count) {
        if (!firstKnown) {
            pos += static_cast<unsigned>(Locate(after + pos, before + pos, count - pos));
            if (pos == count) return;
        }
        firstKnown = false;
        // Small clips cannot contain a whole equal block between two edits.
        if (count - pos <= 33) {
            while (count > pos + 1 && before[count - 1] == after[count - 1]) --count;
            visit(pos, count);
            return;
        }
        const auto run = findRun(before + pos, after + pos, count - pos, split);
        visit(pos, pos + run.end);
        pos += run.resume;
    }
}

} // namespace YR::Simd
