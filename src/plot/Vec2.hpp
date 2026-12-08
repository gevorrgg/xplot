#pragma once

/// @file Vec2.hpp
/// @brief The vector type used for points and directions on the plane.

#include <SFML/System/Vector2.hpp>

namespace gc::plot {

/// A point or direction on the plane. Doubles keep precision at deep zoom.
/// SFML provides `length()`, `dot()` and `cross()` (the 2D determinant
/// `a.x·b.y − a.y·b.x`).
using Vec2d = sf::Vector2<double>;

}  // namespace gc::plot
