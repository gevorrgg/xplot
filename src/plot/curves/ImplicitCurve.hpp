#pragma once

/// @file ImplicitCurve.hpp
/// @brief Tracing an implicit curve F(u, v) = 0 on screen.

#include "concurrency/ThreadPool.hpp"
#include "math/ExpressionPool.hpp"
#include "plot/curves/CurveSampler.hpp"
#include "plot/view/PlotTransform.hpp"

#include <vector>

namespace gc::plot {

/// Side of the cells of the grid an implicit curve is traced on, in pixels.
inline constexpr double kImplicitCellPixels = 6.0;

/// Traces the curve F(u, v) = 0, with (u, v) the basis coordinates and @p expression_pool
/// the function F of x = u and y = v, as screen polylines over the canvas.
///
/// Marching squares: F is evaluated at the corners of a grid of square
/// cells covering the canvas (in parallel on @p threads, when given). Where
/// F changes sign along a cell edge the curve crosses it; the crossing is
/// found to a fraction of a pixel by false position, and the crossings of a
/// cell are joined — a cell with four, a saddle, is decided by the sign at
/// its centre. Joined segments are chained into polylines, closed where the
/// curve closes.
///
/// A sign change across a pole (`x y = 1` near an asymptote of the form
/// 1/(x − a)) is not a crossing: there |F| grows instead of vanishing, and
/// such edges are skipped. Nor is a sign change across a jump of F
/// (`floor(x) = y` between the steps): halving the interval around it, the
/// values at its ends stay apart. Curves narrower than a cell, or touching
/// zero without a sign change (`x^2 + y^2 = 0`, `(x - y)^2 = 0`), are not
/// seen: the result is then empty.
[[nodiscard]] std::vector<ScreenPolyline> traceImplicit(const math::ExpressionPool& expression_pool,
                                                        const PlotTransform& transform,
                                                        concurrency::ThreadPool* threads = nullptr);

}  // namespace gc::plot
