#pragma once

/// @file LineClipping.hpp
/// @brief Which part of an infinite line lies inside a rectangle.

#include "plot/geometry/Vec2.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <optional>

namespace gc::plot {

/// An interval [from, to] of the line parameter t.
struct ParameterRange {
    double from;  ///< where the line enters
    double to;    ///< where it leaves
};

/// Clips the infinite line { @p point + t·@p direction : t ∈ ℝ } to
/// @p rect (Liang–Barsky): returns the range of t inside the rectangle,
/// or nothing if the line misses it or @p direction is zero.
[[nodiscard]] std::optional<ParameterRange> clip_line(Vec2d point, Vec2d direction,
                                                      const sf::FloatRect& rect);

}  // namespace gc::plot
