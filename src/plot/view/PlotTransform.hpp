#pragma once

/// @file PlotTransform.hpp
/// @brief The full mapping from basis coordinates to screen pixels.

#include "plot/geometry/Vec2.hpp"
#include "plot/view/Basis.hpp"
#include "plot/view/Viewport.hpp"

#include <SFML/System/Vector2.hpp>

namespace gc::plot {

/// The visible region in basis coordinates, as bounds on u and v.
///
/// The canvas is a rectangle; the inverse of an affine map takes it to a
/// parallelogram, and u and v — linear functions — reach their extremes at
/// its corners. Every visible point has u ∈ [u_min, u_max], v ∈ [v_min, v_max].
/// (For a non-standard basis the converse does not hold: not every such
/// (u, v) is visible.)
struct CoordinateRange {
    double u_min;  ///< least u
    double u_max;  ///< greatest u
    double v_min;  ///< least v
    double v_max;  ///< greatest v
};

/// screen = Viewport(Basis(u, v)): basis coordinates → standard
/// coordinates → pixels.
///
/// The two maps are kept apart on purpose. The viewport is the camera —
/// panning and zooming move it — and works in standard coordinates; the
/// basis says what the coordinates of a point *are*. Changing the basis
/// therefore transforms the plane without moving the camera, and zooming
/// never changes the basis. Everything that draws or hit-tests in basis
/// coordinates (grid, curves, picking) goes through this class.
///
/// A lightweight view: holds references, so create it for the frame.
class PlotTransform {
public:
    /// Both must outlive the transform, which only refers to them.
    PlotTransform(const Viewport& viewport, const Basis& basis)
        : m_viewport(viewport), m_basis(basis) {}

    // Both are held by reference: binding a temporary would dangle.
    PlotTransform(const Viewport&&, const Basis&) = delete;
    PlotTransform(const Viewport&, const Basis&&) = delete;

    [[nodiscard]] const Viewport& viewport() const { return m_viewport; }  ///< the camera
    [[nodiscard]] const Basis& basis() const { return m_basis; }           ///< the basis

    /// Basis coordinates → screen pixels, in double precision.
    [[nodiscard]] Vec2d to_screen_exact(Vec2d coordinates) const;
    /// The same in single precision, as SFML draws.
    [[nodiscard]] sf::Vector2f to_screen(Vec2d coordinates) const;

    /// Screen pixels → basis coordinates.
    [[nodiscard]] Vec2d to_coordinates(sf::Vector2f screen) const;

    /// The linear part of the mapping, M = diag(sx, −sy) · B: its columns
    /// are î and ĵ as drawn on screen, in pixels (screen Y points down).
    [[nodiscard]] Mat2 screen_matrix() const;

    /// How far, in pixels, a step of @p delta in basis coordinates moves a
    /// point on screen: to_screen(p + δ) = to_screen(p) + M·δ.
    [[nodiscard]] Vec2d screen_delta(Vec2d delta) const { return screen_matrix() * delta; }

    /// The smallest ranges of u and v that cover the canvas.
    [[nodiscard]] CoordinateRange visible_range() const;

    /// Pixels travelled along the u axis per unit of u: |M·e₁|.
    [[nodiscard]] double pixels_per_unit_u() const;

    /// Pixels between the lines u = k and u = k + 1 *on screen*: the area of
    /// the unit cell as drawn over its side along ĵ, |det M| / |M·e₂|. Never
    /// more than pixels_per_unit_u(): the lines are slanted unless they are
    /// perpendicular on screen. Measured on screen, not in world units,
    /// because X and Y may be zoomed by different amounts.
    [[nodiscard]] double pixels_between_u_lines() const;

    /// Pixels between the lines v = k and v = k + 1: |det M| / |M·e₁|.
    [[nodiscard]] double pixels_between_v_lines() const;

    /// How much u and v change from one pixel to the next: what the screen
    /// can tell apart.
    [[nodiscard]] Vec2d units_per_pixel() const {
        return {1.0 / pixels_between_u_lines(), 1.0 / pixels_between_v_lines()};
    }

private:
    const Viewport& m_viewport;
    const Basis& m_basis;
};

}  // namespace gc::plot
