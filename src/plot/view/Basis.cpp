#include "plot/view/Basis.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace gc::plot {
namespace {

/// Mirrors the second basis vector: right-multiplying by F flips ĵ.
constexpr Mat2 kFlipJ{1.0, 0.0, 0.0, -1.0};

/// @p radians wrapped into (−π, π]: the short way round.
double shortestTurn(double radians) {
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    double turn = std::remainder(radians, kTwoPi);
    if (turn <= -std::numbers::pi) turn += kTwoPi;
    return turn;
}

/// Inverse by the adjugate; the caller guarantees det m ≠ 0.
Mat2 inverse(const Mat2& m) {
    const double det = m.determinant();
    return Mat2{m.d / det, -m.b / det, -m.c / det, m.a / det};
}

/// Orientation-preserving path: polar decomposition, rotation the short way,
/// stretches blended linearly. Requires det(from) and det(to) of one sign.
std::optional<Basis> interpolateRigidly(const Basis& from, const Basis& to, double t);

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
    const auto finite = [](Vec2d v) { return std::isfinite(v.x) && std::isfinite(v.y); };
    if (!finite(i) || !finite(j)) return std::unexpected(BasisError::NotFinite);

    const double iLength = i.length();
    const double jLength = j.length();
    if (iLength < kMinLength || jLength < kMinLength) return std::unexpected(BasisError::TooShort);
    if (iLength > kMaxLength || jLength > kMaxLength) return std::unexpected(BasisError::TooLong);

    // |î × ĵ| = |î|·|ĵ|·|sin∠(î, ĵ)|
    const double sine = i.cross(j) / (iLength * jLength);
    if (std::abs(sine) < kMinSine) return std::unexpected(BasisError::Parallel);

    return Basis(Mat2::fromColumns(i, j));
}

std::expected<Basis, BasisError> Basis::with(BasisVector basis_vector, Vec2d vector) const {
    return basis_vector == BasisVector::I ? make(vector, j()) : make(i(), vector);
}

Vec2d Basis::toCoordinates(Vec2d standard) const {
    const double det = determinant();
    return {standard.cross(j()) / det, i().cross(standard) / det};
}

namespace {

std::optional<Basis> interpolateRigidly(const Basis& from, const Basis& to, double t) {
    // A mirrored basis B is written as (B·F)·F with det(B·F) > 0, and only
    // the orientation-preserving part B·F is interpolated.
    const bool mirrored = from.determinant() < 0.0;
    const Mat2 flip = mirrored ? kFlipJ : Mat2::identity();
    const PolarDecomposition a = polarDecompose(from.matrix() * flip);
    const PolarDecomposition b = polarDecompose(to.matrix() * flip);

    const double angle = a.angle + t * shortestTurn(b.angle - a.angle);
    const Mat2 stretch = a.stretch * (1.0 - t) + b.stretch * t;
    const Mat2 matrix = Mat2::rotation(angle) * stretch * flip;

    if (auto basis = Basis::make(matrix.column0(), matrix.column1())) return *basis;
    return std::nullopt;
}

/// Smallest |cos| of the page turn: the plane is never shown exactly edge-on,
/// where î and ĵ would be parallel. Raised further if a basis needs it.
constexpr double kMinFlipCosine = 0.02;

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
std::optional<Basis> interpolateThroughFlip(const Basis& from, const Basis& to, double t) {
    constexpr Mat2 kD{1.0, 0.0, 0.0, -1.0};
    const Mat2 n = to.matrix() * inverse(from.matrix());
    const PolarDecomposition dn = polarDecompose(kD * n);
    const double phi = -dn.angle / 2.0;
    const Mat2 reflection = Mat2::rotation(phi) * kD * Mat2::rotation(-phi);

    const Mat2 c = reflection * to.matrix();
    const auto unmirrored = Basis::make(c.column0(), c.column1());
    if (!unmirrored) return std::nullopt;
    const auto rigid = interpolateRigidly(from, *unmirrored, t);
    if (!rigid) return std::nullopt;

    // Edge-on (cos πt ≈ 0) the vectors would be parallel: keep |cos| just
    // large enough for a valid basis. The sign still flips at t = ½, so the
    // turn is continuous to the eye.
    const double cosine = std::cos(std::numbers::pi * t);
    const double sign = t <= 0.5 ? 1.0 : -1.0;
    for (double magnitude = std::max(std::abs(cosine), kMinFlipCosine); magnitude <= 1.0;
         magnitude = std::min(1.0, magnitude * 1.5)) {
        const Mat2 turn = Mat2::rotation(phi) * Mat2{1.0, 0.0, 0.0, sign * magnitude} * Mat2::rotation(-phi);
        const Mat2 matrix = turn * rigid->matrix();
        if (auto basis = Basis::make(matrix.column0(), matrix.column1())) return *basis;
        if (magnitude == 1.0) break;
    }
    return std::nullopt;
}

}  // namespace

std::optional<Basis> Basis::interpolate(const Basis& from, const Basis& to, double t) {
    if (t <= 0.0) return from;
    if (t >= 1.0) return to;
    if ((from.determinant() < 0.0) != (to.determinant() < 0.0)) return interpolateThroughFlip(from, to, t);
    return interpolateRigidly(from, to, t);
}

}  // namespace gc::plot
