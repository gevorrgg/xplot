#include "plot/Picking.hpp"

#include "plot/Palette.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// Upper bound on evaluations per curve per pick.
constexpr double max_samples = 4000.0;

}  // namespace

std::optional<CurvePoint> find_curve_point_near(const GraphList& graphs,
                                                const PlotTransform& transform, sf::Vector2f cursor,
                                                float max_distance) {
    // A point within max_distance pixels of the cursor lies between the
    // lines u = u₀ ± max_distance / (pixels between u-lines), so only that
    // band of u needs checking. Within it, sample once per pixel along the
    // u axis: on steep curves the nearest point is not straight above or
    // below the cursor.
    const double cursor_u = transform.to_coordinates(cursor).x;
    const double max_distance_u = max_distance / transform.pixels_between_u_lines();
    const double step =
        std::max(1.0 / transform.pixels_per_unit_u(), 2.0 * max_distance_u / max_samples);
    const auto steps = static_cast<long long>(std::ceil(max_distance_u / step));

    std::optional<CurvePoint> closest;
    float closest_distance = max_distance;

    for (const Graph& graph : graphs) {
        if (!graph.is_plottable()) continue;

        for (long long sample_index = -steps; sample_index <= steps; ++sample_index) {
            const double u = cursor_u + static_cast<double>(sample_index) * step;
            const double v = graph.evaluate(u);
            if (!std::isfinite(v)) continue;

            const sf::Vector2f screen = transform.to_screen({u, v});
            const float distance = (screen - cursor).length();
            if (distance < closest_distance) {
                closest_distance = distance;
                closest = CurvePoint{graph.id(), graph.color(), {u, v}, screen};
            }
        }
    }
    return closest;
}

std::optional<CurvePoint> find_traced_point_near(const GraphList& graphs, const Scene& scene,
                                                 const PlotTransform& transform,
                                                 sf::Vector2f cursor, float max_distance) {
    std::optional<CurvePoint> closest;
    float closest_distance = max_distance;

    for (const Graph& graph : graphs) {
        if (!graph.is_plottable() || graph.is_function()) continue;
        const SampledCurve* curve = scene.find_curve(graph.id());
        if (curve == nullptr) continue;

        // The closest point of each segment: segments are a few pixels
        // long, so this is the curve to within a fraction of a pixel.
        for (const ScreenPolyline& piece : curve->pieces) {
            for (std::size_t i = 1; i < piece.size(); ++i) {
                const sf::Vector2f start = piece[i - 1];
                const sf::Vector2f segment = piece[i] - start;
                const float length_squared = segment.lengthSquared();
                const float position_on_segment =
                    length_squared > 0.0f
                        ? std::clamp((cursor - start).dot(segment) / length_squared, 0.0f, 1.0f)
                        : 0.0f;
                const sf::Vector2f projection = start + position_on_segment * segment;
                const float distance = (projection - cursor).length();
                if (distance < closest_distance) {
                    closest_distance = distance;
                    closest = CurvePoint{graph.id(), graph.color(),
                                         transform.to_coordinates(projection), projection};
                }
            }
        }
    }
    return closest;
}

std::optional<CurvePoint> find_intersection_near(const Scene& scene, sf::Vector2f cursor,
                                                 float max_distance) {
    std::optional<CurvePoint> closest;
    float closest_distance = max_distance;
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

std::optional<CurvePoint> find_point_near(const GraphList& graphs, const Scene& scene,
                                          const PlotTransform& transform, sf::Vector2f cursor,
                                          float max_distance) {
    if (auto marker = find_intersection_near(scene, cursor, max_distance)) return marker;

    // The closer of the nearest function point and the nearest curve point.
    std::optional<CurvePoint> closest =
        find_curve_point_near(graphs, transform, cursor, max_distance);
    const float max_curve_distance = closest ? (closest->screen - cursor).length() : max_distance;
    if (auto point = find_traced_point_near(graphs, scene, transform, cursor, max_curve_distance))
        closest = point;
    return closest;
}

sf::Vector2f locate_basis_vector_tip(const PlotTransform& transform, BasisVector basis_vector) {
    return transform.to_screen(basis_vector == BasisVector::I ? Vec2d{1.0, 0.0} : Vec2d{0.0, 1.0});
}

std::optional<BasisVector> find_basis_handle_near(const PlotTransform& transform,
                                                  sf::Vector2f cursor, float max_distance) {
    std::optional<BasisVector> closest;
    float closest_distance = max_distance;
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
