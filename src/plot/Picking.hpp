#pragma once

/// @file Picking.hpp
/// @brief Finding what is under the mouse cursor: curve points and the
/// handles of the basis vectors.

#include "plot/Scene.hpp"
#include "plot/graphs/GraphList.hpp"
#include "plot/view/Basis.hpp"
#include "plot/view/PlotTransform.hpp"

#include <optional>

namespace gc::plot {

/// A point on one of the curves.
struct CurvePoint {
    /// What is special about the point.
    enum class Kind {
        OnCurve,       ///< nothing: an ordinary point of the curve
        Intersection,  ///< curves, or a curve and an axis, meet here
    };

    GraphId graph;                   ///< which graph the point belongs to (the first, for an intersection)
    std::optional<sf::Color> color;  ///< that graph's color; none where two graphs meet
    Vec2d coordinates;               ///< (x, f(x)), or (x(t), y(t)), in the current basis
    sf::Vector2f screen;             ///< position in the window
    Kind kind = Kind::OnCurve;       ///< whether curves meet here
};

/// Returns the point of a visible function's graph closest to @p cursor,
/// if one lies within @p max_distance pixels.
[[nodiscard]] std::optional<CurvePoint> find_curve_point_near(const GraphList& graphs,
                                                              const PlotTransform& transform,
                                                              sf::Vector2f cursor,
                                                              float max_distance = 10.0f);

/// The same for the visible parametric and implicit curves, found on their
/// traced polylines in @p scene.
[[nodiscard]] std::optional<CurvePoint> find_traced_point_near(const GraphList& graphs,
                                                               const Scene& scene,
                                                               const PlotTransform& transform,
                                                               sf::Vector2f cursor,
                                                               float max_distance = 10.0f);

/// What the cursor points at, within @p max_distance pixels of it: an
/// intersection marker if there is one — it wins over the curves through it —
/// otherwise the closest point of a function or a parametric curve.
[[nodiscard]] std::optional<CurvePoint> find_point_near(const GraphList& graphs, const Scene& scene,
                                                        const PlotTransform& transform,
                                                        sf::Vector2f cursor, float max_distance);

/// The intersection marker within @p max_distance pixels of @p cursor
/// (the closest one), as a point to highlight.
[[nodiscard]] std::optional<CurvePoint> find_intersection_near(const Scene& scene,
                                                               sf::Vector2f cursor,
                                                               float max_distance);

/// Screen position of the tip of a basis vector, i.e. of the point with
/// coordinates (1, 0) for î or (0, 1) for ĵ.
[[nodiscard]] sf::Vector2f locate_basis_vector_tip(const PlotTransform& transform,
                                                   BasisVector basis_vector);

/// The basis vector whose tip is within @p max_distance pixels of @p cursor
/// (the closer one if both are).
[[nodiscard]] std::optional<BasisVector> find_basis_handle_near(const PlotTransform& transform,
                                                                sf::Vector2f cursor,
                                                                float max_distance);

}  // namespace gc::plot
