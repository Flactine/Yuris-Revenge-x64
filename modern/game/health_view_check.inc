// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/health_view.h"

static int CheckHealthView()
{
    using namespace YR::ECS;
    const BattleView key{7, 2}, changed{7, 3}, retired{8, 2};
    const HealthPoint anchor{100, 200};
    struct Mark {
        int frame, x, y, index, count;
        bool operator==(const Mark&) const noexcept = default;
    };
    std::vector<Mark> marks;
    auto board = [&](int frame, int x, int y) { marks.push_back({frame, x, y, -1, 0}); };
    auto pip = [&](int frame, int x, int y, int index, int count) {
        marks.push_back({frame, x, y, index, count});
    };
    const auto infantry = HealthView::Mobile(key, anchor, 3, true);
    CHECK(infantry.Length() == 8 && infantry.Count(0.0) == 1 && infantry.Count(1.5) == 8);
    CHECK(infantry.Count(0.499) == 3 && infantry.Count(0.5) == 4);
    CHECK(HealthView::MobileFrame(0.51, 0.5, 0.25) == 16);
    CHECK(HealthView::MobileFrame(0.5, 0.5, 0.25) == 17);
    CHECK(HealthView::MobileFrame(0.25, 0.25, 0.25) == 18);
    infantry.DrawBoard(changed, board);
    infantry.Draw(retired, 16, 4, pip);
    CHECK(marks.empty());
    infantry.DrawBoard(key, board);
    infantry.Draw(key, 18, 4, pip);
    CHECK((marks == std::vector<Mark>{{1,111,178,-1,0}, {18,95,179,0,1}}));
    marks.clear();

    const auto vehicle = HealthView::Mobile(key, anchor, 0, false, 12, 2);
    vehicle.DrawBoard(key, board);
    vehicle.Draw(key, 17, 2 * 4 + 3, pip);
    CHECK((marks == std::vector<Mark>{{0,101,174,-1,0}, {17,90,175,0,2}, {17,90,176,0,2},
        {17,92,175,1,2}, {17,92,176,1,2}}));
    marks.clear();
    const auto noRows = HealthView::Mobile(key, anchor, -1, false, 17, 0);
    noRows.DrawBoard(key, board);
    noRows.Draw(key, 16, 4, pip);
    CHECK((marks == std::vector<Mark>{{0,101,173,-1,0}}));
    marks.clear();

    const auto shield = HealthView::Shield(key, anchor, 3, 2, -7, 17, 2);
    CHECK(shield.ShieldCount(1, 100) == 1 && shield.ShieldCount(50, 100) == 8);
    CHECK(shield.ShieldCount(2000000000, 2000000000) == 17 && shield.ShieldCount(0, 0) == 0);
    shield.DrawBoard(key, board);
    shield.Draw(key, 19, 4, pip);
    CHECK((marks == std::vector<Mark>{{0,101,162,-1,0}, {19,85,163,0,1}, {19,85,164,0,1}}));
    marks.clear();

    const auto layout = BuildingHealthLayout::Projected(9, 5, 8,
        [](int x, int y, int z) { return HealthPoint{x - y, x + y - z}; });
    CHECK(layout.length == 3 && layout.base.x == -8 && layout.base.y == -2);
    const auto building = HealthView::Building(key, anchor, layout);
    auto shieldBar = [&](HealthPoint start, int length) {
        marks.push_back({-1, start.x, start.y, -1, length});
    };
    building.DrawShield(changed, shieldBar);
    building.DrawShield(retired, shieldBar);
    vehicle.DrawShield(key, shieldBar);
    HealthView::Building(key, anchor, {}).DrawShield(key, shieldBar);
    HealthView::Building(key, anchor, {{}, {}, -1}).DrawShield(key, shieldBar);
    CHECK(marks.empty());
    building.DrawShield(key, shieldBar);
    CHECK((marks == std::vector<Mark>{{-1,107,188,-1,3}}));
    marks.clear();
    building.DrawBoard(key, board);
    building.Draw(key, 4, 4 + 2, pip);
    CHECK((marks == std::vector<Mark>{{4,107,188,0,1}, {0,103,190,1,1}, {0,99,192,2,1}}));
    marks.clear();
    building.Draw(key, 1, 0, pip);
    CHECK((marks == std::vector<Mark>{{0,107,188,0,0}, {0,103,190,1,0}, {0,99,192,2,0}}));
    // Differential test of full, prefix-only and refused repeats. The
    // caller still owns the first unrecorded column and the fractional one.
    for (const auto& bar : {infantry, vehicle, shield, building,
        HealthView::Mobile(key, anchor, 0, false, 65, 1)}) {
        for (int filled : {0, 1, (std::min)(3,bar.Length()), bar.Length()}) {
            for (int alpha = 0; alpha != 4; ++alpha) {
                const int packed = filled * 4 + alpha;
                marks.clear();
                bar.Draw(key, 4, packed, pip);
                const auto baseline = marks;
                for (int available : {0,1,2,16,64}) {
                    marks.clear();
                    bool valid = true;
                    bar.Draw(key, 4, packed, pip, [&](int image, int x, int y, MarkerRun run) {
                        const int start = image ? 0 : filled;
                        const int end = image ? filled - int(alpha != 0) : bar.Length();
                        valid &= run.count == end - start && run.count >= 2 && run.count <= 64 &&
                            bar.Length() != 12 && bar.Length() != 17 && run.diagonal == (bar.Length() == 3);
                        const int accepted = (std::min)(available, run.count);
                        for (int i = 0; i < accepted; ++i)
                            pip(image, x + run.X(i), y + run.Y(i), start + i, filled);
                        return accepted;
                    });
                    CHECK(valid && marks == baseline);
                }
            }
        }
    }
    marks.clear();
    int rejected{};
    infantry.Draw(changed, 16, 32, pip, [&](int, int, int, MarkerRun) { return ++rejected; });
    CHECK(!rejected && marks.empty());
    std::puts("PASS health strip prefixes, translucent tails, two-row fallback and retired viewers.");
    return 0;
}
