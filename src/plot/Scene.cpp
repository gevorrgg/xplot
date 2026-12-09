#include "plot/Scene.hpp"

#include "plot/Intersections.hpp"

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

/// A range of samples of one curve, evaluated by one task.
struct Chunk {
    const Graph* graph;
    SampledCurve* curve;
    std::size_t begin;
    std::size_t end;
};

}  // namespace

const SampledCurve* Scene::curve(GraphId id) const {
    const auto found = m_curves.find(id);
    return found == m_curves.end() ? nullptr : &found->second;
}

void Scene::update(const GraphList& graphs, const PlotTransform& transform) {
    // A different view invalidates every sample.
    const ViewKey view{transform.toScreenExact({0.0, 0.0}), transform.screenMatrix(),
                       transform.viewport().canvas()};
    if (m_view != view) {
        m_view = view;
        m_grid = sampleGrid(transform);
        m_curves.clear();
        m_intersectionInputs.clear();
    }

    // Forget graphs that were removed, hidden or broken; find the ones that
    // are new or edited.
    std::vector<const Graph*> plotted;
    std::vector<const Graph*> stale;
    for (const Graph& graph : graphs) {
        if (!graph.isPlottable()) continue;
        plotted.push_back(&graph);
        const SampledCurve* existing = curve(graph.id());
        if (existing == nullptr || existing->revision != graph.revision()) stale.push_back(&graph);
    }
    std::erase_if(m_curves, [&](const auto& entry) {
        return std::ranges::none_of(plotted, [&](const Graph* g) { return g->id() == entry.first; });
    });

    const auto isFunction = [](const Graph* graph) { return !graph->isParametric(); };
    if (!stale.empty()) {
        std::vector<const Graph*> functions;
        std::vector<const Graph*> parametric;
        for (const Graph* graph : stale) (isFunction(graph) ? functions : parametric).push_back(graph);
        sampleCurves(functions);
        buildPolylines(functions, transform);
        traceParametric(parametric, transform);
    }

    std::vector<const Graph*> functions;
    std::vector<std::pair<GraphId, std::uint64_t>> inputs;
    for (const Graph* graph : plotted | std::views::filter(isFunction)) {
        functions.push_back(graph);
        inputs.emplace_back(graph->id(), graph->revision());
    }
    if (inputs != m_intersectionInputs) {
        findAllIntersections(functions, transform);
        m_intersectionInputs = std::move(inputs);
    }
}

void Scene::sampleCurves(std::span<const Graph* const> stale) {
    const std::size_t chunkSize =
        std::max(kMinChunk, (m_grid.count * stale.size()) / (4 * m_pool->concurrency()) + 1);

    std::vector<Chunk> chunks;
    for (const Graph* graph : stale) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.values.assign(m_grid.count, std::numeric_limits<double>::quiet_NaN());
        curve.pieces.clear();
        for (std::size_t begin = 0; begin < m_grid.count; begin += chunkSize) {
            chunks.push_back({graph, &curve, begin, std::min(begin + chunkSize, m_grid.count)});
        }
    }

    m_pool->parallelFor(chunks.size(), [&](std::size_t i) {
        const Chunk& chunk = chunks[i];
        const auto f = chunk.graph->evaluators()->acquire();
        for (std::size_t n = chunk.begin; n < chunk.end; ++n) chunk.curve->values[n] = f(m_grid.u(n));
    });
}

void Scene::buildPolylines(std::span<const Graph* const> stale, const PlotTransform& transform) {
    m_pool->parallelFor(stale.size(), [&](std::size_t i) {
        SampledCurve& curve = m_curves.at(stale[i]->id());
        curve.pieces = plot::buildPolylines(m_grid, curve.values, transform);
    });
}

void Scene::traceParametric(std::span<const Graph* const> stale, const PlotTransform& transform) {
    for (const Graph* graph : stale) {
        SampledCurve& curve = m_curves[graph->id()];
        curve.revision = graph->revision();
        curve.values.clear();
        curve.pieces.clear();
    }
    m_pool->parallelFor(stale.size(), [&](std::size_t i) {
        const Graph& graph = *stale[i];
        const auto x = graph.evaluators(0)->acquire();
        const auto y = graph.evaluators(1)->acquire();
        m_curves.at(graph.id()).pieces =
            sampleParametric([&](double t) { return Vec2d{x(t), y(t)}; }, graph.range(), transform);
    });
}

void Scene::findAllIntersections(std::span<const Graph* const> plotted,
                                 const PlotTransform& transform) {
    std::vector<std::pair<const Graph*, const Graph*>> pairs;
    for (std::size_t a = 0; a < plotted.size(); ++a) {
        for (std::size_t b = a + 1; b < plotted.size(); ++b) pairs.emplace_back(plotted[a], plotted[b]);
    }

    std::vector<std::vector<Intersection>> found(pairs.size());
    const sf::FloatRect& canvas = transform.viewport().canvas();
    const sf::FloatRect area{canvas.position - sf::Vector2f(kMarkerMargin, kMarkerMargin),
                             canvas.size + sf::Vector2f(2.0f * kMarkerMargin, 2.0f * kMarkerMargin)};

    m_pool->parallelFor(pairs.size(), [&](std::size_t i) {
        const auto [first, second] = pairs[i];
        // Leases from two different pools: each thread has its own copies.
        const auto f = first->evaluators()->acquire();
        const auto g = second->evaluators()->acquire();
        const auto points = findIntersections(
            m_grid, m_curves.at(first->id()).values, m_curves.at(second->id()).values,
            [&f](double u) { return f(u); }, [&g](double u) { return g(u); });

        for (const Vec2d point : points) {
            const sf::Vector2f screen = transform.toScreen(point);
            if (area.contains(screen)) found[i].push_back({point, screen, first->id(), second->id()});
        }
    });

    m_intersections.clear();
    for (const auto& pairPoints : found) {
        m_intersections.insert(m_intersections.end(), pairPoints.begin(), pairPoints.end());
    }
}

}  // namespace gc::plot
