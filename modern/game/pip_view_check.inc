// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/pip_view.h"

static int CheckPipView()
{
    using namespace YR::ECS;
    const BattleView key{17, 2};
    const auto base = PipArt::Primary, alt = PipArt::Secondary;
    struct Mark {
        PipArt art;
        int frame, x, y;
        bool darken{};
        bool operator==(const Mark&) const noexcept = default;
    };
    std::vector<Mark> marks;
    auto draw = [&](PipArt art, int frame, int x, int y, bool darken) {
        marks.push_back({art, frame, x, y, darken});
    };
    const PipView car(key, {50, 30}, false, false, {-4, 1}, false);
    const PipView building(key, {50, 30}, true, false, {5, 2}, false);
    const PipView soldier(key, {50, 30}, false, true, {0, 0}, false);
    PipSlots cargo(5, PipOrder::Cargo);
    cargo.Add(5, 2);
    cargo.Add(9, 1);
    car.Seats({17, 3}, cargo, true, draw);
    car.Spawns({18, 2}, 4, 2, {9, 9}, draw);
    car.Ammunition({17, 2, true}, 8, 0, 2, 4, draw);
    CHECK(marks.empty());
    car.Seats(key, cargo, true, draw);
    CHECK((marks == std::vector<Mark>{{alt,9,45,30}, {alt,5,33,33}, {alt,3,29,34},
        {alt,0,25,35}, {alt,0,21,36}}));
    marks.clear();
    cargo.Add(2, 12);
    cargo.Add(7);
    CHECK(cargo.Full() && cargo.FrameAt(0) == 2 && cargo.FrameAt(1) == 3 && cargo.FrameAt(2) == 9);
    PipSlots shared(3, PipOrder::Absorbed);
    shared.Add(4, 2);
    shared.Add(8);
    building.Seats(key, shared, false, draw);
    CHECK((marks == std::vector<Mark>{{base,4,56,29}, {base,8,61,31}, {base,0,66,33}}));
    marks.clear();
    PipSlots occupants(256, PipOrder::Garrison);
    for (int i = 0; i < 255; ++i) occupants.Add(i);
    building.Seats(key, occupants, false, draw);
    CHECK(marks.size() == 256 && marks[31].frame == 31 && marks[32].frame == 32);
    CHECK(marks[254].frame == 254 && marks[255].frame == 6);
    marks.clear();
    PipSlots large(36, PipOrder::Cargo);
    for (int i = 0; i < 34; ++i) large.Add(i);
    CHECK(large.FrameAt(0) == 33 && large.FrameAt(2) == 31 && large.FrameAt(34) == 0);
    building.Spawns(key, 3, 2, {-1, 5}, draw);
    CHECK((marks == std::vector<Mark>{{base,1,56,29}, {base,1,55,34}, {base,0,54,39}}));
    marks.clear();
    soldier.Charge(key, 2, 1, true, true, draw);
    soldier.Healing(key, 13, {19, -35}, true, draw);
    CHECK((marks == std::vector<Mark>{{alt,1,56,30}, {alt,0,56,30}, {alt,3,56,30}, {base,13,75,-5,true}}));
    marks.clear();
    building.Minerals(key, 4, 8, 1, 1, 1, 2, draw);
    CHECK((marks == std::vector<Mark>{{base,5,56,29}, {base,2,61,31}, {base,2,66,33}, {base,0,71,35}}));
    marks.clear();

    const PipView silo(key, {50, 30}, true, false, {12, -3}, true);
    silo.Spawns(key, 2, 1, {12, -3}, draw);
    silo.Ammunition(key, 3, 2, 0, 0, draw);
    CHECK((marks == std::vector<Mark>{{base,1,56,29}, {base,0,68,26}, {alt,13,56,26}, {alt,13,60,28}}));
    // Independent native reference. Wrap uses raw ammo, not rounded count.
    // Include negative, partial, overfilled and oversized wrap cases.
    for (int capacity = 0; capacity <= 16; ++capacity) {
        for (int wrap = 1; wrap <= 18; ++wrap) {
            for (int ammo = -1; ammo <= capacity + 2; ++ammo) {
                marks.clear();
                silo.Ammunition(key, capacity, 0, ammo, wrap, draw);
                CHECK(int(marks.size()) == wrap);
                for (int i = 0; i < wrap; ++i) {
                    int frame = 14;
                    for (int j = capacity / wrap - 1; j >= 0; --j)
                        if (i + j * wrap < ammo) { frame = j + 15; break; }
                    CHECK((marks[i] == Mark{alt, frame, 56 + 4 * i, 26 + 2 * i}));
                }
            }
        }
    }
    return 0;
}
