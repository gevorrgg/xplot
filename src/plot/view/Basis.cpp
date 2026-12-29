#include "plot/view/Basis.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace gc::plot {
namespace {

/// Mirrors the second basis vector: right-multiplying by F flips ĵ.
constexpr Mat2 flip_j{1.0, 0.0, 0.0, -1.0};

/// Smallest |cos| of the page turn: the plane is never shown exactly edge-on,
/// where î and ĵ would be parallel. Raised further if a basis needs it.
constexpr double min_flip_cosine = 0.02;

std::optional<Basis> interpolate_through_flip(const Basis& from, const Basis& to, double progress);
std::optional<Basis> interpolate_rigidly(const Basis& from, const Basis& to, double progress);
Mat2 inverse(const Mat2& matrix);
double shortest_turn(double radians);

}  // namespace

std::string_view describe(BasisError error) {
    switch (error) {
        case BasisError::NotFinite: return "Every component must be a finite number.";
        case BasisError::TooShort: return "A basis vector cannot be zero.";
        case BasisError::TooLong: return "A basis vector is too long.";
        case BasisError::Parallel: return "î and ĵ must not be parallel: together they would span only a line.";
    }
    return "Not a basis.";
}

std::expected<Basis, BasisError> Basis::make(Vec2d i, Vec2d j) {
    const auto is_finite = [](Vec2d vector) {
        return std::isfinite(vector.x) && std::isfinite(vector.y);
    };
    if (!is_finite(i) || !is_finite(j)) return std::unexpected(BasisError::NotFinite);

    const double i_length = i.length();
    const double j_length = j.length();
    if (i_length < min_length || j_length < min_length)
        return std::unexpected(BasisError::TooShort);
    if (i_length > max_length || j_length > max_length) return std::unexpected(BasisError::TooLong);

    // |î × ĵ| = |î|·|ĵ|·|sin∠(î, ĵ)|
    const double sine = i.cross(j) / (i_length * j_length);
    if (std::abs(sine) < min_sine) return std::unexpected(BasisError::Parallel);

    return Basis(Mat2::from_columns(i, j));
}

std::expected<Basis, BasisError> Basis::with_vector(BasisVector basis_vector, Vec2d vector) const {
    return basis_vector == BasisVector::I ? make(vector, j()) : make(i(), vector);
}

Vec2d Basis::to_coordinates(Vec2d standard) const {
    const double basis_determinant = determinant();
    return {standard.cross(j()) / basis_determinant, i().cross(standard) / basis_determinant};
}

std::optional<Basis> Basis::interpolate(const Basis& from, const Basis& to, double progress) {
    if (progress <= 0.0) return from;
    if (progress >= 1.0) return to;
    if ((from.determinant() < 0.0) != (to.determinant() < 0.0))
        return interpolate_through_flip(from, to, progress);
    return interpolate_rigidly(from, to, progress);
}

namespace {

/// The path to a mirror image: the plane turns over in space like a page.
///
/// With N = B₁·B₀⁻¹ (det N < 0), polar decomposition gives N = Q·P with Q a
/// reflection in a line at angle φ and P symmetric positive definite (from
/// D·N = R(θ)·P with D = diag(1, −1): Q = D·R(θ), φ = −θ/2). Then
/// C = Q·B₁ = P·B₀ keeps B₀'s orientation, and
///
///     B(t) = T(t) · rigid(B₀ → C, t),   T(t) = R(φ)·diag(1, cos πt)·R(−φ),
///
/// where T turns the plane by πt about the line at angle φ, seen from
/// above: lengths along the line stay, across it they shrink by cos πt and
/// come out mirrored. T(1) = Q, so B(1) = Q·C = B₁. Choosing the axis of N's
/// own reflection means the rigid part has no rotation left to do: for
/// "swap x ↔ y" (N = reflection in y = x, P = I) the motion is a pure turn
/// about the diagonal.
std::optional<Basis> interpolate_through_flip(const Basis& from, const Basis& to, double progress) {
    constexpr Mat2 mirror{1.0, 0.0, 0.0, -1.0};
    const Mat2 transition = to.matrix() * inverse(from.matrix());
    const PolarDecomposition mirrored_transition = plot::polar_decompose(mirror * transition);
    const double mirror_angle = -mirrored_transition.angle / 2.0;
    const Mat2 reflection = Mat2::rotation(mirror_angle) * mirror * Mat2::rotation(-mirror_angle);

    const Mat2 unmirrored_matrix = reflection * to.matrix();
    const auto unmirrored_target =
        Basis::make(unmirrored_matrix.column0(), unmirrored_matrix.column1());
    if (!unmirrored_target) return std::nullopt;
    const auto unmirrored_basis = interpolate_rigidly(from, *unmirrored_target, progress);
    if (!unmirrored_basis) return std::nullopt;

    // Edge-on (cos πt ≈ 0) the vectors would be parallel: keep |cos| just
    // large enough for a valid basis. The sign still flips at t = ½, so the
    // turn is continuous to the eye.
    const double cosine = std::cos(std::numbers::pi * progress);
    const double sign = progress <= 0.5 ? 1.0 : -1.0;
    for (double magnitude = std::max(std::abs(cosine), min_flip_cosine); magnitude <= 1.0;
         magnitude = std::min(1.0, magnitude * 1.5)) {
        const Mat2 partial_mirror = Mat2::rotation(mirror_angle) *
                                    Mat2{1.0, 0.0, 0.0, sign * magnitude} *
                                    Mat2::rotation(-mirror_angle);
        const Mat2 matrix = partial_mirror * unmirrored_basis->matrix();
        if (auto basis = Basis::make(matrix.column0(), matrix.column1())) return *basis;
        if (magnitude == 1.0) break;
    }
    return std::nullopt;
}

/// Orientation-preserving path: polar decomposition, rotation the short way,
/// stretches blended linearly. Requires det(from) and det(to) of one sign.
std::optional<Basis> interpolate_rigidly(const Basis& from, const Basis& to, double progress) {
    // A mirrored basis B is written as (B·F)·F with det(B·F) > 0, and only
    // the orientation-preserving part B·F is interpolated.
    const bool is_mirrored = from.determinant() < 0.0;
    const Mat2 flip = is_mirrored ? flip_j : Mat2::identity();
    const PolarDecomposition start = plot::polar_decompose(from.matrix() * flip);
    const PolarDecomposition end = plot::polar_decompose(to.matrix() * flip);

    const double angle = start.angle + progress * shortest_turn(end.angle - start.angle);
    const Mat2 stretch = start.stretch * (1.0 - progress) + end.stretch * progress;
    const Mat2 matrix = Mat2::rotation(angle) * stretch * flip;

    if (auto basis = Basis::make(matrix.column0(), matrix.column1())) return *basis;
    return std::nullopt;
}

/// Inverse by the adjugate; the caller guarantees det m ≠ 0.
Mat2 inverse(const Mat2& matrix) {
    const double determinant = matrix.determinant();
    return Mat2{matrix.d / determinant, -matrix.b / determinant, -matrix.c / determinant,
                matrix.a / determinant};
}

/// @p radians wrapped into (−π, π]: the short way round.
double shortest_turn(double radians) {
    constexpr double two_pi = 2.0 * std::numbers::pi;
    double turn = std::remainder(radians, two_pi);
    if (turn <= -std::numbers::pi) turn += two_pi;
    return turn;
}

}  // namespace

}  // namespace gc::plot
