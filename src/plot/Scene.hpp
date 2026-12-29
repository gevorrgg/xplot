#pragma once

/// @file Scene.hpp
/// @brief Everything computed from the functions for one view: sampled
/// curves and their intersections, built in parallel and cached.

#include "concurrency/ThreadPool.hpp"
#include "plot/curves/CurveSampler.hpp"
#include "plot/geometry/Mat2.hpp"
#include "plot/graphs/GraphList.hpp"
#include "plot/view/PlotTransform.hpp"

#include <SFML/Graphics/Rect.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace gc::plot {

/// One function sampled on the scene's grid, or a parametric or implicit curve traced.
struct SampledCurve {
    std::uint64_t revision = 0;          ///< Graph::revision() it was sampled from
    std::vector<double> samples;  ///< f(grid.u(n)); NaN where undefined; empty for other curves
    std::vector<ScreenPolyline> pieces;  ///< ready to draw
    std::vector<std::vector<double>> parameters;  ///< t of every point of pieces; parametric curves only
};

/// A point where two visible graphs meet, or where one crosses an axis.
struct Intersection {
    Vec2d coordinates;              ///< (u, v) in the current basis
    sf::Vector2f screen;            ///< position in the window
    GraphId first;                  ///< the graph (the first of the two)
    std::optional<GraphId> second;  ///< the other graph; none for an axis crossing
    /// Ring color: the graph's on an axis; none where two graphs meet, which
    /// is drawn in the theme's neutral marker color.
    std::optional<sf::Color> ring;
};

/// The geometry of all visible graphs in the current view.
///
/// update() brings it up to date and does only the work that is needed:
/// nothing when neither the view nor any function changed (a still frame),
/// only the edited graph, its intersections with the others and its axis
/// crossings when one formula or parameter changes. The work is spread over a
/// thread pool:
///  1. every curve is cut into chunks of samples, evaluated in parallel —
///     each chunk with its own copy of the function (math::ExpressionPool),
///     because one muparser instance cannot be used by two threads;
///  2. the curves are turned into polylines, one task per curve;
///  3. intersections are searched for, one task per pair of graphs, and the
///     axis crossings — zeros and the value at 0 — one per graph.
/// Parametric curves are traced one task per curve, and implicit curves one
/// after another, each on all threads, in place of steps 1–2. Two functions
/// meet where f − g vanishes on the sample grid (Intersections.hpp); a pair
/// with any other curve, where their polylines cross (CurveIntersections.hpp).
/// update() returns when all of it is done, so reading the scene needs no
/// synchronisation.
class Scene {
public:
    /// A scene that computes on @p pool, which must outlive it.
    explicit Scene(concurrency::ThreadPool& pool) : m_pool(&pool) {}

    /// Recomputes what changed since the last call.
    void update(const GraphList& graphs, const PlotTransform& transform);

    /// The samples of graph @p id, or null if it is not plotted.
    [[nodiscard]] const SampledCurve* find_curve(GraphId id) const;

    /// Intersections of every pair of visible graphs and their crossings
    /// with the axes, inside the canvas.
    [[nodiscard]] std::span<const Intersection> intersections() const { return m_intersections; }

    /// How many searches for intersections the last update() ran — one per
    /// pair of graphs, one per graph for the axes; 0 if all were up to date.
    [[nodiscard]] std::size_t search_count() const { return m_search_count; }

    /// Where the functions were sampled by the last update.
    [[nodiscard]] const SampleGrid& grid() const { return m_grid; }

private:
    /// Everything about the view the samples depend on.
    struct ViewKey {
        Vec2d origin;  ///< screen position of (0, 0)
        Mat2 matrix;   ///< screen matrix (camera · basis)
        sf::FloatRect canvas;
        /// The same view, up to rounding: moving the plot's focus (the
        /// sidebar sliding) shifts the camera and back by amounts that leave
        /// the origin a few 1e-13 px off, which must not resample everything.
        [[nodiscard]] bool is_close_to(const ViewKey& other) const;
    };

    /// A graph as it was at one moment: its id and Graph::revision().
    using GraphVersion = std::pair<GraphId, std::uint64_t>;

    /// What a search was made for: a pair of graphs, or one and the axes. In
    /// one view its result depends on nothing else.
    struct GraphPairKey {
        GraphVersion first;
        std::optional<GraphVersion> second;  ///< none for the axes
        auto operator<=>(const GraphPairKey&) const = default;
    };

    // The steps of update().
    void reset_if_view_changed(const PlotTransform& transform);
    [[nodiscard]] static std::vector<const Graph*> collect_plotted_graphs(const GraphList& graphs);
    [[nodiscard]] std::vector<const Graph*> find_outdated_graphs(
        std::span<const Graph* const> plotted) const;
    void remove_unplotted_curves(std::span<const Graph* const> plotted);
    /// Samples or traces the @p outdated graphs anew, each kind its own way.
    void resample_curves(std::span<const Graph* const> outdated, const PlotTransform& transform);
    void update_intersections_if_graphs_changed(std::span<const Graph* const> plotted,
                                                const PlotTransform& transform);
    void refresh_axis_marker_colors(std::span<const Graph* const> plotted);

    void sample_curves(std::span<const Graph* const> outdated);
    void build_polylines(std::span<const Graph* const> outdated, const PlotTransform& transform);
    void trace_parametric(std::span<const Graph* const> outdated, const PlotTransform& transform);
    void trace_implicit(std::span<const Graph* const> outdated, const PlotTransform& transform);
    /// Brings m_intersections up to date, searching only for the pairs and
    /// axis crossings that m_cached_intersections does not have yet.
    void update_intersections(std::span<const Graph* const> plotted,
                              const PlotTransform& transform);
    [[nodiscard]] std::vector<Intersection> find_intersections_between(
        const Graph& first, const Graph* second, const PlotTransform& transform) const;
    [[nodiscard]] std::vector<Intersection> find_axis_crossings(const Graph& graph,
                                                                const PlotTransform& transform,
                                                                const sf::FloatRect& area) const;
    [[nodiscard]] std::vector<Intersection> find_curve_axis_crossings(
        const Graph& graph, const PlotTransform& transform, const sf::FloatRect& area) const;
    [[nodiscard]] std::vector<Vec2d> find_curve_intersections(const Graph& first,
                                                              const Graph& second,
                                                              const PlotTransform& transform) const;

    concurrency::ThreadPool* m_pool;
    std::optional<ViewKey> m_last_view;
    SampleGrid m_grid;
    std::unordered_map<GraphId, SampledCurve> m_curves;
    std::vector<GraphVersion> m_intersected_versions;  ///< the graphs m_intersections is for
    std::map<GraphPairKey, std::vector<Intersection>>
        m_cached_intersections;  ///< the result of every search, in this view
    std::vector<Intersection>
        m_intersections;  ///< all of m_cached_intersections, in the order of the graphs
    std::size_t m_search_count = 0;
};

}  // namespace gc::plot
