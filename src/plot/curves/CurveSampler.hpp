#pragma once

/// @file CurveSampler.hpp
/// @brief Turning a function into screen-space polylines.

#include "plot/graphs/Graph.hpp"
#include "plot/view/PlotTransform.hpp"

#include <SFML/System/Vector2.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

namespace gc::plot {

/// A connected piece of a curve, in screen coordinates.
using ScreenPolyline = std::vector<sf::Vector2f>;

/// Where a function is sampled: u = first + n·step for n = 0 … count − 1.
///
/// u covers the visible range in steps of one pixel along the u axis (with
/// the standard basis: one sample per pixel column), plus one sample beyond
/// each end so curves reach the canvas edges. Every graph uses the same
/// grid, so their samples line up — which is what intersection search needs.
struct SampleGrid {
    double first = 0.0;     ///< u of sample 0
    double step = 1.0;      ///< distance between samples, in units of u
    std::size_t count = 0;  ///< number of samples

    /// u of sample @p n.
    [[nodiscard]] double u(std::size_t n) const { return first + static_cast<double>(n) * step; }
};

/// The sample grid for the current view.
[[nodiscard]] SampleGrid sampleGrid(const PlotTransform& transform);

/// Turns samples of y = f(x), drawn in basis coordinates — the curve
/// u ↦ B·(u, f(u)) — into screen polylines. @p values[n] is f(grid.u(n)),
/// NaN where f is undefined.
///
/// The curve is split into separate pieces where the function is undefined
/// (`sqrt(x)` for x < 0) and across vertical asymptotes (`tan(x)`), so no
/// false connecting lines are drawn. Given @p f, which evaluates the
/// function exactly, it is also split at jumps (`floor(x)`, `sign(x)`):
/// where neighbouring points are a few pixels apart, the segment between
/// them is halved, keeping the half that changes more, and if that does not
/// bring the points together the function jumps there.
[[nodiscard]] std::vector<ScreenPolyline> buildPolylines(const SampleGrid& grid,
                                                         std::span<const double> values,
                                                         const PlotTransform& transform,
                                                         const std::function<double(double)>& f = {});

/// Traces the parametric curve t ↦ @p point(t), t ∈ @p range, given in
/// basis coordinates, as screen polylines.
///
/// t is sampled evenly, then every segment longer than a few pixels on
/// screen is halved until it is short enough — so tight loops are smooth
/// and straight stretches cost little. The curve is split where it is
/// undefined and across jumps that halving does not close (`(t, tan(t))`).
[[nodiscard]] std::vector<ScreenPolyline> sampleParametric(const std::function<Vec2d(double)>& point,
                                                           TRange range,
                                                           const PlotTransform& transform);

/// A parametric curve traced by traceParametric(): its pieces, and the t of
/// every point of them (parameters[i][k] belongs to pieces[i][k]).
struct ParametricTrace {
    std::vector<ScreenPolyline> pieces;           ///< the connected pieces, in pixels
    std::vector<std::vector<double>> parameters;  ///< t at every point of the pieces
};

/// sampleParametric(), keeping the t of every point.
[[nodiscard]] ParametricTrace traceParametric(const std::function<Vec2d(double)>& point, TRange range,
                                              const PlotTransform& transform);

/// Samples @p graph on the view's grid (or along t, for a parametric curve)
/// and builds its polylines, on the calling thread. (The Scene does the
/// same in parallel and caches it.)
[[nodiscard]] std::vector<ScreenPolyline> sampleCurve(const Graph& graph,
                                                      const PlotTransform& transform);

}  // namespace gc::plot
