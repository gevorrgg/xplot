#include "plot/Picking.hpp"

#include "plot/Palette.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// Upper bound on evaluations per curve per pick.
constexpr double kMaxSamples = 4000.0;

}  // namespace

std::optional<CurvePoint> findCurvePointNear(const GraphList& graphs, const PlotTransform& transform,
                                             sf::Vector2f cursor, float maxDistance) {
    // A point within maxDistance pixels of the cursor lies between the
    // lines u = u₀ ± maxDistance / (pixels between u-lines), so only that
    // band of u needs checking. Within it, sample once per pixel along the
    // u axis: on steep curves the nearest point is not straight above or
    // below the cursor.
    const double uCursor = transform.toCoordinates(cursor).x;
    const double uReach = maxDistance / transform.pixelsBetweenULines();
    const double step = std::max(1.0 / transform.pixelsPerUnitU(), 2.0 * uReach / kMaxSamples);
    const auto steps = static_cast<long long>(std::ceil(uReach / step));

    std::optional<CurvePoint> best;
    float bestDistance = maxDistance;

    for (const Graph& graph : graphs) {
        if (!graph.isPlottable()) continue;

        for (long long n = -steps; n <= steps; ++n) {
            const double u = uCursor + static_cast<double>(n) * step;
            const double v = graph.evaluate(u);
            if (!std::isfinite(v)) continue;

            const sf::Vector2f screen = transform.toScreen({u, v});
            const float distance = (screen - cursor).length();
            if (distance < bestDistance) {
                bestDistance = distance;
                best = CurvePoint{graph.id(), graph.color(), {u, v}, screen};
            }
        }
    }
    return best;
}

std::optional<CurvePoint> findTracedPointNear(const GraphList& graphs, const Scene& scene,
                                                  const PlotTransform& transform, sf::Vector2f cursor,
                                                  float maxDistance) {
    std::optional<CurvePoint> best;
    float bestDistance = maxDistance;

    for (const Graph& graph : graphs) {
        if (!graph.isPlottable() || graph.isFunction()) continue;
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        // The closest point of each segment: segments are a few pixels
        // long, so this is the curve to within a fraction of a pixel.
        for (const ScreenPolyline& piece : curve->pieces) {
            for (std::size_t i = 1; i < piece.size(); ++i) {
                const sf::Vector2f a = piece[i - 1];
                const sf::Vector2f ab = piece[i] - a;
                const float lengthSquared = ab.lengthSquared();
                const float along =
                    lengthSquared > 0.0f ? std::clamp((cursor - a).dot(ab) / lengthSquared, 0.0f, 1.0f) : 0.0f;
                const sf::Vector2f closest = a + along * ab;
                const float distance = (closest - cursor).length();
                if (distance < bestDistance) {
                    bestDistance = distance;
                    best = CurvePoint{graph.id(), graph.color(), transform.toCoordinates(closest), closest};
                }
            }
        }
    }
    return best;
}

std::optional<CurvePoint> findIntersectionNear(const Scene& scene, sf::Vector2f cursor,
                                               float maxDistance) {
    std::optional<CurvePoint> best;
    float bestDistance = maxDistance;
    for (const Intersection& point : scene.intersections()) {
        const float distance = (point.screen - cursor).length();
        if (distance <= bestDistance) {
            bestDistance = distance;
            best = CurvePoint{point.first, point.ring, point.coordinates, point.screen,
                              CurvePoint::Kind::Intersection};
        }
    }
    return best;
}

std::optional<CurvePoint> findPointNear(const GraphList& graphs, const Scene& scene,
                                        const PlotTransform& transform, sf::Vector2f cursor,
                                        float maxDistance) {
    if (auto marker = findIntersectionNear(scene, cursor, maxDistance)) return marker;

    // The closer of the nearest function point and the nearest curve point.
    std::optional<CurvePoint> best = findCurvePointNear(graphs, transform, cursor, maxDistance);
    const float reach = best ? (best->screen - cursor).length() : maxDistance;
    if (auto point = findTracedPointNear(graphs, scene, transform, cursor, reach)) best = point;
    return best;
}

sf::Vector2f locate_basis_vector_tip(const PlotTransform& transform, BasisVector basis_vector) {
    return transform.toScreen(basis_vector == BasisVector::I ? Vec2d{1.0, 0.0} : Vec2d{0.0, 1.0});
}

std::optional<BasisVector> findBasisHandleNear(const PlotTransform& transform, sf::Vector2f cursor,
                                               float maxDistance) {
    std::optional<BasisVector> best;
    float bestDistance = maxDistance;
    for (const BasisVector basis_vector : {BasisVector::I, BasisVector::J}) {
        const float distance = (locate_basis_vector_tip(transform, basis_vector) - cursor).length();
        if (distance <= bestDistance) {
            bestDistance = distance;
            best = basis_vector;
        }
    }
    return best;
}

}  // namespace gc::plot
