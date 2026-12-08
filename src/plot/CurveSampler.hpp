#pragma once

/// @file CurveSampler.hpp
/// @brief Turning a function into screen-space polylines.

#include "plot/Graph.hpp"
#include "plot/Viewport.hpp"

#include <SFML/System/Vector2.hpp>

#include <vector>

namespace gc::plot {

/// A connected piece of a curve, in screen coordinates.
using ScreenPolyline = std::vector<sf::Vector2f>;

/// Samples @p graph once per horizontal pixel of the canvas.
///
/// The curve is split into separate pieces where the function is undefined
/// (`sqrt(x)` for x < 0) and across vertical asymptotes (`tan(x)`), so no
/// false vertical lines are drawn.
[[nodiscard]] std::vector<ScreenPolyline> sampleCurve(const Graph& graph, const Viewport& viewport);

}  // namespace gc::plot
