// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/selection_view.h"

static int CheckSelectionView()
{
    using namespace YR::ECS;
    SelectionLine lines[21]{};
    unsigned count = 0;
    auto collect = [&](SelectionLine line) { if (count < 21) lines[count] = line; ++count; };
    const SelectionView box({-7, 13, -5}, {11, 15, 9});
    box.Pre(collect);
    CHECK(count == 10);
    box.PostBeforeHealth(collect);
    CHECK(count == 18);
    box.PostAfterHealth(collect);
    CHECK(count == 21);

    // Explicit native edge order; each pair expands into its first and
    // second endpoint quarter, except the final three single brackets.
    const SelectionPoint corners[] = {
        {-12, 6, -5}, {-12, 6, 4}, {-2, 6, -5}, {-12, 20, -5},
        {-12, 20, 4}, {-2, 6, 4}, {-2, 20, -5}, {-2, 20, 4}
    };
    const unsigned edges[][2] = {
        {0,1}, {0,2}, {0,3}, {1,4}, {1,5},
        {6,3}, {6,2}, {3,4}, {2,5}, {6,7}, {5,7}, {4,7}
    };
    unsigned line = 0;
    for (unsigned edge = 0; edge < 12; ++edge) {
        for (unsigned end = 0; end < (edge < 9 ? 2u : 1u); ++end) {
            const auto a = corners[edges[edge][end]], b = corners[edges[edge][1-end]];
            const SelectionPoint q{(a.x+a.x+a.x+b.x)/4,
                (a.y+a.y+a.y+b.y)/4, (a.z+a.z+a.z+b.z)/4};
            const SelectionLine expected = a.z > q.z ? SelectionLine{a,q} : SelectionLine{q,a};
            CHECK(lines[line] == expected);
            ++line;
        }
    }
    CHECK(line == 21);
    // Signed division must truncate toward zero, before screen projection.
    count = 0;
    SelectionView::Double({-5, -1, -5}, {-2, 2, 4}, collect);
    CHECK(count == 2);
    CHECK((lines[0] == SelectionLine{{-4,0,-2},{-5,-1,-5}}));
    CHECK((lines[1] == SelectionLine{{-2,2,4},{-2,1,1}}));
    count = 0;
    SelectionView::Single({4, 4, 7}, {4, 4, 7}, collect);
    CHECK(count == 1 && lines[0].from == lines[0].to);
    return 0;
}
