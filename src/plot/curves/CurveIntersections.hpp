#pragma once

/// @file CurveIntersections.hpp
/// @brief Points where two curves of any kind meet: functions, parametric
/// and implicit curves, and the axes.

#include "plot/curves/CurveSampler.hpp"
#include "plot/geometry/Vec2.hpp"
#include "plot/view/PlotTransform.hpp"

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

namespace gc::plot {

/// A curve as the intersection search sees it: its polylines on screen, and
/// what is known exactly about it, in basis coordinates p = (u, v).
///
/// A curve traced along a parameter s has `point`, p(s); one given by an
/// equation has `equation`, E(p) = 0 on the curve. A function has both.
struct CurveShape {
    /// The curve as drawn: its connected pieces, in pixels.
    std::span<const ScreenPolyline> pieces;

    /// The point at parameter s; empty for an implicit curve.
    std::function<Vec2d(double)> point;
    /// s at every point of the pieces (parametric curves). When empty, s is
    /// a coordinate of the point, picked by `parameter_axis`: 0 → u, 1 → v.
    std::span<const std::vector<double>> parameters;
    int parameter_axis = 0;  ///< which coordinate s is when `parameters` is empty: 0 → u, 1 → v

    /// E(p), zero on the curve; empty for a parametric curve.
    std::function<double(Vec2d)> equation;
};

/// v = f(u): parameter u, equation v − f(u).
[[nodiscard]] CurveShape make_function_shape(std::span<const ScreenPolyline> pieces,
                                             std::function<double(double)> function);

/// t ↦ p(t), with the t of every point of @p pieces.
[[nodiscard]] CurveShape make_parametric_shape(std::span<const ScreenPolyline> pieces,
                                               std::span<const std::vector<double>> parameters,
                                               std::function<Vec2d(double)> point);

/// F(u, v) = 0.
[[nodiscard]] CurveShape make_implicit_shape(std::span<const ScreenPolyline> pieces,
                                             std::function<double(Vec2d)> function);

/// One segment of an axis across the whole canvas: the u axis (v = 0) for
/// @p axis 0, the v axis (u = 0) for 1.
[[nodiscard]] std::vector<ScreenPolyline> make_axis_pieces(int axis,
                                                           const PlotTransform& transform);

/// The u axis (@p axis 0) or the v axis (1), drawn as @p pieces from make_axis_pieces().
[[nodiscard]] CurveShape make_axis_shape(int axis, std::span<const ScreenPolyline> pieces);

/// Finds the points where curves @p first and @p second cross, in basis coordinates.
///
/// Every crossing of their polylines on screen is a candidate; a spatial
/// grid keeps the search linear in the number of segments. Each candidate
/// is then refined to full precision from the exact description:
///  - a parametrised curve against one with an equation — E(p(s)) = 0, a
///    root in s bracketed by the segment, found by false position. A sign
///    change of E that does not shrink there is a pole, and is rejected;
///  - two equations — E₁ = E₂ = 0 by Newton's method in (u, v);
///  - two parametric curves — p₁(s) = p₂(t) by Newton's method in (s, t).
/// A candidate whose refined point lands more than a few pixels away is
/// dropped. Points where the curves only touch, without crossing, are not
/// found. At most @p limit points are returned.
[[nodiscard]] std::vector<Vec2d> find_curve_intersections(const CurveShape& first,
                                                          const CurveShape& second,
                                                          const PlotTransform& transform,
                                                          std::size_t limit = 256);

}  // namespace gc::plot
