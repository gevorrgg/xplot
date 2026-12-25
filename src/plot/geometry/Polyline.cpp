#include "plot/geometry/Polyline.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace gc::plot {
namespace {

/// Miters are never longer than this many half-widths.
constexpr float kMiterLimit = 3.0f;

sf::Vector2f normalized(sf::Vector2f v) {
    const float length = std::hypot(v.x, v.y);
    return length > 0.0f ? v / length : sf::Vector2f{};
}

sf::Vector2f perpendicular(sf::Vector2f v) { return {-v.y, v.x}; }

/// Offset from point @p i to the edges of the thick line.
sf::Vector2f joinOffset(std::span<const sf::Vector2f> points, std::size_t i, float halfWidth) {
    const bool hasPrev = i > 0;
    const bool hasNext = i + 1 < points.size();

    const sf::Vector2f incoming = hasPrev ? normalized(points[i] - points[i - 1]) : sf::Vector2f{};
    const sf::Vector2f outgoing = hasNext ? normalized(points[i + 1] - points[i]) : incoming;
    const sf::Vector2f segment = hasPrev ? incoming : outgoing;

    sf::Vector2f tangent = normalized(segment + outgoing);
    if (tangent == sf::Vector2f{}) tangent = segment;  // a 180° turn

    const sf::Vector2f miter = perpendicular(tangent);
    const float cosine = std::max(miter.dot(perpendicular(segment)), 1.0f / kMiterLimit);
    return miter * (halfWidth / cosine);
}

}  // namespace

void appendThickPolyline(sf::VertexArray& triangles, std::span<const sf::Vector2f> points,
                         float width, sf::Color color) {
    if (points.size() < 2) return;

    const float halfWidth = width / 2.0f;

    std::vector<sf::Vector2f> left;
    std::vector<sf::Vector2f> right;
    left.reserve(points.size());
    right.reserve(points.size());

    for (std::size_t i = 0; i < points.size(); ++i) {
        const sf::Vector2f offset = joinOffset(points, i, halfWidth);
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

}  // namespace gc::plot
