// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include <vector>

namespace YR::Display {

// The first pass can have a pixel delta before tactical coordinates change.
constexpr bool Ground_Needs_Redraw(bool dirty, bool first, bool moved, bool pixels)
{
    return dirty || ((first || moved) && pixels);
}

// Scratch for *one* terrain or building pass. Layer slots and bounds, never
// object pointers, are reused only while simulation and camera are stationary.
template<class Box>
class GroundRedraw {
    struct Candidate {
        Box bounds;
        int slot;
    };
    std::vector<Box> clips;
    std::vector<Candidate> candidates;
    Box extent;

public:
    bool Active() const { return !clips.empty(); }

    // Every clip is significant: merging or sorting them changes blending.
    void Add(const Box& box)
    {
        if (clips.empty()) {
            extent = box;
        } else {
            const int right = extent.X + extent.Width;
            const int bottom = extent.Y + extent.Height;
            if (box.X < extent.X) extent.X = box.X;
            if (box.Y < extent.Y) extent.Y = box.Y;
            extent.Width = (box.X + box.Width > right ? box.X + box.Width : right) - extent.X;
            extent.Height = (box.Y + box.Height > bottom ? box.Y + box.Height : bottom) - extent.Y;
        }
        clips.push_back(box);
    }

    struct Sequential {
        int operator()(int i) const noexcept { return i; }
    };
    template<bool Reverse, class Bounds, class Paint, class Seek = Sequential>
    void Replay(int count, Bounds bounds, Paint paint, Seek seek = {})
    {
        if (clips.empty()) return;
        // One ordered scan instead of a ground layer walk per clip. Draw the
        // first clip as we go, retaining only candidates for subsequent clips.
        constexpr int step = Reverse ? -1 : 1;
        for (int slot = seek(Reverse ? count - 1 : 0); unsigned(slot) < unsigned(count); slot = seek(slot + step)) {
            Box box;
            if (!bounds(slot, box) || !box.Is_Overlapping(extent)) continue;
            if (box.Is_Overlapping(clips.front())) paint(slot, clips.front());
            if (clips.size() > 1) candidates.push_back({box, slot});
        }
        for (std::size_t i = 1; i < clips.size(); ++i) {
            for (const auto& item : candidates) {
                if (item.bounds.Is_Overlapping(clips[i])) paint(item.slot, clips[i]);
            }
        }
        candidates.clear();
        clips.clear();
    }
};

}
