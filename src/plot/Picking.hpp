#pragma once

/// @file Picking.hpp
/// @brief Finding the curve point under the mouse cursor.

#include "plot/GraphList.hpp"
#include "plot/Viewport.hpp"

#include <optional>

namespace gc::plot {

/// A point on one of the curves.
struct CurvePoint {
    GraphId graph;        ///< which graph the point belongs to
    sf::Color color;      ///< that graph's color
    Vec2d world;          ///< coordinates on the plane
    sf::Vector2f screen;  ///< position in the window
};

/// Returns the point of a visible curve closest to @p cursor, if one lies
/// within @p maxDistance pixels.
[[nodiscard]] std::optional<CurvePoint> findCurvePointNear(const GraphList& graphs,
                                                           const Viewport& viewport,
                                                           sf::Vector2f cursor,
                                                           float maxDistance = 10.0f);

}  // namespace gc::plot
