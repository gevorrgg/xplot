#pragma once

/// @file Picking.hpp
/// @brief Finding what is under the mouse cursor: curve points and the
/// handles of the basis vectors.

#include "plot/Basis.hpp"
#include "plot/GraphList.hpp"
#include "plot/PlotTransform.hpp"
#include "plot/Scene.hpp"

#include <optional>

namespace gc::plot {

/// A point on one of the curves.
struct CurvePoint {
    enum class Kind { OnCurve, Intersection };

    GraphId graph;        ///< which graph the point belongs to (the first, for an intersection)
    sf::Color color;      ///< that graph's color, or the marker color for an intersection
    Vec2d coordinates;    ///< (x, f(x)) in the current basis
    sf::Vector2f screen;  ///< position in the window
    Kind kind = Kind::OnCurve;
};

/// Returns the point of a visible curve closest to @p cursor, if one lies
/// within @p maxDistance pixels.
[[nodiscard]] std::optional<CurvePoint> findCurvePointNear(const GraphList& graphs,
                                                           const PlotTransform& transform,
                                                           sf::Vector2f cursor,
                                                           float maxDistance = 10.0f);

/// The intersection marker within @p maxDistance pixels of @p cursor
/// (the closest one), as a point to highlight.
[[nodiscard]] std::optional<CurvePoint> findIntersectionNear(const Scene& scene, sf::Vector2f cursor,
                                                             float maxDistance);

/// Screen position of the tip of a basis vector, i.e. of the point with
/// coordinates (1, 0) for î or (0, 1) for ĵ.
[[nodiscard]] sf::Vector2f basisVectorTip(const PlotTransform& transform, BasisVector which);

/// The basis vector whose tip is within @p maxDistance pixels of @p cursor
/// (the closer one if both are).
[[nodiscard]] std::optional<BasisVector> findBasisHandleNear(const PlotTransform& transform,
                                                             sf::Vector2f cursor,
                                                             float maxDistance);

}  // namespace gc::plot
