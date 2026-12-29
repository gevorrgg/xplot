#pragma once

/// @file PointText.hpp
/// @brief The coordinates of a point as text, as precise as the zoom.

#include "math/NumberFormat.hpp"
#include "plot/geometry/Vec2.hpp"

#include <string>

namespace gc::ui {

/// The two coordinates of a point, ready to show.
struct PointText {
    std::string x;  ///< the first coordinate
    std::string y;  ///< the second coordinate
};

/// Writes @p coordinates with enough digits to tell neighbouring pixels apart.
/// @param coordinates the point, in the current basis.
/// @param units_per_pixel plot::PlotTransform::units_per_pixel().
[[nodiscard]] inline PointText describe_point(plot::Vec2d coordinates,
                                              plot::Vec2d units_per_pixel) {
    const auto text = [](double value, double resolution) {
        return math::format_number(value, math::choose_significant_digits(value, resolution));
    };
    return {text(coordinates.x, units_per_pixel.x), text(coordinates.y, units_per_pixel.y)};
}

}  // namespace gc::ui
