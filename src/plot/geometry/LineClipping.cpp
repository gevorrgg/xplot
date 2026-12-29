#include "plot/geometry/LineClipping.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace gc::plot {
namespace {

bool clip_to_slab(double point, double direction, double min, double max, ParameterRange& range);

}  // namespace

std::optional<ParameterRange> clip_line(Vec2d point, Vec2d direction, const sf::FloatRect& rect) {
    if (direction == Vec2d{}) return std::nullopt;

    constexpr double infinity = std::numeric_limits<double>::infinity();
    ParameterRange range{-infinity, infinity};

    const double left = rect.position.x;
    const double top = rect.position.y;
    const double right = left + rect.size.x;
    const double bottom = top + rect.size.y;

    if (!clip_to_slab(point.x, direction.x, left, right, range)) return std::nullopt;
    if (!clip_to_slab(point.y, direction.y, top, bottom, range)) return std::nullopt;
    return range;
}

namespace {

/// Narrows @p range to the t where point + t·direction lies in the slab
/// [min, max] along one axis. Returns false if nothing is left.
bool clip_to_slab(double point, double direction, double min, double max, ParameterRange& range) {
    if (direction == 0.0) return point >= min && point <= max;  // parallel to the slab

    double entry = (min - point) / direction;
    double exit = (max - point) / direction;
    if (entry > exit) std::swap(entry, exit);

    range.from = std::max(range.from, entry);
    range.to = std::min(range.to, exit);
    return range.from <= range.to;
}

}  // namespace

}  // namespace gc::plot
