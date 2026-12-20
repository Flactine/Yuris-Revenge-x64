// SPDX-License-Identifier: GPL-3.0-or-later
// API semantics follow YRpp/YRMathVector.h (pd's vector classes), as used by
// Phobos-Mix and Kaleidoscope. Independent fixed-width SDK implementation.
#pragma once
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace YRpp {
namespace coord_detail {
// Define formerly undefined signed overflow by saturation. Floating conversion
// truncates toward zero; NaN maps to zero, infinities/out-of-range clamp.
constexpr int32_t Narrow(double v) noexcept {
    return v != v                   ? 0
           : v >= double(INT32_MAX) ? INT32_MAX
           : v <= double(INT32_MIN) ? INT32_MIN
                                    : static_cast<int32_t>(v);
}
constexpr int32_t Narrow(int64_t v) noexcept {
    return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : static_cast<int32_t>(v);
}
constexpr int32_t Divide(int32_t v, double divisor) noexcept {
    if (divisor != 0.0)
        return Narrow(double(v) / divisor);
    // A zero divisor is outside YRpp's domain. Avoid a floating trap or
    // a conversion from infinity, even for compile-time vectors.
    return v > 0 ? INT32_MAX : v < 0 ? INT32_MIN : 0;
}
} // namespace coord_detail
struct CellStruct {
    int32_t X, Y;
    static const CellStruct Empty;
    constexpr bool operator==(const CellStruct&) const noexcept = default;
    constexpr CellStruct operator+(const CellStruct& a) const noexcept {
        return {coord_detail::Narrow(int64_t(X) + a.X), coord_detail::Narrow(int64_t(Y) + a.Y)};
    }
    constexpr CellStruct& operator+=(const CellStruct& a) noexcept { return *this = *this + a; }
    constexpr CellStruct operator-(const CellStruct& a) const noexcept {
        return {coord_detail::Narrow(int64_t(X) - a.X), coord_detail::Narrow(int64_t(Y) - a.Y)};
    }
    constexpr CellStruct& operator-=(const CellStruct& a) noexcept { return *this = *this - a; }
    constexpr CellStruct operator-() const noexcept {
        return {coord_detail::Narrow(-int64_t(X)), coord_detail::Narrow(-int64_t(Y))};
    }
    constexpr CellStruct operator*(double r) const noexcept {
        return {coord_detail::Narrow(double(X) * r), coord_detail::Narrow(double(Y) * r)};
    }
    constexpr CellStruct& operator*=(double r) noexcept { return *this = *this * r; }
    constexpr CellStruct operator/(double r) const noexcept {
        return {coord_detail::Divide(X, r), coord_detail::Divide(Y, r)};
    }
    constexpr CellStruct& operator/=(double r) noexcept { return *this = *this / r; }
    constexpr double operator*(const CellStruct& a) const noexcept {
        return double(X) * a.X + double(Y) * a.Y;
    }
    constexpr double MagnitudeSquared() const noexcept { return *this * *this; }
    double Magnitude() const noexcept { return std::sqrt(MagnitudeSquared()); }
    constexpr double DistanceFromSquared(const CellStruct& a) const noexcept {
        return (double(X) - a.X) * (double(X) - a.X) + (double(Y) - a.Y) * (double(Y) - a.Y);
    }
    double DistanceFrom(const CellStruct& a) const noexcept { return std::sqrt(DistanceFromSquared(a)); }
    CellStruct Normalized() const noexcept {
        const double m = Magnitude();
        return m > 0 ? *this / m : Empty;
    }
};
inline constexpr CellStruct CellStruct::Empty{};
struct CoordStruct {
    int32_t X, Y, Z;
    static const CoordStruct Empty;
    constexpr bool operator==(const CoordStruct&) const noexcept = default;
    constexpr CoordStruct operator+(const CoordStruct& a) const noexcept {
        return {coord_detail::Narrow(int64_t(X) + a.X), coord_detail::Narrow(int64_t(Y) + a.Y),
                coord_detail::Narrow(int64_t(Z) + a.Z)};
    }
    constexpr CoordStruct& operator+=(const CoordStruct& a) noexcept { return *this = *this + a; }
    constexpr CoordStruct operator-(const CoordStruct& a) const noexcept {
        return {coord_detail::Narrow(int64_t(X) - a.X), coord_detail::Narrow(int64_t(Y) - a.Y),
                coord_detail::Narrow(int64_t(Z) - a.Z)};
    }
    constexpr CoordStruct& operator-=(const CoordStruct& a) noexcept { return *this = *this - a; }
    constexpr CoordStruct operator-() const noexcept {
        return {coord_detail::Narrow(-int64_t(X)), coord_detail::Narrow(-int64_t(Y)),
                coord_detail::Narrow(-int64_t(Z))};
    }
    constexpr CoordStruct operator*(double r) const noexcept {
        return {coord_detail::Narrow(double(X) * r), coord_detail::Narrow(double(Y) * r),
                coord_detail::Narrow(double(Z) * r)};
    }
    constexpr CoordStruct& operator*=(double r) noexcept { return *this = *this * r; }
    constexpr CoordStruct operator/(double r) const noexcept {
        return {coord_detail::Divide(X, r), coord_detail::Divide(Y, r), coord_detail::Divide(Z, r)};
    }
    constexpr CoordStruct& operator/=(double r) noexcept { return *this = *this / r; }
    constexpr double operator*(const CoordStruct& a) const noexcept {
        return double(X) * a.X + double(Y) * a.Y + double(Z) * a.Z;
    }
    constexpr double MagnitudeSquared() const noexcept { return *this * *this; }
    double Magnitude() const noexcept { return std::sqrt(MagnitudeSquared()); }
    constexpr double DistanceFromSquared(const CoordStruct& a) const noexcept {
        return (double(X) - a.X) * (double(X) - a.X) + (double(Y) - a.Y) * (double(Y) - a.Y) +
               (double(Z) - a.Z) * (double(Z) - a.Z);
    }
    double DistanceFrom(const CoordStruct& a) const noexcept { return std::sqrt(DistanceFromSquared(a)); }
    CoordStruct Normalized() const noexcept {
        const double m = Magnitude();
        return m > 0 ? *this / m : Empty;
    }
};
inline constexpr CoordStruct CoordStruct::Empty{};
// Pure conversions from both YRpp/CellClass.h variants. Coordinates are
// leptons. Match truncation toward zero, including for negative inputs.
namespace Unsorted {
inline constexpr int32_t LeptonsPerCell = 256;
}
namespace CellClass {
constexpr CellStruct Coord2Cell(const CoordStruct& pos) noexcept {
    // Preserve the original signed 16-bit cell result within the wider S1 view.
    return {static_cast<int16_t>(pos.X / Unsorted::LeptonsPerCell),
            static_cast<int16_t>(pos.Y / Unsorted::LeptonsPerCell)};
}
constexpr CoordStruct Cell2Coord(const CellStruct& cell, int32_t z = 0) noexcept {
    constexpr auto center = [](int32_t v) {
        return coord_detail::Narrow(int64_t(v) * Unsorted::LeptonsPerCell + Unsorted::LeptonsPerCell / 2);
    };
    return {center(cell.X), center(cell.Y), z};
}
} // namespace CellClass
static_assert(std::is_aggregate_v<CoordStruct> && std::is_trivially_copyable_v<CoordStruct> &&
              sizeof(CoordStruct) == 12);
static_assert(std::is_aggregate_v<CellStruct> && std::is_trivially_copyable_v<CellStruct> &&
              sizeof(CellStruct) == 8);
} // namespace YRpp
