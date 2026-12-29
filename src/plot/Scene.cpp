#include "plot/Scene.hpp"

#include "plot/curves/CurveIntersections.hpp"
#include "plot/curves/FunctionIntersections.hpp"
#include "plot/curves/ImplicitCurve.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>

namespace gc::plot {
namespace {

/// Samples per parallel task: large enough that scheduling is negligible
/// next to the evaluations, small enough to balance the threads.
constexpr std::size_t min_chunk = 256;

/// Intersection markers this far outside the canvas (in pixels) are still
/// kept, so a marker on the edge is drawn whole.
constexpr float marker_margin = 8.0f;

/// A graph as the intersection search sees it, evaluated through leases
/// held by the task: neither copyable nor movable, because the shape's
/// functions point into it.
class LeasedShape {
public:
    LeasedShape(const Graph& graph, const SampledCurve& curve)
        : m_first(graph.expression_pool(0)->acquire()) {
        switch (graph.kind()) {
            case Graph::Kind::Function:
                m_shape = plot::make_function_shape(curve.pieces,
                                                    [this](double u) { return m_first(u); });
                break;
            case Graph::Kind::Parametric:
                m_second.emplace(graph.expression_pool(1)->acquire());
                m_shape = plot::make_parametric_shape(
                    curve.pieces, curve.parameters,
                    [this](double t) { return Vec2d{m_first(t), (*m_second)(t)}; });
                break;
            case Graph::Kind::Implicit:
                m_shape = plot::make_implicit_shape(
                    curve.pieces, [this](Vec2d point) { return m_first(point.x, point.y); });
                break;
        }
    }
    LeasedShape(const LeasedShape&) = delete;
    LeasedShape& operator=(const LeasedShape&) = delete;

    [[nodiscard]] const CurveShape& shape() const { return m_shape; }

private:
    math::ExpressionPool::Lease m_first;
    std::optional<math::ExpressionPool::Lease> m_second;
    CurveShape m_shape;
};

/// A range of samples of one curve, evaluated by one task.
struct Chunk {
    const Graph* graph;
    SampledCurve* curve;
    std::size_t begin;
    std::size_t end;
};

}  // namespace

bool Scene::ViewKey::is_close_to(const ViewKey& other) const {
    constexpr double tolerance = 1e-6;  // pixels: far below anything visible
    return std::abs(origin.x - other.origin.x) <= tolerance &&
           std::abs(origin.y - other.origin.y) <= tolerance && matrix == other.matrix &&
           canvas == other.canvas;
}

const SampledCurve* Scene::find_curve(GraphId id) const {
    const auto entry = m_curves.find(id);
    return entry == m_curves.end() ? nullptr : &entry->second;
}

void Scene::update(const GraphList& graphs, const PlotTransform& transform) {
    reset_if_view_changed(transform);
    const std::vector<const Graph*> plotted = collect_plotted_graphs(graphs);
    const std::vector<const Graph*> outdated = find_outdated_graphs(plotted);
    remove_unplotted_curves(plotted);
    resample_curves(outdated, transform);
    update_intersections_if_graphs_changed(plotted, transform);
    refresh_axis_marker_colors(plotted);
}

void Scene::reset_if_view_changed(const PlotTransform& transform) {
    // A different view invalidates every sample.
    const ViewKey view{transform.to_screen_exact({0.0, 0.0}), transform.screen_matrix(),
                       transform.viewport().canvas()};
    if (m_last_view && m_last_view->is_close_to(view)) return;
    m_last_view = view;
    m_grid = plot::make_sample_grid(transform);
    m_curves.clear();
    m_intersected_versions.clear();
    m_cached_intersections.clear();
}

std::vector<const Graph*> Scene::collect_plotted_graphs(const GraphList& graphs) {
    // Hidden and broken graphs are not plotted.
    std::vector<const Graph*> plotted;
    for (const Graph& graph : graphs) {
        if (graph.is_plottable()) plotted.push_back(&graph);
    }
    return plotted;
}

std::vector<const Graph*> Scene::find_outdated_graphs(std::span<const Graph* const> plotted) const {
    // New or edited since they were sampled.
    std::vector<const Graph*> outdated;
    for (const Graph* graph : plotted) {
        const SampledCurve* sampled_curve = find_curve(graph->id());
        if (sampled_curve == nullptr || sampled_curve->revision != graph->revision())
            outdated.push_back(graph);
    }
    return outdated;
}

void Scene::remove_unplotted_curves(std::span<const Graph* const> plotted) {
    // Graphs that were removed, hidden or broken.
    std::erase_if(m_curves, [&](const auto& entry) {
        return std::ranges::none_of(plotted,
                                    [&](const Graph* graph) { return graph->id() == entry.first; });
    });
}

void Scene::resample_curves(std::span<const Graph* const> outdated,
                            const PlotTransform& transform) {
    if (outdated.empty()) return;
    std::vector<const Graph*> functions;
    std::vector<const Graph*> parametric;
    std::vector<const Graph*> implicit;
    for (const Graph* graph : outdated) {
        switch (graph->kind()) {
            case Graph::Kind::Function: functions.push_back(graph); break;
            case Graph::Kind::Parametric: parametric.push_back(graph); break;
            case Graph::Kind::Implicit: implicit.push_back(graph); break;
        }
    }
    sample_curves(functions);
    build_polylines(functions, transform);
    trace_parametric(parametric, transform);
    trace_implicit(implicit, transform);
}

void Scene::update_intersections_if_graphs_changed(std::span<const Graph* const> plotted,
                                                   const PlotTransform& transform) {
    m_search_count = 0;
    std::vector<GraphVersion> graph_versions;
    for (const Graph* graph : plotted) graph_versions.emplace_back(graph->id(), graph->revision());
    if (graph_versions == m_intersected_versions) return;
    update_intersections(plotted, transform);
    m_intersected_versions = std::move(graph_versions);
}

void Scene::refresh_axis_marker_colors(std::span<const Graph* const> plotted) {
    // A color change does not change the revision, so nothing above saw it.
    for (Intersection& point : m_intersections) {
        if (point.second) continue;
        const auto graph = std::ranges::find(plotted, point.first, &Graph::id);
        if (graph != plotted.end()) point.ring = (*graph)->color();
    }
}

void Scene::sample_curves(std::span<const Graph* const> outdated) {
    const std::size_t chunk_size =
        std::max(min_chunk, (m_grid.count * outdated.size()) / (4 * m_pool->concurrency()) + 1);

    std::vector<Chunk> chunks;
    for (const Graph* graph : outdated) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.assign(m_grid.count, std::numeric_limits<double>::quiet_NaN());
        curve.pieces.clear();
        for (std::size_t begin = 0; begin < m_grid.count; begin += chunk_size) {
            chunks.push_back({graph, &curve, begin, std::min(begin + chunk_size, m_grid.count)});
        }
    }

    m_pool->parallel_for(chunks.size(), [&](std::size_t i) {
        const Chunk& chunk = chunks[i];
        const auto expression = chunk.graph->expression_pool()->acquire();
        for (std::size_t sample_index = chunk.begin; sample_index < chunk.end; ++sample_index)
            chunk.curve->samples[sample_index] = expression(m_grid.u(sample_index));
    });
}

void Scene::build_polylines(std::span<const Graph* const> outdated,
                            const PlotTransform& transform) {
    m_pool->parallel_for(outdated.size(), [&](std::size_t i) {
        SampledCurve& curve = m_curves.at(outdated[i]->id());
        const auto expression = outdated[i]->expression_pool()->acquire();
        curve.pieces = plot::build_polylines(m_grid, curve.samples, transform,
                                             [&expression](double u) { return expression(u); });
    });
}

void Scene::trace_parametric(std::span<const Graph* const> outdated,
                             const PlotTransform& transform) {
    for (const Graph* graph : outdated) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.clear();
        curve.pieces.clear();
        curve.parameters.clear();
    }
    m_pool->parallel_for(outdated.size(), [&](std::size_t i) {
        const Graph& graph = *outdated[i];
        const auto x_expression = graph.expression_pool(0)->acquire();
        const auto y_expression = graph.expression_pool(1)->acquire();
        ParametricTrace trace = plot::trace_parametric(
            [&](double t) { return Vec2d{x_expression(t), y_expression(t)}; }, graph.range(),
            transform);
        SampledCurve& curve = m_curves.at(graph.id());
        curve.pieces = std::move(trace.pieces);
        curve.parameters = std::move(trace.parameters);
    });
}

void Scene::trace_implicit(std::span<const Graph* const> outdated, const PlotTransform& transform) {
    // One curve at a time, each evaluated in parallel: a curve's grid is
    // large, and loops nested in a pool task would run on one thread.
    for (const Graph* graph : outdated) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.clear();
        curve.parameters.clear();
        curve.pieces = plot::trace_implicit(*graph->expression_pool(), transform, m_pool);
    }
}

std::vector<Intersection> Scene::find_axis_crossings(const Graph& graph,
                                                     const PlotTransform& transform,
                                                     const sf::FloatRect& area) const {
    const auto expression = graph.expression_pool()->acquire();
    std::vector<Intersection> crossings;
    const auto add_crossing = [&](Vec2d point) {
        const sf::Vector2f screen = transform.to_screen(point);
        if (!area.contains(screen)) return;
        // A zero at u = 0 is also the value at 0: mark it once.
        for (const Intersection& other : crossings) {
            if ((other.screen - screen).length() < 1.0f) return;
        }
        crossings.push_back({point, screen, graph.id(), std::nullopt, graph.color()});
    };

    // Zeros: where the function meets the u axis, v = 0.
    const std::vector<double> zeros(m_grid.count, 0.0);
    for (const Vec2d point : plot::find_intersections(
             m_grid, m_curves.at(graph.id()).samples, zeros,
             [&expression](double u) { return expression(u); }, [](double) { return 0.0; })) {
        add_crossing({point.x, 0.0});
    }

    // The value at 0: where it meets the v axis, u = 0.
    if (const double v = expression(0.0); std::isfinite(v)) add_crossing({0.0, v});
    return crossings;
}

std::vector<Intersection> Scene::find_curve_axis_crossings(const Graph& graph,
                                                           const PlotTransform& transform,
                                                           const sf::FloatRect& area) const {
    const LeasedShape curve(graph, m_curves.at(graph.id()));
    std::vector<Intersection> crossings;
    for (const int axis : {0, 1}) {
        const std::vector<ScreenPolyline> pieces = plot::make_axis_pieces(axis, transform);
        for (const Vec2d point : plot::find_curve_intersections(
                 curve.shape(), plot::make_axis_shape(axis, pieces), transform)) {
            const sf::Vector2f screen = transform.to_screen(point);
            if (!area.contains(screen)) continue;
            // A crossing at the origin is on both axes: mark it once.
            const bool is_duplicate = std::ranges::any_of(
                crossings,
                [&](const Intersection& other) { return (other.screen - screen).length() < 1.0f; });
            if (!is_duplicate)
                crossings.push_back({point, screen, graph.id(), std::nullopt, graph.color()});
        }
    }
    return crossings;
}

std::vector<Vec2d> Scene::find_curve_intersections(const Graph& first, const Graph& second,
                                                   const PlotTransform& transform) const {
    if (first.is_function() && second.is_function()) {
        // Two functions share the sample grid: compare them sample by sample.
        // Leases from two different pools: each thread has its own copies.
        const auto first_expression = first.expression_pool()->acquire();
        const auto second_expression = second.expression_pool()->acquire();
        return plot::find_intersections(
            m_grid, m_curves.at(first.id()).samples, m_curves.at(second.id()).samples,
            [&first_expression](double u) { return first_expression(u); },
            [&second_expression](double u) { return second_expression(u); });
    }
    const LeasedShape first_shape(first, m_curves.at(first.id()));
    const LeasedShape second_shape(second, m_curves.at(second.id()));
    return plot::find_curve_intersections(first_shape.shape(), second_shape.shape(), transform);
}

std::vector<Intersection> Scene::find_intersections_between(const Graph& first, const Graph* second,
                                                            const PlotTransform& transform) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const sf::FloatRect area{
        canvas.position - sf::Vector2f(marker_margin, marker_margin),
        canvas.size + sf::Vector2f(2.0f * marker_margin, 2.0f * marker_margin)};
    if (second == nullptr) {
        return first.is_function() ? find_axis_crossings(first, transform, area)
                                   : find_curve_axis_crossings(first, transform, area);
    }
    std::vector<Intersection> points;
    for (const Vec2d point : find_curve_intersections(first, *second, transform)) {
        const sf::Vector2f screen = transform.to_screen(point);
        if (area.contains(screen)) points.push_back({point, screen, first.id(), second->id(), std::nullopt});
    }
    return points;
}

void Scene::update_intersections(std::span<const Graph* const> plotted,
                                 const PlotTransform& transform) {
    struct GraphPair {
        const Graph* first;
        const Graph* second;  ///< null for the axes
        GraphPairKey key;
    };
    const auto make_version = [](const Graph& graph) {
        return GraphVersion{graph.id(), graph.revision()};
    };

    // Every pair, then every graph with the axes: also the order of the points.
    std::vector<GraphPair> graph_pairs;
    for (std::size_t first_index = 0; first_index < plotted.size(); ++first_index) {
        for (std::size_t second_index = first_index + 1; second_index < plotted.size();
             ++second_index) {
            graph_pairs.push_back(
                {plotted[first_index],
                 plotted[second_index],
                 {make_version(*plotted[first_index]), make_version(*plotted[second_index])}});
        }
    }
    for (const Graph* graph : plotted)
        graph_pairs.push_back({graph, nullptr, {make_version(*graph), std::nullopt}});

    // Keep the results that still hold; the others are of graphs that were
    // edited, hidden or removed. What is missing is searched for, one task each.
    std::map<GraphPairKey, std::vector<Intersection>> intersections;
    std::vector<std::pair<const GraphPair*, std::vector<Intersection>*>> uncached_pairs;
    for (const GraphPair& graph_pair : graph_pairs) {
        if (auto cached = m_cached_intersections.extract(graph_pair.key)) {
            intersections.insert(std::move(cached));
        } else {
            uncached_pairs.emplace_back(
                &graph_pair,
                &intersections[graph_pair.key]);  // a map's elements stay where they are
        }
    }
    m_pool->parallel_for(uncached_pairs.size(), [&](std::size_t i) {
        const auto& [graph_pair, points] = uncached_pairs[i];
        *points =
            this->find_intersections_between(*graph_pair->first, graph_pair->second, transform);
    });
    m_cached_intersections = std::move(intersections);
    m_search_count = uncached_pairs.size();

    m_intersections.clear();
    for (const GraphPair& graph_pair : graph_pairs) {
        const std::vector<Intersection>& points = m_cached_intersections.at(graph_pair.key);
        m_intersections.insert(m_intersections.end(), points.begin(), points.end());
    }
}

}  // namespace gc::plot
