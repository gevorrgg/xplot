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
    [[nodiscard]] static constexpr Mat2 from_columns(Vec2d first, Vec2d second) {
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

    /// The image of the vector @p vector.
    [[nodiscard]] constexpr Vec2d operator*(Vec2d vector) const {
        return {a * vector.x + b * vector.y, c * vector.x + d * vector.y};
    }

    /// The composition: first @p matrix, then this matrix.
    [[nodiscard]] constexpr Mat2 operator*(const Mat2& matrix) const {
        return {a * matrix.a + b * matrix.c, a * matrix.b + b * matrix.d,
                c * matrix.a + d * matrix.c, c * matrix.b + d * matrix.d};
    }

    /// Every entry times @p scalar.
    [[nodiscard]] constexpr Mat2 operator*(double scalar) const {
        return {a * scalar, b * scalar, c * scalar, d * scalar};
    }
    /// The sum, entry by entry.
    [[nodiscard]] constexpr Mat2 operator+(const Mat2& matrix) const {
        return {a + matrix.a, b + matrix.b, c + matrix.c, d + matrix.d};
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

/// Computes the polar decomposition of @p matrix. Requires det matrix > 0.
///
/// For R(θ)ᵀ·M to be symmetric, θ must satisfy tan θ = (c − b) / (a + d);
/// choosing θ = atan2(c − b, a + d) also makes trace P > 0, and with
/// det P = det M > 0 both eigenvalues of P are positive.
[[nodiscard]] PolarDecomposition polar_decompose(const Mat2& matrix);

}  // namespace gc::plot
