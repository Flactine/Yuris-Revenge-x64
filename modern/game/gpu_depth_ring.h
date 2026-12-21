// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "zbuffer.h"
#include <cstddef>
#include "simd/planes.h"

namespace YR::Display {

// Stop at the first mixed cache line. A short result means that normal
// damage handling is required, not that the next sample is necessarily near.
inline std::size_t Clear_Depth_Prefix(const unsigned short* pixels, std::size_t count)
{
    return YR::Simd::PlanePrefix<0xffffu>(pixels, count);
}

// A successful read covers ALL possible CPU writes since a proven clear,
// including those through pointers borrowed before that clear. No ring pointer
// escapes this synchronous operation. A full list is never treated as complete.
class RingWritePages {
public:
    static constexpr unsigned Limit = 16;
    static constexpr unsigned PageBytes = 4096;
    bool Query(void* storage, std::size_t bytes)
    {
        ULONG_PTR n = Limit + 1;
        DWORD granularity;
        // Never consume the write record. Both publication and the next
        // clear must still see writes through outstanding raw pointers.
        if (GetWriteWatch(0, storage, bytes, pages, &n, &granularity) ||
            n > Limit || granularity != PageBytes) return false;
        count = unsigned(n);
        return true;
    }

    bool Empty() const { return !count; }

    // One physical page can straddle the logical seam. Visit each of its
    // samples at most once, clipping the last page to the actual allocation.
    template<class Visit>
    void VisitSpans(RasterBufferAddress end, unsigned size, RasterBufferAddress origin, Visit visit) const
    {
        constexpr unsigned pageWords = PageBytes / sizeof(unsigned short);
        const unsigned tail = unsigned((end - origin) / sizeof(unsigned short));
        for (unsigned i = 0; i < count; ++i) {
            auto* data = static_cast<unsigned short*>(pages[i]);
            const auto address = reinterpret_cast<RasterBufferAddress>(data);
            const unsigned left = unsigned((end - address) / sizeof(*data));
            const unsigned length = left < pageWords ? left : pageWords;
            const unsigned start = (left > tail ? size : 0) + tail - left;
            const unsigned first = length < size - start ? length : size - start;
            visit(data, start, first);
            if (length > first) visit(data + first, 0, length - first);
        }
    }

private:
    void* pages[Limit + 1];
    unsigned count{};
};

class DepthRingWrites : public RingWritePages {
public:
    bool Read(const ZBuffer& ring);
    // Only after a successful clear or a complete proof on the game thread.
    static void Reset_Far(const ZBuffer& ring);

    template<class Visit>
    void Spans(const ZBuffer& ring, RasterBufferAddress origin, Visit visit) const
    {
        VisitSpans(ring.Get_Buffer_End(), ring.Get_Buffer_Width() * ring.Get_Buffer_Height(), origin, visit);
    }
};

} // namespace YR::Display
