#pragma once

/// @file Mat2.hpp
/// @brief 2×2 real matrices and their polar decomposition.

#include "plot/geometry/Vec2.hpp"

namespace gc::plot {

/// A 2×2 real matrix
///
///     ⎡ a  b ⎤
///     ⎣ c  d ⎦
///
/// acting on column vectors. Its columns (a, c) and (b, d) are the images
/// of the standard basis vectors e₁ and e₂.
struct Mat2 {
    double a = 1.0;  ///< row 1, column 1
    double b = 0.0;  ///< row 1, column 2
    double c = 0.0;  ///< row 2, column 1
    double d = 1.0;  ///< row 2, column 2

    /// The matrix that changes nothing.
    [[nodiscard]] static constexpr Mat2 identity() { return {}; }

    /// The matrix whose columns are @p first and @p second.
    [[nodiscard]] static constexpr Mat2 fromColumns(Vec2d first, Vec2d second) {
        return {first.x, second.x, first.y, second.y};
    }

    /// Counter-clockwise rotation by @p radians.
    [[nodiscard]] static Mat2 rotation(double radians);

    [[nodiscard]] constexpr Vec2d column0() const { return {a, c}; }  ///< (a, c), the image of e₁
    [[nodiscard]] constexpr Vec2d column1() const { return {b, d}; }  ///< (b, d), the image of e₂

    /// The signed factor by which areas grow; negative if the plane is mirrored.
    [[nodiscard]] constexpr double determinant() const { return a * d - b * c; }
    /// The sum of the diagonal, a + d.
    [[nodiscard]] constexpr double trace() const { return a + d; }

    /// The image of the vector @p v.
    [[nodiscard]] constexpr Vec2d operator*(Vec2d v) const { return {a * v.x + b * v.y, c * v.x + d * v.y}; }

    /// The composition: first @p m, then this matrix.
    [[nodiscard]] constexpr Mat2 operator*(const Mat2& m) const {
        return {a * m.a + b * m.c, a * m.b + b * m.d, c * m.a + d * m.c, c * m.b + d * m.d};
    }

    /// Every entry times @p s.
    [[nodiscard]] constexpr Mat2 operator*(double s) const { return {a * s, b * s, c * s, d * s}; }
    /// The sum, entry by entry.
    [[nodiscard]] constexpr Mat2 operator+(const Mat2& m) const {
        return {a + m.a, b + m.b, c + m.c, d + m.d};
    }

    /// Exactly the same entries, with no tolerance.
    [[nodiscard]] constexpr bool operator==(const Mat2&) const = default;
};

/// Polar decomposition M = R(angle) · P of a matrix with det M > 0.
/// Applied to a vector, M first *stretches* it with the symmetric positive
/// definite P — scaling along two perpendicular directions — and then
/// rotates it with R.
struct PolarDecomposition {
    double angle;  ///< of the rotation R, in radians, in (−π, π]
    Mat2 stretch;  ///< P: symmetric, positive definite
};

/// Computes the polar decomposition of @p m. Requires det m > 0.
///
/// For R(θ)ᵀ·M to be symmetric, θ must satisfy tan θ = (c − b) / (a + d);
/// choosing θ = atan2(c − b, a + d) also makes trace P > 0, and with
/// det P = det M > 0 both eigenvalues of P are positive.
[[nodiscard]] PolarDecomposition polarDecompose(const Mat2& m);

}  // namespace gc::plot
