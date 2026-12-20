// SPDX-License-Identifier: GPL-3.0-or-later
void CheckYRppCoords() {
    using namespace YRpp;
    static_assert(CellClass::Coord2Cell({-255, -257, 30}) == CellStruct{0, -1});
    static_assert(CellClass::Coord2Cell({255, 256, -64}) == CellStruct{0, 1});
    static_assert(CellClass::Coord2Cell({32768 * 256, -32769 * 256, 0}) == CellStruct{-32768, 32767});
    static_assert(CellClass::Cell2Coord({0, 1}, 99) == CoordStruct{128, 384, 99});
    static_assert(CellClass::Cell2Coord({-1, -2}) == CoordStruct{-128, -384});
    static_assert(CellClass::Cell2Coord({INT32_MIN, INT32_MAX}) == CoordStruct{INT32_MIN, INT32_MAX, 0});
    constexpr CoordStruct a{3, 4, 12};
    static_assert(a.MagnitudeSquared() == 169);
    static_assert((a + CoordStruct{1, -2, 3}) == CoordStruct{4, 2, 15});
    static_assert((a * 0.5) == CoordStruct{1, 2, 6});
    static_assert((-CoordStruct{INT32_MIN, 0, 0}).X == INT32_MAX);
    Verify(a.Magnitude() == 13, "YRpp 3D magnitude");
    Verify(a.DistanceFrom({3, 4, 0}) == 12, "YRpp 3D distance");
    Verify(CellStruct{3, 4}.Magnitude() == 5, "YRpp cell magnitude");
    Verify(CoordStruct{}.Normalized() == CoordStruct::Empty, "YRpp zero normalization");
    Verify((CoordStruct{INT32_MAX, 0, 0} + CoordStruct{1, 0, 0}).X == INT32_MAX, "YRpp overflow saturation");
    Verify(CoordStruct{INT32_MIN, 0, 0}.DistanceFrom({INT32_MAX, 0, 0}) == 4294967295.0,
           "YRpp wide distance");
    Verify((a * std::numeric_limits<double>::quiet_NaN()) == CoordStruct::Empty, "YRpp NaN conversion");
    Verify((a / 0.0) == CoordStruct{INT32_MAX, INT32_MAX, INT32_MAX}, "YRpp division by zero conversion");
}
