#include "plot/geometry/Polyline.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace gc::plot {
namespace {

/// Miters are never longer than this many half-widths.
constexpr float miter_limit = 3.0f;

sf::Vector2f compute_join_offset(std::span<const sf::Vector2f> points, std::size_t point_index,
                                 float half_width);
sf::Vector2f normalize(sf::Vector2f vector);
sf::Vector2f rotate_quarter_turn(sf::Vector2f vector);

}  // namespace

void append_thick_polyline(sf::VertexArray& triangles, std::span<const sf::Vector2f> points,
                           float width, sf::Color color) {
    if (points.size() < 2) return;

    const float half_width = width / 2.0f;

    std::vector<sf::Vector2f> left;
    std::vector<sf::Vector2f> right;
    left.reserve(points.size());
    right.reserve(points.size());

    for (std::size_t i = 0; i < points.size(); ++i) {
        const sf::Vector2f offset = compute_join_offset(points, i, half_width);
        left.push_back(points[i] + offset);
        right.push_back(points[i] - offset);
    }

    for (std::size_t i = 0; i + 1 < points.size(); ++i) {
        triangles.append({left[i], color});
        triangles.append({right[i], color});
        triangles.append({left[i + 1], color});

        triangles.append({right[i], color});
        triangles.append({right[i + 1], color});
        triangles.append({left[i + 1], color});
    }
}

namespace {

/// Offset from point @p point_index to the edges of the thick line.
sf::Vector2f compute_join_offset(std::span<const sf::Vector2f> points, std::size_t point_index,
                                 float half_width) {
    const bool has_previous = point_index > 0;
    const bool has_next = point_index + 1 < points.size();

    const sf::Vector2f incoming =
        has_previous ? normalize(points[point_index] - points[point_index - 1]) : sf::Vector2f{};
    const sf::Vector2f outgoing =
        has_next ? normalize(points[point_index + 1] - points[point_index]) : incoming;
    const sf::Vector2f segment = has_previous ? incoming : outgoing;

    sf::Vector2f tangent = normalize(segment + outgoing);
    if (tangent == sf::Vector2f{}) tangent = segment;  // a 180° turn

    const sf::Vector2f join_direction = rotate_quarter_turn(tangent);
    const float cosine =
        std::max(join_direction.dot(rotate_quarter_turn(segment)), 1.0f / miter_limit);
    return join_direction * (half_width / cosine);
}

sf::Vector2f normalize(sf::Vector2f vector) {
    const float length = std::hypot(vector.x, vector.y);
    return length > 0.0f ? vector / length : sf::Vector2f{};
}

sf::Vector2f rotate_quarter_turn(sf::Vector2f vector) {
    return {-vector.y, vector.x};
}

}  // namespace

}  // namespace gc::plot
