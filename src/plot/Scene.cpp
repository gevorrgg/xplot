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
constexpr std::size_t kMinChunk = 256;

/// Intersection markers this far outside the canvas (in pixels) are still
/// kept, so a marker on the edge is drawn whole.
constexpr float kMarkerMargin = 8.0f;

/// A graph as the intersection search sees it, evaluated through leases
/// held by the task: neither copyable nor movable, because the shape's
/// functions point into it.
class LeasedShape {
public:
    LeasedShape(const Graph& graph, const SampledCurve& curve)
        : m_first(graph.expression_pool(0)->acquire()) {
        switch (graph.kind()) {
            case Graph::Kind::Function:
                m_shape =
                    make_function_shape(curve.pieces, [this](double u) { return m_first(u); });
                break;
            case Graph::Kind::Parametric:
                m_second.emplace(graph.expression_pool(1)->acquire());
                m_shape = make_parametric_shape(curve.pieces, curve.parameters, [this](double t) {
                    return Vec2d{m_first(t), (*m_second)(t)};
                });
                break;
            case Graph::Kind::Implicit:
                m_shape = make_implicit_shape(curve.pieces,
                                              [this](Vec2d p) { return m_first(p.x, p.y); });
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

bool Scene::ViewKey::matches(const ViewKey& other) const {
    constexpr double kTolerance = 1e-6;  // pixels: far below anything visible
    return std::abs(origin.x - other.origin.x) <= kTolerance && std::abs(origin.y - other.origin.y) <= kTolerance &&
           matrix == other.matrix && canvas == other.canvas;
}

const SampledCurve* Scene::find_curve(GraphId id) const {
    const auto found = m_curves.find(id);
    return found == m_curves.end() ? nullptr : &found->second;
}

void Scene::update(const GraphList& graphs, const PlotTransform& transform) {
    resetIfTheViewChanged(transform);
    const std::vector<const Graph*> plotted = collectPlottedGraphs(graphs);
    const std::vector<const Graph*> stale = findStaleGraphs(plotted);
    removeUnplottedCurves(plotted);
    resample(stale, transform);
    updateIntersectionsIfGraphsChanged(plotted, transform);
    refreshAxisMarkerColors(plotted);
}

void Scene::resetIfTheViewChanged(const PlotTransform& transform) {
    // A different view invalidates every sample.
    const ViewKey view{transform.toScreenExact({0.0, 0.0}), transform.screenMatrix(),
                       transform.viewport().canvas()};
    if (m_view && m_view->matches(view)) return;
    m_view = view;
    m_grid = make_sample_grid(transform);
    m_curves.clear();
    m_intersectionInputs.clear();
    m_found.clear();
}

std::vector<const Graph*> Scene::collectPlottedGraphs(const GraphList& graphs) {
    // Hidden and broken graphs are not plotted.
    std::vector<const Graph*> plotted;
    for (const Graph& graph : graphs) {
        if (graph.isPlottable()) plotted.push_back(&graph);
    }
    return plotted;
}

std::vector<const Graph*> Scene::findStaleGraphs(std::span<const Graph* const> plotted) const {
    // New or edited since they were sampled.
    std::vector<const Graph*> stale;
    for (const Graph* graph : plotted) {
        const SampledCurve* existing = find_curve(graph->id());
        if (existing == nullptr || existing->revision != graph->revision()) stale.push_back(graph);
    }
    return stale;
}

void Scene::removeUnplottedCurves(std::span<const Graph* const> plotted) {
    // Graphs that were removed, hidden or broken.
    std::erase_if(m_curves, [&](const auto& entry) {
        return std::ranges::none_of(plotted, [&](const Graph* g) { return g->id() == entry.first; });
    });
}

void Scene::resample(std::span<const Graph* const> stale, const PlotTransform& transform) {
    if (stale.empty()) return;
    std::vector<const Graph*> functions;
    std::vector<const Graph*> parametric;
    std::vector<const Graph*> implicit;
    for (const Graph* graph : stale) {
        switch (graph->kind()) {
            case Graph::Kind::Function: functions.push_back(graph); break;
            case Graph::Kind::Parametric: parametric.push_back(graph); break;
            case Graph::Kind::Implicit: implicit.push_back(graph); break;
        }
    }
    sampleCurves(functions);
    buildPolylines(functions, transform);
    traceParametric(parametric, transform);
    traceImplicit(implicit, transform);
}

void Scene::updateIntersectionsIfGraphsChanged(std::span<const Graph* const> plotted, const PlotTransform& transform) {
    m_searchesRun = 0;
    std::vector<Version> inputs;
    for (const Graph* graph : plotted) inputs.emplace_back(graph->id(), graph->revision());
    if (inputs == m_intersectionInputs) return;
    updateIntersections(plotted, transform);
    m_intersectionInputs = std::move(inputs);
}

void Scene::refreshAxisMarkerColors(std::span<const Graph* const> plotted) {
    // A color change does not change the revision, so nothing above saw it.
    for (Intersection& point : m_intersections) {
        if (point.second) continue;
        const auto graph = std::ranges::find(plotted, point.first, &Graph::id);
        if (graph != plotted.end()) point.ring = (*graph)->color();
    }
}

void Scene::sampleCurves(std::span<const Graph* const> stale) {
    const std::size_t chunkSize =
        std::max(kMinChunk, (m_grid.count * stale.size()) / (4 * m_pool->concurrency()) + 1);

    std::vector<Chunk> chunks;
    for (const Graph* graph : stale) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.assign(m_grid.count, std::numeric_limits<double>::quiet_NaN());
        curve.pieces.clear();
        for (std::size_t begin = 0; begin < m_grid.count; begin += chunkSize) {
            chunks.push_back({graph, &curve, begin, std::min(begin + chunkSize, m_grid.count)});
        }
    }

    m_pool->parallelFor(chunks.size(), [&](std::size_t i) {
        const Chunk& chunk = chunks[i];
        const auto f = chunk.graph->expression_pool()->acquire();
        for (std::size_t n = chunk.begin; n < chunk.end; ++n)
            chunk.curve->samples[n] = f(m_grid.u(n));
    });
}

void Scene::buildPolylines(std::span<const Graph* const> stale, const PlotTransform& transform) {
    m_pool->parallelFor(stale.size(), [&](std::size_t i) {
        SampledCurve& curve = m_curves.at(stale[i]->id());
        const auto f = stale[i]->expression_pool()->acquire();
        curve.pieces =
            plot::buildPolylines(m_grid, curve.samples, transform, [&f](double u) { return f(u); });
    });
}

void Scene::traceParametric(std::span<const Graph* const> stale, const PlotTransform& transform) {
    for (const Graph* graph : stale) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.clear();
        curve.pieces.clear();
        curve.parameters.clear();
    }
    m_pool->parallelFor(stale.size(), [&](std::size_t i) {
        const Graph& graph = *stale[i];
        const auto x = graph.expression_pool(0)->acquire();
        const auto y = graph.expression_pool(1)->acquire();
        ParametricTrace trace =
            plot::traceParametric([&](double t) { return Vec2d{x(t), y(t)}; }, graph.range(), transform);
        SampledCurve& curve = m_curves.at(graph.id());
        curve.pieces = std::move(trace.pieces);
        curve.parameters = std::move(trace.parameters);
    });
}

void Scene::traceImplicit(std::span<const Graph* const> stale, const PlotTransform& transform) {
    // One curve at a time, each evaluated in parallel: a curve's grid is
    // large, and loops nested in a pool task would run on one thread.
    for (const Graph* graph : stale) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.samples.clear();
        curve.parameters.clear();
        curve.pieces = plot::traceImplicit(*graph->expression_pool(), transform, m_pool);
    }
}

std::vector<Intersection> Scene::findAxisCrossings(const Graph& graph, const PlotTransform& transform,
                                                   const sf::FloatRect& area) const {
    const auto f = graph.expression_pool()->acquire();
    std::vector<Intersection> crossings;
    const auto add = [&](Vec2d point) {
        const sf::Vector2f screen = transform.toScreen(point);
        if (!area.contains(screen)) return;
        // A zero at u = 0 is also the value at 0: mark it once.
        for (const Intersection& other : crossings) {
            if ((other.screen - screen).length() < 1.0f) return;
        }
        crossings.push_back({point, screen, graph.id(), std::nullopt, graph.color()});
    };

    // Zeros: where the function meets the u axis, v = 0.
    const std::vector<double> zeros(m_grid.count, 0.0);
    for (const Vec2d point : findIntersections(
             m_grid, m_curves.at(graph.id()).samples, zeros, [&f](double u) { return f(u); },
             [](double) { return 0.0; })) {
        add({point.x, 0.0});
    }

    // The value at 0: where it meets the v axis, u = 0.
    if (const double v = f(0.0); std::isfinite(v)) add({0.0, v});
    return crossings;
}

std::vector<Intersection> Scene::findCurveAxisCrossings(const Graph& graph, const PlotTransform& transform,
                                                        const sf::FloatRect& area) const {
    const LeasedShape curve(graph, m_curves.at(graph.id()));
    std::vector<Intersection> crossings;
    for (const int axis : {0, 1}) {
        const std::vector<ScreenPolyline> pieces = make_axis_pieces(axis, transform);
        for (const Vec2d point : plot::findCurveIntersections(
                 curve.shape(), make_axis_shape(axis, pieces), transform)) {
            const sf::Vector2f screen = transform.toScreen(point);
            if (!area.contains(screen)) continue;
            // A crossing at the origin is on both axes: mark it once.
            const bool seen = std::ranges::any_of(
                crossings, [&](const Intersection& other) { return (other.screen - screen).length() < 1.0f; });
            if (!seen) crossings.push_back({point, screen, graph.id(), std::nullopt, graph.color()});
        }
    }
    return crossings;
}

std::vector<Vec2d> Scene::findCurveIntersections(const Graph& first, const Graph& second,
                                                 const PlotTransform& transform) const {
    if (first.isFunction() && second.isFunction()) {
        // Two functions share the sample grid: compare them sample by sample.
        // Leases from two different pools: each thread has its own copies.
        const auto f = first.expression_pool()->acquire();
        const auto g = second.expression_pool()->acquire();
        return findIntersections(
            m_grid, m_curves.at(first.id()).samples, m_curves.at(second.id()).samples,
            [&f](double u) { return f(u); }, [&g](double u) { return g(u); });
    }
    const LeasedShape a(first, m_curves.at(first.id()));
    const LeasedShape b(second, m_curves.at(second.id()));
    return plot::findCurveIntersections(a.shape(), b.shape(), transform);
}

std::vector<Intersection> Scene::search(const Graph& first, const Graph* second,
                                        const PlotTransform& transform) const {
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const sf::FloatRect area{canvas.position - sf::Vector2f(kMarkerMargin, kMarkerMargin),
                             canvas.size + sf::Vector2f(2.0f * kMarkerMargin, 2.0f * kMarkerMargin)};
    if (second == nullptr) {
        return first.isFunction() ? findAxisCrossings(first, transform, area)
                                  : findCurveAxisCrossings(first, transform, area);
    }
    std::vector<Intersection> points;
    for (const Vec2d point : findCurveIntersections(first, *second, transform)) {
        const sf::Vector2f screen = transform.toScreen(point);
        if (area.contains(screen)) points.push_back({point, screen, first.id(), second->id(), std::nullopt});
    }
    return points;
}

void Scene::updateIntersections(std::span<const Graph* const> plotted, const PlotTransform& transform) {
    struct Search {
        const Graph* first;
        const Graph* second;  ///< null for the axes
        SearchKey key;
    };
    const auto version = [](const Graph& graph) { return Version{graph.id(), graph.revision()}; };

    // Every pair, then every graph with the axes: also the order of the points.
    std::vector<Search> wanted;
    for (std::size_t a = 0; a < plotted.size(); ++a) {
        for (std::size_t b = a + 1; b < plotted.size(); ++b) {
            wanted.push_back({plotted[a], plotted[b], {version(*plotted[a]), version(*plotted[b])}});
        }
    }
    for (const Graph* graph : plotted) wanted.push_back({graph, nullptr, {version(*graph), std::nullopt}});

    // Keep the results that still hold; the others are of graphs that were
    // edited, hidden or removed. What is missing is searched for, one task each.
    std::map<SearchKey, std::vector<Intersection>> found;
    std::vector<std::pair<const Search*, std::vector<Intersection>*>> missing;
    for (const Search& search : wanted) {
        if (auto known = m_found.extract(search.key)) {
            found.insert(std::move(known));
        } else {
            missing.emplace_back(&search, &found[search.key]);  // a map's elements stay where they are
        }
    }
    m_pool->parallelFor(missing.size(), [&](std::size_t i) {
        const auto& [search, points] = missing[i];
        *points = this->search(*search->first, search->second, transform);
    });
    m_found = std::move(found);
    m_searchesRun = missing.size();

    m_intersections.clear();
    for (const Search& search : wanted) {
        const std::vector<Intersection>& points = m_found.at(search.key);
        m_intersections.insert(m_intersections.end(), points.begin(), points.end());
    }
}

}  // namespace gc::plot
