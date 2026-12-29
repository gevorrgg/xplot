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
    const double cursor_u = transform.toCoordinates(cursor).x;
    const double max_distance_u = maxDistance / transform.pixelsBetweenULines();
    const double step =
        std::max(1.0 / transform.pixelsPerUnitU(), 2.0 * max_distance_u / kMaxSamples);
    const auto steps = static_cast<long long>(std::ceil(max_distance_u / step));

    std::optional<CurvePoint> closest;
    float closest_distance = maxDistance;

    for (const Graph& graph : graphs) {
        if (!graph.isPlottable()) continue;

        for (long long sample_index = -steps; sample_index <= steps; ++sample_index) {
            const double u = cursor_u + static_cast<double>(sample_index) * step;
            const double v = graph.evaluate(u);
            if (!std::isfinite(v)) continue;

            const sf::Vector2f screen = transform.toScreen({u, v});
            const float distance = (screen - cursor).length();
            if (distance < closest_distance) {
                closest_distance = distance;
                closest = CurvePoint{graph.id(), graph.color(), {u, v}, screen};
            }
        }
    }
    return closest;
}

std::optional<CurvePoint> findTracedPointNear(const GraphList& graphs, const Scene& scene,
                                                  const PlotTransform& transform, sf::Vector2f cursor,
                                                  float maxDistance) {
    std::optional<CurvePoint> closest;
    float closest_distance = maxDistance;

    for (const Graph& graph : graphs) {
        if (!graph.isPlottable() || graph.isFunction()) continue;
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        // The closest point of each segment: segments are a few pixels
        // long, so this is the curve to within a fraction of a pixel.
        for (const ScreenPolyline& piece : curve->pieces) {
            for (std::size_t i = 1; i < piece.size(); ++i) {
                const sf::Vector2f start = piece[i - 1];
                const sf::Vector2f segment = piece[i] - start;
                const float lengthSquared = segment.lengthSquared();
                const float position_on_segment =
                    lengthSquared > 0.0f
                        ? std::clamp((cursor - start).dot(segment) / lengthSquared, 0.0f, 1.0f)
                        : 0.0f;
                const sf::Vector2f projection = start + position_on_segment * segment;
                const float distance = (projection - cursor).length();
                if (distance < closest_distance) {
                    closest_distance = distance;
                    closest = CurvePoint{graph.id(), graph.color(),
                                         transform.toCoordinates(projection), projection};
                }
            }
        }
    }
    return closest;
}

std::optional<CurvePoint> findIntersectionNear(const Scene& scene, sf::Vector2f cursor,
                                               float maxDistance) {
    std::optional<CurvePoint> closest;
    float closest_distance = maxDistance;
    for (const Intersection& point : scene.intersections()) {
        const float distance = (point.screen - cursor).length();
        if (distance <= closest_distance) {
            closest_distance = distance;
            closest = CurvePoint{point.first, point.ring, point.coordinates, point.screen,
                                 CurvePoint::Kind::Intersection};
        }
    }
    return closest;
}

std::optional<CurvePoint> findPointNear(const GraphList& graphs, const Scene& scene,
                                        const PlotTransform& transform, sf::Vector2f cursor,
                                        float maxDistance) {
    if (auto marker = findIntersectionNear(scene, cursor, maxDistance)) return marker;

    // The closer of the nearest function point and the nearest curve point.
    std::optional<CurvePoint> closest = findCurvePointNear(graphs, transform, cursor, maxDistance);
    const float max_curve_distance = closest ? (closest->screen - cursor).length() : maxDistance;
    if (auto point = findTracedPointNear(graphs, scene, transform, cursor, max_curve_distance))
        closest = point;
    return closest;
}

sf::Vector2f locate_basis_vector_tip(const PlotTransform& transform, BasisVector basis_vector) {
    return transform.toScreen(basis_vector == BasisVector::I ? Vec2d{1.0, 0.0} : Vec2d{0.0, 1.0});
}

std::optional<BasisVector> findBasisHandleNear(const PlotTransform& transform, sf::Vector2f cursor,
                                               float maxDistance) {
    std::optional<BasisVector> closest;
    float closest_distance = maxDistance;
    for (const BasisVector basis_vector : {BasisVector::I, BasisVector::J}) {
        const float distance = (locate_basis_vector_tip(transform, basis_vector) - cursor).length();
        if (distance <= closest_distance) {
            closest_distance = distance;
            closest = basis_vector;
        }
    }
    return closest;
}

}  // namespace gc::plot
