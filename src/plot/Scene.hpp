#pragma once

/// @file Scene.hpp
/// @brief Everything computed from the functions for one view: sampled
/// curves and their intersections, built in parallel and cached.

#include "concurrency/ThreadPool.hpp"
#include "plot/CurveSampler.hpp"
#include "plot/GraphList.hpp"
#include "plot/Mat2.hpp"
#include "plot/PlotTransform.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace gc::plot {

/// One function sampled on the scene's grid, or a parametric curve traced.
struct SampledCurve {
    std::uint64_t revision = 0;          ///< Graph::revision() it was sampled from
    std::vector<double> values;          ///< f(grid.u(n)); NaN where undefined; empty for a parametric curve
    std::vector<ScreenPolyline> pieces;  ///< ready to draw
};

/// A point where two visible functions meet.
struct Intersection {
    Vec2d coordinates;    ///< (u, v) in the current basis
    sf::Vector2f screen;  ///< position in the window
    GraphId first;
    GraphId second;
};

/// The geometry of all visible graphs in the current view.
///
/// update() brings it up to date and does only the work that is needed:
/// nothing when neither the view nor any function changed (a still frame),
/// only the edited graph when one formula changes. The work is spread over
/// a thread pool:
///  1. every curve is cut into chunks of samples, evaluated in parallel —
///     each chunk with its own copy of the function (math::ExpressionPool),
///     because one muparser instance cannot be used by two threads;
///  2. the curves are turned into polylines, one task per curve;
///  3. intersections are searched for, one task per pair of functions.
/// Parametric curves are traced one task per curve, in place of steps 1–2;
/// their intersections are not searched for.
/// update() returns when all of it is done, so reading the scene needs no
/// synchronisation.
class Scene {
public:
    explicit Scene(concurrency::ThreadPool& pool) : m_pool(&pool) {}

    /// Recomputes what changed since the last call.
    void update(const GraphList& graphs, const PlotTransform& transform);

    /// The samples of graph @p id, or null if it is not plotted.
    [[nodiscard]] const SampledCurve* curve(GraphId id) const;

    /// Intersections of every pair of visible functions, inside the canvas.
    [[nodiscard]] std::span<const Intersection> intersections() const { return m_intersections; }

    [[nodiscard]] const SampleGrid& grid() const { return m_grid; }

private:
    /// Everything about the view the samples depend on.
    struct ViewKey {
        Vec2d origin;  ///< screen position of (0, 0)
        Mat2 matrix;   ///< screen matrix (camera · basis)
        sf::FloatRect canvas;
        bool operator==(const ViewKey&) const = default;
    };

    void sampleCurves(std::span<const Graph* const> stale);
    void buildPolylines(std::span<const Graph* const> stale, const PlotTransform& transform);
    void traceParametric(std::span<const Graph* const> stale, const PlotTransform& transform);
    void findAllIntersections(std::span<const Graph* const> plotted, const PlotTransform& transform);

    concurrency::ThreadPool* m_pool;
    std::optional<ViewKey> m_view;
    SampleGrid m_grid;
    std::unordered_map<GraphId, SampledCurve> m_curves;
    std::vector<std::pair<GraphId, std::uint64_t>> m_intersectionInputs;  ///< what they were found for
    std::vector<Intersection> m_intersections;
};

}  // namespace gc::plot
