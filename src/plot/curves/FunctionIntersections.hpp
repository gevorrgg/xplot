#pragma once

/// @file FunctionIntersections.hpp
/// @brief Points where two graphs meet.

#include "plot/curves/CurveSampler.hpp"
#include "plot/geometry/Vec2.hpp"

#include <functional>
#include <span>
#include <vector>

namespace gc::plot {

/// Finds the points (u, v) where v = f(u) and v = g(u) meet within the
/// sample grid.
///
/// @p first_samples and @p second_samples are the two functions on @p grid (NaN where
/// undefined); @p first and @p second evaluate them exactly, to refine each point to
/// full precision. The difference d = f − g is scanned for
///  - sign changes — crossings, refined by bisection. A sign change that
///    does not shrink to d = 0 is a jump or an asymptote (`tan x` against
///    `0`, `floor x` against `x − 0.5`) and is rejected;
///  - local minima of |d| that reach zero — tangent points (`x²` and `0`,
///    `sin x` and `1`), refined by golden-section search;
///  - the edges of the domain where both are defined, if the curves meet
///    exactly there (`sqrt x` and `x/2` at 0), found by bisection.
///
/// Curves that coincide on an interval have no isolated intersections
/// there, so samples where d = 0 exactly over a run are ignored. At most
/// @p limit points are returned, ordered by u.
[[nodiscard]] std::vector<Vec2d> find_intersections(const SampleGrid& grid,
                                                    std::span<const double> first_samples,
                                                    std::span<const double> second_samples,
                                                    const std::function<double(double)>& first,
                                                    const std::function<double(double)>& second,
                                                    std::size_t limit = 256);

}  // namespace gc::plot
