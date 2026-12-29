#pragma once

/// @file Basis.hpp
/// @brief The basis (î, ĵ) in which functions are plotted.

#include "plot/geometry/Mat2.hpp"
#include "plot/geometry/Vec2.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace gc::plot {

/// Why a pair of vectors cannot serve as a basis.
enum class BasisError {
    NotFinite,  ///< a component is infinite or NaN
    TooShort,   ///< a vector is (almost) zero
    TooLong,    ///< a vector is too long to draw reliably
    Parallel,   ///< the vectors are (almost) parallel, so they span only a line
};

/// A short, user-facing explanation of @p error.
[[nodiscard]] std::string_view describe(BasisError error);

/// Identifies one of the two basis vectors.
enum class BasisVector { I, J };

/// An ordered basis (î, ĵ) of the plane.
///
/// î and ĵ are given in *standard* coordinates, the coordinates of the
/// camera (see Viewport). A point with coordinates (u, v) relative to the
/// basis lies at
///
///     u·î + v·ĵ = B·(u, v),    B = [î ĵ]  (the vectors as columns).
///
/// A function y = f(x) is drawn in basis coordinates: its points are
/// B·(x, f(x)). With the standard basis î = (1, 0), ĵ = (0, 1) this is the
/// usual graph.
///
/// Invariant: B is invertible, and not just barely — the angle between î
/// and ĵ is at least asin(min_sine) and their lengths lie within
/// [min_length, max_length]. Instances are created through make(), which
/// enforces this, so the conversions below are always well defined.
class Basis {
public:
    /// Smallest |sin∠(î, ĵ)| accepted (≈ 1.1°). It bounds the condition of
    /// B: closer to parallel, coordinates would explode and the grid
    /// would degenerate into a smear of nearly coincident lines.
    static constexpr double min_sine = 0.02;
    static constexpr double min_length = 1e-4;  ///< the shortest basis vector allowed
    static constexpr double max_length = 1e4;   ///< the longest basis vector allowed

    /// î = (1, 0), ĵ = (0, 1).
    Basis() = default;

    /// The standard basis: î = (1, 0), ĵ = (0, 1).
    [[nodiscard]] static Basis standard() { return {}; }

    /// Validates the pair and builds a basis from it.
    [[nodiscard]] static std::expected<Basis, BasisError> make(Vec2d i, Vec2d j);

    /// The same basis with one vector replaced, if the result is valid.
    [[nodiscard]] std::expected<Basis, BasisError> with_vector(BasisVector basis_vector,
                                                               Vec2d vector) const;

    /// The basis turned counter-clockwise by @p radians: R(θ)·B. Rotation
    /// keeps lengths and angles, so the result is always valid.
    [[nodiscard]] Basis rotated(double radians) const { return Basis(Mat2::rotation(radians) * m_matrix); }

    /// The same basis with î and ĵ exchanged: every graph is mirrored, so
    /// y = f(x) shows the inverse function. Doing it twice gives back the
    /// original basis; the result is always valid (only the sign of the
    /// determinant changes).
    [[nodiscard]] Basis swapped() const { return Basis(Mat2::from_columns(j(), i())); }

    [[nodiscard]] Vec2d i() const { return m_matrix.column0(); }  ///< î in standard coordinates
    [[nodiscard]] Vec2d j() const { return m_matrix.column1(); }  ///< ĵ in standard coordinates
    /// î or ĵ, as @p basis_vector says, in standard coordinates.
    [[nodiscard]] Vec2d vector(BasisVector basis_vector) const {
        return basis_vector == BasisVector::I ? i() : j();
    }

    /// B = [î ĵ].
    [[nodiscard]] const Mat2& matrix() const { return m_matrix; }

    /// det B = î × ĵ: the signed area of the unit cell. Negative when the
    /// basis is "left-handed", i.e. the plane appears mirrored.
    [[nodiscard]] double determinant() const { return m_matrix.determinant(); }

    /// True for exactly î = (1, 0), ĵ = (0, 1).
    [[nodiscard]] bool is_standard() const { return m_matrix == Mat2::identity(); }

    /// Basis coordinates (u, v) → standard coordinates: u·î + v·ĵ.
    [[nodiscard]] Vec2d to_standard(Vec2d coordinates) const { return m_matrix * coordinates; }

    /// Standard coordinates w → basis coordinates, by Cramer's rule:
    /// from w = u·î + v·ĵ, crossing with ĵ and î gives
    /// u = (w × ĵ) / det B and v = (î × w) / det B.
    [[nodiscard]] Vec2d to_coordinates(Vec2d standard) const;

    /// A basis "between" @p from (progress = 0) and @p to (progress = 1), for animation.
    ///
    /// The matrices are not blended entry by entry: halfway between a
    /// rotation by +90° and one by −90° that would give the zero matrix.
    /// Instead each is split into a rotation and a stretch (polar
    /// decomposition): the angle turns the short way and the stretch is
    /// blended linearly. Positive definite stretches stay positive definite
    /// under blending, so every intermediate matrix is invertible.
    ///
    /// A mirror image (det changes sign) cannot be reached inside the plane:
    /// the determinant would pass through zero. Then the plane turns over in
    /// space like a page, about the axis of the mirroring, and is shown from
    /// above; it passes nearly edge-on halfway (never exactly, so every
    /// intermediate basis is still valid).
    ///
    /// Returns nothing only if an intermediate basis would violate the
    /// invariant (e.g. extremely flat stretches).
    [[nodiscard]] static std::optional<Basis> interpolate(const Basis& from, const Basis& to,
                                                          double progress);

    /// Exactly the same vectors, with no tolerance.
    [[nodiscard]] bool operator==(const Basis&) const = default;

private:
    explicit Basis(const Mat2& matrix) : m_matrix(matrix) {}

    Mat2 m_matrix;
};

}  // namespace gc::plot
